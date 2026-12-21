/*
 * rdcumark.c - RDCUMARK.EXE (x86) and RDCUMK64.EXE (x64): the safe-removal
 * mark service, rdcumark (xHCI98's design record 21 section 7.4, revision
 * 3, and its roadmap-usb4.md tasks 42-0.4 and 42-A.5; the decision of
 * xHCI98's owner that the writer of the mark is a privileged NT service;
 * here design record 0017, sections 3.6 and 3.9, and task 9.7).
 *
 * WHAT IT DOES, and nothing else. A device behind a verified tunnel port
 * of rdcucm.sys carries the driver's child filter only while the stack the
 * bridge filter attached it to lasts; a disable and enable, a driver
 * install or update rebuild that stack from the registry and lose it. The
 * mark is a device-specific LowerFilters value naming rdcucm on the unit's
 * own devnode, which the PnP manager reads at every rebuild. This service
 * writes it for each unit the driver reports on an active member, after
 * checking the notice against Windows (the member a devnode at the active
 * member's location, the unit a child devnode of it at the entry's
 * location, never a protected device, the name not yet there), records
 * what it wrote under Services\rdcumark\Marks before it writes, removes
 * its own name when the unit leaves or is no longer behind an active
 * member of a verifiable domain, catches up at its start on departures it
 * missed (and once a day on marks left unrecorded), restarts a first plug
 * the rebuild overtook through the documented, veto-respecting property
 * change (DIF_PROPERTYCHANGE, DICS_PROPCHANGE) once per unit, and writes
 * the driver's eject confirmation for a unit Windows holds for eject
 * (problem 47) on Windows XP and later. It never offers a general registry
 * write and answers nothing but the service controller.
 *
 * A DOMAIN THAT CANNOT BE VERIFIED neither writes nor removes (decision
 * M11): an NHI not answering, inert, contained, stopping, or an epoch
 * that changed between the two reads skips the poll for its units.
 *
 * THE MUTEXES. Global\RdcuMarkWrite around every record-and-write and
 * every removal, which the installer takes for its own inventory and
 * removals; Global\RdcuInstTbAsk, the tools' eject mutex, around the
 * restart's fresh reads and its call, so no restart runs inside an eject
 * of the tools and no eject inside a restart.
 *
 * TARGETS AND BUILDS. Windows 2000 to 10, both architectures, installed by
 * the installer only with the Thunderbolt 3 / USB4 component, its
 * executable in %SystemRoot%\system32 (the native one: the 64-bit build on
 * x64). ANSI C89 built with MSVC 6.0 as RDCUMARK.EXE and with WDK 7.1's
 * amd64 compiler as RDCUMK64.EXE (scripts/build-mark.ps1); every SetupAPI and
 * configuration-manager routine is looked up at run time, so the import
 * table names KERNEL32 and ADVAPI32 alone. The 32-bit build under WOW64
 * refuses to run: device installation actions from a 32-bit process on
 * 64-bit Windows fail (ERROR_IN_WOW64).
 *
 * SWITCHES. None: run as the service (the service controller starts it).
 * -selftest: the pure half over canned answers. -once: one poll in the
 * console, as the service would make it, for a test guest. -register and
 * -unregister: the service's registration by hand in a test guest, before
 * the installer's hooks (42-A.5's legs); the installer does this in a
 * release. Never on a development host.
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <setupapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "../include/rdcu_version.h"
#include "../include/rdcu_cm_query.h"
#include "rdcu_mark_core.h"
#include "../installer/rdcu_inst_bootp.h"

#define XHCIMARK_VERSION XHCI_VER_STR

#define MK_SERVICE          "rdcumark"
#define MK_DISPLAY          "Thunderbolt safe-removal mark service (RDC)"
#define MK_SVC_KEY          "SYSTEM\\CurrentControlSet\\Services\\rdcumark"
#define MK_MARKS_KEY        MK_SVC_KEY "\\Marks"
#define MK_PARAMS_KEY       MK_SVC_KEY "\\Parameters"
#define MK_WRITE_MUTEX      "Global\\RdcuMarkWrite"
#define MK_EJECT_MUTEX      "Global\\RdcuInstTbAsk"
#define MK_LOG_DIR          "\\LogFiles\\RdcUsb"
#define MK_LOG_NAME         "\\RDCUMARK.LOG"
#define MK_LOG_DEFAULT      262144UL
#define MK_INVENTORY_MS     60000UL
#define MK_RETRY_MS         60000UL

#define MK_MAX_NODES        2048
#define MK_MAX_NHIS         16
#define MK_MAX_TRIED        2048    /* every entry of every answer, and more */
#define MK_MAX_RECORDS      65536

/* The configuration manager's numbers (WDK 7.1 cfgmgr32.h and cfg.h, the
 * same in the Windows 2000 DDK's). */
#define MK_CR_SUCCESS               0x00000000UL
#define MK_CR_NO_SUCH_DEVNODE       0x0000000DUL
#define MK_CR_BUFFER_SMALL          0x0000001AUL
#define MK_CR_NO_SUCH_VALUE         0x00000025UL
#define MK_CM_LOCATE_NORMAL         0x00000000UL
#define MK_CM_LOCATE_PHANTOM        0x00000001UL
#define MK_CM_DRP_HARDWAREID        0x00000002UL
#define MK_CM_DRP_COMPATIBLEIDS     0x00000003UL
#define MK_CM_DRP_SERVICE           0x00000005UL
#define MK_CM_DRP_DRIVER            0x0000000AUL
#define MK_CM_DRP_CAPABILITIES      0x00000010UL
#define MK_CM_DRP_CONFIGFLAGS       0x0000000BUL
#define MK_CM_DRP_LOWERFILTERS      0x00000013UL
#define MK_CM_DRP_BUSNUMBER         0x00000016UL
#define MK_CM_DRP_ADDRESS           0x0000001DUL
#define MK_DN_STARTED               0x00000008UL
#define MK_DN_HAS_PROBLEM           0x00000400UL
#define MK_PROB_HELD_FOR_EJECT      0x0000002FUL
#define MK_SPDRP_LOWERFILTERS       0x00000012UL
#define MK_DIF_PROPERTYCHANGE       0x00000012UL
#define MK_DICS_PROPCHANGE          0x00000003UL
#define MK_DICS_FLAG_GLOBAL         0x00000001UL
#define MK_DI_NEEDRESTART           0x00000080UL
#define MK_DI_NEEDREBOOT            0x00000100UL
#define MK_CM_SETUP_DEVNODE_READY   0x00000000UL

/* ======================================================================== */
/* The routines looked up at run time                                       */
/* ======================================================================== */

typedef DWORD (WINAPI *PFN_CM_LOCATE)(DWORD *, char *, ULONG);
typedef DWORD (WINAPI *PFN_CM_STATUS)(ULONG *, ULONG *, DWORD, ULONG);
typedef DWORD (WINAPI *PFN_CM_REL)(DWORD *, DWORD, ULONG);
typedef DWORD (WINAPI *PFN_CM_ID)(DWORD, char *, ULONG, ULONG);
typedef DWORD (WINAPI *PFN_CM_GETPROP)(DWORD, ULONG, ULONG *, void *, ULONG *,
                                       ULONG);
typedef DWORD (WINAPI *PFN_CM_SETPROP)(DWORD, ULONG, void *, ULONG, ULONG);
typedef DWORD (WINAPI *PFN_CM_WAIT)(DWORD);
typedef DWORD (WINAPI *PFN_CM_SETUPDN)(DWORD, ULONG);
typedef HDEVINFO (WINAPI *PFN_GETCLASSDEVS)(const GUID *, PCSTR, HWND, DWORD);
typedef BOOL (WINAPI *PFN_ENUMINFO)(HDEVINFO, DWORD, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PFN_GETINSTID)(HDEVINFO, PSP_DEVINFO_DATA, PSTR, DWORD,
                                     PDWORD);
typedef BOOL (WINAPI *PFN_GETREGPROP)(HDEVINFO, PSP_DEVINFO_DATA, DWORD,
                                      PDWORD, PBYTE, DWORD, PDWORD);
typedef BOOL (WINAPI *PFN_DESTROY)(HDEVINFO);
typedef HDEVINFO (WINAPI *PFN_CREATELIST)(const GUID *, HWND);
typedef BOOL (WINAPI *PFN_OPENINFO)(HDEVINFO, PCSTR, HWND, DWORD,
                                    PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PFN_SETCIPARAMS)(HDEVINFO, PSP_DEVINFO_DATA,
                                       PSP_CLASSINSTALL_HEADER, DWORD);
typedef BOOL (WINAPI *PFN_CALLCI)(DI_FUNCTION, HDEVINFO, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PFN_GETDIPARAMS)(HDEVINFO, PSP_DEVINFO_DATA,
                                       PSP_DEVINSTALL_PARAMS_A);
typedef BOOL (WINAPI *PFN_ISWOW64)(HANDLE, PBOOL);

static struct {
    HMODULE SetupApi;
    HMODULE CfgMgr;
    PFN_CM_LOCATE Locate;
    PFN_CM_STATUS Status;
    PFN_CM_REL Child;
    PFN_CM_REL Sibling;
    PFN_CM_REL Parent;
    PFN_CM_ID DeviceId;
    PFN_CM_GETPROP GetProp;
    PFN_CM_SETPROP SetProp;
    PFN_CM_WAIT WaitInstall;
    PFN_CM_SETUPDN SetupDn;     /* record 21 7.6; optional               */
    PFN_GETCLASSDEVS GetClassDevs;
    PFN_ENUMINFO EnumInfo;
    PFN_GETINSTID GetInstanceId;
    PFN_GETREGPROP GetRegProp;
    PFN_DESTROY Destroy;
    PFN_CREATELIST CreateList;
    PFN_OPENINFO OpenInfo;
    PFN_SETCIPARAMS SetCiParams;
    PFN_CALLCI CallCi;
    PFN_GETDIPARAMS GetDiParams;
} api;

/* ======================================================================== */
/* State                                                                    */
/* ======================================================================== */

typedef struct _MK_NODE {
    DWORD Dn;
    int Parent;
    char Id[INST_ID_CHARS];
    char Hw[1024];
    size_t HwBytes;
    char Compat[1024];
    size_t CompatBytes;
    char Service[64];
    ULONG Bus;
    ULONG Address;
    int HasLoc;
    int StatusOk;           /* CM_Get_DevNode_Status succeeded             */
    int ServiceBad;         /* the Service value could not be read (absent
                               is not bad)                                 */
    int IdsBad;             /* a hardware or compatible id list could not
                               be read (absent is not bad)                 */
    ULONG Status;
    ULONG Problem;
} MK_NODE;

typedef struct _MK_NHI {
    int Node;
    int DevOk;
    int Answered;
    int Verifiable;
    char Driver[128];
    MK_QUERY Q;
    MK_MARKS M;
} MK_NHI;

typedef struct _MK_TRIED {
    char NhiId[INST_ID_CHARS];  /* the domain the serial belongs to       */
    INST_U32 EpochLo;
    INST_U32 EpochHi;
    INST_U32 Serial;
    DWORD At;               /* the last write attempt or restart          */
    int Restarted;          /* the restart was made, until seen listed     */
    int Outcome;            /* its outcome was logged                     */
    int Confirmed;          /* the eject confirmation was written         */
    int Gated;              /* a restart gate's refusal was logged        */
} MK_TRIED;

static MK_NODE *nodes;
static int nodeCount;
static int walkBad;
static MK_NHI nhis[MK_MAX_NHIS];
static int nhiCount;
static int discoveryIncomplete;     /* a devnode could be an NHI unseen   */
static MK_TRIED tried[MK_MAX_TRIED];
static int triedCount;

static OSVERSIONINFOA osv;
static DWORD paramRestart = 1;
static DWORD paramLogBytes = MK_LOG_DEFAULT;
static char logPath[MAX_PATH];
static int logConsole;
static HANDLE stopEvent;
static SERVICE_STATUS_HANDLE statusHandle;
static int powerEvents;         /* the extended handler took the power events */
static SERVICE_STATUS status;
static DWORD lastInventory;
static int inventoryDone;
static const int *curProt;      /* this poll's protected nodes (mk_poll)  */
static int scrubOk;             /* the last CDDB scrub completed          */
static int scrubFailLogged;     /* its failure was logged (once per run)  */
static MK_LOCS locs;            /* the locations kept (record 21 7.8.3)   */
static volatile LONG locResume; /* a resume notice: every record stale    */
static HANDLE idleEvent;        /* set while no poll runs (record 21 7.8.4) */
static MK_HOLD hold;            /* the installer's hold as last seen      */

/* ======================================================================== */
/* The log                                                                  */
/* ======================================================================== */

