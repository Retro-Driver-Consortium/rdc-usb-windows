/*
 * rdcudev.c - the device tool of the rdcuxhci guest readings on Windows
 * 2000 to 10 (tests/guests/rdcu-nt/README.md). Test code, not a driver or
 * program of this project. Win32 console program; built for x86 with
 * MSVC 6.0 and for x64 with WDK 7.1's amd64 compiler (build-rdcudev.cmd).
 * Every setup and configuration manager function is looked up at run
 * time, so one x86 image runs on 2000 to 10.
 *
 *   RDCUDEV tree                    every present device: depth, status,
 *                                   problem, instance id, name
 *   RDCUDEV show <id-prefix>        each present device whose instance id
 *                                   starts with the prefix: its names,
 *                                   status, problem, service, and every
 *                                   value of its driver key
 *   RDCUDEV svc <service>           a service's state, start type and image
 *   RDCUDEV update <inf> <hwid>     UpdateDriverForPlugAndPlayDevices with
 *                                   INSTALLFLAG_FORCE (devcon's "update")
 *   RDCUDEV havedisk <inf> <prefix> the INF's driver for the device chosen
 *                                   as Device Manager's Have Disk does it:
 *                                   the INF's list built, its best match
 *                                   selected (DIF_SELECTBESTCOMPATDRV),
 *                                   DIF_INSTALLDEVICE; a file the copy
 *                                   cannot find is skipped and named
 *   RDCUDEV disable|enable|remove <prefix>   as Device Manager does them
 *   RDCUDEV nodriver <prefix>       the device left with no driver, as
 *                                   Windows leaves one it finds no driver
 *                                   for: no driver selected, the install
 *                                   made with DI_FLAGSEX_SETFAILEDINSTALL
 *                                   (SetupDiInstallDevice's null driver),
 *                                   so that Windows does not look for a
 *                                   driver again at each start
 *
 * A last argument end=<text> narrows <prefix> to the devices whose
 * instance id also ends with the text (two controllers of one model
 * differ only there: their PCI address).
 *   RDCUDEV rescan                  scan for hardware changes
 *   RDCUDEV uninstall <prefix>      the device removed and the OEM INF its
 *                                   driver key names deleted
 *                                   (SetupUninstallOEMInf where Windows has
 *                                   it, else oemN.inf and oemN.pnf)
 *   RDCUDEV off|restart             ExitWindowsEx, forced: power off, or
 *                                   restart (2000 has no shutdown.exe)
 *   RDCUDEV restart-clean           ExitWindowsEx reboot without EWX_FORCE
 *   RDCUDEV waitpnp                 wait up to two minutes for PnP installs
 *   RDCUDEV flush <letter>          FlushFileBuffers on the volume \\.\X:,
 *                                   so that Windows writes out what it
 *                                   holds for the volume before an unplug
 *                                   (as tests/guests/w2k-stick's WSTK flush)
 *   RDCUDEV snap                    the state an uninstall is compared by:
 *                                   every service key, the USB class key's
 *                                   filters and driver keys, every device
 *                                   (present or not) of the controller or
 *                                   named for this package with its Enum
 *                                   key's values, System32\drivers\*.sys,
 *                                   inf\oem*.inf (and which name rdcuxhci),
 *                                   the driver store's folders, pending
 *                                   renames; one line per item, for a diff
 *   RDCUDEV svcdel <service>        the service stopped if it can be and its
 *                                   key deleted (DeleteService)
 *   RDCUDEV delfile <path>          the file deleted, or, where that fails,
 *                                   marked for deletion at the next start
 *                                   (MoveFileEx, MOVEFILE_DELAY_UNTIL_REBOOT)
 *   RDCUDEV filters                 every device's UpperFilters and
 *                                   LowerFilters (present or not, by the
 *                                   device installer) and every
 *                                   CriticalDeviceDatabase entry's, one line
 *                                   per list, then an end line with the
 *                                   errors (the upgrade's reading of design
 *                                   record 0056, section 8)
 *   RDCUDEV setfilt <prefix> U|L <name>...   the present devices' list set
 *                                   by the device installer; "-" alone
 *                                   deletes it (a test's planted mark)
 *   RDCUDEV logx <name> [oldest]    the log's combined export of the
 *                                   controller \\.\<name> (RDCUXHC0,
 *                                   RDCUEHC0), IOCTL_RDCU_LOGX: its header,
 *                                   its directory and its sections, the
 *                                   newest records or, with oldest, from
 *                                   the oldest held (design record 0064)
 *
 * The disable, enable, remove and rescan calls follow tests/guests/guest/
 * e0cm.c (the E0 reading's tool): DIF_PROPERTYCHANGE with DICS_DISABLE or
 * DICS_ENABLE and DICS_FLAG_GLOBAL, DIF_REMOVE with DI_REMOVEDEVICE_GLOBAL,
 * CM_Reenumerate_DevNode on the root.
 *
 * Exit codes: 0 done, 1 bad arguments or no such device, 2 the system
 * refused (its error is printed), 3 done, restart needed.
 */

#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <setupapi.h>
#include <stdio.h>
#include <string.h>
#include "../../../../src/include/rdculogx.h"

typedef DWORD DEVINST_T;
typedef DWORD CONFIGRET_T;
#define CR_OK 0

typedef CONFIGRET_T (WINAPI *PF_LOCATE)(DEVINST_T *, char *, ULONG);
typedef CONFIGRET_T (WINAPI *PF_REL)(DEVINST_T *, DEVINST_T, ULONG);
typedef CONFIGRET_T (WINAPI *PF_ID)(DEVINST_T, char *, ULONG, ULONG);
typedef CONFIGRET_T (WINAPI *PF_STATUS)(ULONG *, ULONG *, DEVINST_T, ULONG);
typedef CONFIGRET_T (WINAPI *PF_DN)(DEVINST_T, ULONG);
typedef CONFIGRET_T (WINAPI *PF_PROP)(DEVINST_T, ULONG, ULONG *, void *, ULONG *, ULONG);

static PF_LOCATE pLocate;
static PF_REL pChild, pSibling;
static PF_ID pGetId;
static PF_STATUS pStatus;
static PF_DN pReenum;
static PF_PROP pProp;

typedef HDEVINFO (WINAPI *PF_GCD)(const GUID *, PCSTR, HWND, DWORD);
typedef BOOL (WINAPI *PF_EDI)(HDEVINFO, DWORD, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PF_GIID)(HDEVINFO, PSP_DEVINFO_DATA, PSTR, DWORD, PDWORD);
typedef BOOL (WINAPI *PF_SCIP)(HDEVINFO, PSP_DEVINFO_DATA, PSP_CLASSINSTALL_HEADER, DWORD);
typedef BOOL (WINAPI *PF_CCI)(DI_FUNCTION, HDEVINFO, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PF_GDIP)(HDEVINFO, PSP_DEVINFO_DATA, PSP_DEVINSTALL_PARAMS_A);
typedef BOOL (WINAPI *PF_SDIP)(HDEVINFO, PSP_DEVINFO_DATA, PSP_DEVINSTALL_PARAMS_A);
typedef BOOL (WINAPI *PF_DDIL)(HDEVINFO);
typedef BOOL (WINAPI *PF_GDRP)(HDEVINFO, PSP_DEVINFO_DATA, DWORD, PDWORD, PBYTE, DWORD, PDWORD);
typedef BOOL (WINAPI *PF_BDIL)(HDEVINFO, PSP_DEVINFO_DATA, DWORD);
typedef BOOL (WINAPI *PF_EDRV)(HDEVINFO, PSP_DEVINFO_DATA, DWORD, DWORD, PSP_DRVINFO_DATA_A);
typedef BOOL (WINAPI *PF_SSD)(HDEVINFO, PSP_DEVINFO_DATA, PSP_DRVINFO_DATA_A);
typedef BOOL (WINAPI *PF_GSD)(HDEVINFO, PSP_DEVINFO_DATA, PSP_DRVINFO_DATA_A);
typedef PVOID (WINAPI *PF_IDQC)(HWND, HWND, UINT, DWORD, PVOID);
typedef UINT (WINAPI *PF_DQC)(PVOID, UINT, UINT_PTR, UINT_PTR);
typedef VOID (WINAPI *PF_TDQC)(PVOID);
typedef BOOL (WINAPI *PF_UOEM)(PCSTR, DWORD, PVOID);
typedef BOOL (WINAPI *PF_UPD)(HWND, LPCSTR, LPCSTR, DWORD, PBOOL);

static PF_GCD gcd;
static PF_EDI edi;
static PF_GIID giid;
static PF_SCIP scip;
static PF_CCI cci;
static PF_GDIP gdip;
static PF_SDIP sdip;
static PF_DDIL ddil;
static PF_GDRP gdrp;
static PF_BDIL bdil;
static PF_EDRV edrv;
static PF_SSD ssd;
static PF_GSD gsd;
static PF_IDQC idqc;
static PF_DQC dqc;
static PF_DQC dqcw;
static PF_TDQC tdqc;
static PF_UOEM uoem;

static int load(void)
{
    HMODULE c = LoadLibraryA("CFGMGR32.DLL");
    HMODULE s = LoadLibraryA("SETUPAPI.DLL");
    if (!c || !s) {
        printf("RDCUDEV: CFGMGR32.DLL or SETUPAPI.DLL not loaded (error %lu)\n", GetLastError());
        return 0;
    }
    pLocate = (PF_LOCATE)GetProcAddress(c, "CM_Locate_DevNodeA");
    pChild = (PF_REL)GetProcAddress(c, "CM_Get_Child");
    pSibling = (PF_REL)GetProcAddress(c, "CM_Get_Sibling");
    pGetId = (PF_ID)GetProcAddress(c, "CM_Get_Device_IDA");
    pStatus = (PF_STATUS)GetProcAddress(c, "CM_Get_DevNode_Status");
    pReenum = (PF_DN)GetProcAddress(c, "CM_Reenumerate_DevNode");
    pProp = (PF_PROP)GetProcAddress(c, "CM_Get_DevNode_Registry_PropertyA");
    gcd = (PF_GCD)GetProcAddress(s, "SetupDiGetClassDevsA");
    edi = (PF_EDI)GetProcAddress(s, "SetupDiEnumDeviceInfo");
    giid = (PF_GIID)GetProcAddress(s, "SetupDiGetDeviceInstanceIdA");
    scip = (PF_SCIP)GetProcAddress(s, "SetupDiSetClassInstallParamsA");
    cci = (PF_CCI)GetProcAddress(s, "SetupDiCallClassInstaller");
    gdip = (PF_GDIP)GetProcAddress(s, "SetupDiGetDeviceInstallParamsA");
    sdip = (PF_SDIP)GetProcAddress(s, "SetupDiSetDeviceInstallParamsA");
    ddil = (PF_DDIL)GetProcAddress(s, "SetupDiDestroyDeviceInfoList");
    gdrp = (PF_GDRP)GetProcAddress(s, "SetupDiGetDeviceRegistryPropertyA");
    bdil = (PF_BDIL)GetProcAddress(s, "SetupDiBuildDriverInfoList");
    edrv = (PF_EDRV)GetProcAddress(s, "SetupDiEnumDriverInfoA");
    ssd = (PF_SSD)GetProcAddress(s, "SetupDiSetSelectedDriverA");
    gsd = (PF_GSD)GetProcAddress(s, "SetupDiGetSelectedDriverA");
    idqc = (PF_IDQC)GetProcAddress(s, "SetupInitDefaultQueueCallbackEx");
    dqc = (PF_DQC)GetProcAddress(s, "SetupDefaultQueueCallbackA");
    dqcw = (PF_DQC)GetProcAddress(s, "SetupDefaultQueueCallbackW");
    tdqc = (PF_TDQC)GetProcAddress(s, "SetupTermDefaultQueueCallback");
    uoem = (PF_UOEM)GetProcAddress(s, "SetupUninstallOEMInfA");
    if (!pLocate || !pChild || !pSibling || !pGetId || !pStatus || !gcd || !edi || !giid
        || !scip || !cci || !gdip || !sdip || !ddil || !gdrp) {
        printf("RDCUDEV: a setup or configuration manager function is missing\n");
        return 0;
    }
    return 1;
}

static const char *wantEnd;

static int prefixed(const char *id, const char *prefix)
{
    if (_strnicmp(id, prefix, strlen(prefix)) != 0)
        return 0;
    if (wantEnd) {
        size_t n = strlen(id), m = strlen(wantEnd);
        if (n < m || _stricmp(id + n - m, wantEnd) != 0)
            return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ tree */

static void name_of(DEVINST_T dn, char *buf, ULONG len)
{
    ULONG type, n = len;
    buf[0] = 0;
    if (!pProp)
        return;
    if (pProp(dn, 0x0D, &type, buf, &n, 0) == CR_OK && buf[0])
        return;
    n = len;
    buf[0] = 0;
    pProp(dn, 0x01, &type, buf, &n, 0);
}

static void walk(DEVINST_T dn, int depth)
{
    char id[512], nm[512];
    ULONG st = 0, pr = 0;
    DEVINST_T c, s;
    id[0] = 0;
    pGetId(dn, id, sizeof(id), 0);
    name_of(dn, nm, sizeof(nm));
    if (pStatus(&st, &pr, dn, 0) == CR_OK)
        printf("%d | status=%08lX | problem=%lu | %s | %s\n", depth, st, pr, id, nm);
    else
        printf("%d | status=- | problem=- | %s | %s\n", depth, id, nm);
    if (pChild(&c, dn, 0) != CR_OK)
        return;
    for (;;) {
        walk(c, depth + 1);
        if (pSibling(&s, c, 0) != CR_OK)
            break;
        c = s;
    }
}

/* ------------------------------------------------------------------ show */

static void prop(HDEVINFO h, SP_DEVINFO_DATA *d, DWORD what, const char *label, char *out, DWORD len)
{
    DWORD type = 0;
    char buf[1024];
    buf[0] = 0;
    if (!gdrp(h, d, what, &type, (PBYTE)buf, sizeof(buf) - 1, NULL))
        buf[0] = 0;
    buf[sizeof(buf) - 1] = 0;
    if (type == REG_MULTI_SZ) {
        char *p = buf;
        printf("  %s =", label);
        while (*p) {
            printf(" [%s]", p);
            p += strlen(p) + 1;
        }
        printf("\n");
    } else {
        printf("  %s = %s\n", label, buf);
    }
    if (out) {
        strncpy(out, buf, len - 1);
        out[len - 1] = 0;
    }
}

static void dump_key(const char *path)
{
    HKEY k;
    DWORD i, nl, dl, type;
    char name[256];
    BYTE data[1024];
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        printf("  driver key HKLM\\%s: not opened, error %ld\n", path, e);
        return;
    }
    printf("  driver key HKLM\\%s:\n", path);
    for (i = 0;; i++) {
        nl = sizeof(name);
        dl = sizeof(data) - 2;
        e = RegEnumValueA(k, i, name, &nl, NULL, &type, data, &dl);
        if (e == ERROR_NO_MORE_ITEMS)
            break;
        if (e != ERROR_SUCCESS)
            continue;
        data[dl] = 0;
        data[dl + 1] = 0;
        if (type == REG_DWORD)
            printf("    %s = dword %lu (0x%lX)\n", name, *(DWORD *)data, *(DWORD *)data);
        else if (type == REG_SZ || type == REG_EXPAND_SZ)
            printf("    %s = \"%s\"\n", name, (char *)data);
        else if (type == REG_BINARY && dl <= 256) {
            /* A short binary value in full, as little-endian dwords and any
             * bytes left: the driver's own records (RdcUsbMode4Refusal). */
            DWORD j;
            printf("    %s = binary, %lu bytes:", name, dl);
            for (j = 0; j + 4 <= dl; j += 4)
                printf(" %08lX", *(DWORD *)(data + j));
            for (; j < dl; j++)
                printf(" %02X", data[j]);
            printf("\n");
        } else
            printf("    %s = type %lu, %lu bytes\n", name, type, dl);
    }
    RegCloseKey(k);
}

static int show(const char *prefix)
{
    HDEVINFO h = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    SP_DEVINFO_DATA d;
    char id[512], drv[512], key[700];
    DWORD i;
    int n = 0;
    if (h == INVALID_HANDLE_VALUE) {
        printf("RDCUDEV: SetupDiGetClassDevs error %lu\n", GetLastError());
        return 2;
    }
    for (i = 0;; i++) {
        ULONG st = 0, pr = 0;
        d.cbSize = sizeof(d);
        if (!edi(h, i, &d))
            break;
        if (!giid(h, &d, id, sizeof(id), NULL) || !prefixed(id, prefix))
            continue;
        n++;
        printf("device %s\n", id);
        if (pStatus(&st, &pr, d.DevInst, 0) == CR_OK)
            printf("  status = %08lX, problem = %lu%s\n", st, pr,
                   (st & 0x00000008) ? " (started)" : " (not started)");
        prop(h, &d, SPDRP_DEVICEDESC, "description", NULL, 0);
        prop(h, &d, SPDRP_FRIENDLYNAME, "friendly name", NULL, 0);
        prop(h, &d, SPDRP_MFG, "manufacturer", NULL, 0);
        prop(h, &d, SPDRP_SERVICE, "service", NULL, 0);
        prop(h, &d, SPDRP_HARDWAREID, "hardware ids", NULL, 0);
        prop(h, &d, SPDRP_LOCATION_INFORMATION, "location", NULL, 0);
        prop(h, &d, SPDRP_DRIVER, "driver", drv, sizeof(drv));
        if (drv[0]) {
            _snprintf(key, sizeof(key), "SYSTEM\\CurrentControlSet\\Control\\Class\\%s", drv);
            key[sizeof(key) - 1] = 0;
            dump_key(key);
        }
    }
    ddil(h);
    if (!n)
        printf("RDCUDEV: no present device starts with %s\n", prefix);
    return n ? 0 : 1;
}

/* ------------------------------------------------------------------ svc */

static int svc(const char *name)
{
    SC_HANDLE m = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    SC_HANDLE s;
    SERVICE_STATUS ss;
    BYTE buf[4096];
    QUERY_SERVICE_CONFIGA *c = (QUERY_SERVICE_CONFIGA *)buf;
    DWORD need;
    if (!m) {
        printf("RDCUDEV: OpenSCManager error %lu\n", GetLastError());
        return 2;
    }
    s = OpenServiceA(m, name, SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG);
    if (!s) {
        printf("service %s: not opened, error %lu\n", name, GetLastError());
        CloseServiceHandle(m);
        return 1;
    }
    if (QueryServiceStatus(s, &ss))
        printf("service %s: state %lu (1 stopped, 4 running), win32 exit %lu, service exit %lu\n",
               name, ss.dwCurrentState, ss.dwWin32ExitCode, ss.dwServiceSpecificExitCode);
    if (QueryServiceConfigA(s, c, sizeof(buf), &need))
        printf("service %s: type %lu, start %lu, error control %lu, image %s, display name %s\n",
               name, c->dwServiceType, c->dwStartType, c->dwErrorControl,
               c->lpBinaryPathName ? c->lpBinaryPathName : "",
               c->lpDisplayName ? c->lpDisplayName : "");
    CloseServiceHandle(s);
    CloseServiceHandle(m);
    return 0;
}

/* ------------------------------------------------------------------ install */

static int update(const char *inf, const char *hwid)
{
    char full[MAX_PATH];
    BOOL reboot = FALSE;
    PF_UPD upd;
    HMODULE h = LoadLibraryA("NEWDEV.DLL");
    if (!h) {
        printf("RDCUDEV: NEWDEV.DLL not loaded (error %lu)\n", GetLastError());
        return 2;
    }
    upd = (PF_UPD)GetProcAddress(h, "UpdateDriverForPlugAndPlayDevicesA");
    if (!upd) {
        printf("RDCUDEV: no UpdateDriverForPlugAndPlayDevicesA\n");
        return 2;
    }
    if (!GetFullPathNameA(inf, sizeof(full), full, NULL))
        strcpy(full, inf);
    printf("RDCUDEV: UpdateDriverForPlugAndPlayDevices %s %s INSTALLFLAG_FORCE\n", hwid, full);
    if (!upd(NULL, hwid, full, 0x00000001, &reboot)) {
        DWORD e = GetLastError();
        printf("RDCUDEV: update failed, error %lu (0x%08lX)\n", e, e);
        return 2;
    }
    printf("RDCUDEV: update done, restart %s\n", reboot ? "needed" : "not needed");
    return reboot ? 3 : 0;
}

typedef struct {
    PVOID def;
    int skipped;
    int wide;       /* the queue's notices carry wide strings */
} QCTX;

/* A full path of the notice (the medium's source path, a copy's source or
   target) read as ANSI that is in fact wide: read as ANSI it is one
   character long, which no full path is (a drive and its colon, or a
   server's two backslashes, come first). Only the first two bytes are
   read, both within any ANSI string that is not empty. Windows 2000's Net
   class installer commits the queue with wide notices to a handler set
   through the ANSI install parameters, which read as ANSI gives paths
   such as d\W (the drive letter of the path and the first letter of the
   file). */
static int looks_wide(const char *s)
{
    return s != NULL && s[0] != 0 && s[1] == 0;
}

static void from_wide(const void *w, char *out, int cap)
{
    out[0] = 0;
    if (w != NULL && !WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)w, -1, out, cap, NULL, NULL))
        out[0] = 0;
    out[cap - 1] = 0;
}