static void mk_log(const char *fmt, ...)
{
    char line[1024];
    char stamp[64];
    SYSTEMTIME t;
    va_list ap;
    HANDLE h;
    DWORD size;
    DWORD wrote;
    size_t n;

    GetLocalTime(&t);
    sprintf(stamp, "%04u-%02u-%02u %02u:%02u:%02u ", t.wYear, t.wMonth, t.wDay,
            t.wHour, t.wMinute, t.wSecond);
    va_start(ap, fmt);
    _vsnprintf(line, sizeof(line) - 3, fmt, ap);
    va_end(ap);
    line[sizeof(line) - 3] = '\0';
    n = strlen(line);
    line[n++] = '\r';
    line[n++] = '\n';
    line[n] = '\0';
    if (logConsole) {
        printf("%s%s", stamp, line);
    }
    if (logPath[0] == '\0') {
        return;
    }
    h = CreateFileA(logPath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                    NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    size = GetFileSize(h, NULL);
    if (size == 0xFFFFFFFFUL ||
        size + strlen(stamp) + n > paramLogBytes) {
        /* Full: rewritten from the top. */
        SetFilePointer(h, 0, NULL, FILE_BEGIN);
        SetEndOfFile(h);
    } else {
        SetFilePointer(h, 0, NULL, FILE_END);
    }
    WriteFile(h, stamp, (DWORD)strlen(stamp), &wrote, NULL);
    WriteFile(h, line, (DWORD)n, &wrote, NULL);
    CloseHandle(h);
}

static void mk_log_open(void)
{
    char dir[MAX_PATH];
    UINT n;

    n = GetSystemDirectoryA(dir, MAX_PATH - 64);
    if (n == 0 || n >= MAX_PATH - 64) {
        return;
    }
    strcat(dir, "\\LogFiles");
    CreateDirectoryA(dir, NULL);
    strcat(dir, "\\RdcUsb");
    CreateDirectoryA(dir, NULL);
    sprintf(logPath, "%s%s", dir, MK_LOG_NAME);
}

static DWORD mk_reg_dword(HKEY root, const char *path, const char *name,
                          DWORD dflt)
{
    HKEY k;
    DWORD type;
    DWORD v;
    DWORD n = sizeof(v);

    if (RegOpenKeyExA(root, path, 0, KEY_READ, &k) != ERROR_SUCCESS) {
        return dflt;
    }
    if (RegQueryValueExA(k, name, NULL, &type, (LPBYTE)&v, &n) !=
            ERROR_SUCCESS || type != REG_DWORD || n != sizeof(v)) {
        v = dflt;
    }
    RegCloseKey(k);
    return v;
}

static void mk_params(void)
{
    paramRestart = mk_reg_dword(HKEY_LOCAL_MACHINE, MK_PARAMS_KEY, "RdcUsbMarkRestart",
                                1);
    paramLogBytes = mk_reg_dword(HKEY_LOCAL_MACHINE, MK_PARAMS_KEY,
                                 "RdcUsbMarkLogBytes", MK_LOG_DEFAULT);
    if (paramLogBytes < 4096UL) {
        paramLogBytes = 4096UL;
    }
}

/* ======================================================================== */
/* The routines                                                             */
/* ======================================================================== */

static FARPROC mk_proc(HMODULE m, const char *name, int *missing)
{
    FARPROC p = (m != NULL) ? GetProcAddress(m, name) : NULL;

    if (p == NULL) {
        mk_log("not available: %s", name);
        (*missing)++;
    }
    return p;
}

/* How many routines the service needs and cannot have (each logged).
 * CMP_WaitNoPendingInstallEvents is optional: without it the restart is
 * never made ("cannot tell"). */
static int mk_load(void)
{
    int missing = 0;
    int optional = 0;

    api.SetupApi = LoadLibraryA("setupapi.dll");
    api.CfgMgr = LoadLibraryA("cfgmgr32.dll");
    api.Locate = (PFN_CM_LOCATE)mk_proc(api.CfgMgr, "CM_Locate_DevNodeA", &missing);
    api.Status = (PFN_CM_STATUS)mk_proc(api.CfgMgr, "CM_Get_DevNode_Status", &missing);
    api.Child = (PFN_CM_REL)mk_proc(api.CfgMgr, "CM_Get_Child", &missing);
    api.Sibling = (PFN_CM_REL)mk_proc(api.CfgMgr, "CM_Get_Sibling", &missing);
    api.Parent = (PFN_CM_REL)mk_proc(api.CfgMgr, "CM_Get_Parent", &missing);
    api.DeviceId = (PFN_CM_ID)mk_proc(api.CfgMgr, "CM_Get_Device_IDA", &missing);
    api.GetProp = (PFN_CM_GETPROP)mk_proc(api.CfgMgr,
                      "CM_Get_DevNode_Registry_PropertyA", &missing);
    api.SetProp = (PFN_CM_SETPROP)mk_proc(api.CfgMgr,
                      "CM_Set_DevNode_Registry_PropertyA", &missing);
    api.WaitInstall = (PFN_CM_WAIT)mk_proc(api.CfgMgr,
                          "CMP_WaitNoPendingInstallEvents", &optional);
    api.SetupDn = (PFN_CM_SETUPDN)mk_proc(api.CfgMgr, "CM_Setup_DevNode",
                                          &optional);
    api.GetClassDevs = (PFN_GETCLASSDEVS)mk_proc(api.SetupApi,
                           "SetupDiGetClassDevsA", &missing);
    api.EnumInfo = (PFN_ENUMINFO)mk_proc(api.SetupApi, "SetupDiEnumDeviceInfo",
                                         &missing);
    api.GetInstanceId = (PFN_GETINSTID)mk_proc(api.SetupApi,
                            "SetupDiGetDeviceInstanceIdA", &missing);
    api.GetRegProp = (PFN_GETREGPROP)mk_proc(api.SetupApi,
                         "SetupDiGetDeviceRegistryPropertyA", &missing);
    api.Destroy = (PFN_DESTROY)mk_proc(api.SetupApi,
                      "SetupDiDestroyDeviceInfoList", &missing);
    api.CreateList = (PFN_CREATELIST)mk_proc(api.SetupApi,
                         "SetupDiCreateDeviceInfoList", &missing);
    api.OpenInfo = (PFN_OPENINFO)mk_proc(api.SetupApi, "SetupDiOpenDeviceInfoA",
                                         &missing);
    api.SetCiParams = (PFN_SETCIPARAMS)mk_proc(api.SetupApi,
                          "SetupDiSetClassInstallParamsA", &missing);
    api.CallCi = (PFN_CALLCI)mk_proc(api.SetupApi, "SetupDiCallClassInstaller",
                                     &missing);
    api.GetDiParams = (PFN_GETDIPARAMS)mk_proc(api.SetupApi,
                          "SetupDiGetDeviceInstallParamsA", &missing);
    return missing;
}

/* ======================================================================== */
/* The tree                                                                 */
/* ======================================================================== */

/* A text property; returns the CONFIGRET (CR_NO_SUCH_VALUE: absent). */
static DWORD mk_prop_text(DWORD dn, ULONG prop, char *out, size_t cap,
                          size_t *bytes)
{
    ULONG type = 0;
    ULONG n = (ULONG)cap - 2;
    DWORD cr;

    memset(out, 0, cap);
    cr = api.GetProp(dn, prop, &type, out, &n, 0);
    if (cr != MK_CR_SUCCESS) {
        memset(out, 0, cap);
        n = 0;
    }
    out[cap - 1] = '\0';
    out[cap - 2] = '\0';
    if (bytes != NULL) {
        *bytes = n;
    }
    return cr;
}

static int mk_prop_dword(DWORD dn, ULONG prop, ULONG *v)
{
    ULONG type = 0;
    ULONG n = sizeof(*v);

    return api.GetProp(dn, prop, &type, v, &n, 0) == MK_CR_SUCCESS &&
           n == sizeof(*v);
}

/* A DWORD property's CONFIGRET; a short answer reads as a failure. */
static DWORD mk_prop_dword_cr(DWORD dn, ULONG prop, ULONG *v)
{
    ULONG type = 0;
    ULONG n = sizeof(*v);
    DWORD cr;

    *v = 0;
    cr = api.GetProp(dn, prop, &type, v, &n, 0);
    return cr == MK_CR_SUCCESS && n != sizeof(*v) ? MK_CR_BUFFER_SMALL : cr;
}

/* Record 21 section 7.8.3 (task 49.26): devnode `dn`'s bus number and
 * address by its instance `id`, `started` its status as just read. On 2000
 * and XP Windows answers the address by asking the device's stack, so it
 * is read once per instance and never while the device is not started; the
 * kept values serve otherwise. 1 with *bus and *address when known. */
static int mk_loc(DWORD dn, const char *id, int started, ULONG *bus,
                  ULONG *address)
{
    INST_U32 b = 0;
    INST_U32 a = 0;
    ULONG vb = 0;
    ULONG va = 0;
    DWORD cr;
    int r;

    if (id[0] == '\0') {
        return 0;
    }
    r = mk_loc_get(&locs, id, started, (INST_U32)GetTickCount(), &b, &a);
    if (r == MK_LOC_KEPT) {
        *bus = (ULONG)b;
        *address = (ULONG)a;
        return 1;
    }
    if (r != MK_LOC_READ) {
        return 0;
    }
    cr = mk_prop_dword_cr(dn, MK_CM_DRP_BUSNUMBER, &vb);
    if (cr == MK_CR_SUCCESS) {
        cr = mk_prop_dword_cr(dn, MK_CM_DRP_ADDRESS, &va);
    }
    r = cr == MK_CR_SUCCESS ? MK_LOC_R_OK :
        cr == MK_CR_NO_SUCH_VALUE ? MK_LOC_R_NOVALUE : MK_LOC_R_FAILED;
    mk_loc_put(&locs, id, r, (INST_U32)vb, (INST_U32)va,
               (INST_U32)GetTickCount());
    if (r != MK_LOC_R_OK) {
        return 0;
    }
    *bus = vb;
    *address = va;
    return 1;
}

/* The same for a devnode read afresh, outside the walk: its id and its
 * status read now. */
static int mk_loc_fresh(DWORD dn, ULONG *bus, ULONG *address)
{
    char id[INST_ID_CHARS];
    ULONG st = 0;
    ULONG pr = 0;
    int started;

    memset(id, 0, sizeof(id));
    if (api.DeviceId(dn, id, sizeof(id) - 1, 0) != MK_CR_SUCCESS) {
        return 0;
    }
    started = api.Status(&st, &pr, dn, 0) == MK_CR_SUCCESS &&
              (st & MK_DN_STARTED) != 0;
    return mk_loc(dn, id, started, bus, address);
}

/* Record 21 section 7.7: what Windows recorded of the unit's capabilities,
 * as mk_win_recorded reads it, on 2000 and XP (NT 5.x) alone; -1 elsewhere
 * and when the read fails. */
static int mk_unit_recorded(DWORD dn)
{
    ULONG caps = 0;
    int have;

    if (osv.dwMajorVersion != 5) {
        return -1;
    }
    have = mk_prop_dword(dn, MK_CM_DRP_CAPABILITIES, &caps);
    return mk_win_recorded(have, (unsigned long)caps);
}

static void mk_walk_from(DWORD dn, int parent, int depth)
{
    DWORD child;
    DWORD sib;
    DWORD cr;
    MK_NODE *t;
    int me;

    for (;;) {
        if (nodeCount >= MK_MAX_NODES || depth > 64) {
            walkBad++;
            return;
        }
        me = nodeCount++;
        t = &nodes[me];
        memset(t, 0, sizeof(*t));
        t->Dn = dn;
        t->Parent = parent;
        if (api.DeviceId(dn, t->Id, sizeof(t->Id) - 1, 0) != MK_CR_SUCCESS) {
            t->Id[0] = '\0';
            walkBad++;
        }
        cr = mk_prop_text(dn, MK_CM_DRP_HARDWAREID, t->Hw, sizeof(t->Hw),
                          &t->HwBytes);
        t->IdsBad = cr != MK_CR_SUCCESS && cr != MK_CR_NO_SUCH_VALUE;
        cr = mk_prop_text(dn, MK_CM_DRP_COMPATIBLEIDS, t->Compat,
                          sizeof(t->Compat), &t->CompatBytes);
        if (cr != MK_CR_SUCCESS && cr != MK_CR_NO_SUCH_VALUE) {
            t->IdsBad = 1;
        }
        cr = mk_prop_text(dn, MK_CM_DRP_SERVICE, t->Service,
                          sizeof(t->Service), NULL);
        t->ServiceBad = cr != MK_CR_SUCCESS && cr != MK_CR_NO_SUCH_VALUE;
        t->StatusOk = api.Status(&t->Status, &t->Problem, dn, 0) ==
                      MK_CR_SUCCESS;
        if (!t->StatusOk) {
            t->Status = 0;
            t->Problem = 0;
        }
        t->HasLoc = mk_loc(dn, t->Id,
                           t->StatusOk && (t->Status & MK_DN_STARTED) != 0,
                           &t->Bus, &t->Address);
        cr = api.Child(&child, dn, 0);
        if (cr == MK_CR_SUCCESS) {
            mk_walk_from(child, me, depth + 1);
        } else if (cr != MK_CR_NO_SUCH_DEVNODE) {
            walkBad++;
        }
        cr = api.Sibling(&sib, dn, 0);
        if (cr != MK_CR_SUCCESS) {
            if (cr != MK_CR_NO_SUCH_DEVNODE) {
                walkBad++;
            }
            return;
        }
        dn = sib;
    }
}

static int mk_walk(void)
{
    DWORD root;

    nodeCount = 0;
    walkBad = 0;
    if (InterlockedExchange((LONG *)&locResume, 0) != 0) {
        mk_loc_stale_all(&locs);
    }
    if (api.Locate(&root, NULL, MK_CM_LOCATE_NORMAL) != MK_CR_SUCCESS) {
        return 0;
    }
    mk_loc_walk_begin(&locs);
    mk_walk_from(root, -1, 0);
    mk_loc_walk_end(&locs, walkBad == 0);
    return 1;
}

static int mk_find_id(const char *id)
{
    int i;

    for (i = 0; i < nodeCount; i++) {
        if (inst_eq(nodes[i].Id, id)) {
            return i;
        }
    }
    return -1;
}

static int mk_is_pci(const MK_NODE *t)
{
    return inst_starts(t->Id, "PCI\\");
}

static ULONG mk_addr_of(INST_U32 bdf)
{
    return (((bdf >> 3) & 0x1FUL) << 16) | (bdf & 7UL);
}

/* The one PCI devnode at `bdf`, or -1 for none or two. */
static int mk_find_loc(INST_U32 bdf)
{
    int i;
    int found = -1;

    for (i = 0; i < nodeCount; i++) {
        if (mk_is_pci(&nodes[i]) && nodes[i].HasLoc &&
            nodes[i].Bus == ((bdf >> 8) & 0xFFUL) &&
            nodes[i].Address == mk_addr_of(bdf)) {
            if (found >= 0) {
                return -1;
            }
            found = i;
        }
    }
    return found;
}

/* The one child devnode of `port` at bus/address, or -1. */
static int mk_find_unit(int port, ULONG bus, ULONG address)
{
    int i;
    int found = -1;

    for (i = 0; i < nodeCount; i++) {
        if (nodes[i].Parent == port && nodes[i].HasLoc &&
            nodes[i].Bus == bus && nodes[i].Address == address) {
            if (found >= 0) {
                return -1;
            }
            found = i;
        }
    }
    return found;
}

static int *mk_protect(void)
{
    static int parent[MK_MAX_NODES];
    static int isNhi[MK_MAX_NODES];
    static int isUsbHc[MK_MAX_NODES];
    static int prot[MK_MAX_NODES];
    int i;

    for (i = 0; i < nodeCount; i++) {
        parent[i] = nodes[i].Parent;
        isNhi[i] = inst_tb_is_nhi(nodes[i].Hw, nodes[i].HwBytes,
                                  nodes[i].Compat, nodes[i].CompatBytes,
                                  nodes[i].Service);
        isUsbHc[i] = inst_tb_is_usbhc(nodes[i].Hw, nodes[i].HwBytes,
                                      nodes[i].Compat, nodes[i].CompatBytes,
                                      nodes[i].Service);
    }
    inst_tb_protect(parent, isNhi, isUsbHc, nodeCount, prot);
    return prot;
}

/* ======================================================================== */
/* The driver's answers                                                     */
/* ======================================================================== */

static int mk_ioctl(HANDLE h, DWORD code, unsigned char **buf, DWORD *got,
                    int marks)
{
    DWORD size = marks ? (DWORD)CM_QM_MAX_BYTES : (DWORD)CM_Q_ASK_BYTES;
    int tries;
    INST_U32 need;
    int r;

    for (tries = 0; tries < 3; tries++) {
        unsigned char *b = (unsigned char *)realloc(*buf, size);
        if (b == NULL) {
            return 0;
        }
        *buf = b;
        *got = 0;
        if (!DeviceIoControl(h, code, NULL, 0, b, size, got, NULL) ||
            *got > size) {
            return 0;
        }
        if (marks) {
            MK_MARKS tmp;
            r = mk_marks_parse(b, *got, &tmp, &need);
        } else {
            MK_QUERY tmp;
            r = mk_query_parse(b, *got, &tmp, &need);
        }
        if (r == -1 && need > size && need <= CM_Q_MAX_BYTES) {
            size = need;
            continue;
        }
        return r == 1;
    }
    return 0;
}

/* Both answers of one NHI, the query's instance id checked against the
 * devnode's. */
static int mk_read_nhi(MK_NHI *h)
{
    char path[INST_ID_CHARS + 96];
    char name[64];
    char dev[80];
    HKEY k;
    DWORD type;
    DWORD n;
    HANDLE dh;
    unsigned char *b = NULL;
    DWORD got;
    INST_U32 need;
    int ok = 0;

    memset(&h->Q, 0, sizeof(h->Q));
    memset(&h->M, 0, sizeof(h->M));
    sprintf(path, "SYSTEM\\CurrentControlSet\\Enum\\%s\\Device Parameters",
            nodes[h->Node].Id);
    name[0] = '\0';
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) ==
        ERROR_SUCCESS) {
        n = sizeof(name) - 1;
        if (RegQueryValueExA(k, CM_Q_NAME_VALUE, NULL, &type, (LPBYTE)name,
                             &n) != ERROR_SUCCESS || type != REG_SZ) {
            name[0] = '\0';
        }
        name[sizeof(name) - 1] = '\0';
        RegCloseKey(k);
    }
    if (name[0] == '\0' || strlen(name) > 16) {
        return 0;
    }
    sprintf(dev, "\\\\.\\%s", name);
    dh = CreateFileA(dev, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                     OPEN_EXISTING, 0, NULL);
    if (dh == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (mk_ioctl(dh, CM_Q_IOCTL, &b, &got, 0) &&
        mk_query_parse(b, got, &h->Q, &need) == 1 &&
        inst_eq(h->Q.Id, nodes[h->Node].Id) &&
        mk_ioctl(dh, CM_QM_IOCTL, &b, &got, 1) &&
        mk_marks_parse(b, got, &h->M, &need) == 1) {
        ok = 1;
    }
    CloseHandle(dh);
    free(b);
    if (!ok) {
        memset(&h->Q, 0, sizeof(h->Q));
        memset(&h->M, 0, sizeof(h->M));
    }
    return ok;
}

/* Every NHI bound to rdcucm, read; 1 when any answered. */
static int mk_read_nhis(void)
{
    int i;
    int any = 0;

    nhiCount = 0;
    discoveryIncomplete = 0;
    for (i = 0; i < nodeCount; i++) {
        MK_NHI *h;
        int unread;
        if (nodes[i].IdsBad) {
            /* Its ids cannot exclude an NHI of this driver: no decision
             * that needs every domain known is made this poll. */
            discoveryIncomplete = 1;
        }
        if (nhiCount >= MK_MAX_NHIS) {
            discoveryIncomplete = 1;
            break;
        }
        /* An NHI whose Service value cannot be read may be this driver's:
         * it is listed, never answered, so it counts as a domain that
         * cannot be verified rather than vanishing from the evidence. */
        unread = nodes[i].ServiceBad &&
                 inst_tb_is_nhi(nodes[i].Hw, nodes[i].HwBytes,
                                nodes[i].Compat, nodes[i].CompatBytes, "");
        if (!unread &&
            (!inst_eq(nodes[i].Service, MK_NAME) ||
             !inst_tb_is_nhi(nodes[i].Hw, nodes[i].HwBytes, nodes[i].Compat,
                             nodes[i].CompatBytes, nodes[i].Service))) {
            continue;
        }
        h = &nhis[nhiCount++];
        memset(h, 0, sizeof(*h));
        h->Node = i;
        h->DevOk = nodes[i].StatusOk &&
                   (nodes[i].Status & MK_DN_STARTED) != 0 &&
                   (nodes[i].Status & MK_DN_HAS_PROBLEM) == 0;
        (void)mk_prop_text(nodes[i].Dn, MK_CM_DRP_DRIVER, h->Driver,
                           sizeof(h->Driver), NULL);
        h->Answered = !unread && mk_read_nhi(h);
        h->Verifiable = h->Answered && mk_verifiable(h->DevOk, &h->Q, &h->M);
        if (h->Answered) {
            any = 1;
        }
    }
    return any;
}

/* ======================================================================== */
/* The records                                                              */
/* ======================================================================== */

static int mk_rec_set(const char *id, INST_U32 member, INST_U32 hi,
                      INST_U32 lo, int state)
{
    HKEY k;
    char text[64];
    LONG r;

    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, MK_MARKS_KEY, 0, NULL, 0,
                        KEY_READ | KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) {
        return 0;
    }
    mk_rec_format(text, sizeof(text), member, hi, lo, state);
    r = RegSetValueExA(k, id, 0, REG_SZ, (const BYTE *)text,
                       (DWORD)strlen(text) + 1);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

static int mk_rec_get(const char *id, char *text, size_t cap)
{
    HKEY k;
    DWORD type;
    DWORD n = (DWORD)cap - 1;
    LONG r;

    text[0] = '\0';
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, MK_MARKS_KEY, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return 0;
    }
    r = RegQueryValueExA(k, id, NULL, &type, (LPBYTE)text, &n);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || type != REG_SZ) {
        text[0] = '\0';
        return 0;
    }
    text[n < cap ? n : cap - 1] = '\0';
    return 1;
}

static void mk_rec_delete(const char *id)
{
    HKEY k;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, MK_MARKS_KEY, 0, KEY_WRITE, &k) ==
        ERROR_SUCCESS) {
        RegDeleteValueA(k, id);
        RegCloseKey(k);
    }
}

/* ======================================================================== */
/* The mutexes                                                              */
/* ======================================================================== */

typedef struct _MK_SA {
    SECURITY_ATTRIBUTES Sa;
    SECURITY_DESCRIPTOR Sd;
    BYTE Acl[512];
    int Ok;
} MK_SA;

/* SYNCHRONIZE and MUTEX_MODIFY_STATE to everyone, full access to SYSTEM
 * and the Administrators (record 25 section 6.3's shared mutex); with
 * everyone 0 no entry for everyone at all (the idle event, record 21
 * section 7.8.4). */
static int mk_obj_owner(HANDLE h);

/* A named object this service made (the handle with WRITE_OWNER) given
 * SYSTEM, this process's own user, as its owner; 1 when it reads so. */
static int mk_obj_owner_system(HANDLE h)
{
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    SECURITY_DESCRIPTOR sd;
    PSID sSystem = NULL;

    if (mk_obj_owner(h) == INST_OWNER_SYSTEM) {
        return 1;
    }
    if (AllocateAndInitializeSid(&nt, 1, SECURITY_LOCAL_SYSTEM_RID, 0, 0, 0,
                                 0, 0, 0, 0, &sSystem)) {
        if (InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) &&
            SetSecurityDescriptorOwner(&sd, sSystem, FALSE)) {
            (void)SetKernelObjectSecurity(h, OWNER_SECURITY_INFORMATION, &sd);
        }
        FreeSid(sSystem);
    }
    return mk_obj_owner(h) == INST_OWNER_SYSTEM;
}

static void mk_make_sa(MK_SA *s, DWORD everyone)
{
    SID_IDENTIFIER_AUTHORITY world = SECURITY_WORLD_SID_AUTHORITY;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID sWorld = NULL;
    PSID sSystem = NULL;
    PSID sAdmins = NULL;

    memset(s, 0, sizeof(*s));
    if (AllocateAndInitializeSid(&world, 1, SECURITY_WORLD_RID, 0, 0, 0, 0,
                                 0, 0, 0, &sWorld) &&
        AllocateAndInitializeSid(&nt, 1, SECURITY_LOCAL_SYSTEM_RID, 0, 0, 0,
                                 0, 0, 0, 0, &sSystem) &&
        AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0,
                                 &sAdmins) &&
        InitializeAcl((PACL)s->Acl, sizeof(s->Acl), ACL_REVISION) &&
        (everyone == 0 ||
         AddAccessAllowedAce((PACL)s->Acl, ACL_REVISION, everyone, sWorld)) &&
        AddAccessAllowedAce((PACL)s->Acl, ACL_REVISION, GENERIC_ALL, sSystem) &&
        AddAccessAllowedAce((PACL)s->Acl, ACL_REVISION, GENERIC_ALL, sAdmins) &&
        InitializeSecurityDescriptor(&s->Sd, SECURITY_DESCRIPTOR_REVISION) &&
        SetSecurityDescriptorDacl(&s->Sd, TRUE, (PACL)s->Acl, FALSE)) {
        s->Sa.nLength = sizeof(s->Sa);
        s->Sa.lpSecurityDescriptor = &s->Sd;
        s->Sa.bInheritHandle = FALSE;
        s->Ok = 1;
    }
    if (sWorld != NULL) {
        FreeSid(sWorld);
    }
    if (sSystem != NULL) {
        FreeSid(sSystem);
    }
    if (sAdmins != NULL) {
        FreeSid(sAdmins);
    }
}

/* Record 21 section 7.8.4: who owns a named object (the handle opened with
 * READ_CONTROL): INST_OWNER_SYSTEM, INST_OWNER_ADMINS, or INST_OWNER_OTHER
 * (another owner, or one that could not be read). */
static int mk_obj_owner(HANDLE h)
{
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    union {
        SECURITY_DESCRIPTOR Sd;
        BYTE B[512];
    } u;
    DWORD need = 0;
    PSID owner = NULL;
    BOOL defaulted = FALSE;
    PSID sSystem = NULL;
    PSID sAdmins = NULL;
    int r = INST_OWNER_OTHER;

    if (h == NULL ||
        !GetKernelObjectSecurity(h, OWNER_SECURITY_INFORMATION, &u.Sd,
                                 sizeof(u), &need) ||
        !GetSecurityDescriptorOwner(&u.Sd, &owner, &defaulted) ||
        owner == NULL) {
        return INST_OWNER_OTHER;
    }
    if (AllocateAndInitializeSid(&nt, 1, SECURITY_LOCAL_SYSTEM_RID, 0, 0, 0,
                                 0, 0, 0, 0, &sSystem) &&
        EqualSid(owner, sSystem)) {
        r = INST_OWNER_SYSTEM;
    } else if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                        DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0,
                                        0, &sAdmins) &&
               EqualSid(owner, sAdmins)) {
        r = INST_OWNER_ADMINS;
    }
    if (sSystem != NULL) {
        FreeSid(sSystem);
    }
    if (sAdmins != NULL) {
        FreeSid(sAdmins);
    }
    return r;
}

#define MK_MUTEX_RIGHTS (SYNCHRONIZE | 0x0001)

/* The named mutex taken, or NULL past `ms`. */
static HANDLE mk_lock(const char *name, DWORD ms)
{
    MK_SA sa;
    HANDLE m;
    DWORD r;

    mk_make_sa(&sa, MK_MUTEX_RIGHTS);
    m = CreateMutexA(sa.Ok ? &sa.Sa : NULL, FALSE, name);
    if (m == NULL) {
        m = OpenMutexA(MK_MUTEX_RIGHTS, FALSE, name);
    }
    if (m == NULL) {
        return NULL;
    }
    r = WaitForSingleObject(m, ms);
    if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) {
        return m;
    }
    CloseHandle(m);
    return NULL;
}

static void mk_unlock(HANDLE m)
{
    if (m != NULL) {
        ReleaseMutex(m);
        CloseHandle(m);
    }
}

/* ======================================================================== */
/* The value                                                                */
/* ======================================================================== */

/* LowerFilters of devnode dn into out: 1 read (possibly absent: *bytes
 * 0), 0 unreadable. */
static int mk_filters_get(DWORD dn, char *out, size_t cap, size_t *bytes)
{
    ULONG type = 0;
    ULONG n = (ULONG)cap - 2;
    DWORD cr;

    memset(out, 0, cap);
    cr = api.GetProp(dn, MK_CM_DRP_LOWERFILTERS, &type, out, &n, 0);
    if (cr == MK_CR_NO_SUCH_VALUE) {
        *bytes = 0;
        return 1;
    }
    if (cr != MK_CR_SUCCESS || (type != REG_MULTI_SZ && type != REG_SZ)) {
        return 0;
    }
    *bytes = n;
    return 1;
}

static int mk_filters_has(DWORD dn, int *has)
{
    char f[MK_FILTERS_BYTES];
    size_t n;

    if (!mk_filters_get(dn, f, sizeof(f), &n)) {
        return 0;
    }
    *has = inst_msz_has(f, n, MK_NAME);
    return 1;
}

/* rdcucm appended; 1 when the value now carries it (read back). */
static int mk_filters_add(DWORD dn)
{
    char f[MK_FILTERS_BYTES];
    char out[MK_FILTERS_BYTES + 16];
    size_t n;
    size_t m;
    int has;

    if (!mk_filters_get(dn, f, sizeof(f), &n)) {
        return 0;
    }
    if (inst_msz_has(f, n, MK_NAME)) {
        return 1;
    }
    m = mk_msz_append(f, n, out, sizeof(out));
    if (m == 0 ||
        api.SetProp(dn, MK_CM_DRP_LOWERFILTERS, out, (ULONG)m, 0) !=
            MK_CR_SUCCESS) {
        return 0;
    }
    return mk_filters_has(dn, &has) && has;
}

/* rdcucm removed, the others kept in order (the value deleted when nothing
 * else is in it); 1 when the value no longer carries it (read back). */
static int mk_filters_remove(DWORD dn)
{
    char f[MK_FILTERS_BYTES];
    char out[MK_FILTERS_BYTES];
    size_t n;
    size_t m;
    int removed;
    int has;
    DWORD cr;

    if (!mk_filters_get(dn, f, sizeof(f), &n)) {
        return 0;
    }
    if (!inst_msz_has(f, n, MK_NAME)) {
        return 1;
    }
    m = inst_msz_remove(f, n, MK_NAME, out, sizeof(out), &removed);
    if (m == (size_t)-1) {
        return 0;
    }
    if (m == 0) {
        cr = api.SetProp(dn, MK_CM_DRP_LOWERFILTERS, NULL, 0, 0);
    } else {
        cr = api.SetProp(dn, MK_CM_DRP_LOWERFILTERS, out, (ULONG)m, 0);
    }
    if (cr != MK_CR_SUCCESS) {
        return 0;
    }
    return mk_filters_has(dn, &has) && !has;
}

/* ======================================================================== */
/* Per entry                                                                */
/* ======================================================================== */

/* Whether an attempt may still matter (decision M3: a restart once per
 * serial until the unit is seen listed after it, mk_entries):
 * kept unless there is positive evidence its serial is gone - its NHI's
 * devnode no longer in the tree, its NHI answering under another epoch
 * (a new start), or answering under that epoch without the serial
 * reported. An NHI that cannot be read keeps its attempts. */
static int mk_tried_live(const MK_TRIED *t)
{
    int i;
    INST_U32 j;

    for (i = 0; i < nhiCount; i++) {
        const MK_NHI *h = &nhis[i];
        if (!inst_eq(nodes[h->Node].Id, t->NhiId)) {
            continue;
        }
        if (!h->Answered) {
            return 1;
        }
        if (h->M.EpochLo != t->EpochLo || h->M.EpochHi != t->EpochHi) {
            return 0;
        }
        for (j = 0; j < h->M.Count; j++) {
            if (h->M.E[j].Serial == t->Serial &&
                (h->M.E[j].Flags & MK_EF_REPORTED) != 0) {
                return 1;
            }
        }
        return 0;
    }
    /* Its NHI is not among this poll's NHIs: retired only when a whole walk
     * no longer has its devnode at all (one present but not read as an NHI
     * now, its Service value missing for a moment, keeps it). */
    return walkBad != 0 || mk_find_id(t->NhiId) >= 0;
}

/* The attempt state of a serial, made when `make`; NULL when the table is
 * full of still-reported serials (the caller then acts on nothing this
 * poll rather than forget an earlier attempt). */
static MK_TRIED *mk_tried(const MK_NHI *h, INST_U32 serial, int make)
{
    const MK_MARKS *m = &h->M;
    int i;

    for (i = 0; i < triedCount; i++) {
        if (tried[i].Serial == serial && tried[i].EpochLo == m->EpochLo &&
            tried[i].EpochHi == m->EpochHi &&
            inst_eq(tried[i].NhiId, nodes[h->Node].Id)) {
            return &tried[i];
        }
    }
    if (!make) {
        return NULL;
    }
    if (triedCount >= MK_MAX_TRIED) {
        for (i = 0; i < triedCount; i++) {
            if (!mk_tried_live(&tried[i])) {
                break;
            }
        }
        if (i == triedCount) {
            return NULL;
        }
        memmove(&tried[i], &tried[i + 1],
                sizeof(tried[0]) * (size_t)(triedCount - i - 1));
        triedCount--;
    }
    memset(&tried[triedCount], 0, sizeof(tried[0]));
    inst_copy(tried[triedCount].NhiId, nodes[h->Node].Id,
              sizeof(tried[triedCount].NhiId));
    tried[triedCount].Serial = serial;
    tried[triedCount].EpochLo = m->EpochLo;
    tried[triedCount].EpochHi = m->EpochHi;
    return &tried[triedCount++];
}

/* The write's checks (section 7.4, "The write"); the unit's node in
 * *unitOut on MK_W_OK and MK_W_PRESENT. */
static int mk_check_entry(const MK_NHI *h, const MK_ENTRY *e,
                          const int *prot, int *unitOut)
{
    int port;
    int unit;
    int has;

    *unitOut = -1;
    if ((e->Flags & MK_EF_LOCATED) == 0) {
        return MK_W_NOT_LOCATED;
    }
    if ((e->Flags & MK_EF_REPORTED) == 0) {
        return MK_W_NOT_REPORTED;
    }
    if ((e->Flags & MK_EF_SAFE_OFF) != 0 || (h->M.Flags & MK_F_SAFE_OFF) != 0) {
        return MK_W_SAFE_OFF;
    }
    if (!mk_member_active(&h->Q, e->Member)) {
        return MK_W_NOT_ACTIVE;
    }
    port = mk_find_loc(e->Member);
    if (port < 0) {
        return MK_W_NO_PORT;
    }
    unit = mk_find_unit(port, e->Bus, e->Address);
    if (unit < 0) {
        return MK_W_NO_UNIT;
    }
    if (!nodes[unit].StatusOk) {
        return MK_W_UNREADABLE;
    }
    if (prot[unit] || prot[port]) {
        return MK_W_PROTECTED;
    }
    *unitOut = unit;
    if (!mk_filters_has(nodes[unit].Dn, &has)) {
        return MK_W_UNREADABLE;
    }
    return has ? MK_W_PRESENT : MK_W_OK;
}

/* Design record 34 section 3.12 item 13: a chained entry's unit for the
 * confirmation alone - the child at the entry's bus and address of the
 * chain port at its landing, that chain port a descendant of the member's
 * devnode - with the write's other checks; never a LowerFilters write.
 * The unit's node in *unitOut on MK_W_OK. */
static int mk_check_chained(const MK_NHI *h, const MK_ENTRY *e,
                            const int *prot, int *unitOut)
{
    static int parents[MK_MAX_NODES];
    int port;
    int chain;
    int unit;
    int up;

    *unitOut = -1;
    if ((e->Flags & MK_EF_LOCATED) == 0) {
        return MK_W_NOT_LOCATED;
    }
    if ((e->Flags & MK_EF_REPORTED) == 0) {
        return MK_W_NOT_REPORTED;
    }
    if ((e->Flags & MK_EF_SAFE_OFF) != 0 || (h->M.Flags & MK_F_SAFE_OFF) != 0) {
        return MK_W_SAFE_OFF;
    }
    if (!mk_member_active(&h->Q, e->Member)) {
        return MK_W_NOT_ACTIVE;
    }
    port = mk_find_loc(e->Member);
    chain = e->Landing != 0 ? mk_find_loc(e->Landing) : -1;
    if (port < 0 || chain < 0) {
        return MK_W_NO_PORT;
    }
    for (up = 0; up < nodeCount && up < MK_MAX_NODES; up++) {
        parents[up] = nodes[up].Parent;
    }
    if (!mk_descends(parents, up, chain, port, 8)) {
        return MK_W_NO_PORT;
    }
    unit = mk_find_unit(chain, e->Bus, e->Address);
    if (unit < 0) {
        return MK_W_NO_UNIT;
    }
    if (!nodes[unit].StatusOk) {
        return MK_W_UNREADABLE;
    }
    if (prot[unit] || prot[chain] || prot[port]) {
        return MK_W_PROTECTED;
    }
    *unitOut = unit;
    return MK_W_OK;
}

/* A unit's last failed write or replay, so both keep one attempt a
 * minute (section 7.4, "The write"); an entry is kept while its record is
 * outstanding and given back once a write succeeds. */
#define MK_MAX_FAILED 256
static struct {
    char Id[INST_ID_CHARS];
    DWORD At;
} failed[MK_MAX_FAILED];

/* 1 when a write or replay of `id` may be tried now: no deadline of its
 * own pending, and room to keep one should it fail (a full table of
 * unexpired deadlines defers new attempts rather than forget one). */
static int mk_write_due(const char *id)
{
    int i;
    int room = 0;

    for (i = 0; i < MK_MAX_FAILED; i++) {
        if (failed[i].Id[0] != '\0' && inst_eq(failed[i].Id, id)) {
            return GetTickCount() - failed[i].At >= MK_RETRY_MS;
        }
        if (failed[i].Id[0] == '\0' ||
            GetTickCount() - failed[i].At >= MK_RETRY_MS) {
            room = 1;
        }
    }
    return room;
}

static void mk_write_failed(const char *id)
{
    int i;
    int oldest = 0;

    for (i = 0; i < MK_MAX_FAILED; i++) {
        if (failed[i].Id[0] != '\0' && inst_eq(failed[i].Id, id)) {
            failed[i].At = GetTickCount();
            return;
        }
    }
    for (i = 0; i < MK_MAX_FAILED; i++) {
        if (failed[i].Id[0] == '\0') {
            oldest = i;
            break;
        }
        if (GetTickCount() - failed[i].At > GetTickCount() - failed[oldest].At) {
            oldest = i;
        }
    }
    /* mk_write_due left room: the oldest is free or past its deadline. */
    inst_copy(failed[oldest].Id, id, sizeof(failed[oldest].Id));
    failed[oldest].At = GetTickCount();
}

static void mk_write_done(const char *id)
{
    int i;

    for (i = 0; i < MK_MAX_FAILED; i++) {
        if (failed[i].Id[0] != '\0' && inst_eq(failed[i].Id, id)) {
            failed[i].Id[0] = '\0';
        }
    }
}

/* The record first, the value, then the record completed (decision M12). */
static void mk_write(const MK_NHI *h, const MK_ENTRY *e, int unit)
{
    HANDLE m;
    int ok;

    if (!mk_write_due(nodes[unit].Id) || !scrubOk) {
        /* An unproven scrub: a new mark could reach the database unseen. */
        return;
    }
    m = mk_lock(MK_WRITE_MUTEX, 5000);
    if (m == NULL) {
        mk_log("write deferred: the write mutex is held (%s)", nodes[unit].Id);
        return;
    }
    ok = mk_rec_set(nodes[unit].Id, e->Member, h->M.EpochHi, h->M.EpochLo,
                    MK_REC_WRITING) &&
         mk_filters_add(nodes[unit].Dn);
    if (ok) {
        (void)mk_rec_set(nodes[unit].Id, e->Member, h->M.EpochHi,
                         h->M.EpochLo, MK_REC_WRITTEN);
        mk_write_done(nodes[unit].Id);
        mk_log("mark written: %s (member %04lX, unit %02lX:%02lX.%lX, serial %lu)",
               nodes[unit].Id, e->Member, e->Bus, e->Address >> 16,
               e->Address & 0xFFFFUL, e->Serial);
    } else {
        mk_write_failed(nodes[unit].Id);
        mk_log("mark write failed, retried within a minute: %s (error %lu)",
               nodes[unit].Id, GetLastError());
    }
    mk_unlock(m);
}

/* The restart's fresh reads (section 7.4, "The first plug"): the NHI's
 * devnode still present and started, both answers read again eligible,
 * the same epoch and marks generation as the sample, the member still
 * active, and the entry reading as it did. */
static int mk_fresh_same(const MK_NHI *h, const MK_ENTRY *e)
{
    static MK_NHI f;
    ULONG st;
    ULONG pr;
    INST_U32 i;

    memset(&f, 0, sizeof(f));
    f.Node = h->Node;
    if (api.Status(&st, &pr, nodes[h->Node].Dn, 0) != MK_CR_SUCCESS) {
        return 0;
    }
    f.DevOk = (st & MK_DN_STARTED) != 0 && (st & MK_DN_HAS_PROBLEM) == 0;
    if (!mk_read_nhi(&f) || !mk_verifiable(f.DevOk, &f.Q, &f.M) ||
        f.Q.EpochLo != h->Q.EpochLo || f.Q.EpochHi != h->Q.EpochHi ||
        f.M.Gen != h->M.Gen || !mk_member_active(&f.Q, e->Member)) {
        return 0;
    }
    for (i = 0; i < f.M.Count; i++) {
        if (f.M.E[i].Serial == e->Serial) {
            return f.M.E[i].Flags == e->Flags &&
                   f.M.E[i].Member == e->Member && f.M.E[i].Bus == e->Bus &&
                   f.M.E[i].Address == e->Address;
        }
    }
    return 0;
}

static int mk_no_install_pending(void)
{
    if (api.WaitInstall == NULL) {
        return 0;
    }
    if (api.WaitInstall(0) != WAIT_OBJECT_0) {
        return 0;
    }
    Sleep(500);
    return api.WaitInstall(0) == WAIT_OBJECT_0;
}

/* The unit's devnode as Windows has it now: located afresh, its parent
 * the member at `member`, its own location the entry's, the mark in its
 * LowerFilters. 1 with *dn when all hold. */
static int mk_fresh_unit(const char *id, const MK_ENTRY *e, DWORD *dn)
{
    DWORD parent;
    ULONG bus;
    ULONG address;
    int has;

    if (api.Locate(dn, (char *)id, MK_CM_LOCATE_NORMAL) != MK_CR_SUCCESS ||
        api.Parent(&parent, *dn, 0) != MK_CR_SUCCESS ||
        !mk_loc_fresh(parent, &bus, &address) ||
        bus != ((e->Member >> 8) & 0xFFUL) || address != mk_addr_of(e->Member) ||
        !mk_loc_fresh(*dn, &bus, &address) || bus != e->Bus ||
        address != e->Address) {
        return 0;
    }
    return mk_filters_has(*dn, &has) && has;
}

/* The first plug's restart (section 7.4, "The first plug"): gated on fresh
 * reads under the tools' eject mutex, once per serial until the unit is
 * seen listed after it (mk_entries re-arms it then), vetoes respected. A
 * departure pending on the entry does not hold it back: a first plug's
 * install removes the BusRelations child after a query-remove and builds
 * the stack again, and the fresh status below (started, no problem) is
 * what tells that from a unit Windows holds for eject or a disabled one. */
/* A unit restart made in this poll: the walk no longer shows the tree. */
static int mkRestartMade;

/* The bridge marks (design record 33 section 4.3), defined after the
 * Stor98 fallback below: a unit's other restarts wait for them, and a
 * restart made for any reason serves them. */
static int mk_br_waiting(const char *id);
static void mk_br_spent(const char *id);
static int mk_br_is_spent(const char *id);
static int mk_br_cooling(const char *id);
static void mk_br_cool(const char *id);
static int mk_br_pending(DWORD dn);
static int mk_br_follows(const MK_NHI *h, int unit);
static const char *mk_br_gate(int u);
static const MK_ENTRY *mk_entry_of(const MK_NHI *h, INST_U32 member,
                                   int unit);
static int mkBrRewalked;
static int mk_is_bridge(const MK_NODE *t);
static int mk_br_owner(int node, MK_NHI **owner, INST_U32 *memberBdf,
                       int *unit);
static DWORD mk_bridge_req(const MK_NHI *h);