/* The notices whose first parameter is a FILEPATHS. */
static int has_paths(UINT n)
{
    return n == SPFILENOTIFY_STARTCOPY || n == SPFILENOTIFY_ENDCOPY ||
           n == SPFILENOTIFY_COPYERROR || n == SPFILENOTIFY_STARTDELETE ||
           n == SPFILENOTIFY_ENDDELETE || n == SPFILENOTIFY_DELETEERROR ||
           n == SPFILENOTIFY_STARTRENAME || n == SPFILENOTIFY_ENDRENAME ||
           n == SPFILENOTIFY_RENAMEERROR;
}

/* Windows' own handler of the form the notices take. */
static UINT chain(QCTX *q, UINT n, UINT_PTR p1, UINT_PTR p2)
{
    if (q->wide && dqcw != NULL)
        return dqcw(q->def, n, p1, p2);
    return dqc(q->def, n, p1, p2);
}

static UINT CALLBACK queue_cb(PVOID ctx, UINT n, UINT_PTR p1, UINT_PTR p2)
{
    QCTX *q = (QCTX *)ctx;
    if (n == SPFILENOTIFY_NEEDMEDIA) {
        SOURCE_MEDIA_A *m = (SOURCE_MEDIA_A *)p1;
        char dir[MAX_PATH], file[MAX_PATH], desc[MAX_PATH];
        char path[MAX_PATH * 2];
        if (!q->wide && looks_wide(m->SourcePath))
            q->wide = 1;
        if (q->wide) {
            from_wide(m->SourcePath, dir, sizeof(dir));
            from_wide(m->SourceFile, file, sizeof(file));
            from_wide(m->Description, desc, sizeof(desc));
        } else {
            _snprintf(dir, sizeof(dir), "%s", m->SourcePath ? m->SourcePath : "");
            _snprintf(file, sizeof(file), "%s", m->SourceFile ? m->SourceFile : "");
            _snprintf(desc, sizeof(desc), "%s", m->Description ? m->Description : "");
            dir[sizeof(dir) - 1] = 0;
            file[sizeof(file) - 1] = 0;
            desc[sizeof(desc) - 1] = 0;
        }
        _snprintf(path, sizeof(path), "%s\\%s", dir, file);
        path[sizeof(path) - 1] = 0;
        /* A file that is there is copied as Windows' own handler copies
           it; one that is not is skipped and named, where the handler
           would ask the user for a disk. */
        if (GetFileAttributesA(path) != 0xFFFFFFFF)
            return chain(q, n, p1, p2);
        printf("RDCUDEV: the copy asks for %s (disk \"%s\"), which is not there: skipped\n",
               path, desc);
        q->skipped++;
        return FILEOP_SKIP;
    }
    if (has_paths(n)) {
        FILEPATHS_A *f = (FILEPATHS_A *)p1;
        if (!q->wide && (looks_wide(f->Source) || looks_wide(f->Target)))
            q->wide = 1;
        if (n == SPFILENOTIFY_COPYERROR) {
            char src[MAX_PATH], dst[MAX_PATH];
            if (q->wide) {
                from_wide(f->Source, src, sizeof(src));
                from_wide(f->Target, dst, sizeof(dst));
            } else {
                _snprintf(src, sizeof(src), "%s", f->Source ? f->Source : "");
                _snprintf(dst, sizeof(dst), "%s", f->Target ? f->Target : "");
                src[sizeof(src) - 1] = 0;
                dst[sizeof(dst) - 1] = 0;
            }
            printf("RDCUDEV: copy error %lu on %s to %s: skipped\n", f->Win32Error, src, dst);
            q->skipped++;
            return FILEOP_SKIP;
        }
    }
    return chain(q, n, p1, p2);
}