static void mk_restart(const MK_NHI *h, const MK_ENTRY *e, int unit)
{
    MK_TRIED *t;
    HANDLE em;
    HDEVINFO set = INVALID_HANDLE_VALUE;
    SP_DEVINFO_DATA data;
    SP_PROPCHANGE_PARAMS pcp;
    SP_DEVINSTALL_PARAMS_A ip;
    DWORD dn;
    ULONG st;
    ULONG pr;
    BOOL called;
    const char *why = NULL;
    int rec;
    char unitKeep[INST_ID_CHARS];

    t = mk_tried(h, e->Serial, 1);
    if (t == NULL || t->Restarted || paramRestart == 0) {
        return;
    }
    inst_copy(unitKeep, nodes[unit].Id, sizeof(unitKeep));
    if (mk_br_follows(h, unit) && mk_br_is_spent(unitKeep)) {
        /* This arrival's one restart was made already, whatever for
         * (record 33 section 4.3). */
        return;
    }
    if (mk_br_follows(h, unit) && (why = mk_br_gate(unit)) != NULL) {
        /* Refused on this walk already: no walk again for it. */
        if (!t->Gated) {
            mk_log("restart not made: %s: %s. Unplug the dock safely and "
                   "plug it in again", unitKeep, why);
            t->Gated = 1;
        }
        return;
    }
    em = mk_lock(MK_EJECT_MUTEX, 1000);
    if (em == NULL) {
        return;
    }
    if (!mk_no_install_pending()) {
        why = "an installation is pending (or cannot be told)";
    } else if (!mk_fresh_same(h, e)) {
        why = "the driver's answer changed since the sample";
    } else if (!mk_fresh_unit(nodes[unit].Id, e, &dn)) {
        why = "the unit's identity or mark changed";
    }
    if (why == NULL && mk_br_follows(h, unit) && mk_br_cooling(unitKeep)) {
        why = "an attempt a moment ago did not go through";
    } else if (why == NULL && mk_br_follows(h, unit)) {
        /* A unit the bridge marks follow (record 33 section 4.3): the
         * widened gate, on the tree as it is now. The poll ends after
         * this walk (mkBrRewalked). */
        char unitId[INST_ID_CHARS];
        int u2;

        inst_copy(unitId, nodes[unit].Id, sizeof(unitId));
        mkBrRewalked = 1;
        if (!mk_walk() || walkBad != 0) {
            why = "the device tree could not be walked again";
        } else if ((u2 = mk_find_id(unitId)) < 0) {
            why = "the unit is gone";
        } else {
            why = mk_br_gate(u2);
        }
        if (why != NULL && !t->Gated) {
            mk_log("restart not made: %s: %s. Unplug the dock safely and "
                   "plug it in again", unitId, why);
            t->Gated = 1;
        }
        unit = -1;
    }
    if (why == NULL) {
        set = api.CreateList(NULL, NULL);
        if (set == INVALID_HANDLE_VALUE) {
            why = "no device information set";
        }
    }
    if (why == NULL) {
        memset(&data, 0, sizeof(data));
        data.cbSize = sizeof(data);
        if (!api.OpenInfo(set, unitKeep, NULL, 0, &data)) {
            why = "the unit could not be opened";
            api.Destroy(set);
        }
    }
    if (why == NULL &&
        (api.Status(&st, &pr, dn, 0) != MK_CR_SUCCESS ||
         (st & MK_DN_STARTED) == 0 || (st & MK_DN_HAS_PROBLEM) != 0)) {
        why = "the unit is not started (held for eject, disabled or installing)";
        api.Destroy(set);
    } else if (why == NULL && (e->Flags & MK_EF_REMOVABLE) != 0 &&
               (rec = mk_unit_recorded(dn)) != 0) {
        /* Record 21 section 7.7: an answered unit is restarted only while
         * Windows' recorded capabilities, read again now, still lack
         * Removable (and SurpriseRemovalOK). */
        why = rec == 1 ? "Windows has recorded it as removable now"
                       : "its recorded capabilities could not be read, or "
                         "say SurpriseRemovalOK";
        api.Destroy(set);
    }
    if (why != NULL) {
        if (mkBrRewalked) {
            mk_br_cool(unitKeep);
        }
        if (!t->Gated) {
            t->Gated = 1;
            mk_log("restart not made yet: %s: %s", unitKeep, why);
        }
        mk_unlock(em);
        return;
    }
    /* Immediately after the status read: the call itself. One restart a
     * unit's arrival, whatever it is made for and however it ends (record
     * 33 section 4.3): every budget is spent at the call. */
    t->Restarted = 1;
    t->At = GetTickCount();
    called = FALSE;
    memset(&pcp, 0, sizeof(pcp));
    pcp.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
    pcp.ClassInstallHeader.InstallFunction = MK_DIF_PROPERTYCHANGE;
    pcp.StateChange = MK_DICS_PROPCHANGE;
    pcp.Scope = MK_DICS_FLAG_GLOBAL;
    pcp.HwProfile = 0;
    if (api.SetCiParams(set, &data, &pcp.ClassInstallHeader, sizeof(pcp))) {
        /* The bridge and Stor98 arrivals' budgets go with the call,
         * whatever its result. */
        mk_br_spent(unitKeep);
        called = api.CallCi(MK_DIF_PROPERTYCHANGE, set, &data);
        memset(&ip, 0, sizeof(ip));
        ip.cbSize = sizeof(ip);
        if (called && api.GetDiParams(set, &data, &ip) &&
            (ip.Flags & (MK_DI_NEEDREBOOT | MK_DI_NEEDRESTART)) != 0) {
            mk_log("restart not made now (vetoed or needs a restart of "
                   "Windows): %s; the tool's fallback stands until its "
                   "next start", unitKeep);
            called = FALSE;
            t->Outcome = 1;
        }
    }
    api.Destroy(set);
    if (called) {
        mkRestartMade = 1;
        mk_log("restart made: %s (serial %lu)", unitKeep, e->Serial);
    } else if (!t->Outcome) {
        mk_log("restart failed: %s (error %lu); the tool's fallback stands",
               unitKeep, GetLastError());
        t->Outcome = 1;
    }
    mk_unlock(em);
}

/* The confirmation of a unit Windows holds for eject (XP and later), under
 * the tools' eject mutex, which every writer of the value takes around its
 * check and write, so no writer overwrites another's: written only while
 * the value is absent or empty, and again while the departure stays
 * pending after the thread had the time to read it. */
#define MK_CONFIRM_AGAIN_MS 5000UL
static void mk_confirm(const MK_NHI *h, const MK_ENTRY *e, int unit)
{
    MK_TRIED *t;
    unsigned char v[MK_QC_BYTES];
    char path[200];
    HKEY k;
    HANDLE em;
    DWORD type;
    DWORD n;
    LONG r;
    BYTE old[64];

    if (osv.dwMajorVersion < 5 ||
        (osv.dwMajorVersion == 5 && osv.dwMinorVersion < 1)) {
        return;     /* 2000: problem 24 is no confirmation */
    }
    if ((nodes[unit].Status & MK_DN_HAS_PROBLEM) == 0 ||
        nodes[unit].Problem != MK_PROB_HELD_FOR_EJECT) {
        return;
    }
    t = mk_tried(h, e->Serial, 1);
    if (t == NULL || h->Driver[0] == '\0' ||
        (t->Confirmed && GetTickCount() - t->At < MK_CONFIRM_AGAIN_MS)) {
        return;
    }
    sprintf(path, "SYSTEM\\CurrentControlSet\\Control\\Class\\%.120s",
            h->Driver);
    em = mk_lock(MK_EJECT_MUTEX, 1000);
    if (em == NULL) {
        return;
    }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_SET_VALUE,
                      &k) != ERROR_SUCCESS) {
        mk_unlock(em);
        mk_log("confirmation not written: the NHI's driver key did not open");
        return;
    }
    n = sizeof(old);
    r = RegQueryValueExA(k, CM_QC_VALUE, NULL, &type, old, &n);
    if (!(r == ERROR_FILE_NOT_FOUND || (r == ERROR_SUCCESS && n == 0))) {
        /* Another confirmation waits for the thread, or the value cannot
         * be read: nothing is written over it. */
        RegCloseKey(k);
        mk_unlock(em);
        return;
    }
    mk_confirm_build(v, &h->M, e);
    if (RegSetValueExA(k, CM_QC_VALUE, 0, REG_BINARY, v, MK_QC_BYTES) ==
        ERROR_SUCCESS) {
        if (!t->Confirmed) {
            mk_log("eject confirmed: %s held for eject (serial %lu)",
                   nodes[unit].Id, e->Serial);
        }
        t->Confirmed = 1;
        t->At = GetTickCount();
    }
    RegCloseKey(k);
    mk_unlock(em);
}

/* ======================================================================== */
/* The poll                                                                 */
/* ======================================================================== */

#define MK_RESTART_CANDS (MK_MAX_NHIS * MK_MAX_ENTRIES)
static unsigned candRot;
static struct {
    int H;
    int E;
    int Unit;
} cand[MK_RESTART_CANDS];

static void mk_entries(const int *prot)
{
    int i;
    INST_U32 j;
    int w;
    int unit;
    int c;
    int k;
    int rec;
    int nCand = 0;

    for (i = 0; i < nhiCount; i++) {
        MK_NHI *h = &nhis[i];
        if (!h->Verifiable) {
            continue;
        }
        for (j = 0; j < h->M.Count; j++) {
            MK_ENTRY *e = &h->M.E[j];
            MK_TRIED *t;
            if ((e->Flags & MK_EF_REPORTED) == 0) {
                continue;
            }
            if ((e->Flags & MK_EF_CHAINED) != 0) {
                /* Record 34 section 3.12 item 13: confirmed when Windows
                 * holds it for eject, never written. */
                if (mk_check_chained(h, e, prot, &unit) == MK_W_OK &&
                    e->Pending != 0) {
                    mk_confirm(h, e, unit);
                }
                continue;
            }
            w = mk_check_entry(h, e, prot, &unit);
            if ((w == MK_W_OK || w == MK_W_PRESENT) && e->Pending != 0) {
                /* A departure after a query-remove: confirmed only when
                 * Windows holds the unit for eject, marked or not. */
                mk_confirm(h, e, unit);
            }
            if (w == MK_W_OK) {
                if (mk_br_follows(h, unit) && mk_br_pending(nodes[unit].Dn)) {
                    continue;
                }
                mk_write(h, e, unit);
                continue;
            }
            if (w != MK_W_PRESENT) {
                t = mk_tried(h, e->Serial, 0);
                if (w != MK_W_NOT_LOCATED && (t == NULL || !t->Outcome)) {
                    t = mk_tried(h, e->Serial, 1);
                    if (t == NULL) {
                        continue;
                    }
                    t->Outcome = 1;
                    mk_log("notice not acted on: member %04lX unit %02lX "
                           "serial %lu: %s", e->Member, e->Bus, e->Serial,
                           mk_w_text(w));
                }
                continue;
            }
            /* The mark is there. */
            rec = mk_unit_recorded(nodes[unit].Dn);
            t = mk_tried(h, e->Serial, 0);
            if (t != NULL && t->Restarted &&
                (e->Flags & (MK_EF_BUS_ATT | MK_EF_ADD_ATT)) != 0 &&
                (e->Flags & MK_EF_REMOVABLE) != 0 &&
                (osv.dwMajorVersion != 5 || rec == 1)) {
                /* Listed after the restart: the restart worked, so a later
                 * loss of the mark is a new event and may have its own one
                 * restart. Windows' driver installation deletes a device's
                 * own LowerFilters value (read on XP: a driver update of a
                 * unit marked and listed left it unmarked, the value
                 * written again after it); a restart Windows vetoed never
                 * reaches here, so it is never repeated. */
                if (!t->Outcome) {
                    mk_log("restarted, now listed: %s", nodes[unit].Id);
                }
                t->Restarted = 0;
                t->Outcome = 0;
                t->Gated = 0;
            }
            if (mk_restart_wanted(e, 1, rec) &&
                (nodes[unit].Status & MK_DN_STARTED) != 0 &&
                (nodes[unit].Status & MK_DN_HAS_PROBLEM) == 0 &&
                !mk_br_waiting(nodes[unit].Id) &&
                nCand < MK_RESTART_CANDS) {
                cand[nCand].H = i;
                cand[nCand].E = (int)j;
                cand[nCand].Unit = unit;
                nCand++;
            }
        }
    }
    /* The restarts after every write and confirmation of this poll: a
     * restart (or its fresh walk of the tree, mkBrRewalked) ends the
     * poll's use of the walk's indices. */
    for (c = 0; c < nCand && !mkBrRewalked && !mkRestartMade; c++) {
        k = (int)((candRot + (unsigned)c) % (unsigned)nCand);
        mk_restart(&nhis[cand[k].H], &nhis[cand[k].H].M.E[cand[k].E],
                   cand[k].Unit);
    }
    candRot++;
}

/* The domain whose answer lists location `bdf` as a member, or NULL. */
static MK_NHI *mk_owner(INST_U32 bdf)
{
    int i;
    INST_U32 k;

    if (bdf == 0) {
        return NULL;
    }
    for (i = 0; i < nhiCount; i++) {
        if (!nhis[i].Answered) {
            continue;
        }
        for (k = 0; k < nhis[i].Q.Ports; k++) {
            if (nhis[i].Q.Port[k] == bdf) {
                return &nhis[i];
            }
        }
    }
    return NULL;
}

/* A record's devnode against its owning domain (decisions M2 and M11):
 * the domain whose answer lists the devnode's parent as a member (a
 * present devnode) or the record's member (an absent one). Nothing is
 * removed or replayed for a domain that cannot be verified, and a lookup
 * that fails is never read as an absence. */
static void mk_judge(const char *id, const char *text)
{
    INST_U32 member;
    INST_U32 hi;
    INST_U32 lo;
    int state;
    DWORD dn;
    DWORD cr;
    int presence;
    int node = -1;
    int parent;
    INST_U32 pbdf = 0;
    int i;
    int anyVerif = 0;
    int anyUnverif = 0;
    int listed = 0;
    int incomplete = 0;
    int safeOff = 0;
    int memberActive = 0;
    int verdict;
    int w;
    int unit;
    MK_NHI *owner = NULL;
    const MK_ENTRY *le = NULL;
    HANDLE m;
    int bridge = 0;
    int bunit = -1;
    INST_U32 mbdf = 0;

    if (!mk_rec_parse(text, &member, &hi, &lo, &state)) {
        member = 0;
        state = MK_REC_WRITTEN;
    }
    cr = api.Locate(&dn, (char *)id, MK_CM_LOCATE_NORMAL);
    if (cr == MK_CR_SUCCESS) {
        presence = MK_P_PRESENT;
    } else if (cr == MK_CR_NO_SUCH_DEVNODE) {
        cr = api.Locate(&dn, (char *)id, MK_CM_LOCATE_PHANTOM);
        if (cr == MK_CR_SUCCESS) {
            presence = MK_P_ABSENT;
        } else if (cr == MK_CR_NO_SUCH_DEVNODE) {
            /* The devnode itself is gone, and its value with it. */
            m = mk_lock(MK_WRITE_MUTEX, 5000);
            if (m != NULL) {
                mk_rec_delete(id);
                mk_unlock(m);
                mk_log("record deleted: %s no longer exists", id);
            }
            return;
        } else {
            presence = MK_P_UNKNOWN;
        }
    } else {
        presence = MK_P_UNKNOWN;
    }
    if (presence == MK_P_PRESENT) {
        node = mk_find_id(id);
        if (node < 0) {
            /* Present but not in the walk: nothing can be judged. */
            return;
        }
        parent = nodes[node].Parent;
        if (parent >= 0 && !mk_is_pci(&nodes[parent]) &&
            nodes[parent].Id[0] != '\0') {
            /* A parent read and not a PCI function (the root bus, ACPI's
             * PCI bus): the devnode is no child of a tunnel port, so no
             * domain owns it; one that took the name from a
             * CriticalDeviceDatabase copy is removed once every NHI is
             * verifiable. */
            owner = NULL;
        } else if (!nodes[node].HasLoc || parent < 0 ||
                   !nodes[parent].HasLoc) {
            /* A location that cannot be read is no proof the unit is
             * outside every domain. */
            return;
        } else {
            pbdf = (nodes[parent].Bus << 8) |
                   (((nodes[parent].Address >> 16) & 0x1FUL) << 3) |
                   (nodes[parent].Address & 7UL);
            owner = mk_owner(pbdf);
            if (owner == NULL && osv.dwMajorVersion == 5 &&
                mk_is_bridge(&nodes[node]) &&
                mk_br_owner(node, &owner, &mbdf, &bunit)) {
                /* A bridge mark (record 33 section 4.3): a bridge in the
                 * subtree of a unit behind an active member. */
                bridge = 1;
                pbdf = mbdf;
            }
        }
    } else {
        owner = mk_owner(member);
    }
    for (i = 0; i < nhiCount; i++) {
        if (nhis[i].Verifiable) {
            anyVerif = 1;
        } else {
            anyUnverif = 1;
        }
    }
    if (discoveryIncomplete) {
        anyUnverif = 1;
    }
    if (owner != NULL && owner->Verifiable) {
        incomplete = (owner->M.Flags & MK_F_INCOMPLETE) != 0;
        safeOff = (owner->M.Flags & MK_F_SAFE_OFF) != 0;
        memberActive = mk_member_active(&owner->Q,
                                        presence == MK_P_PRESENT ? pbdf : member);
        if (bridge && mk_bridge_req(owner) != 1UL) {
            /* RdcUsbCmBridgeReq 0 or 2: no bridge mark (section 9.1). */
            safeOff = 1;
        }
        if (presence == MK_P_PRESENT && memberActive) {
            switch (mk_listed(&owner->M, pbdf,
                              nodes[bridge ? bunit : node].Bus,
                              nodes[bridge ? bunit : node].Address, &le)) {
            case MK_L_LISTED:
                listed = 1;
                break;
            case MK_L_UNSURE:
                /* An entry behind the member that cannot be placed may be
                 * this unit: as an incomplete answer, it proves nothing. */
                incomplete = 1;
                break;
            default:
                break;
            }
        }
    }
    verdict = mk_reconcile(presence, owner != NULL,
                           owner != NULL && owner->Verifiable, anyUnverif,
                           anyVerif, memberActive, listed, incomplete,
                           safeOff);
    if (verdict == MK_R_LEAVE) {
        return;
    }
    if (verdict == MK_R_KEEP && bridge) {
        /* A bridge mark's replay: the value written again, then the
         * record completed - under the write's own conditions (record 33
         * section 4.3): not protected, the bridge's install done. */
        if (state == MK_REC_WRITING && scrubOk && mk_write_due(id) &&
            curProt != NULL && !curProt[node] && !mk_br_pending(dn)) {
            m = mk_lock(MK_WRITE_MUTEX, 5000);
            if (m != NULL) {
                char rec[96];
                HKEY rk;
                if (mk_filters_add(dn) &&
                    RegOpenKeyExA(HKEY_LOCAL_MACHINE, MK_MARKS_KEY, 0,
                                  KEY_SET_VALUE, &rk) == ERROR_SUCCESS) {
                    mk_rec_format_bridge(rec, sizeof(rec), member, hi, lo,
                                         MK_REC_WRITTEN);
                    (void)RegSetValueExA(rk, id, 0, REG_SZ,
                                         (const BYTE *)rec,
                                         (DWORD)strlen(rec) + 1);
                    RegCloseKey(rk);
                    mk_write_done(id);
                    mk_log("bridge mark record replayed: %s", id);
                } else {
                    mk_write_failed(id);
                }
                mk_unlock(m);
            }
        }
        return;
    }
    if (verdict == MK_R_KEEP) {
        if (state != MK_REC_WRITING || le == NULL || curProt == NULL ||
            !scrubOk) {
            /* A replay writes a mark: not while the scrub is unproven. */
            return;
        }
        /* A replay is a write: the write's own checks first, the unit the
         * one the record names. */
        w = mk_check_entry(owner, le, curProt, &unit);
        if ((w != MK_W_OK && w != MK_W_PRESENT) || unit != node) {
            return;
        }
        if (mk_br_follows(owner, unit) && mk_br_pending(dn)) {
            /* A bridge unit's mark waits for its install, as its write
             * does (record 33 section 4.3). */
            return;
        }
        if (mk_write_due(id)) {
            m = mk_lock(MK_WRITE_MUTEX, 5000);
            if (m != NULL) {
                if (mk_filters_add(dn)) {
                    (void)mk_rec_set(id, member, hi, lo, MK_REC_WRITTEN);
                    mk_write_done(id);
                    mk_log("record replayed: %s", id);
                } else {
                    mk_write_failed(id);
                    mk_log("record replay failed, retried within a minute: %s",
                           id);
                }
                mk_unlock(m);
            }
        }
        return;
    }
    if (presence == MK_P_PRESENT &&
        api.Locate(&dn, (char *)id, MK_CM_LOCATE_PHANTOM) != MK_CR_SUCCESS) {
        return;
    }
    m = mk_lock(MK_WRITE_MUTEX, 5000);
    if (m == NULL) {
        return;
    }
    if (mk_filters_remove(dn)) {
        mk_rec_delete(id);
        mk_log("mark removed: %s (%s; member %04lX)", id,
               presence == MK_P_ABSENT ? "the unit left" :
               bridge && safeOff ? "safe eject or the bridge marks are off" :
               safeOff ? "safe eject is off" :
               !memberActive ? "its member is not an active tunnel port" :
               "not listed by the driver behind its member",
               presence == MK_P_PRESENT ? pbdf : member);
    } else {
        mk_log("mark removal failed, kept for the next poll: %s (error %lu)",
               id, GetLastError());
    }
    mk_unlock(m);
}

/* Every record, read whole before any is judged (a judgement deletes
 * values and so moves the enumeration's indices), and judged once a poll. */
static void mk_reconcile_all(void)
{
    HKEY k;
    DWORD i;
    char name[INST_ID_CHARS + 8];
    char text[96];
    DWORD nn;
    DWORD tn;
    DWORD type;
    DWORD values = 0;
    char (*ids)[INST_ID_CHARS + 8];
    char (*texts)[96];
    int count = 0;
    int c;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, MK_MARKS_KEY, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return;
    }
    if (RegQueryInfoKeyA(k, NULL, NULL, NULL, NULL, NULL, NULL, &values,
                         NULL, NULL, NULL, NULL) != ERROR_SUCCESS) {
        RegCloseKey(k);
        return;
    }
    if (values > MK_MAX_RECORDS) {
        values = MK_MAX_RECORDS;
    }
    if (values == 0) {
        RegCloseKey(k);
        return;
    }
    ids = malloc(values * sizeof(*ids));
    texts = malloc(values * sizeof(*texts));
    if (ids == NULL || texts == NULL) {
        free(ids);
        free(texts);
        RegCloseKey(k);
        return;
    }
    for (i = 0; (DWORD)count < values; i++) {
        nn = sizeof(name) - 1;
        tn = sizeof(text) - 1;
        if (RegEnumValueA(k, i, name, &nn, NULL, &type, (LPBYTE)text, &tn) !=
            ERROR_SUCCESS) {
            break;
        }
        name[nn < sizeof(name) ? nn : sizeof(name) - 1] = '\0';
        text[tn < sizeof(text) ? tn : sizeof(text) - 1] = '\0';
        if (type != REG_SZ) {
            text[0] = '\0';
        }
        inst_copy(ids[count], name, sizeof(ids[count]));
        inst_copy(texts[count], text, sizeof(texts[count]));
        count++;
    }
    RegCloseKey(k);
    for (c = 0; c < count; c++) {
        mk_judge(ids[c], texts[c]);
    }
    free(ids);
    free(texts);
}

/* The CriticalDeviceDatabase scrub (record 21 section 7.4): Windows 2000
 * and XP copy a boot-critical device's own LowerFilters into its class's
 * entry there when they install it (pci#cc_0604 for a bridge,
 * pci#cc_010802 for an NVMe controller, as read on 2000), and
 * from then on every new device of that class would get rdcucm as a lower
 * filter, recorded nowhere - against "never on another PCI device". Every
 * poll, under the write mutex, rdcucm is taken out of every entry's
 * LowerFilters, the other names kept, the value deleted when nothing else
 * is in it. The entries' UpperFilters copies of the filter INF are its own
 * and stay while it is installed; the uninstall removes those. Returns how
 * many values it changed, *complete 1 when every entry was read; a key
 * that could not be read leaves *complete 0. */
static int mk_cddb_scrub(int *complete)
{
    HKEY root;
    HKEY k;
    HANDLE m;
    DWORD i;
    DWORD nn;
    DWORD type;
    DWORD n;
    LONG r;
    char name[256];
    char (*names)[256];
    DWORD count = 0;
    DWORD c;
    char f[MK_FILTERS_BYTES];
    char nf[MK_FILTERS_BYTES];
    size_t ob;
    int changed = 0;
    int act;

    *complete = 0;
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_CDDB_KEY, 0, KEY_READ, &root);
    if (r == ERROR_FILE_NOT_FOUND) {
        *complete = 1;
        return 0;
    }
    if (r != ERROR_SUCCESS) {
        mk_log("CriticalDeviceDatabase: the key did not open (error %ld)", r);
        return 0;
    }
    if (RegQueryInfoKeyA(root, NULL, NULL, NULL, &count, NULL, NULL, NULL,
                         NULL, NULL, NULL, NULL) != ERROR_SUCCESS) {
        mk_log("CriticalDeviceDatabase: the key could not be read");
        RegCloseKey(root);
        return 0;
    }
    if (count == 0) {
        RegCloseKey(root);
        *complete = 1;
        return 0;
    }
    names = malloc(count * sizeof(*names));
    if (names == NULL) {
        RegCloseKey(root);
        return 0;
    }
    *complete = 1;
    for (i = 0, c = 0; c < count; i++) {
        nn = sizeof(name);
        r = RegEnumKeyExA(root, i, name, &nn, NULL, NULL, NULL, NULL);
        if (r == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (r != ERROR_SUCCESS) {
            /* A name longer than the buffer or a read that failed: the walk
             * cannot prove every entry clean. */
            *complete = 0;
            if (r != ERROR_MORE_DATA) {
                break;
            }
            continue;
        }
        inst_copy(names[c], name, sizeof(names[c]));
        c++;
    }
    count = c;
    m = NULL;
    for (c = 0; c < count; c++) {
        r = RegOpenKeyExA(root, names[c], 0, KEY_QUERY_VALUE | KEY_SET_VALUE,
                          &k);
        if (r != ERROR_SUCCESS) {
            if (r != ERROR_FILE_NOT_FOUND) {
                *complete = 0;
            }
            continue;
        }
        memset(f, 0, sizeof(f));
        n = sizeof(f) - 2;
        r = RegQueryValueExA(k, "LowerFilters", NULL, &type, (LPBYTE)f, &n);
        if (r != ERROR_SUCCESS && r != ERROR_FILE_NOT_FOUND) {
            *complete = 0;
            if (!scrubFailLogged) {
                mk_log("CriticalDeviceDatabase\\%s: its LowerFilters could "
                       "not be read (error %ld)", names[c], r);
            }
        }
        if (r == ERROR_SUCCESS && (type == REG_MULTI_SZ || type == REG_SZ)) {
            act = inst_filter_drop(f, n + 1, MK_NAME, nf, sizeof(nf), &ob);
            if (act != INST_FD_NONE) {
                if (m == NULL) {
                    m = mk_lock(MK_WRITE_MUTEX, 5000);
                    if (m == NULL) {
                        RegCloseKey(k);
                        *complete = 0;
                        break;
                    }
                }
                /* Read again under the lock: the installer edits it too. */
                memset(f, 0, sizeof(f));
                n = sizeof(f) - 2;
                r = RegQueryValueExA(k, "LowerFilters", NULL, &type,
                                     (LPBYTE)f, &n);
                if (r == ERROR_SUCCESS &&
                    (type == REG_MULTI_SZ || type == REG_SZ)) {
                    act = inst_filter_drop(f, n + 1, MK_NAME, nf, sizeof(nf),
                                           &ob);
                } else {
                    act = INST_FD_NONE;
                    if (r != ERROR_FILE_NOT_FOUND) {
                        /* Not gone, not readable: the entry is unresolved. */
                        *complete = 0;
                        mk_log("CriticalDeviceDatabase\\%s: its LowerFilters "
                               "could not be read again (error %ld)", names[c],
                               r);
                    }
                }
            }
            if (act == INST_FD_SET) {
                r = RegSetValueExA(k, "LowerFilters", 0, REG_MULTI_SZ,
                                   (const BYTE *)nf, (DWORD)ob);
            } else if (act == INST_FD_DELETE) {
                r = RegDeleteValueA(k, "LowerFilters");
            } else if (act == INST_FD_ERROR) {
                r = ERROR_INSUFFICIENT_BUFFER;
            }
            if (act != INST_FD_NONE) {
                if (r != ERROR_SUCCESS) {
                    *complete = 0;
                }
                if (r == ERROR_SUCCESS) {
                    changed++;
                    mk_log("CriticalDeviceDatabase\\%s: %s taken out of its "
                           "LowerFilters (Windows copied it there from a "
                           "marked unit's install)", names[c], MK_NAME);
                } else {
                    mk_log("CriticalDeviceDatabase\\%s: %s could not be taken "
                           "out of its LowerFilters (error %ld)", names[c],
                           MK_NAME, r);
                }
            }
        }
        RegCloseKey(k);
    }
    mk_unlock(m);
    free(names);
    RegCloseKey(root);
    return changed;
}

/* Every PCI devnode, present or not, whose LowerFilters carries the name
 * and which has no record: recorded, then judged at once as any record is -
 * kept only on a unit behind an active member of a verifiable domain,
 * removed from any other device (one that took the name from a
 * CriticalDeviceDatabase copy, say) once its domain can be judged. */
static void mk_inventory(int quiet)
{
    HDEVINFO set;
    SP_DEVINFO_DATA data;
    DWORD i;
    char id[INST_ID_CHARS];
    char f[MK_FILTERS_BYTES];
    char text[96];
    DWORD type;
    DWORD n;
    int found = 0;

    set = api.GetClassDevs(NULL, "PCI", NULL, DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) {
        mk_log("inventory failed: no PCI device set (error %lu)", GetLastError());
        return;
    }
    for (i = 0;; i++) {
        memset(&data, 0, sizeof(data));
        data.cbSize = sizeof(data);
        if (!api.EnumInfo(set, i, &data)) {
            break;
        }
        if (!api.GetInstanceId(set, &data, id, sizeof(id), NULL)) {
            continue;
        }
        memset(f, 0, sizeof(f));
        n = 0;
        if (!api.GetRegProp(set, &data, MK_SPDRP_LOWERFILTERS, &type,
                            (PBYTE)f, sizeof(f) - 2, &n)) {
            continue;
        }
        if (inst_msz_has(f, n, MK_NAME) && !mk_rec_get(id, text, sizeof(text))) {
            (void)mk_rec_set(id, 0, 0, 0, MK_REC_WRITTEN);
            mk_log("inventory: an unrecorded mark on %s, recorded to be "
                   "judged (kept only on a unit behind an active member)", id);
            found++;
        }
    }
    api.Destroy(set);
    if (!quiet || found != 0) {
        mk_log("inventory: %d unrecorded mark(s)", found);
    }
}

/* 1 when node k is node u or below it in this walk. */
static int mk_within(int k, int u)
{
    int steps;

    for (steps = 0; k >= 0 && steps < 64; k = nodes[k].Parent, steps++) {
        if (k == u) {
            return 1;
        }
    }
    return 0;
}

/* ======================================================================== */
/* The bridge marks (design record 33 section 4.3, task 45.12)              */
/* ======================================================================== */

/* On 2000, XP and XP x64 each bridge's first-time install rebuilds its
 * stack and the child filter the BusRelations chain put there is lost.
 * Every PCI-to-PCI bridge in a unit's subtree (the unit itself when it is
 * one) gets a device LowerFilters value naming rdcucm once its install is
 * done - a bridge mark, recorded and reconciled as a unit mark is - so the
 * PnP manager builds the filter into its stack again; and the unit is
 * restarted once where a bridge below it is at problem 12 or runs with no
 * filter of this driver on it (the driver's bridge inventory), so the
 * bridges start again with the filter there and their requirement lists
 * rewritten. The unit's other restarts wait for the bridge marks (at most
 * MK_BRIDGE_WAIT from the unit's arrival) and for every bridge install
 * below it, so one restart serves all; one restart a unit's arrival,
 * whatever it is made for. */

#define MK_CM_DRP_CLASSGUID         0x00000009UL
#define MK_BR_UNITS_MAX             64
#define MK_BR_DEPTH_MAX             6   /* below the unit (record 31 4.3) */

static struct {
    char Id[INST_ID_CHARS];
    DWORD Walk;             /* the last whole walk that saw it            */
    DWORD Arrived;          /* the tick of this arrival's first sight     */
    int Waiting;            /* bridge marks not all written, in the wait  */
    int Pending;            /* a bridge below with its install pending    */
    int MarkedInTime;       /* every mark written before the wait ran out */
    int Spent;              /* this arrival's restart made, any reason    */
    int Why;                /* the reason last logged, 0 none             */
    char RestartWhy[96];    /* the restart's reason last logged, or ""    */
    int NeedLogged;         /* what asked for the restart was logged      */
    DWORD RetryAt;          /* an attempt that walked the tree again and
                               ended unspent: none before this tick, so a
                               failure cannot take every poll (0 none)    */
} brUnit[MK_BR_UNITS_MAX];
static int brUnitCount;
static DWORD brWalk;
/* mkBrRewalked (declared above): the device tree was walked again inside
 * this poll (mk_br_restart); its indices no longer hold, and the poll
 * ends. */

/* Every unit's presence at this whole walk: one seen at the walk before
 * keeps its arrival; one a whole walk missed starts a new arrival when it
 * is seen again. Called once per whole walk, before any unit is looked
 * at. */
static void mk_br_presence(void)
{
    int i;

    brWalk++;
    for (i = 0; i < brUnitCount; i++) {
        if (brUnit[i].Id[0] == '\0' || mk_find_id(brUnit[i].Id) < 0) {
            continue;
        }
        if (brUnit[i].Walk + 1 != brWalk) {
            char keep[INST_ID_CHARS];

            inst_copy(keep, brUnit[i].Id, sizeof(keep));
            memset(&brUnit[i], 0, sizeof(brUnit[i]));
            inst_copy(brUnit[i].Id, keep, sizeof(brUnit[i].Id));
            brUnit[i].Arrived = GetTickCount();
        }
        brUnit[i].Walk = brWalk;
    }
}

/* The unit's arrival entry (mk_br_presence ran at this walk): an entry
 * absent at this walk is reused for a new one. -1 when every entry is a
 * unit present now. */
static int mk_br_seen(const char *id)
{
    int i;

    for (i = 0; i < brUnitCount; i++) {
        if (brUnit[i].Walk == brWalk && inst_eq(brUnit[i].Id, id)) {
            return i;
        }
    }
    for (i = 0; i < brUnitCount; i++) {
        if (brUnit[i].Walk != brWalk) {
            break;
        }
    }
    if (i == brUnitCount) {
        if (brUnitCount >= MK_BR_UNITS_MAX) {
            return -1;
        }
        brUnitCount++;
    }
    memset(&brUnit[i], 0, sizeof(brUnit[i]));
    inst_copy(brUnit[i].Id, id, sizeof(brUnit[i].Id));
    brUnit[i].Walk = brWalk;
    brUnit[i].Arrived = GetTickCount();
    return i;
}

static int mk_br_find(const char *id)
{
    int i;

    for (i = 0; i < brUnitCount; i++) {
        if (brUnit[i].Walk == brWalk && inst_eq(brUnit[i].Id, id)) {
            return i;
        }
    }
    return -1;
}

/* 1 while the unit's other restarts wait: its bridge marks not all
 * written within the wait, or a bridge install below it pending. */
static int mk_br_waiting(const char *id)
{
    int i = mk_br_find(id);

    return i >= 0 && (brUnit[i].Waiting || brUnit[i].Pending);
}

/* A restart of the unit made for any reason: this arrival's one. */
static void mk_br_spent(const char *id)
{
    int i = mk_br_find(id);

    if (i < 0) {
        i = mk_br_seen(id);
    }
    if (i >= 0) {
        brUnit[i].Spent = 1;
    }
}

static int mk_br_is_spent(const char *id)
{
    int i = mk_br_find(id);

    return i >= 0 && brUnit[i].Spent;
}

/* The cooldown every restart path shares for a unit the bridge marks
 * follow: an attempt that walked the tree again and ended unspent leaves
 * the next one MK_RETRY_MS away, so no failure takes every poll. */
static int mk_br_cooling(const char *id)
{
    int i = mk_br_find(id);

    return i >= 0 && brUnit[i].RetryAt != 0 &&
           (LONG)(GetTickCount() - brUnit[i].RetryAt) < 0;
}

static void mk_br_cool(const char *id)
{
    int i = mk_br_find(id);

    if (i < 0) {
        /* A unit the bridge marks do not follow (the Stor98 tag
         * restart's): an entry of its own for the cooldown. */
        i = mk_br_seen(id);
    }
    if (i >= 0) {
        brUnit[i].RetryAt = GetTickCount() + MK_RETRY_MS;
        if (brUnit[i].RetryAt == 0) {
            brUnit[i].RetryAt = 1;
        }
    }
}

/* Mirror cmQuery's distinction between an absent value and a present
 * value that leaves the default in force. A short buffer proves presence
 * even when it cannot hold the value. */
static int mk_bridge_req_at(const char *path, DWORD *value)
{
    HKEY k;
    DWORD type;
    DWORD v;
    DWORD n = sizeof(v);
    LONG r;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k) !=
            ERROR_SUCCESS) {
        return 0;
    }
    r = RegQueryValueExA(k, "RdcUsbCmBridgeReq", NULL, &type, (LPBYTE)&v, &n);
    RegCloseKey(k);
    if (r == ERROR_MORE_DATA) {
        return 1;
    }
    if (r != ERROR_SUCCESS || (type == REG_NONE && n == 0)) {
        return 0;
    }
    if ((type == REG_DWORD || type == REG_BINARY) && n == sizeof(v) &&
            v <= 2UL) {
        *value = v;
    }
    return 1;
}

/* RdcUsbCmBridgeReq (record 33 section 9.1): Services\RdcUsb wins when
 * the value is present. The NHI driver key is the fallback, with 1 as
 * the default for a missing or unusable reading. */
static DWORD mk_bridge_req(const MK_NHI *h)
{
    char path[200];
    DWORD v = 1UL;

    if (!mk_bridge_req_at(INST_MW_KEY, &v) && h->Driver[0] != '\0') {
        sprintf(path, "SYSTEM\\CurrentControlSet\\Control\\Class\\%.120s",
                h->Driver);
        mk_bridge_req_at(path, &v);
    }
    return v;
}

static int mk_is_bridge(const MK_NODE *t)
{
    return mk_is_pci(t) &&
           inst_msz_has(t->Compat, t->CompatBytes, "PCI\\CC_0604");
}

/* Node k at most MK_BR_DEPTH_MAX levels below unit u, or u itself. */
static int mk_br_below(int k, int u)
{
    int steps;

    for (steps = 0; k >= 0 && steps <= MK_BR_DEPTH_MAX;
         k = nodes[k].Parent, steps++) {
        if (k == u) {
            return 1;
        }
    }
    return 0;
}

static INST_U32 mk_node_bdf(const MK_NODE *t)
{
    return (t->Bus << 8) | (((t->Address >> 16) & 0x1FUL) << 3) |
           (t->Address & 7UL);
}

/* A bridge's install as Windows has it now (mk_bridge_pending). */
static int mk_br_pending(DWORD dn)
{
    char drv[128];
    ULONG cfg = 0;
    int flagsRead;

    drv[0] = '\0';
    (void)mk_prop_text(dn, MK_CM_DRP_DRIVER, drv, sizeof(drv), NULL);
    flagsRead = mk_prop_dword(dn, MK_CM_DRP_CONFIGFLAGS, &cfg);
    return mk_bridge_pending(drv[0] != '\0', flagsRead, cfg);
}

/* A bridge mark's record, in its state. */
static int mk_br_rec_set(const char *id, INST_U32 member, INST_U32 hi,
                         INST_U32 lo, int state)
{
    char rec[96];
    HKEY key;
    LONG r;

    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, MK_MARKS_KEY, 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &key, NULL) != ERROR_SUCCESS) {
        return 0;
    }
    mk_rec_format_bridge(rec, sizeof(rec), member, hi, lo, state);
    r = RegSetValueExA(key, id, 0, REG_SZ, (const BYTE *)rec,
                       (DWORD)strlen(rec) + 1);
    RegCloseKey(key);
    return r == ERROR_SUCCESS;
}

/* One bridge mark: the record first, the value, the record completed. */
static int mk_write_bridge(const MK_NHI *h, const MK_ENTRY *e, int k,
                           int unit)
{
    HANDLE m;
    int ok;

    if (!mk_write_due(nodes[k].Id) || !scrubOk) {
        return 0;
    }
    m = mk_lock(MK_WRITE_MUTEX, 5000);
    if (m == NULL) {
        return 0;
    }
    ok = mk_br_rec_set(nodes[k].Id, e->Member, h->M.EpochHi, h->M.EpochLo,
                       MK_REC_WRITING) &&
         mk_filters_add(nodes[k].Dn);
    if (ok) {
        (void)mk_br_rec_set(nodes[k].Id, e->Member, h->M.EpochHi,
                            h->M.EpochLo, MK_REC_WRITTEN);
        mk_write_done(nodes[k].Id);
        mk_log("bridge mark written: %s (member %04lX, below unit %s)",
               nodes[k].Id, e->Member, nodes[unit].Id);
    } else {
        mk_write_failed(nodes[k].Id);
        mk_log("bridge mark write failed, retried within a minute: %s "
               "(error %lu)", nodes[k].Id, GetLastError());
    }
    mk_unlock(m);
    return ok;
}

/* The widened restart gate over the current walk (record 33 section 4.3):
 * no devnode below the unit unreadable or a started disk, volume or CD-ROM
 * drive, and no bridge below it with its install pending. NULL when it
 * passes, else why not. */
static const char *mk_br_gate(int u)
{
    char cls[64];
    int k;
    int read;

    if (walkBad != 0) {
        return "this walk of the device tree was not whole";
    }
    for (k = 0; k < nodeCount; k++) {
        if (k == u || !mk_within(k, u)) {
            continue;
        }
        read = mk_prop_text(nodes[k].Dn, MK_CM_DRP_CLASSGUID, cls,
                            sizeof(cls), NULL) == MK_CR_SUCCESS;
        if (mk_bridge_gate_refuses(nodes[k].StatusOk,
                                   (nodes[k].Status & MK_DN_STARTED) != 0,
                                   read, cls)) {
            return nodes[k].StatusOk
                       ? "a disk or volume below the unit is in use"
                       : "a device below the unit could not be read";
        }
        if (mk_is_bridge(&nodes[k]) && mk_br_pending(nodes[k].Dn)) {
            return "a bridge below the unit is still being installed";
        }
    }
    return NULL;
}