static int havedisk(const char *inf, const char *prefix)
{
    HDEVINFO h;
    SP_DEVINFO_DATA d;
    SP_DEVINSTALL_PARAMS_A ip;
    SP_DRVINFO_DATA_A dr;
    char id[512], full[MAX_PATH];
    DWORD i;
    int found = 0, picked = 0, rc = 2;
    QCTX q;
    if (!bdil || !edrv || !ssd || !idqc || !dqc || !tdqc) {
        printf("RDCUDEV: a driver selection function is missing\n");
        return 2;
    }
    if (!GetFullPathNameA(inf, sizeof(full), full, NULL))
        strcpy(full, inf);
    h = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (h == INVALID_HANDLE_VALUE)
        return 2;
    for (i = 0;; i++) {
        d.cbSize = sizeof(d);
        if (!edi(h, i, &d))
            break;
        if (giid(h, &d, id, sizeof(id), NULL) && prefixed(id, prefix)) {
            found = 1;
            break;
        }
    }
    if (!found) {
        printf("RDCUDEV: no present device starts with %s\n", prefix);
        ddil(h);
        return 1;
    }
    printf("RDCUDEV: have disk %s for %s\n", full, id);
    ip.cbSize = sizeof(ip);
    gdip(h, &d, &ip);
    strncpy(ip.DriverPath, full, sizeof(ip.DriverPath) - 1);
    ip.DriverPath[sizeof(ip.DriverPath) - 1] = 0;
    ip.Flags |= DI_ENUMSINGLEINF;
    ip.FlagsEx |= DI_FLAGSEX_ALLOWEXCLUDEDDRVS;
    if (!sdip(h, &d, &ip) || !bdil(h, &d, SPDIT_COMPATDRIVER)) {
        printf("RDCUDEV: driver list not built, error %lu\n", GetLastError());
        goto out;
    }
    for (i = 0;; i++) {
        dr.cbSize = sizeof(dr);
        if (!edrv(h, &d, SPDIT_COMPATDRIVER, i, &dr))
            break;
        printf("RDCUDEV: the INF offers \"%s\", provider \"%s\", manufacturer \"%s\"\n",
               dr.Description, dr.ProviderName, dr.MfgName);
    }
    /* The best of the INF's matches, as Device Manager preselects it. */
    if (!cci(DIF_SELECTBESTCOMPATDRV, h, &d)) {
        printf("RDCUDEV: DIF_SELECTBESTCOMPATDRV failed, error %lu\n", GetLastError());
        goto out;
    }
    dr.cbSize = sizeof(dr);
    if (gsd && gsd(h, &d, &dr)) {
        printf("RDCUDEV: selected \"%s\", provider \"%s\"\n", dr.Description, dr.ProviderName);
        picked = _stricmp(dr.ProviderName, "Retro Driver Consortium") == 0;
    }
    if (!picked) {
        printf("RDCUDEV: the INF offers no driver of Retro Driver Consortium for the device\n");
        goto out;
    }
    q.skipped = 0;
    q.wide = 0;
    q.def = idqc(NULL, (HWND)INVALID_HANDLE_VALUE, 0, 0, NULL);
    ip.cbSize = sizeof(ip);
    gdip(h, &d, &ip);
    ip.InstallMsgHandler = (PSP_FILE_CALLBACK)queue_cb;
    ip.InstallMsgHandlerContext = &q;
    sdip(h, &d, &ip);
    if (!cci(DIF_INSTALLDEVICE, h, &d)) {
        DWORD e = GetLastError();
        printf("RDCUDEV: DIF_INSTALLDEVICE failed, error %lu (0x%08lX), %d file(s) skipped\n", e, e, q.skipped);
        tdqc(q.def);
        goto out;
    }
    tdqc(q.def);
    rc = 0;
    ip.cbSize = sizeof(ip);
    if (gdip(h, &d, &ip) && (ip.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART)))
        rc = 3;
    printf("RDCUDEV: installed, %d file(s) skipped, restart %s\n", q.skipped, rc == 3 ? "needed" : "not needed");
out:
    ddil(h);
    return rc;
}

/* ------------------------------------------------------------------ changes */

static int change(const char *prefix, int what, char *infpath, DWORD inflen)
{
    HDEVINFO h = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    SP_DEVINFO_DATA d;
    SP_DEVINSTALL_PARAMS_A ip;
    char id[512];
    DWORD i;
    int rc = 1;
    if (h == INVALID_HANDLE_VALUE)
        return 2;
    for (i = 0;; i++) {
        d.cbSize = sizeof(d);
        if (!edi(h, i, &d))
            break;
        if (!giid(h, &d, id, sizeof(id), NULL) || !prefixed(id, prefix))
            continue;
        printf("RDCUDEV: %s %s\n", what == 'd' ? "disable" : what == 'e' ? "enable" : "remove", id);
        if (infpath) {
            char drv[512], key[700];
            HKEY k;
            DWORD type, len = inflen;
            infpath[0] = 0;
            drv[0] = 0;
            gdrp(h, &d, SPDRP_DRIVER, &type, (PBYTE)drv, sizeof(drv), NULL);
            _snprintf(key, sizeof(key), "SYSTEM\\CurrentControlSet\\Control\\Class\\%s", drv);
            key[sizeof(key) - 1] = 0;
            if (drv[0] && RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k) == ERROR_SUCCESS) {
                if (RegQueryValueExA(k, "InfPath", NULL, &type, (LPBYTE)infpath, &len) != ERROR_SUCCESS)
                    infpath[0] = 0;
                RegCloseKey(k);
            }
            printf("RDCUDEV: its driver key names InfPath \"%s\"\n", infpath);
        }
        if (what == 'r') {
            SP_REMOVEDEVICE_PARAMS rp;
            rp.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
            rp.ClassInstallHeader.InstallFunction = DIF_REMOVE;
            rp.Scope = DI_REMOVEDEVICE_GLOBAL;
            rp.HwProfile = 0;
            if (!scip(h, &d, &rp.ClassInstallHeader, sizeof(rp)) || !cci(DIF_REMOVE, h, &d)) {
                printf("RDCUDEV: DIF_REMOVE error %lu\n", GetLastError());
                rc = 2;
                break;
            }
        } else {
            SP_PROPCHANGE_PARAMS pc;
            pc.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
            pc.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
            pc.StateChange = (what == 'd') ? DICS_DISABLE : DICS_ENABLE;
            pc.Scope = DICS_FLAG_GLOBAL;
            pc.HwProfile = 0;
            if (!scip(h, &d, &pc.ClassInstallHeader, sizeof(pc)) || !cci(DIF_PROPERTYCHANGE, h, &d)) {
                printf("RDCUDEV: DIF_PROPERTYCHANGE error %lu\n", GetLastError());
                rc = 2;
                break;
            }
        }
        rc = 0;
        ip.cbSize = sizeof(ip);
        if (gdip(h, &d, &ip) && (ip.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART)))
            rc = 3;
        printf("RDCUDEV: done%s\n", rc == 3 ? ", restart needed" : "");
        break;
    }
    if (rc == 1)
        printf("RDCUDEV: no present device starts with %s\n", prefix);
    ddil(h);
    return rc;
}

/* The device left with no driver: SetupDiInstallDevice with no driver
 * selected installs the null driver, and with DI_FLAGSEX_SETFAILEDINSTALL
 * it marks the device as one whose install failed (CONFIGFLAG_FAILEDINSTALL),
 * which is how Windows leaves a device it found no driver for. */
static int nodriver(const char *prefix)
{
    HDEVINFO h = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    SP_DEVINFO_DATA d;
    SP_DEVINSTALL_PARAMS_A ip;
    char id[512];
    DWORD i;
    int rc = 1;
    if (h == INVALID_HANDLE_VALUE)
        return 2;
    for (i = 0;; i++) {
        d.cbSize = sizeof(d);
        if (!edi(h, i, &d))
            break;
        if (!giid(h, &d, id, sizeof(id), NULL) || !prefixed(id, prefix))
            continue;
        printf("RDCUDEV: nodriver %s\n", id);
        if (!ssd(h, &d, NULL)) {
            printf("RDCUDEV: SetupDiSetSelectedDriver(NULL) error %lu\n", GetLastError());
            rc = 2;
            break;
        }
        ip.cbSize = sizeof(ip);
        if (!gdip(h, &d, &ip)) {
            printf("RDCUDEV: SetupDiGetDeviceInstallParams error %lu\n", GetLastError());
            rc = 2;
            break;
        }
        ip.FlagsEx |= 0x00000080;   /* DI_FLAGSEX_SETFAILEDINSTALL */
        if (!sdip(h, &d, &ip) || !cci(DIF_INSTALLDEVICE, h, &d)) {
            printf("RDCUDEV: DIF_INSTALLDEVICE (no driver) error %lu\n", GetLastError());
            rc = 2;
            break;
        }
        rc = 0;
        ip.cbSize = sizeof(ip);
        if (gdip(h, &d, &ip) && (ip.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART)))
            rc = 3;
        printf("RDCUDEV: done%s\n", rc == 3 ? ", restart needed" : "");
        break;
    }
    if (rc == 1)
        printf("RDCUDEV: no present device starts with %s\n", prefix);
    ddil(h);
    return rc;
}

static int rescan(void)
{
    DEVINST_T root;
    CONFIGRET_T r;
    if (!pReenum)
        return 2;
    r = pLocate(&root, NULL, 0);
    if (r == CR_OK)
        r = pReenum(root, 0);
    printf("RDCUDEV: rescan CR %lu\n", r);
    return r == CR_OK ? 0 : 2;
}