/* One restart a unit's arrival, whatever it is made for: this one's, the
 * unit mark's (per serial until listed again, mk_entries) and the Stor98
 * tag restart's (per arrival). */
static int mk_unit_spent(const MK_NHI *h, const MK_ENTRY *e, const char *id)
{
    MK_TRIED *t;

    if (mk_br_is_spent(id)) {
        return 1;
    }
    t = mk_tried(h, e->Serial, 0);
    if (t != NULL && t->Restarted) {
        return 1;
    }
    return 0;
}

/* The budget spent: `t` the unit entry's attempt state, taken before a
 * restart that may walk the tree again (mk_tried reads the NHI's node). */
static void mk_unit_spend(MK_TRIED *t, const char *id)
{
    mk_br_spent(id);
    if (t != NULL) {
        t->Restarted = 1;
        t->At = GetTickCount();
    }
}

/* The unit's restart for its bridges, under the tools' eject mutex (and
 * the Stor98 switch mutex mk_mark_rerun takes): no installation pending,
 * the driver's answer and the unit as sampled, each plain driverless
 * drive below set to install again as mk_restart sets it; then the tree
 * walked again under the locks, the unit found again and the gate passed
 * on that walk, the unit started; then DICS_PROPCHANGE. *spent 1 once the
 * class installer was called, made or not (vetoed, failed): the budget is
 * gone either way. 1 when it was made. Every path past the first checks
 * walks the tree again (mkBrRewalked). */
static int mk_br_restart(const MK_NHI *h, const MK_ENTRY *e, int unit,
                         int *spent, const char **whyOut)
{
    char unitId[INST_ID_CHARS];
    HANDLE em;
    HDEVINFO set;
    SP_DEVINFO_DATA data;
    SP_PROPCHANGE_PARAMS pcp;
    SP_DEVINSTALL_PARAMS_A ip;
    DWORD dn;
    ULONG st;
    ULONG pr;
    int u2;
    BOOL called = FALSE;
    const char *why = NULL;

    *spent = 0;
    inst_copy(unitId, nodes[unit].Id, sizeof(unitId));
    em = mk_lock(MK_EJECT_MUTEX, 1000);
    if (em == NULL) {
        return 0;
    }
    if (!mk_no_install_pending()) {
        why = "an installation is pending (or cannot be told)";
    } else if (!mk_fresh_same(h, e)) {
        why = "the driver's answer changed since the sample";
    } else if (!mk_fresh_unit(unitId, e, &dn)) {
        why = "the unit's identity or mark changed";
    } else if (api.Status(&st, &pr, dn, 0) != MK_CR_SUCCESS ||
               (st & MK_DN_STARTED) == 0 || (st & MK_DN_HAS_PROBLEM) != 0) {
        /* Before any walk: a unit that is not started asks nothing of a
         * fresh walk, and costs none at each poll. */
        why = "the unit is not started";
    }
    if (why == NULL) {
        /* The descendants' state as it is now, not as the poll sampled
         * it: a disk may have started meanwhile. */
        mkBrRewalked = 1;
        if (!mk_walk() || walkBad != 0) {
            why = "the device tree could not be walked again";
        } else if ((u2 = mk_find_id(unitId)) < 0) {
            why = "the unit is gone";
        } else {
            why = mk_br_gate(u2);
        }
    }
    if (why == NULL &&
        (api.Status(&st, &pr, dn, 0) != MK_CR_SUCCESS ||
         (st & MK_DN_STARTED) == 0 || (st & MK_DN_HAS_PROBLEM) != 0)) {
        why = "the unit is not started";
    }
    set = INVALID_HANDLE_VALUE;
    if (why == NULL) {
        set = api.CreateList(NULL, NULL);
        memset(&data, 0, sizeof(data));
        data.cbSize = sizeof(data);
        if (set == INVALID_HANDLE_VALUE ||
            !api.OpenInfo(set, unitId, NULL, 0, &data)) {
            why = "the unit could not be opened";
        }
    }
    if (why == NULL) {
        memset(&pcp, 0, sizeof(pcp));
        pcp.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
        pcp.ClassInstallHeader.InstallFunction = MK_DIF_PROPERTYCHANGE;
        pcp.StateChange = MK_DICS_PROPCHANGE;
        pcp.Scope = MK_DICS_FLAG_GLOBAL;
        pcp.HwProfile = 0;
        if (api.SetCiParams(set, &data, &pcp.ClassInstallHeader,
                            sizeof(pcp))) {
            *spent = 1;
            called = api.CallCi(MK_DIF_PROPERTYCHANGE, set, &data);
            memset(&ip, 0, sizeof(ip));
            ip.cbSize = sizeof(ip);
            if (called && api.GetDiParams(set, &data, &ip) &&
                (ip.Flags & (MK_DI_NEEDREBOOT | MK_DI_NEEDRESTART)) != 0) {
                why = "Windows vetoed it or asks for a restart";
                called = FALSE;
            }
        }
        if (!called && why == NULL) {
            why = "the restart failed";
        }
    }
    if (set != INVALID_HANDLE_VALUE) {
        api.Destroy(set);
    }
    mk_unlock(em);
    *whyOut = why;
    if (called) {
        mkRestartMade = 1;
        mk_log("restart made for the bridges: %s, so that its PCI Express "
               "ports start again with rdcucm below them", unitId);
        return 1;
    }
    if (*spent) {
        mk_log("restart for the bridges not made: %s: %s. Unplug the dock "
               "safely and plug it in again: its PCI Express ports are then "
               "set up with rdcucm", unitId, why);
    }
    return 0;
}

/* One unit of an active member: its bridges marked, its wait, and its
 * restart when a bridge asks for it. */
static void mk_br_unit(const MK_NHI *h, const MK_ENTRY *e, int unit,
                       const int *prot)
{
    int u;
    int k;
    int any = 0;
    int allMarked = 1;
    int anyPending = 0;
    int needs = 0;
    int has;
    int att;
    int late;
    int expired;
    int code;
    int spent;
    const char *no;

    u = mk_br_seen(nodes[unit].Id);
    if (u < 0) {
        return;
    }
    /* Latched before any mark of this poll: a bridge marked after the
     * wait ran out gets no restart of its own in this arrival. */
    late = GetTickCount() - brUnit[u].Arrived >= MK_BRIDGE_WAIT;
    expired = late && !brUnit[u].MarkedInTime;
    for (k = 0; k < nodeCount; k++) {
        if (!mk_br_below(k, unit) || !mk_is_bridge(&nodes[k]) || prot[k]) {
            continue;
        }
        any = 1;
        if (mk_br_pending(nodes[k].Dn)) {
            /* Left for a later poll: its install would delete the value,
             * or copy it into the Critical Device Database. */
            allMarked = 0;
            anyPending = 1;
            continue;
        }
        if (!mk_filters_has(nodes[k].Dn, &has)) {
            allMarked = 0;
            continue;
        }
        if (!has) {
            if (k == unit || !mk_write_bridge(h, e, k, unit)) {
                /* The unit's own mark is mk_write's. */
                allMarked = 0;
                continue;
            }
        }
        /* A bridge whose location is not known (one never started, record
         * 21 section 7.8.3) is judged with its attachment unknown: problem
         * 12 still asks for the restart. */
        att = nodes[k].HasLoc ?
              mk_bridge_attached(&h->M, e->Member, mk_node_bdf(&nodes[k])) :
              MK_BA_UNKNOWN;
        if (mk_bridge_needs(nodes[k].StatusOk,
                            (nodes[k].Status & MK_DN_STARTED) != 0,
                            (nodes[k].Status & MK_DN_HAS_PROBLEM) != 0,
                            nodes[k].Problem, att)) {
            if (!brUnit[u].NeedLogged) {
                mk_log("the bridges of %s ask for its restart: %s %s",
                       nodes[unit].Id, nodes[k].Id,
                       (nodes[k].Status & MK_DN_HAS_PROBLEM) != 0
                           ? "has no resources (problem 12)"
                           : "runs with no filter of rdcucm below it");
            }
            needs = 1;
        }
    }
    if (needs) {
        brUnit[u].NeedLogged = 1;
    }
    if (any && allMarked && !late) {
        brUnit[u].MarkedInTime = 1;
    }
    brUnit[u].Pending = anyPending;
    brUnit[u].Waiting = any && !allMarked && !late;
    if (!any || !allMarked || !needs || brUnit[u].Spent) {
        return;
    }
    code = 0;
    no = NULL;
    if (expired) {
        code = 1;
        no = "its bridges were marked after the wait for them ran out";
    } else if (paramRestart == 0) {
        code = 2;
        no = "the service's restarts are off (Parameters\\Restart 0)";
    } else if (mk_unit_spent(h, e, nodes[unit].Id)) {
        brUnit[u].Spent = 1;
        return;
    } else if (!nodes[unit].StatusOk ||
               (nodes[unit].Status & MK_DN_STARTED) == 0 ||
               (nodes[unit].Status & MK_DN_HAS_PROBLEM) != 0) {
        code = 4;
        no = "the unit is not started";
    } else {
        no = mk_br_gate(unit);
        code = no != NULL ? 3 : 0;
    }
    if (code != 0) {
        if (brUnit[u].Why != code) {
            mk_log("restart for the bridges not made: %s: %s. Unplug the "
                   "dock safely and plug it in again: its PCI Express ports "
                   "are then set up with rdcucm", nodes[unit].Id, no);
        }
        brUnit[u].Why = code;
        return;
    }
    {
        char unitId[INST_ID_CHARS];
        MK_TRIED *t;
        const char *why = NULL;

        inst_copy(unitId, nodes[unit].Id, sizeof(unitId));
        if (mk_br_cooling(unitId)) {
            return;
        }
        t = mk_tried(h, e->Serial, 1);
        (void)mk_br_restart(h, e, unit, &spent, &why);
        if (!spent && mkBrRewalked) {
            mk_br_cool(unitId);
        }
        if (spent) {
            mk_unit_spend(t, unitId);
        } else if (why != NULL &&
                   strncmp(brUnit[u].RestartWhy, why,
                           sizeof(brUnit[u].RestartWhy) - 1) != 0) {
            /* The tree may have been walked again: the entry is the
             * unit's by its id, which the walk does not move. */
            mk_log("restart for the bridges not made yet: %s: %s", unitId,
                   why);
            inst_copy(brUnit[u].RestartWhy, why,
                      sizeof(brUnit[u].RestartWhy));
        }
    }
}

/* 1 when the bridge marks follow the unit at `unit` of domain `h`: 2000,
 * XP or XP x64, safe eject on, RdcUsbCmBridgeReq 1, and the unit a bridge. */
static int mk_br_follows(const MK_NHI *h, int unit)
{
    return osv.dwMajorVersion == 5 && (h->M.Flags & MK_F_SAFE_OFF) == 0 &&
           mk_bridge_req(h) == 1UL && mk_is_bridge(&nodes[unit]);
}

/* One poll's bridge marks, on 2000, XP and XP x64, for every unit reported
 * on an active member of a verifiable domain with safe eject on and
 * RdcUsbCmBridgeReq 1. The poll ends after it when it walked the tree again
 * (mkBrRewalked) or made a restart. */
static void mk_bridges(const int *prot)
{
    int i;
    INST_U32 j;
    int port;
    int unit;

    mkBrRewalked = 0;
    mk_br_presence();
    if (osv.dwMajorVersion != 5) {
        return;
    }
    for (i = 0; i < nhiCount && !mkRestartMade && !mkBrRewalked; i++) {
        MK_NHI *h = &nhis[i];
        if (!h->Verifiable || (h->M.Flags & MK_F_SAFE_OFF) != 0 ||
            mk_bridge_req(h) != 1UL) {
            continue;
        }
        for (j = 0; j < h->M.Count && !mkRestartMade && !mkBrRewalked; j++) {
            MK_ENTRY *e = &h->M.E[j];
            if ((e->Flags & MK_EF_REPORTED) == 0 ||
                (e->Flags & MK_EF_LOCATED) == 0 ||
                (e->Flags & MK_EF_SAFE_OFF) != 0 ||
                !mk_member_active(&h->Q, e->Member)) {
                continue;
            }
            port = mk_find_loc(e->Member);
            if (port < 0) {
                continue;
            }
            unit = mk_find_unit(port, e->Bus, e->Address);
            if (unit < 0 || prot[unit] || prot[port] ||
                !mk_is_bridge(&nodes[unit])) {
                continue;
            }
            mk_br_unit(h, e, unit, prot);
        }
    }
}

/* The reported entry of `h` for the unit at node `unit` behind member
 * `member`, or NULL. */
static const MK_ENTRY *mk_entry_of(const MK_NHI *h, INST_U32 member,
                                   int unit)
{
    INST_U32 j;

    for (j = 0; j < h->M.Count; j++) {
        const MK_ENTRY *e = &h->M.E[j];
        if ((e->Flags & MK_EF_REPORTED) != 0 &&
            (e->Flags & MK_EF_LOCATED) != 0 && e->Member == member &&
            nodes[unit].HasLoc && e->Bus == nodes[unit].Bus &&
            e->Address == nodes[unit].Address) {
            return e;
        }
    }
    return NULL;
}

/* A bridge mark's judgement (mk_judge): the domain whose active member is
 * the nearest ancestor of `node` answered as a member, the unit the
 * member's child on the way, and whether the domain lists that unit. *bdf
 * the member's location. 1 when an ancestor is a member of an answered
 * domain (*owner set), 0 when none is. */
static int mk_br_owner(int node, MK_NHI **owner, INST_U32 *memberBdf,
                       int *unit)
{
    int p;
    int c;
    int steps;
    MK_NHI *o;

    c = node;
    for (p = nodes[node].Parent, steps = 0; p >= 0 && steps <= 8;
         c = p, p = nodes[p].Parent, steps++) {
        if (!mk_is_pci(&nodes[p]) || !nodes[p].HasLoc) {
            continue;
        }
        o = mk_owner(mk_node_bdf(&nodes[p]));
        if (o != NULL) {
            *owner = o;
            *memberBdf = mk_node_bdf(&nodes[p]);
            *unit = c;
            return 1;
        }
    }
    return 0;
}

/* ======================================================================== */
/* A hot-added controller waiting for a restart (record 21 section 7.6)     */
/* ======================================================================== */

/* The arrivals this service has met, by instance id: an entry stays while
 * its id is on the walk (one start a dock's arrival), and keeps the last
 * reason logged so a deferral is logged once. */
#define MK_CTL_MAX  16
typedef struct _MK_CTL_SEEN {
    char Id[INST_ID_CHARS];
    int Tried;
    int LastWhy;
    int Seen;
} MK_CTL_SEEN;
static MK_CTL_SEEN ctlSeen[MK_CTL_MAX];
static int ctlSeenCount;

static MK_CTL_SEEN *mk_ctl_seen(const char *id, int make)
{
    int i;

    for (i = 0; i < ctlSeenCount; i++) {
        if (inst_eq(ctlSeen[i].Id, id)) {
            return &ctlSeen[i];
        }
    }
    if (!make || ctlSeenCount >= MK_CTL_MAX) {
        return NULL;
    }
    memset(&ctlSeen[ctlSeenCount], 0, sizeof(ctlSeen[0]));
    inst_copy(ctlSeen[ctlSeenCount].Id, id, sizeof(ctlSeen[0].Id));
    ctlSeen[ctlSeenCount].LastWhy = -1;
    return &ctlSeen[ctlSeenCount++];
}

/* 32-bit Windows Vista or 7, this service the native 32-bit one. */
static int mk_ctl_system(void)
{
#ifdef _WIN64
    return 0;
#else
    return osv.dwMajorVersion == 6 && osv.dwMinorVersion <= 1;
#endif
}

/* The helper's service reads SERVICE_RUNNING. */
static int mk_ctl_helper(void)
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    SERVICE_STATUS st;
    int up = 0;

    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return 0;
    }
    svc = OpenServiceA(scm, "rdcuhlpr", SERVICE_QUERY_STATUS);
    if (svc != NULL) {
        up = QueryServiceStatus(svc, &st) &&
             st.dwCurrentState == SERVICE_RUNNING;
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return up;
}

/* The devnode's driver key: its InfSection and MatchingDeviceId. */
static int mk_ctl_drvkey(DWORD dn, char *sec, size_t secCap, char *match,
                         size_t matchCap)
{
    char drv[128];
    char path[200];
    HKEY k;
    DWORD type;
    DWORD n;
    int ok = 0;

    sec[0] = '\0';
    match[0] = '\0';
    if (mk_prop_text(dn, MK_CM_DRP_DRIVER, drv, sizeof(drv), NULL) !=
        MK_CR_SUCCESS || drv[0] == '\0' || strlen(drv) > 100) {
        return 0;
    }
    sprintf(path, "SYSTEM\\CurrentControlSet\\Control\\Class\\%s", drv);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return 0;
    }
    /* Each value zeroed first and terminated at the length read: a value
     * stored without its NUL never takes the rest of an earlier read. */
    memset(sec, 0, secCap);
    n = (DWORD)secCap - 1;
    if (RegQueryValueExA(k, "InfSection", NULL, &type, (LPBYTE)sec, &n) ==
        ERROR_SUCCESS && type == REG_SZ && n < (DWORD)secCap) {
        sec[n] = '\0';
        memset(match, 0, matchCap);
        n = (DWORD)matchCap - 1;
        if (RegQueryValueExA(k, "MatchingDeviceId", NULL, &type,
                             (LPBYTE)match, &n) == ERROR_SUCCESS &&
            type == REG_SZ && n < (DWORD)matchCap) {
            match[n] = '\0';
            ok = 1;
        }
    }
    RegCloseKey(k);
    if (!ok) {
        sec[0] = '\0';
        match[0] = '\0';
    }
    return ok;
}

/* The member node above `node` (within eight steps, as mk_br_owner) and
 * its domain: 1 with *owner and *member when found. */
static int mk_ctl_member(int node, MK_NHI **owner, int *member)
{
    int p;
    int steps;
    MK_NHI *o;

    for (p = nodes[node].Parent, steps = 0; p >= 0 && steps <= 8;
         p = nodes[p].Parent, steps++) {
        if (!mk_is_pci(&nodes[p]) || !nodes[p].HasLoc) {
            continue;
        }
        o = mk_owner(mk_node_bdf(&nodes[p]));
        if (o != NULL) {
            *owner = o;
            *member = p;
            return 1;
        }
    }
    return 0;
}

/* The inputs of devnode `dn` (id `id`) read afresh, but the walk's
 * Behind, Protected and Tried, which the caller fills. */
static void mk_ctl_read(DWORD dn, MK_CTL_IN *in, char *service,
                        size_t serviceCap, char *compat, size_t compatCap,
                        char *sec, size_t secCap, char *match,
                        size_t matchCap)
{
    size_t compatBytes = 0;
    DWORD cr;
    ULONG st = 0;
    ULONG pr = 0;
    ULONG flags = 0;

    cr = mk_prop_text(dn, MK_CM_DRP_SERVICE, service, serviceCap, NULL);
    in->Service = cr == MK_CR_SUCCESS ? service : NULL;
    if (mk_prop_text(dn, MK_CM_DRP_COMPATIBLEIDS, compat, compatCap,
                     &compatBytes) == MK_CR_SUCCESS) {
        in->XhciCompat = inst_msz_has(compat, compatBytes, MK_CTL_MATCH);
    }
    in->DrvRead = mk_ctl_drvkey(dn, sec, secCap, match, matchCap);
    in->InfSection = sec;
    in->MatchingId = match;
    in->FlagsRead = mk_prop_dword(dn, MK_CM_DRP_CONFIGFLAGS, &flags);
    in->Flags = flags;
    in->StatusOk = api.Status(&st, &pr, dn, 0) == MK_CR_SUCCESS;
    in->Status = st;
    in->Problem = pr;
}

/* The start, once the walk found a candidate: every condition read again
 * under the tools' eject mutex, the owning domain's answer with them; a
 * change defers to a later poll and spends nothing. */
static void mk_ctl_start(int node, MK_NHI *owner, int member,
                         MK_CTL_SEEN *seen)
{
    static MK_NHI f;
    MK_CTL_IN in;
    HANDLE em;
    DWORD dn;
    DWORD p;
    DWORD cr;
    ULONG st;
    ULONG pr;
    int steps;
    int why;
    int chain = 0;
    char id[INST_ID_CHARS];
    char pid[INST_ID_CHARS];
    char memberId[INST_ID_CHARS];
    char service[64];
    char compat[1024];
    char sec[64];
    char match[128];

    inst_copy(id, nodes[node].Id, sizeof(id));
    inst_copy(memberId, nodes[member].Id, sizeof(memberId));
    em = mk_lock(MK_EJECT_MUTEX, 1000);
    if (em == NULL) {
        return;
    }
    memset(&in, 0, sizeof(in));
    in.Restart = paramRestart != 0;
    in.Nt6x86 = mk_ctl_system();
    in.Pci = inst_starts(id, "PCI\\");
    in.Protected = 0;   /* the walk's answer; a protected device is never
                           behind a verified port's chain afresh */
    in.Tried = seen->Tried;
    in.InstallIdle = mk_no_install_pending();
    in.HelperRunning = mk_ctl_helper();
    /* the owning domain, read again: verifiable, the same epoch and
     * generation, the member still active */
    memset(&f, 0, sizeof(f));
    f.Node = owner->Node;
    if (api.Status(&st, &pr, nodes[owner->Node].Dn, 0) == MK_CR_SUCCESS) {
        f.DevOk = (st & MK_DN_STARTED) != 0 && (st & MK_DN_HAS_PROBLEM) == 0;
        in.Behind = mk_read_nhi(&f) && mk_verifiable(f.DevOk, &f.Q, &f.M) &&
                    f.Q.EpochLo == owner->Q.EpochLo &&
                    f.Q.EpochHi == owner->Q.EpochHi &&
                    f.M.Gen == owner->M.Gen &&
                    mk_member_active(&f.Q, mk_node_bdf(&nodes[member]));
    }
    /* the devnode afresh, its parent chain reaching the same member */
    if (api.Locate(&dn, id, MK_CM_LOCATE_NORMAL) != MK_CR_SUCCESS) {
        in.StatusOk = 0;
        why = MK_CTL_NOT_WAITING;
    } else {
        for (cr = api.Parent(&p, dn, 0), steps = 0;
             cr == MK_CR_SUCCESS && steps <= 8;
             cr = api.Parent(&p, p, 0), steps++) {
            if (api.DeviceId(p, pid, sizeof(pid) - 1, 0) == MK_CR_SUCCESS) {
                pid[sizeof(pid) - 1] = '\0';
                if (inst_eq(pid, memberId)) {
                    chain = 1;
                    break;
                }
            }
        }
        if (!chain) {
            in.Behind = 0;
        }
        mk_ctl_read(dn, &in, service, sizeof(service), compat,
                    sizeof(compat), sec, sizeof(sec), match, sizeof(match));
        why = mk_ctl_ready_why(&in);
    }
    if (why != MK_CTL_GO) {
        if (seen->LastWhy != why) {
            mk_log("controller not started yet: %s: %s", id,
                   mk_ctl_why_text(why));
            seen->LastWhy = why;
        }
        mk_unlock(em);
        return;
    }
    /* Immediately after the fresh reads: the call, the attempt spent. */
    seen->Tried = 1;
    mkRestartMade = 1;
    cr = api.SetupDn(dn, MK_CM_SETUP_DEVNODE_READY);
    Sleep(500);
    st = 0;
    pr = 0;
    if (cr == MK_CR_SUCCESS && api.Status(&st, &pr, dn, 0) == MK_CR_SUCCESS &&
        (st & MK_DN_STARTED) != 0 && (st & MK_DN_HAS_PROBLEM) == 0) {
        mk_log("controller started: %s (it waited for a restart of Windows; "
               "the helper is running)", id);
    } else {
        mk_log("controller not started: %s: CM_Setup_DevNode %lu, status "
               "%08lX problem %lu; a restart of Windows starts it", id,
               (unsigned long)cr, (unsigned long)st, (unsigned long)pr);
    }
    mk_unlock(em);
}

/* One poll's look (after the marks): the arrivals no longer on the walk
 * forgotten, then the first candidate started. */
static void mk_ctl_poll(const int *prot)
{
    int i;
    int j;
    int cand = -1;
    int candMember = -1;
    MK_NHI *candOwner = NULL;
    MK_CTL_SEEN *seen;

    for (j = 0; j < ctlSeenCount; j++) {
        ctlSeen[j].Seen = 0;
    }
    for (i = 0; i < nodeCount; i++) {
        if ((seen = mk_ctl_seen(nodes[i].Id, 0)) != NULL) {
            seen->Seen = 1;
        }
    }
    for (j = 0; j < ctlSeenCount; ) {
        if (!ctlSeen[j].Seen) {
            ctlSeen[j] = ctlSeen[--ctlSeenCount];
        } else {
            j++;
        }
    }
    if (api.SetupDn == NULL || !mk_ctl_system()) {
        return;
    }
    for (i = 0; i < nodeCount && cand < 0; i++) {
        MK_CTL_IN in;
        MK_NHI *o = NULL;
        int member = -1;
        char sec[64];
        char match[128];
        int why;

        if (!mk_is_pci(&nodes[i]) || !inst_eq(nodes[i].Service, "rdcuxhci") ||
            !nodes[i].StatusOk ||
            (nodes[i].Status & MK_DN_HAS_PROBLEM) == 0) {
            continue;
        }
        memset(&in, 0, sizeof(in));
        in.Restart = paramRestart != 0;
        in.Nt6x86 = 1;
        in.Pci = 1;
        in.Service = nodes[i].ServiceBad ? NULL : nodes[i].Service;
        in.XhciCompat = inst_msz_has(nodes[i].Compat, nodes[i].CompatBytes,
                                     MK_CTL_MATCH);
        in.DrvRead = mk_ctl_drvkey(nodes[i].Dn, sec, sizeof(sec), match,
                                   sizeof(match));
        in.InfSection = sec;
        in.MatchingId = match;
        in.FlagsRead = mk_prop_dword(nodes[i].Dn, MK_CM_DRP_CONFIGFLAGS,
                                     &in.Flags);
        in.StatusOk = 1;
        in.Status = nodes[i].Status;
        in.Problem = nodes[i].Problem;
        in.Behind = mk_ctl_member(i, &o, &member) && o->Verifiable &&
                    mk_member_active(&o->Q, mk_node_bdf(&nodes[member]));
        in.Protected = prot[i] != 0;
        in.HelperRunning = 1;   /* read with the install's state, afresh */
        in.InstallIdle = 1;
        seen = mk_ctl_seen(nodes[i].Id, 0);
        in.Tried = seen != NULL && seen->Tried;
        why = mk_ctl_ready_why(&in);
        if (why == MK_CTL_GO) {
            cand = i;
            candOwner = o;
            candMember = member;
        } else if (why != MK_CTL_NOT_OURS && why != MK_CTL_DRIVER_KEY &&
                   why != MK_CTL_NOT_WAITING && why != MK_CTL_TRIED) {
            /* a controller waiting for a restart that stays so: once */
            seen = mk_ctl_seen(nodes[i].Id, 1);
            if (seen != NULL && seen->LastWhy != why) {
                mk_log("controller not started: %s: %s", nodes[i].Id,
                       mk_ctl_why_text(why));
                seen->LastWhy = why;
            }
        }
    }
    if (cand >= 0) {
        seen = mk_ctl_seen(nodes[cand].Id, 1);
        if (seen != NULL) {
            mk_ctl_start(cand, candOwner, candMember, seen);
        }
    }
}

/* One poll; returns the milliseconds to the next. */
/* The connection manager off the boot path (design record 23 section
 * 5.14; task 44.32, xHCI98's owner): the setup engine makes rdcucm a
 * boot driver whenever it installs the filter on a PCI bridge - a port
 * that first appears after the install, an update by hand - and a start
 * that cannot load a boot driver does not finish; each poll sets it back
 * to demand start, the INFs' StartType=3. A failure is logged once until
 * a change succeeds. */
static int cmStartFailLogged;
static int cmStartKeepLast = -1;    /* the last kept answer, -1 none     */
static DWORD cmStartKeepStart;      /* the start type it was kept at      */
static DWORD cmStartKeepTick;       /* when the path was last read        */

static void mk_cm_start(void)
{
    SC_HANDLE scm;
    SC_HANDLE s;
    DWORD start;
    DWORD e = 0;
    int ok = 0;
    int keep;

    start = mk_reg_dword(HKEY_LOCAL_MACHINE,
                         "SYSTEM\\CurrentControlSet\\Services\\" MK_NAME,
                         "Start", 0xFFFFFFFFUL);
    if (!inst_cm_start_fix(start != 0xFFFFFFFFUL, INST_REG_DWORD_TYPE,
                           (INST_U32)start)) {
        cmStartKeepLast = -1;
        return;
    }
    /* The disk Windows starts from needs every driver of its path at boot
     * (inst_bootp.c): read when the value is to be changed, and while it
     * is kept again once a minute or when the value changes. */
    if (cmStartKeepLast >= 0 && start == cmStartKeepStart &&
        GetTickCount() - cmStartKeepTick < MK_INVENTORY_MS) {
        return;
    }
    keep = inst_cm_start_action(1, inst_boot_path_names(MK_NAME));
    if (keep != INST_CMST_SET) {
        if (keep != cmStartKeepLast || start != cmStartKeepStart) {
            mk_log("rdcucm: start type %lu kept: %s", (unsigned long)start,
                   keep == INST_CMST_KEEP_PATH ?
                   "the system disk's path names it" :
                   "the system disk's path could not be read");
        }
        cmStartKeepLast = keep;
        cmStartKeepStart = start;
        cmStartKeepTick = GetTickCount();
        return;
    }
    cmStartKeepLast = -1;
    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    s = scm != NULL ? OpenServiceA(scm, MK_NAME, SERVICE_CHANGE_CONFIG) : NULL;
    if (s != NULL &&
        ChangeServiceConfigA(s, SERVICE_NO_CHANGE, SERVICE_DEMAND_START,
                             SERVICE_NO_CHANGE, NULL, NULL, NULL, NULL, NULL,
                             NULL, NULL)) {
        /* Only the value read back counts: what the next start reads. */
        ok = mk_reg_dword(HKEY_LOCAL_MACHINE,
                          "SYSTEM\\CurrentControlSet\\Services\\" MK_NAME,
                          "Start", 0xFFFFFFFFUL) == INST_CM_START_DEMAND;
        e = ok ? 0 : ERROR_INVALID_DATA;
    } else {
        e = GetLastError();
    }
    if (s != NULL) {
        CloseServiceHandle(s);
    }
    if (scm != NULL) {
        CloseServiceHandle(scm);
    }
    if (ok) {
        mk_log("rdcucm: start type %lu set back to demand start",
               (unsigned long)start);
        cmStartFailLogged = 0;
    } else if (!cmStartFailLogged) {
        mk_log("rdcucm: start type %lu could not be set back to demand start "
               "(error %lu)", (unsigned long)start, (unsigned long)e);
        cmStartFailLogged = 1;
    }
}

/* ======================================================================== */
/* The flush at the suspend notice (record 22 section 11.1.11 Q2)           */
/* ======================================================================== */

/*
 * Best effort (xHCI98's owner): at the system's suspend notice the
 * volumes whose disk is behind a member of a tunnel-port set are flushed,
 * all at once, within MK_FLUSH_BOUND_MS, and each outcome logged. Windows
 * does not wait for the service beyond the notice's own allowance; a
 * flush not finished, a service not running or a write after the flush
 * is not protected. The member list is the poll thread's last reading
 * (mk_flush_note); the notice runs on the control dispatcher's thread.
 */
#define MK_FLUSH_MAX_MEMBERS    (MK_MAX_NHIS * 4)
#define MK_SERVICE_ACCEPT_POWEREVENT    0x00000040UL
#define MK_SERVICE_CONTROL_POWEREVENT   0x0000000DUL
#define MK_IOCTL_STORAGE_GET_DEVICE_NUMBER 0x002D1080UL
#define MK_DIGCF_PRESENT        0x00000002UL
#define MK_DIGCF_DEVICEINTERFACE 0x00000010UL

typedef DWORD (WINAPI *PFN_HANDLER_EX)(DWORD, DWORD, LPVOID, LPVOID);
typedef SERVICE_STATUS_HANDLE (WINAPI *PFN_REGISTER_EX)(LPCSTR, PFN_HANDLER_EX, LPVOID);

typedef struct _MK_SDN {        /* STORAGE_DEVICE_NUMBER */
    DWORD DeviceType;
    DWORD DeviceNumber;
    DWORD PartitionNumber;
} MK_SDN;

typedef struct _MK_IFD {        /* SP_DEVICE_INTERFACE_DATA */
    DWORD cbSize;
    GUID InterfaceClassGuid;
    DWORD Flags;
    void *Reserved;
} MK_IFD;

typedef BOOL (WINAPI *PFN_ENUMIFACE)(HDEVINFO, PSP_DEVINFO_DATA, const GUID *, DWORD,
                                     MK_IFD *);
typedef BOOL (WINAPI *PFN_IFACEDETAIL)(HDEVINFO, MK_IFD *, void *, DWORD, PDWORD,
                                       PSP_DEVINFO_DATA);

/* GUID_DEVINTERFACE_DISK */
static const GUID mkDiskGuid = {
    0x53F56307UL, 0xB6BF, 0x11D0, { 0x94, 0xF2, 0x00, 0xA0, 0xC9, 0x1E, 0xFB, 0x8B }
};

static volatile LONG flushMemberCount;
static INST_U32 flushMembers[MK_FLUSH_MAX_MEMBERS];

typedef struct _MK_FLUSH_JOB {
    char Path[8];
    volatile LONG Done;         /* 0 running, 1 done, 2 failed */
    DWORD Error;
} MK_FLUSH_JOB;

/* After each reading of the NHIs: the members of every answered domain. */
static void mk_flush_note(void)
{
    int i;
    INST_U32 k;
    LONG n = 0;

    for (i = 0; i < nhiCount; i++) {
        if (!nhis[i].Answered) {
            continue;
        }
        for (k = 0; k < nhis[i].Q.Ports && k < 4; k++) {
            if (n < MK_FLUSH_MAX_MEMBERS) {
                flushMembers[n++] = nhis[i].Q.Port[k];
            }
        }
    }
    InterlockedExchange((LONG *)&flushMemberCount, n);
}

/* The disk number of a volume, or -1. */
static long mk_flush_disk_of(const char *path)
{
    HANDLE h;
    MK_SDN sdn;
    DWORD got = 0;
    long disk = -1;

    h = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return -1;
    }
    if (DeviceIoControl(h, MK_IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, &sdn, sizeof(sdn),
                        &got, NULL) && got >= sizeof(sdn)) {
        disk = (long)sdn.DeviceNumber;
    }
    CloseHandle(h);
    return disk;
}

/* 1 when disk number `disk` is a devnode behind a member. */
static int mk_flush_disk_behind(long disk, const INST_U32 *members, int m)
{
    HMODULE sa = api.SetupApi;
    PFN_ENUMIFACE enumIface;
    PFN_IFACEDETAIL detail;
    HDEVINFO set;
    MK_IFD ifd;
    SP_DEVINFO_DATA di;
    DWORD i;
    DWORD need;
    DWORD dn;
    DWORD up;
    ULONG bus;
    ULONG addr;
    ULONG st;
    ULONG pr;
    INST_U32 chain[64];
    int n;
    int behind = 0;
    union {
        DWORD Size;
        char Bytes[1024];
    } d;

    if (sa == NULL || api.GetClassDevs == NULL || api.Destroy == NULL) {
        return 0;
    }
    enumIface = (PFN_ENUMIFACE)GetProcAddress(sa, "SetupDiEnumDeviceInterfaces");
    detail = (PFN_IFACEDETAIL)GetProcAddress(sa, "SetupDiGetDeviceInterfaceDetailA");
    if (enumIface == NULL || detail == NULL) {
        return 0;
    }
    set = api.GetClassDevs(&mkDiskGuid, NULL, NULL, MK_DIGCF_PRESENT | MK_DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (i = 0; !behind; i++) {
        memset(&ifd, 0, sizeof(ifd));
        ifd.cbSize = sizeof(ifd);
        if (!enumIface(set, NULL, &mkDiskGuid, i, &ifd)) {
            break;
        }
        memset(&d, 0, sizeof(d));
        /* SP_DEVICE_INTERFACE_DETAIL_DATA_A's cbSize: the packed DWORD and
         * one character on x86, 8 on x64. */
        d.Size = sizeof(void *) == 8 ? 8 : 5;
        memset(&di, 0, sizeof(di));
        di.cbSize = sizeof(di);
        need = 0;
        if (!detail(set, &ifd, &d, sizeof(d), &need, &di)) {
            continue;
        }
        if (mk_flush_disk_of(d.Bytes + 4) != disk) {
            continue;
        }
        n = 0;
        dn = di.DevInst;
        while (n < 64 && api.Parent(&up, dn, 0) == MK_CR_SUCCESS) {
            dn = up;
            /* Another thread than the walk's (record 21 section 7.8.3):
             * its own reads, once per notice, never of a devnode not
             * started. */
            if (api.Status(&st, &pr, dn, 0) == MK_CR_SUCCESS &&
                (st & MK_DN_STARTED) != 0 &&
                mk_prop_dword(dn, MK_CM_DRP_BUSNUMBER, &bus) &&
                mk_prop_dword(dn, MK_CM_DRP_ADDRESS, &addr)) {
                chain[n++] = (INST_U32)(((bus & 0xFFUL) << 8) | (((addr >> 16) & 0x1FUL) << 3) |
                                        (addr & 7UL));
            }
        }
        behind = mk_flush_behind(chain, n, members, m);
        break;
    }
    api.Destroy(set);
    return behind;
}

/* One notice's work, owned by its worker thread from start to end: the
 * volumes found, a flush thread each, then the outcomes logged and the
 * block freed - all off the control dispatcher's thread, which waits for
 * it at most MK_FLUSH_BOUND_MS from the notice. A notice that finds the
 * previous one's worker still running starts nothing (flushBusy). */
typedef struct _MK_FLUSH_OP {
    DWORD Event;
    int Members;
    INST_U32 Member[MK_FLUSH_MAX_MEMBERS];
    MK_FLUSH_JOB Job[26];
} MK_FLUSH_OP;

static volatile LONG flushBusy;

static DWORD WINAPI mk_flush_one(LPVOID p)
{
    MK_FLUSH_JOB *j = (MK_FLUSH_JOB *)p;
    HANDLE h;

    h = CreateFileA(j->Path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        j->Error = GetLastError();
        InterlockedExchange((LONG *)&j->Done, 2);
        return 0;
    }
    if (!FlushFileBuffers(h)) {
        j->Error = GetLastError();
        CloseHandle(h);
        InterlockedExchange((LONG *)&j->Done, 2);
        return 0;
    }
    CloseHandle(h);
    InterlockedExchange((LONG *)&j->Done, 1);
    return 0;
}

static DWORD WINAPI mk_flush_work(LPVOID p)
{
    MK_FLUSH_OP *op = (MK_FLUSH_OP *)p;
    HANDLE th[26];
    char root[4];
    int i;
    int n = 0;
    int t = 0;
    UINT type;
    long disk;
    DWORD tid;
    DWORD start;
    DWORD left;

    start = GetTickCount();
    for (i = 0; i < 26; i++) {
        root[0] = (char)('A' + i);
        root[1] = ':';
        root[2] = '\\';
        root[3] = '\0';
        type = GetDriveTypeA(root);
        if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE) {
            continue;
        }
        sprintf(op->Job[n].Path, "\\\\.\\%c:", 'A' + i);
        disk = mk_flush_disk_of(op->Job[n].Path);
        if (disk < 0 || !mk_flush_disk_behind(disk, op->Member, op->Members)) {
            continue;
        }
        op->Job[n].Done = 0;
        op->Job[n].Error = 0;
        th[t] = CreateThread(NULL, 0, mk_flush_one, &op->Job[n], 0, &tid);
        if (th[t] != NULL) {
            t++;
        } else {
            op->Job[n].Done = 2;
            op->Job[n].Error = GetLastError();
        }
        n++;
    }
    if (n == 0) {
        mk_log("suspend notice %lu: no volume behind a tunnel port", (unsigned long)op->Event);
    }
    if (t != 0) {
        left = GetTickCount() - start;
        left = left < MK_FLUSH_BOUND_MS ? MK_FLUSH_BOUND_MS - left : 0;
        (void)WaitForMultipleObjects((DWORD)t, th, TRUE, left);
    }
    for (i = 0; i < n; i++) {
        if (op->Job[i].Done == 1) {
            mk_log("suspend notice %lu: %s flushed", (unsigned long)op->Event, op->Job[i].Path + 4);
        } else if (op->Job[i].Done == 2) {
            mk_log("suspend notice %lu: %s flush failed, error %lu", (unsigned long)op->Event,
                   op->Job[i].Path + 4, (unsigned long)op->Job[i].Error);
        } else {
            mk_log("suspend notice %lu: %s flush not finished within %lu ms",
                   (unsigned long)op->Event, op->Job[i].Path + 4,
                   (unsigned long)MK_FLUSH_BOUND_MS);
        }
    }
    /* The jobs are the flush threads' until they end: the block is freed
     * only after every one has, however long that takes. */
    if (t != 0) {
        (void)WaitForMultipleObjects((DWORD)t, th, TRUE, INFINITE);
    }
    for (i = 0; i < t; i++) {
        CloseHandle(th[i]);
    }
    free(op);
    InterlockedExchange((LONG *)&flushBusy, 0);
    return 0;
}