static int uninstall(const char *prefix)
{
    char inf[MAX_PATH], win[MAX_PATH], path[MAX_PATH * 2];
    int rc = change(prefix, 'r', inf, sizeof(inf));
    if (rc != 0 && rc != 3)
        return rc;
    if (_strnicmp(inf, "oem", 3) != 0) {
        printf("RDCUDEV: InfPath is not an OEM INF; nothing deleted\n");
        return rc;
    }
    if (uoem) {
        if (uoem(inf, 1 /* SUOI_FORCEDELETE */, NULL))
            printf("RDCUDEV: SetupUninstallOEMInf %s done\n", inf);
        else
            printf("RDCUDEV: SetupUninstallOEMInf %s error %lu\n", inf, GetLastError());
        return rc;
    }
    GetWindowsDirectoryA(win, sizeof(win));
    _snprintf(path, sizeof(path), "%s\\inf\\%s", win, inf);
    path[sizeof(path) - 1] = 0;
    printf("RDCUDEV: no SetupUninstallOEMInf; delete %s: %s\n", path, DeleteFileA(path) ? "done" : "failed");
    strcpy(path + strlen(path) - 3, "pnf");
    printf("RDCUDEV: delete %s: %s\n", path, DeleteFileA(path) ? "done" : "failed");
    return rc;
}

/* ------------------------------------------------------------------ flush */

static int flush(const char *letter)
{
    char path[16];
    HANDLE h;
    _snprintf(path, sizeof(path), "\\\\.\\%c:", letter[0]);
    path[sizeof(path) - 1] = 0;
    h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        printf("RDCUDEV: open %s error %lu\n", path, GetLastError());
        return 2;
    }
    if (!FlushFileBuffers(h)) {
        printf("RDCUDEV: FlushFileBuffers %s error %lu\n", path, GetLastError());
        CloseHandle(h);
        return 2;
    }
    CloseHandle(h);
    printf("RDCUDEV: FlushFileBuffers %s done (error 0)\n", path);
    return 0;
}

/* ------------------------------------------------------------------ snap */

static void val_text(DWORD type, BYTE *data, DWORD dl, char *out, DWORD len)
{
    out[0] = 0;
    if (type == REG_DWORD && dl >= 4) {
        _snprintf(out, len, "0x%lX", *(DWORD *)data);
    } else if (type == REG_SZ || type == REG_EXPAND_SZ) {
        _snprintf(out, len, "\"%s\"", (char *)data);
    } else if (type == REG_MULTI_SZ) {
        char *p = (char *)data;
        DWORD o = 0;
        while (*p && o + 4 < len) {
            int w = _snprintf(out + o, len - o, "[%s]", p);
            if (w < 0)
                break;
            o += (DWORD)w;
            p += strlen(p) + 1;
        }
    } else {
        _snprintf(out, len, "type %lu, %lu bytes", type, dl);
    }
    out[len - 1] = 0;
}

/* Every value of a key, and of each key under it, one line each. */
static void dump_tree(HKEY root, const char *path, int depth)
{
    HKEY k;
    DWORD i, nl, dl, type;
    char name[256], sub[700], text[1200];
    static BYTE data[8192];
    if (RegOpenKeyExA(root, path, 0, KEY_READ, &k) != ERROR_SUCCESS)
        return;
    for (i = 0;; i++) {
        LONG e;
        nl = sizeof(name);
        dl = sizeof(data) - 2;
        e = RegEnumValueA(k, i, name, &nl, NULL, &type, data, &dl);
        if (e == ERROR_NO_MORE_ITEMS)
            break;
        if (e != ERROR_SUCCESS)
            continue;
        data[dl] = 0;
        data[dl + 1] = 0;
        val_text(type, data, dl, text, sizeof(text));
        printf("enumkey | %s | %s = %s\n", path, name[0] ? name : "(default)", text);
    }
    if (depth < 4) {
        for (i = 0;; i++) {
            nl = sizeof(name);
            if (RegEnumKeyExA(k, i, name, &nl, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            _snprintf(sub, sizeof(sub), "%s\\%s", path, name);
            sub[sizeof(sub) - 1] = 0;
            dump_tree(root, sub, depth + 1);
        }
    }
    RegCloseKey(k);
}

static void reg_text(HKEY k, const char *value, char *out, DWORD len)
{
    static BYTE data[4096];
    DWORD type = 0, dl = sizeof(data) - 2;
    out[0] = 0;
    if (RegQueryValueExA(k, value, NULL, &type, data, &dl) != ERROR_SUCCESS) {
        strcpy(out, "-");
        return;
    }
    data[dl] = 0;
    data[dl + 1] = 0;
    val_text(type, data, dl, out, len);
}

static void snap_services(void)
{
    HKEY k, s;
    DWORD i, nl;
    char name[256], ty[64], st[64], ec[64], img[600], grp[200], del[64];
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &k)
        != ERROR_SUCCESS) {
        printf("service | not opened\n");
        return;
    }
    for (i = 0;; i++) {
        nl = sizeof(name);
        if (RegEnumKeyExA(k, i, name, &nl, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        if (RegOpenKeyExA(k, name, 0, KEY_READ, &s) != ERROR_SUCCESS) {
            printf("service | %s | not opened\n", name);
            continue;
        }
        reg_text(s, "Type", ty, sizeof(ty));
        reg_text(s, "Start", st, sizeof(st));
        reg_text(s, "ErrorControl", ec, sizeof(ec));
        reg_text(s, "ImagePath", img, sizeof(img));
        reg_text(s, "Group", grp, sizeof(grp));
        reg_text(s, "DeleteFlag", del, sizeof(del));
        printf("service | %s | type %s | start %s | error %s | image %s | group %s | deleteflag %s\n",
               name, ty, st, ec, img, grp, del);
        RegCloseKey(s);
    }
    RegCloseKey(k);
}

static void snap_class(void)
{
    const char *path = "SYSTEM\\CurrentControlSet\\Control\\Class\\{36FC9E60-C465-11CF-8056-444553540000}";
    HKEY k, s;
    DWORD i, nl;
    char name[256], t1[600], t2[600], t3[600], t4[600], t5[600], t6[600];
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) != ERROR_SUCCESS) {
        printf("usbclass | not opened\n");
        return;
    }
    reg_text(k, "UpperFilters", t1, sizeof(t1));
    reg_text(k, "LowerFilters", t2, sizeof(t2));
    printf("usbclass | filters | upper %s | lower %s\n", t1, t2);
    for (i = 0;; i++) {
        nl = sizeof(name);
        if (RegEnumKeyExA(k, i, name, &nl, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        if (RegOpenKeyExA(k, name, 0, KEY_READ, &s) != ERROR_SUCCESS)
            continue;
        reg_text(s, "DriverDesc", t1, sizeof(t1));
        reg_text(s, "ProviderName", t2, sizeof(t2));
        reg_text(s, "InfPath", t3, sizeof(t3));
        reg_text(s, "InfSection", t4, sizeof(t4));
        reg_text(s, "MatchingDeviceId", t5, sizeof(t5));
        reg_text(s, "DriverVersion", t6, sizeof(t6));
        printf("usbclass | %s | %s | %s | %s | %s | %s | %s\n", name, t1, t2, t3, t4, t5, t6);
        RegCloseKey(s);
    }
    RegCloseKey(k);
}

static int contains_ci(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    for (; *hay; hay++)
        if (_strnicmp(hay, needle, n) == 0)
            return 1;
    return 0;
}

static void snap_devices(void)
{
    HDEVINFO h = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES);
    SP_DEVINFO_DATA d;
    DWORD i, type;
    char id[512], svc[256], drv[512], key[700], inf[MAX_PATH], sect[256];
    if (h == INVALID_HANDLE_VALUE) {
        printf("device | SetupDiGetClassDevs error %lu\n", GetLastError());
        return;
    }
    for (i = 0;; i++) {
        ULONG st = 0, pr = 0;
        DEVINST_T dn;
        int present;
        d.cbSize = sizeof(d);
        if (!edi(h, i, &d))
            break;
        if (!giid(h, &d, id, sizeof(id), NULL))
            continue;
        svc[0] = 0;
        if (!gdrp(h, &d, SPDRP_SERVICE, &type, (PBYTE)svc, sizeof(svc), NULL))
            svc[0] = 0;
        if (!prefixed(id, "PCI\\VEN_1B36&DEV_000D") && !contains_ci(id, "RDCU")
            && !contains_ci(svc, "rdcu"))
            continue;
        present = pLocate(&dn, id, 0) == CR_OK;
        drv[0] = 0;
        if (!gdrp(h, &d, SPDRP_DRIVER, &type, (PBYTE)drv, sizeof(drv), NULL))
            drv[0] = 0;
        inf[0] = 0;
        sect[0] = 0;
        if (drv[0]) {
            HKEY k;
            _snprintf(key, sizeof(key), "SYSTEM\\CurrentControlSet\\Control\\Class\\%s", drv);
            key[sizeof(key) - 1] = 0;
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k) == ERROR_SUCCESS) {
                reg_text(k, "InfPath", inf, sizeof(inf));
                reg_text(k, "InfSection", sect, sizeof(sect));
                RegCloseKey(k);
            }
        }
        if (present && pStatus(&st, &pr, dn, 0) == CR_OK)
            printf("device | %s | present | status %08lX | problem %lu | service %s | driver %s | inf %s | section %s\n",
                   id, st, pr, svc, drv, inf, sect);
        else
            printf("device | %s | %s | service %s | driver %s | inf %s | section %s\n",
                   id, present ? "present, no status" : "not present", svc, drv, inf, sect);
        _snprintf(key, sizeof(key), "SYSTEM\\CurrentControlSet\\Enum\\%s", id);
        key[sizeof(key) - 1] = 0;
        dump_tree(HKEY_LOCAL_MACHINE, key, 0);
    }
    ddil(h);
}