static void mk_flush(DWORD event)
{
    MK_FLUSH_OP *op;
    HANDLE w;
    DWORD tid;
    int i;
    int m;

    m = (int)flushMemberCount;
    if (m <= 0) {
        return;
    }
    if (InterlockedExchange((LONG *)&flushBusy, 1) != 0) {
        mk_log("suspend notice %lu: the last notice's flush still running",
               (unsigned long)event);
        return;
    }
    op = (MK_FLUSH_OP *)calloc(1, sizeof(*op));
    if (op == NULL) {
        InterlockedExchange((LONG *)&flushBusy, 0);
        return;
    }
    op->Event = event;
    if (m > MK_FLUSH_MAX_MEMBERS) {
        m = MK_FLUSH_MAX_MEMBERS;
    }
    for (i = 0; i < m; i++) {
        op->Member[i] = flushMembers[i];
    }
    op->Members = m;
    w = CreateThread(NULL, 0, mk_flush_work, op, 0, &tid);
    if (w == NULL) {
        free(op);
        InterlockedExchange((LONG *)&flushBusy, 0);
        return;
    }
    (void)WaitForSingleObject(w, MK_FLUSH_BOUND_MS);
    CloseHandle(w);
}

static DWORD mk_poll_run(void)
{
    int any;
    int *prot;

    mk_cm_start();
    if (!mk_walk()) {
        mk_log("the device tree could not be walked");
        return 10000;
    }
    any = mk_read_nhis();
    mk_flush_note();
    /* The scrub every poll; when it found a copy, or every
     * MK_INVENTORY_MS, the inventory too, since a device Windows found
     * meanwhile may have taken the name from it. */
    {
        int complete;
        int hits = mk_cddb_scrub(&complete);

        if (!complete && !scrubFailLogged) {
            mk_log("CriticalDeviceDatabase: the scrub did not complete; no "
                   "new mark is written until it does");
            scrubFailLogged = 1;
        } else if (complete && scrubFailLogged) {
            mk_log("CriticalDeviceDatabase: the scrub completes again");
            scrubFailLogged = 0;
        }
        scrubOk = complete;
        if (hits > 0) {
            lastInventory = GetTickCount() - MK_INVENTORY_MS;
        }
    }
    if (!inventoryDone || GetTickCount() - lastInventory >= MK_INVENTORY_MS) {
        mk_inventory(inventoryDone);
        inventoryDone = 1;
        lastInventory = GetTickCount();
    }
    prot = mk_protect();
    curProt = prot;
    if (walkBad != 0) {
        /* An incomplete walk proves no parent and no absence. */
        mk_log("the device tree walk was incomplete (%d); poll skipped",
               walkBad);
        return mk_poll_ms(any);
    }
    mkRestartMade = 0;
    mk_bridges(prot);
    if (mkRestartMade || mkBrRewalked) {
        /* The walk no longer shows the tree: the rest waits a poll. */
        return mk_poll_ms(any);
    }
    mk_entries(prot);
    if (mkRestartMade || mkBrRewalked) {
        return mk_poll_ms(any);
    }
    mk_ctl_poll(prot);
    if (mkRestartMade) {
        return mk_poll_ms(any);
    }
    mk_reconcile_all();
    return mk_poll_ms(any);
}

/* Record 21 section 7.8.4 (task 49.26): the idle event is reset before
 * the installer's hold event is tested and set again when the poll has
 * ended, whether it ran or not, so an installer that made its hold and
 * then saw the idle event set knows no poll is under way and none starts
 * after: a poll that tested the event before it existed holds the idle
 * event reset until it ends. The run's number (HoldRun) is read with the
 * event: a new number is a new run's hold even when the event was never
 * seen absent between two runs, and a poll skipped for a number writes it
 * back as HoldAck, which the run waits for. A hold is ignored once it has
 * lasted MK_HOLD_MAX_MS, and so is a hold event that neither SYSTEM nor
 * the Administrators own (not an installer's). Nothing here waits. */
static int holdForeignLogged;

/* HoldRun as this poll passes it to mk_hold_step: the value read; when it
 * cannot be read, the number of the hold under way (a failed read never
 * begins a new hold, so it cannot stretch the 15 minutes), or 0 (which
 * holds and is never acknowledged). Then HoldAck written: 1 when written. */
static INST_U32 mk_hold_gen_read(void)
{
    HKEY k;
    DWORD v = 0;
    DWORD n = sizeof(v);
    DWORD type = 0;
    int ok = 0;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, MK_PARAMS_KEY, 0, KEY_QUERY_VALUE,
                      &k) == ERROR_SUCCESS) {
        ok = RegQueryValueExA(k, INST_MK_HOLD_RUN, NULL, &type, (LPBYTE)&v,
                              &n) == ERROR_SUCCESS && type == REG_DWORD &&
             n == sizeof(v);
        RegCloseKey(k);
    }
    if (!ok) {
        return hold.Held ? hold.Gen : 0;
    }
    return (INST_U32)v;
}

static int mk_hold_ack_write(INST_U32 gen)
{
    HKEY k;
    DWORD v = (DWORD)gen;
    LONG e;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, MK_PARAMS_KEY, 0, KEY_SET_VALUE,
                      &k);
    if (e == ERROR_SUCCESS) {
        e = RegSetValueExA(k, INST_MK_HOLD_ACK, 0, REG_DWORD,
                           (const BYTE *)&v, sizeof(v));
        RegCloseKey(k);
    }
    return e == ERROR_SUCCESS;
}

static DWORD mk_poll(void)
{
    HANDLE e;
    DWORD r = 1000;
    DWORD now;
    INST_U32 since = hold.Since;
    INST_U32 lastGen = hold.Gen;
    int wasHeld = hold.Held;
    int exists;
    int ev;

    if (idleEvent != NULL) {
        ResetEvent(idleEvent);
    }
    exists = 0;
    e = OpenEventA(SYNCHRONIZE | READ_CONTROL, FALSE, INST_MK_HOLD_EVENT);
    if (e != NULL) {
        exists = inst_mk_owner_ok(mk_obj_owner(e), 0);
        CloseHandle(e);
        if (!exists && !holdForeignLogged) {
            mk_log("a hold event that no installer made (its owner is neither "
                   "SYSTEM nor the Administrators) is ignored");
            holdForeignLogged = 1;
        }
    }
    now = GetTickCount();
    if (mk_hold_step(&hold, exists, exists ? mk_hold_gen_read() : 0,
                     (INST_U32)now, &ev)) {
        if (ev == MK_HOLD_EV_EXPIRED) {
            mk_log("the installer's hold has lasted %lu minutes: the poll runs "
                   "again", (unsigned long)(MK_HOLD_MAX_MS / 60000UL));
        } else if (ev == MK_HOLD_EV_ENDED) {
            mk_log("the installer's hold ended after %lu s",
                   (unsigned long)((now - (DWORD)since) / 1000UL));
        }
        r = mk_poll_run();
    } else if (ev == MK_HOLD_EV_BEGAN && wasHeld) {
        mk_log("the installer's hold is a new run's (its number %lu, the "
               "last %lu): counted again from now", (unsigned long)hold.Gen,
               (unsigned long)lastGen);
    } else if (ev == MK_HOLD_EV_BEGAN) {
        mk_log("the installer's hold: no device is read until it ends");
    }
    if (hold.AckDue && mk_hold_ack_write(hold.Gen)) {
        hold.AckedGen = hold.Gen;
    }
    if (idleEvent != NULL) {
        SetEvent(idleEvent);
    }
    return r;
}

/* ======================================================================== */
/* The service                                                              */
/* ======================================================================== */

static void mk_set_status(DWORD state, DWORD exitCode)
{
    status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    status.dwCurrentState = state;
    status.dwControlsAccepted = state == SERVICE_RUNNING ?
        (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN |
         (powerEvents ? MK_SERVICE_ACCEPT_POWEREVENT : 0)) : 0;
    status.dwWin32ExitCode = exitCode;
    status.dwServiceSpecificExitCode = 0;
    status.dwCheckPoint = 0;
    status.dwWaitHint = state == SERVICE_RUNNING ? 0 : 30000;
    if (statusHandle != (SERVICE_STATUS_HANDLE)0) {
        SetServiceStatus(statusHandle, &status);
    }
}

static VOID WINAPI mk_handler(DWORD control)
{
    if (control == SERVICE_CONTROL_STOP || control == SERVICE_CONTROL_SHUTDOWN) {
        mk_set_status(SERVICE_STOP_PENDING, NO_ERROR);
        SetEvent(stopEvent);
        return;
    }
    if (statusHandle != (SERVICE_STATUS_HANDLE)0) {
        SetServiceStatus(statusHandle, &status);
    }
}

/* The extended handler (2000 and later): the power events too. */
static DWORD WINAPI mk_handler_ex(DWORD control, DWORD type, LPVOID data, LPVOID ctx)
{
    (void)data;
    (void)ctx;
    if (control == MK_SERVICE_CONTROL_POWEREVENT) {
        if (mk_flush_wants((INST_U32)type)) {
            mk_flush(type);
        }
        if (mk_loc_resume_event((INST_U32)type)) {
            /* Record 21 section 7.8.3: the poll thread marks every kept
             * location stale at its next walk. */
            InterlockedExchange((LONG *)&locResume, 1);
        }
        return NO_ERROR;
    }
    mk_handler(control);
    return NO_ERROR;
}

static int mk_wow64(void)
{
    PFN_ISWOW64 is;
    BOOL w = FALSE;

    is = (PFN_ISWOW64)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                     "IsWow64Process");
    return is != NULL && is(GetCurrentProcess(), &w) && w;
}

/* Common to the service and -once: 0 when the poll may run. */
static int mk_prepare(void)
{
    osv.dwOSVersionInfoSize = sizeof(osv);
    GetVersionExA(&osv);
    mk_log_open();
    mk_params();
    if (osv.dwPlatformId != VER_PLATFORM_WIN32_NT) {
        mk_log("not on Windows 98 SE or ME: this service is NT only");
        return 1;
    }
    if (mk_wow64()) {
        mk_log("refused: the 32-bit build on 64-bit Windows; RDCUMK64.EXE is "
               "this system's");
        return 1;
    }
    if (mk_load() != 0) {
        mk_log("refused: a routine the service needs is missing");
        return 1;
    }
    nodes = (MK_NODE *)calloc(MK_MAX_NODES, sizeof(MK_NODE));
    if (nodes == NULL) {
        mk_log("refused: no memory for the device tree");
        return 1;
    }
    mk_loc_reset(&locs);
    /* Record 21 section 7.8.4: the idle event, made by the service alone
     * (never by -once, which takes no part), owned by SYSTEM, open to
     * SYSTEM and the Administrators only, and kept for its life, so an
     * installer that finds it owned by SYSTEM knows the running service
     * honours its hold; without it the installer stops the service for its
     * run instead. One that another process made first is not used. */
    idleEvent = NULL;
    if (!logConsole) {
        MK_SA sa;
        DWORD e = 0;

        mk_make_sa(&sa, 0);
        if (sa.Ok) {
            idleEvent = CreateEventA(&sa.Sa, TRUE, TRUE, INST_MK_IDLE_EVENT);
            e = GetLastError();
        }
        if (idleEvent != NULL && e == ERROR_ALREADY_EXISTS &&
            mk_obj_owner(idleEvent) != INST_OWNER_SYSTEM) {
            CloseHandle(idleEvent);
            idleEvent = NULL;
            mk_log("the idle event was made by another process before this "
                   "service: it is not used, and an installer run stops this "
                   "service instead of holding it");
        } else if (idleEvent != NULL && e != ERROR_ALREADY_EXISTS &&
                   !mk_obj_owner_system(idleEvent)) {
            /* The LocalSystem token's default owner is not SYSTEM (XP,
             * measured), so SYSTEM is named the owner explicitly: an
             * installer trusts this event only with that owner. */
            e = GetLastError();
            CloseHandle(idleEvent);
            idleEvent = NULL;
            mk_log("the idle event could not be given SYSTEM as its owner "
                   "(error %lu): an installer run stops this service instead "
                   "of holding it", (unsigned long)e);
        } else if (idleEvent == NULL) {
            mk_log("the idle event could not be made (error %lu): an "
                   "installer run stops this service instead of holding it",
                   (unsigned long)(sa.Ok ? e : ERROR_INVALID_SECURITY_DESCR));
        }
    }
    return 0;
}

static VOID WINAPI mk_service_main(DWORD argc, LPSTR *argv)
{
    DWORD wait;
    PFN_REGISTER_EX regEx;

    (void)argc;
    (void)argv;
    regEx = (PFN_REGISTER_EX)GetProcAddress(GetModuleHandleA("advapi32.dll"),
                                            "RegisterServiceCtrlHandlerExA");
    if (regEx != NULL) {
        statusHandle = regEx(MK_SERVICE, mk_handler_ex, NULL);
        powerEvents = statusHandle != (SERVICE_STATUS_HANDLE)0;
    }
    if (statusHandle == (SERVICE_STATUS_HANDLE)0) {
        statusHandle = RegisterServiceCtrlHandlerA(MK_SERVICE, mk_handler);
    }
    if (statusHandle == (SERVICE_STATUS_HANDLE)0) {
        return;
    }
    mk_set_status(SERVICE_START_PENDING, NO_ERROR);
    stopEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (stopEvent == NULL || mk_prepare() != 0) {
        mk_set_status(SERVICE_STOPPED, ERROR_SERVICE_SPECIFIC_ERROR);
        return;
    }
    mk_log("started: rdcumark %s, Windows %lu.%lu build %lu, Restart %lu",
           XHCIMARK_VERSION, osv.dwMajorVersion, osv.dwMinorVersion,
           osv.dwBuildNumber, paramRestart);
    mk_set_status(SERVICE_RUNNING, NO_ERROR);
    wait = 0;
    while (WaitForSingleObject(stopEvent, wait) == WAIT_TIMEOUT) {
        wait = mk_poll();
    }
    mk_log("stopped");
    mk_set_status(SERVICE_STOPPED, NO_ERROR);
}

/* ======================================================================== */
/* The hand registration of a test guest                                    */
/* ======================================================================== */

static int mk_register(void)
{
    char self[MAX_PATH];
    char sys[MAX_PATH];
    char quoted[MAX_PATH + 4];
    SC_HANDLE scm;
    SC_HANDLE svc;

    if (GetModuleFileNameA(NULL, self, sizeof(self)) == 0 ||
        GetSystemDirectoryA(sys, sizeof(sys)) == 0) {
        printf("ERROR: the paths could not be read\n");
        return 1;
    }
    if (_strnicmp(self, sys, strlen(sys)) != 0 || self[strlen(sys)] != '\\' ||
        strchr(self + strlen(sys) + 1, '\\') != NULL) {
        printf("ERROR: %s is not in %s: a LocalSystem service runs only from "
               "the system directory (record 21 section 7.4, decision M8)\n",
               self, sys);
        return 1;
    }
    sprintf(quoted, "\"%s\"", self);
    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
    if (scm == NULL) {
        printf("ERROR: the service controller did not open (error %lu)\n",
               GetLastError());
        return 1;
    }
    svc = CreateServiceA(scm, MK_SERVICE, MK_DISPLAY, SERVICE_ALL_ACCESS,
                         SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START,
                         SERVICE_ERROR_NORMAL, quoted, NULL, NULL, NULL, NULL,
                         NULL);
    if (svc == NULL) {
        printf("ERROR: CreateService failed (error %lu)\n", GetLastError());
        CloseServiceHandle(scm);
        return 1;
    }
    if (!StartServiceA(svc, 0, NULL)) {
        printf("registered, but the start failed (error %lu)\n", GetLastError());
    } else {
        printf("registered and started: %s\n", quoted);
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return 0;
}

static int mk_unregister(void)
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    SERVICE_STATUS st;
    int i;

    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        printf("ERROR: the service controller did not open (error %lu)\n",
               GetLastError());
        return 1;
    }
    svc = OpenServiceA(scm, MK_SERVICE, SERVICE_STOP | SERVICE_QUERY_STATUS |
                                        DELETE);
    if (svc == NULL) {
        printf("ERROR: no %s service (error %lu)\n", MK_SERVICE, GetLastError());
        CloseServiceHandle(scm);
        return 1;
    }
    (void)ControlService(svc, SERVICE_CONTROL_STOP, &st);
    for (i = 0; i < 30; i++) {
        if (!QueryServiceStatus(svc, &st) ||
            st.dwCurrentState == SERVICE_STOPPED) {
            break;
        }
        Sleep(1000);
    }
    if (!DeleteService(svc)) {
        printf("ERROR: DeleteService failed (error %lu)\n", GetLastError());
        CloseServiceHandle(svc);
        CloseServiceHandle(scm);
        return 1;
    }
    printf("stopped and deleted; the marks it wrote stay until the installer "
           "removes them\n");
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return 0;
}

/* ======================================================================== */
/* main                                                                     */
/* ======================================================================== */

static int stFails;
static int stChecks;

static void mk_report(int ok, const char *what)
{
    stChecks++;
    if (!ok) {
        stFails++;
    }
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static void mk_usage(void)
{
    printf("RDCUMARK %s - the Thunderbolt safe-removal mark service (RDC)\n",
           XHCIMARK_VERSION);
    printf("Started by the service controller; the installer registers it.\n");
    printf("  -selftest    the pure half over canned answers\n");
    printf("  -once        one poll in this console (an administrator, a test guest)\n");
    printf("  -register    register and start it from the system directory (a test guest)\n");
    printf("  -unregister  stop and delete it (a test guest)\n");
}

int main(int argc, char **argv)
{
    static SERVICE_TABLE_ENTRYA table[] = {
        { MK_SERVICE, mk_service_main },
        { NULL, NULL }
    };
    if (argc == 2 && (inst_eq(argv[1], "-selftest") ||
                      inst_eq(argv[1], "/selftest"))) {
        printf("RDCUMARK %s self-test\n", XHCIMARK_VERSION);
        stFails = 0;
        stChecks = 0;
        (void)mk_selftest(mk_report);
        printf("\n%d checks, %d failures\n", stChecks, stFails);
        return stFails == 0 ? 0 : 1;
    }
    if (argc == 2 && (inst_eq(argv[1], "-once") || inst_eq(argv[1], "/once"))) {
        logConsole = 1;
        if (mk_prepare() != 0) {
            return 1;
        }
        (void)mk_poll();
        return 0;
    }
    if (argc == 2 && (inst_eq(argv[1], "-register") ||
                      inst_eq(argv[1], "/register"))) {
        return mk_register();
    }
    if (argc == 2 && (inst_eq(argv[1], "-unregister") ||
                      inst_eq(argv[1], "/unregister"))) {
        return mk_unregister();
    }
    if (argc != 1) {
        mk_usage();
        return 1;
    }
    if (!StartServiceCtrlDispatcherA(table)) {
        mk_usage();
        return 1;
    }
    return 0;
}