static void snap_files(const char *dir, const char *pattern, const char *label, int look)
{
    WIN32_FIND_DATAA f;
    HANDLE h;
    char path[MAX_PATH * 2];
    _snprintf(path, sizeof(path), "%s\\%s", dir, pattern);
    path[sizeof(path) - 1] = 0;
    h = FindFirstFileA(path, &f);
    if (h == INVALID_HANDLE_VALUE) {
        printf("%s | none (%s, error %lu)\n", label, path, GetLastError());
        return;
    }
    do {
        const char *mark = "";
        if (look && !(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            /* Which OEM INFs are this package's: "rdcuxhci" in its bytes, the
               zero bytes of a UTF-16 file dropped first. */
            static char buf[262144];
            DWORD n = 0, j, o = 0;
            HANDLE fh;
            _snprintf(path, sizeof(path), "%s\\%s", dir, f.cFileName);
            path[sizeof(path) - 1] = 0;
            fh = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            if (fh != INVALID_HANDLE_VALUE) {
                ReadFile(fh, buf, sizeof(buf) - 1, &n, NULL);
                CloseHandle(fh);
            }
            for (j = 0; j < n; j++)
                if (buf[j])
                    buf[o++] = buf[j];
            buf[o] = 0;
            mark = contains_ci(buf, "rdcuxhci") ? " | names rdcuxhci" : "";
        }
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (strcmp(f.cFileName, ".") && strcmp(f.cFileName, ".."))
                printf("%s | %s\n", label, f.cFileName);
        } else {
            printf("%s | %s | %lu bytes%s\n", label, f.cFileName, f.nFileSizeLow, mark);
        }
    } while (FindNextFileA(h, &f));
    FindClose(h);
}

static int snap(void)
{
    char sys[MAX_PATH], win[MAX_PATH], dir[MAX_PATH * 2], t[4096];
    HKEY k;
    GetSystemDirectoryA(sys, sizeof(sys));
    GetWindowsDirectoryA(win, sizeof(win));
    snap_services();
    snap_class();
    snap_devices();
    _snprintf(dir, sizeof(dir), "%s\\drivers", sys);
    dir[sizeof(dir) - 1] = 0;
    snap_files(dir, "*.sys", "driverfile", 0);
    _snprintf(dir, sizeof(dir), "%s\\inf", win);
    dir[sizeof(dir) - 1] = 0;
    snap_files(dir, "oem*.inf", "oeminf", 1);
    snap_files(dir, "oem*.pnf", "oempnf", 0);
    _snprintf(dir, sizeof(dir), "%s\\DriverStore\\FileRepository", sys);
    dir[sizeof(dir) - 1] = 0;
    if (GetFileAttributesA(dir) != 0xFFFFFFFF)
        snap_files(dir, "*", "store", 0);
    else
        printf("store | no driver store\n");
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0,
                      KEY_READ, &k) == ERROR_SUCCESS) {
        reg_text(k, "PendingFileRenameOperations", t, sizeof(t));
        printf("pending | %s\n", t);
        RegCloseKey(k);
    }
    return 0;
}

/* ------------------------------------------------------------------ filters */

/* A REG_MULTI_SZ list as "a,b,c" (at most cap bytes); 0 where it does not
 * fit. */
static int multi_text(const char *m, DWORD n, char *out, size_t cap)
{
    DWORD i = 0;
    size_t k = 0;
    out[0] = 0;
    while (i < n && m[i]) {
        size_t l = strlen(m + i);
        if (k + l + 2 > cap)
            return 0;
        if (k)
            out[k++] = ',';
        memcpy(out + k, m + i, l);
        k += l;
        out[k] = 0;
        i += (DWORD)l + 1;
    }
    return 1;
}

/* Every device's UpperFilters and LowerFilters, present or not, read by
 * the device installer as the installer's sweep reads them (design record
 * 0056, section 8), and every CriticalDeviceDatabase entry's two lists:
 * one line per list there, "filt | dev | <id> | U | a,b" or "filt | cddb |
 * <entry> | L | a,b"; a list of another type "| type N", counted as an
 * error, since stage 1 stops on it; then the end line with the counts and
 * the errors, which a reading takes as read whole only where the errors are
 * 0. */
static int filters(void)
{
    static const char *const nm[2] = { "UpperFilters", "LowerFilters" };
    static const DWORD what[2] = { SPDRP_UPPERFILTERS, SPDRP_LOWERFILTERS };
    HDEVINFO h = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES);
    SP_DEVINFO_DATA d;
    DWORD i, type, n, e;
    char id[512], buf[2048], txt[2100], sub[256];
    unsigned long devs = 0, cddb = 0, errs = 0;
    HKEY k, s;
    int u;
    if (h == INVALID_HANDLE_VALUE) {
        printf("filt | end | SetupDiGetClassDevs error %lu\n", GetLastError());
        return 2;
    }
    for (i = 0;; i++) {
        d.cbSize = sizeof(d);
        if (!edi(h, i, &d)) {
            if (GetLastError() != ERROR_NO_MORE_ITEMS)
                errs++;
            break;
        }
        devs++;
        if (!giid(h, &d, id, sizeof(id), NULL)) {
            errs++;
            continue;
        }
        for (u = 0; u < 2; u++) {
            memset(buf, 0, sizeof(buf));
            type = 0;
            if (!gdrp(h, &d, what[u], &type, (PBYTE)buf, sizeof(buf) - 2, &n)) {
                e = GetLastError();
                if (e != ERROR_INVALID_DATA) {
                    printf("filt | dev | %s | %c | error %lu\n", id, u ? 'L' : 'U', e);
                    errs++;
                }
                continue;
            }
            if (type != REG_MULTI_SZ) {
                /* Not a list the sweep reads: stage 1 stops on it. */
                printf("filt | dev | %s | %c | type %lu\n", id, u ? 'L' : 'U', type);
                errs++;
                continue;
            }
            if (!multi_text(buf, n, txt, sizeof(txt))) {
                printf("filt | dev | %s | %c | too long\n", id, u ? 'L' : 'U');
                errs++;
                continue;
            }
            printf("filt | dev | %s | %c | %s\n", id, u ? 'L' : 'U', txt);
        }
    }
    ddil(h);
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\CriticalDeviceDatabase", 0,
                      KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        /* No database at all is an empty one, as the installer's sweep
         * takes it (upg_filter_sweep). */
        if (e != ERROR_FILE_NOT_FOUND)
            errs++;
    } else {
        for (i = 0;; i++) {
            n = sizeof(sub);
            e = RegEnumKeyExA(k, i, sub, &n, NULL, NULL, NULL, NULL);
            if (e == ERROR_NO_MORE_ITEMS)
                break;
            if (e != ERROR_SUCCESS) {
                errs++;
                break;
            }
            cddb++;
            if (RegOpenKeyExA(k, sub, 0, KEY_READ, &s) != ERROR_SUCCESS) {
                errs++;
                continue;
            }
            for (u = 0; u < 2; u++) {
                memset(buf, 0, sizeof(buf));
                n = sizeof(buf) - 2;
                type = 0;
                e = RegQueryValueExA(s, nm[u], NULL, &type, (BYTE *)buf, &n);
                if (e == ERROR_FILE_NOT_FOUND)
                    continue;
                if (e != ERROR_SUCCESS) {
                    printf("filt | cddb | %s | %c | error %lu\n", sub, u ? 'L' : 'U', e);
                    errs++;
                    continue;
                }
                if (type != REG_MULTI_SZ) {
                    printf("filt | cddb | %s | %c | type %lu\n", sub, u ? 'L' : 'U', type);
                    errs++;
                    continue;
                }
                if (!multi_text(buf, n, txt, sizeof(txt))) {
                    printf("filt | cddb | %s | %c | too long\n", sub, u ? 'L' : 'U');
                    errs++;
                    continue;
                }
                printf("filt | cddb | %s | %c | %s\n", sub, u ? 'L' : 'U', txt);
            }
            RegCloseKey(s);
        }
        RegCloseKey(k);
    }
    printf("filt | end | devices %lu | cddb %lu | errors %lu\n", devs, cddb, errs);
    return errs ? 2 : 0;
}

/* RDCUDEV setfilt <prefix> U|L <name>... : the present devices' list set
 * to the names given, through the device installer (the Enum keys are not
 * the administrators' to write); "-" alone deletes the list. A test's
 * plant of a mark (design record 0002, section 6.4's table: LowerFilters
 * naming xhcicm on PCI devices). */
static int setfilt(const char *prefix, const char *which, int count, char **names)
{
    typedef BOOL (WINAPI *PF_SDRP)(HDEVINFO, PSP_DEVINFO_DATA, DWORD, const BYTE *, DWORD);
    PF_SDRP sdrp = (PF_SDRP)GetProcAddress(GetModuleHandleA("SETUPAPI.DLL"), "SetupDiSetDeviceRegistryPropertyA");
    HDEVINFO h;
    SP_DEVINFO_DATA d;
    DWORD i, n = 0;
    char id[512], buf[1024];
    int j, hit = 0, rc = 0;
    DWORD what = (which[0] == 'L' || which[0] == 'l') ? SPDRP_LOWERFILTERS : SPDRP_UPPERFILTERS;
    int del = count == 1 && strcmp(names[0], "-") == 0;
    if (!sdrp)
        return 2;
    if (!del) {
        for (j = 0; j < count; j++) {
            size_t l = strlen(names[j]) + 1;
            if (n + l + 1 > sizeof(buf))
                return 1;
            memcpy(buf + n, names[j], l);
            n += (DWORD)l;
        }
        buf[n++] = 0;
    }
    h = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (h == INVALID_HANDLE_VALUE)
        return 2;
    for (i = 0;; i++) {
        d.cbSize = sizeof(d);
        if (!edi(h, i, &d))
            break;
        if (!giid(h, &d, id, sizeof(id), NULL) || !prefixed(id, prefix))
            continue;
        hit++;
        if (!sdrp(h, &d, what, del ? NULL : (const BYTE *)buf, del ? 0 : n)) {
            printf("RDCUDEV: setfilt %s %c error %lu\n", id, what == SPDRP_LOWERFILTERS ? 'L' : 'U',
                   GetLastError());
            rc = 2;
        } else {
            printf("RDCUDEV: setfilt %s %c done\n", id, what == SPDRP_LOWERFILTERS ? 'L' : 'U');
        }
    }
    ddil(h);
    if (!hit) {
        printf("RDCUDEV: no present device starts with %s\n", prefix);
        return 1;
    }
    return rc;
}

/* ------------------------------------------------------------------ cleanup */

static int svcdel(const char *name)
{
    SC_HANDLE m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    SC_HANDLE s;
    SERVICE_STATUS ss;
    int rc = 0;
    if (!m) {
        printf("RDCUDEV: OpenSCManager error %lu\n", GetLastError());
        return 2;
    }
    s = OpenServiceA(m, name, SERVICE_STOP | SERVICE_QUERY_STATUS | DELETE);
    if (!s) {
        printf("RDCUDEV: service %s not opened, error %lu\n", name, GetLastError());
        CloseServiceHandle(m);
        return 1;
    }
    if (QueryServiceStatus(s, &ss))
        printf("RDCUDEV: service %s state %lu before\n", name, ss.dwCurrentState);
    if (ControlService(s, SERVICE_CONTROL_STOP, &ss))
        printf("RDCUDEV: service %s stop asked, state %lu\n", name, ss.dwCurrentState);
    else
        printf("RDCUDEV: service %s stop refused, error %lu\n", name, GetLastError());
    if (DeleteService(s)) {
        printf("RDCUDEV: DeleteService %s done\n", name);
    } else {
        printf("RDCUDEV: DeleteService %s error %lu\n", name, GetLastError());
        rc = 2;
    }
    CloseServiceHandle(s);
    CloseServiceHandle(m);
    return rc;
}

static int delfile(const char *path)
{
    if (GetFileAttributesA(path) == 0xFFFFFFFF) {
        printf("RDCUDEV: %s is not there (error %lu)\n", path, GetLastError());
        return 1;
    }
    if (DeleteFileA(path)) {
        printf("RDCUDEV: deleted %s\n", path);
        return 0;
    }
    printf("RDCUDEV: delete %s error %lu\n", path, GetLastError());
    if (MoveFileExA(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) {
        printf("RDCUDEV: %s marked for deletion at the next start\n", path);
        return 3;
    }
    printf("RDCUDEV: MoveFileEx %s error %lu\n", path, GetLastError());
    return 2;
}

/*
 * RDCUDEV logx <name> [oldest]: the log's combined export of a controller,
 * IOCTL_RDCU_LOGX (src/include/rdculogx.h; design record 0064), asked of
 * \\.\<name> twice, as a reader asks it: 64 bytes for the header alone and
 * the size a whole answer needs, then that size. Every header word, every
 * directory entry, each text section line by line and each word section
 * eight words a line; the image's sizes checked as it is walked; an end
 * line with the count of what did not hold. Exit 0 when it all held, 2
 * when the system refused (its error printed), 1 for an image that did
 * not hold.
 */
static DWORD lgx32(const BYTE *b, DWORD off)
{
    return (DWORD)b[off] | ((DWORD)b[off + 1] << 8) | ((DWORD)b[off + 2] << 16) | ((DWORD)b[off + 3] << 24);
}

static void lgxPut32(BYTE *b, DWORD off, DWORD v)
{
    b[off] = (BYTE)v;
    b[off + 1] = (BYTE)(v >> 8);
    b[off + 2] = (BYTE)(v >> 16);
    b[off + 3] = (BYTE)(v >> 24);
}

static void lgxText(const char *tag, const BYTE *p, DWORD n)
{
    char line[256];
    DWORD i;
    DWORD k = 0;

    for (i = 0; i < n; i++) {
        if (p[i] == '\n' || k == sizeof(line) - 1) {
            line[k] = 0;
            printf("logx: %s| %s\n", tag, line);
            k = 0;
            if (p[i] == '\n') {
                continue;
            }
        }
        line[k++] = (p[i] >= 0x20 && p[i] < 0x7F) ? (char)p[i] : '.';
    }
    if (k != 0) {
        line[k] = 0;
        printf("logx: %s| %s (no LF)\n", tag, line);
    }
}

static int logx(const char *name, const char *how)
{
    char path[80];
    BYTE in[RDCU_LGX_IN_BYTES];
    BYTE head[RDCU_LGX_OUT_MIN];
    BYTE *img;
    HANDLE h;
    DWORD inLen = 0;
    DWORD got = 0;
    DWORD need;
    DWORD entries, at, eb, e, kind, off, bytes, w;
    int errors = 0;

    if (lstrlenA(name) > 60) {
        return 1;
    }
    wsprintfA(path, "\\\\.\\%s", name);
    h = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        printf("logx: open %s error %lu\n", path, GetLastError());
        return 2;
    }
    if (how != NULL) {
        if (_stricmp(how, "oldest") != 0) {
            CloseHandle(h);
            return 1;
        }
        lgxPut32(in, RDCU_LGX_IN_O_VERSION, RDCU_LGX_IN_VERSION);
        lgxPut32(in, RDCU_LGX_IN_O_MODE, RDCU_LGX_FROM_OLDEST);
        lgxPut32(in, RDCU_LGX_IN_O_CURSORS, 0);
        lgxPut32(in, RDCU_LGX_IN_O_ZERO, 0);
        inLen = RDCU_LGX_IN_BYTES;
    }
    if (!DeviceIoControl(h, RDCU_LGX_IOCTL, inLen ? in : NULL, inLen, head, sizeof(head), &got, NULL)) {
        printf("logx: %s header ask error %lu\n", name, GetLastError());
        CloseHandle(h);
        return 2;
    }
    need = (got >= RDCU_LGX_OUT_MIN) ? lgx32(head, 4 * RDCU_LGX_H_NEEDED_BYTES) : 0;
    printf("logx: %s header ask %lu bytes, flags %08lx, needed %lu\n", name, got,
           got >= RDCU_LGX_OUT_MIN ? lgx32(head, 4 * RDCU_LGX_H_FLAGS) : 0UL, need);
    if (got != RDCU_LGX_OUT_MIN || need < RDCU_LGX_OUT_MIN || need > 0x100000UL) {
        printf("logx: end, errors 1 (the header ask)\n");
        CloseHandle(h);
        return 1;
    }
    /* room for lines put between the two asks */
    need += 4096;
    img = (BYTE *)LocalAlloc(LPTR, need);
    if (img == NULL) {
        CloseHandle(h);
        return 2;
    }
    if (!DeviceIoControl(h, RDCU_LGX_IOCTL, inLen ? in : NULL, inLen, img, need, &got, NULL)) {
        printf("logx: %s ask error %lu\n", name, GetLastError());
        LocalFree(img);
        CloseHandle(h);
        return 2;
    }
    CloseHandle(h);
    if (got < RDCU_LGX_OUT_MIN) {
        printf("logx: end, errors 1 (%lu bytes)\n", got);
        LocalFree(img);
        return 1;
    }
    printf("logx: %s bytes %lu magic %08lx version %lu header %lu total %lu flags %08lx entries %lu"
           " contract %08lx core %08lx clock %lu needed %lu mode %lu\n", name, got,
           lgx32(img, 4 * RDCU_LGX_H_MAGIC), lgx32(img, 4 * RDCU_LGX_H_VERSION),
           lgx32(img, 4 * RDCU_LGX_H_HEADER_BYTES), lgx32(img, 4 * RDCU_LGX_H_TOTAL_BYTES),
           lgx32(img, 4 * RDCU_LGX_H_FLAGS), lgx32(img, 4 * RDCU_LGX_H_ENTRIES),
           lgx32(img, 4 * RDCU_LGX_H_CONTRACT), lgx32(img, 4 * RDCU_LGX_H_CORE),
           lgx32(img, 4 * RDCU_LGX_H_CLOCK_MS), lgx32(img, 4 * RDCU_LGX_H_NEEDED_BYTES),
           lgx32(img, 4 * RDCU_LGX_H_MODE));
    entries = lgx32(img, 4 * RDCU_LGX_H_ENTRIES);
    at = lgx32(img, 4 * RDCU_LGX_H_ENTRIES_AT);
    eb = lgx32(img, 4 * RDCU_LGX_H_ENTRY_BYTES);
    if (lgx32(img, 4 * RDCU_LGX_H_MAGIC) != RDCU_LGX_MAGIC || lgx32(img, 4 * RDCU_LGX_H_VERSION) != RDCU_LGX_VERSION ||
        lgx32(img, 4 * RDCU_LGX_H_TOTAL_BYTES) != got || eb < 44 || entries > 1024 || at < RDCU_LGX_OUT_MIN ||
        at > got || (got - at) / eb < entries) {
        printf("logx: end, errors 1 (the header does not hold)\n");
        LocalFree(img);
        return 1;
    }
    for (e = 0; e < entries; e++) {
        const BYTE *d = img + at + e * eb;

        kind = lgx32(d, 4 * RDCU_LGX_E_KIND);
        off = lgx32(d, 4 * RDCU_LGX_E_OFFSET);
        bytes = lgx32(d, 4 * RDCU_LGX_E_BYTES);
        printf("logx: entry %lu kind %lu instance %lu version %lu flags %08lx offset %lu bytes %lu"
               " epoch %lu first %lu next %lu lost %lu units %lu\n", e, kind,
               lgx32(d, 4 * RDCU_LGX_E_INSTANCE), lgx32(d, 4 * RDCU_LGX_E_VERSION),
               lgx32(d, 4 * RDCU_LGX_E_FLAGS), off, bytes, lgx32(d, 4 * RDCU_LGX_E_EPOCH),
               lgx32(d, 4 * RDCU_LGX_E_FIRST), lgx32(d, 4 * RDCU_LGX_E_NEXT),
               lgx32(d, 4 * RDCU_LGX_E_LOST), lgx32(d, 4 * RDCU_LGX_E_UNITS));
        if (bytes == 0) {
            continue;
        }
        if (off > got || got - off < bytes) {
            printf("logx: entry %lu outside the image\n", e);
            errors++;
            continue;
        }
        if (kind == RDCU_LGX_K_TEXT || kind == RDCU_LGX_K_XHCI_NOTES) {
            lgxText(kind == RDCU_LGX_K_TEXT ? "text" : "note", img + off, bytes);
            continue;
        }
        for (w = 0; w + 4 <= bytes; w += 4) {
            if ((w % 32) == 0) {
                printf("logx: words %lu %4lu:", kind, w / 4);
            }
            printf(" %08lx", lgx32(img, off + w));
            if ((w % 32) == 28 || w + 8 > bytes) {
                printf("\n");
            }
        }
    }
    printf("logx: end, entries %lu, errors %d\n", entries, errors);
    LocalFree(img);
    return errors != 0 ? 1 : 0;
}

static int off(UINT how)
{
    HANDLE t;
    TOKEN_PRIVILEGES tp;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) {
        LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid);
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(t, FALSE, &tp, 0, NULL, NULL);
        CloseHandle(t);
    }
    if (!ExitWindowsEx(how, 0)) {
        printf("RDCUDEV: ExitWindowsEx error %lu\n", GetLastError());
        return 2;
    }
    return 0;
}

static int waitpnp(void)
{
    typedef DWORD (WINAPI *PF_WAIT)(DWORD);
    const char *dll[] = {"CFGMGR32.DLL", "SETUPAPI.DLL"};
    HMODULE module;
    PF_WAIT wait;
    DWORD result;
    unsigned int i;

    for (i = 0; i < sizeof(dll) / sizeof(dll[0]); ++i) {
        module = LoadLibraryA(dll[i]);
        if (module == NULL)
            continue;
        wait = (PF_WAIT)GetProcAddress(module, "CMP_WaitNoPendingInstallEvents");
        if (wait != NULL) {
            result = wait(120000UL);
            FreeLibrary(module);
            if (result == WAIT_OBJECT_0) {
                printf("PnP install queue drained\n");
                return 0;
            }
            printf("PnP install queue wait returned %lu\n", result);
            return 2;
        }
        FreeLibrary(module);
    }
    printf("CMP_WaitNoPendingInstallEvents unavailable\n");
    return 2;
}

int main(int argc, char **argv)
{
    DEVINST_T root;
    if (argc < 2) {
        printf("usage: RDCUDEV tree | show <prefix> | svc <name> | update <inf> <hwid> |"
               " havedisk <inf> <prefix> | disable|enable|remove|uninstall|nodriver <prefix> | rescan |"
               " off | restart | restart-clean | waitpnp | flush <letter> | snap | svcdel <name> | delfile <path> | filters |"
               " setfilt <prefix> U|L <name>... | setfilt <prefix> U|L - | logx <name> [oldest];"
               " a last argument end=<text> narrows <prefix>\n");
        return 1;
    }
    if (argc >= 3 && _strnicmp(argv[argc - 1], "end=", 4) == 0) {
        wantEnd = argv[argc - 1] + 4;
        argc--;
    }
    if (_stricmp(argv[1], "off") == 0)
        return off(EWX_POWEROFF | EWX_SHUTDOWN | EWX_FORCE);
    if (_stricmp(argv[1], "restart") == 0)
        return off(EWX_REBOOT | EWX_FORCE);
    if (_stricmp(argv[1], "restart-clean") == 0)
        return off(EWX_REBOOT);
    if (_stricmp(argv[1], "waitpnp") == 0)
        return waitpnp();
    if (_stricmp(argv[1], "flush") == 0 && argc >= 3)
        return flush(argv[2]);
    if (_stricmp(argv[1], "svcdel") == 0 && argc >= 3)
        return svcdel(argv[2]);
    if (_stricmp(argv[1], "delfile") == 0 && argc >= 3)
        return delfile(argv[2]);
    if (_stricmp(argv[1], "logx") == 0 && argc >= 3)
        return logx(argv[2], argc >= 4 ? argv[3] : NULL);
    if (!load())
        return 2;
    if (_stricmp(argv[1], "snap") == 0)
        return snap();
    if (_stricmp(argv[1], "tree") == 0) {
        if (pLocate(&root, NULL, 0) != CR_OK)
            return 2;
        walk(root, 0);
        return 0;
    }
    if (_stricmp(argv[1], "rescan") == 0)
        return rescan();
    if (_stricmp(argv[1], "filters") == 0)
        return filters();
    if (_stricmp(argv[1], "setfilt") == 0 && argc >= 5)
        return setfilt(argv[2], argv[3], argc - 4, argv + 4);
    if (argc < 3)
        return 1;
    if (_stricmp(argv[1], "show") == 0)
        return show(argv[2]);
    if (_stricmp(argv[1], "svc") == 0)
        return svc(argv[2]);
    if (_stricmp(argv[1], "disable") == 0)
        return change(argv[2], 'd', NULL, 0);
    if (_stricmp(argv[1], "enable") == 0)
        return change(argv[2], 'e', NULL, 0);
    if (_stricmp(argv[1], "remove") == 0)
        return change(argv[2], 'r', NULL, 0);
    if (_stricmp(argv[1], "uninstall") == 0)
        return uninstall(argv[2]);
    if (_stricmp(argv[1], "nodriver") == 0)
        return nodriver(argv[2]);
    if (argc < 4)
        return 1;
    if (_stricmp(argv[1], "update") == 0)
        return update(argv[2], argv[3]);
    if (_stricmp(argv[1], "havedisk") == 0)
        return havedisk(argv[2], argv[3]);
    return 1;
}
