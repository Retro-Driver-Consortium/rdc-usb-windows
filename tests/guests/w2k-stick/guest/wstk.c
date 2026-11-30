/*
 * wstk.c - the stick tool of the Windows 2000 stick readings
 * (tests/guests/w2k-stick/README.md). Test code, not a driver or program
 * of this project. Win32 console program, built for x86 with MSVC 6.0
 * (build-wstk.cmd). Every configuration manager and native function is
 * looked up at run time.
 *
 *   WSTK info <letter>    what Windows says the drive is: its drive type,
 *                         file system, the disk's media type, the storage
 *                         descriptor (removable, bus type, ids), the disk's
 *                         cache information, the volume's device
 *                         characteristics, and for each present device
 *                         whose instance id starts with USB\VID_46F4 or
 *                         USBSTOR\ its capabilities
 *   WSTK flush <letter>   FlushFileBuffers on the volume (\\.\X:)
 *   WSTK eject <prefix>   CM_Request_Device_Eject on the first present
 *                         device whose instance id starts with the prefix,
 *                         as "Unplug or Eject Hardware" asks for it
 *   WSTK off              ExitWindowsEx(EWX_POWEROFF | EWX_FORCE)
 *
 * Exit codes: 0 done, 1 bad arguments or no such device, 2 the system
 * refused (its error is printed).
 */

#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <string.h>

/* Values of the Windows 2000 DDK's ntddstor.h and ntdddisk.h, which MSVC
 * 6.0's winioctl.h does not carry. */
#define W_IOCTL_STORAGE_QUERY_PROPERTY CTL_CODE(IOCTL_STORAGE_BASE, 0x0500, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define W_IOCTL_DISK_GET_CACHE_INFORMATION CTL_CODE(IOCTL_DISK_BASE, 0x0035, METHOD_BUFFERED, FILE_READ_ACCESS)

typedef struct {
    DWORD PropertyId;
    DWORD QueryType;
    BYTE AdditionalParameters[1];
} W_STORAGE_PROPERTY_QUERY;

typedef struct {
    DWORD Version;
    DWORD Size;
    BYTE DeviceType;
    BYTE DeviceTypeModifier;
    BOOLEAN RemovableMedia;
    BOOLEAN CommandQueueing;
    DWORD VendorIdOffset;
    DWORD ProductIdOffset;
    DWORD ProductRevisionOffset;
    DWORD SerialNumberOffset;
    DWORD BusType;
    DWORD RawPropertiesLength;
    BYTE RawDeviceProperties[1];
} W_STORAGE_DEVICE_DESCRIPTOR;

typedef struct {
    BOOLEAN ParametersSavable;
    BOOLEAN ReadCacheEnabled;
    BOOLEAN WriteCacheEnabled;
    DWORD ReadRetentionPriority;
    DWORD WriteRetentionPriority;
    WORD DisablePrefetchTransferLength;
    BOOLEAN PrefetchScalar;
    union {
        struct { WORD Minimum; WORD Maximum; WORD MaximumBlocks; } ScalarPrefetch;
        struct { WORD Minimum; WORD Maximum; } BlockPrefetch;
    } u;
} W_DISK_CACHE_INFORMATION;

typedef struct { LONG Status; ULONG Information; } W_IO_STATUS_BLOCK;  /* x86 only */
typedef struct { DWORD DeviceType; ULONG Characteristics; } W_FILE_FS_DEVICE_INFORMATION;
typedef LONG (WINAPI *PF_NQVIF)(HANDLE, W_IO_STATUS_BLOCK *, PVOID, ULONG, DWORD);

typedef DWORD (WINAPI *PF_LOCATE)(DWORD *, char *, ULONG);
typedef DWORD (WINAPI *PF_REL)(DWORD *, DWORD, ULONG);
typedef DWORD (WINAPI *PF_ID)(DWORD, char *, ULONG, ULONG);
typedef DWORD (WINAPI *PF_STATUS)(ULONG *, ULONG *, DWORD, ULONG);
typedef DWORD (WINAPI *PF_PROP)(DWORD, ULONG, ULONG *, void *, ULONG *, ULONG);
typedef DWORD (WINAPI *PF_EJECT)(DWORD, DWORD *, char *, ULONG, ULONG);

static PF_LOCATE pLocate;
static PF_REL pChild, pSibling;
static PF_ID pGetId;
static PF_STATUS pStatus;
static PF_PROP pProp;
static PF_EJECT pEject;

#define W_CM_DRP_CAPABILITIES 0x10
#define W_CM_DRP_REMOVAL_POLICY 0x20

static int load(void)
{
    HMODULE c = LoadLibraryA("CFGMGR32.DLL");
    if (!c) {
        printf("WSTK: CFGMGR32.DLL not loaded (error %lu)\n", GetLastError());
        return 0;
    }
    pLocate = (PF_LOCATE)GetProcAddress(c, "CM_Locate_DevNodeA");
    pChild = (PF_REL)GetProcAddress(c, "CM_Get_Child");
    pSibling = (PF_REL)GetProcAddress(c, "CM_Get_Sibling");
    pGetId = (PF_ID)GetProcAddress(c, "CM_Get_Device_IDA");
    pStatus = (PF_STATUS)GetProcAddress(c, "CM_Get_DevNode_Status");
    pProp = (PF_PROP)GetProcAddress(c, "CM_Get_DevNode_Registry_PropertyA");
    pEject = (PF_EJECT)GetProcAddress(c, "CM_Request_Device_EjectA");
    if (!pEject) {
        /* Windows 2000's cfgmgr32.dll does not export it; its setupapi.dll
         * does. */
        HMODULE s = LoadLibraryA("SETUPAPI.DLL");
        if (s) {
            pEject = (PF_EJECT)GetProcAddress(s, "CM_Request_Device_EjectA");
        }
    }
    if (!pLocate || !pChild || !pSibling || !pGetId || !pStatus || !pProp) {
        printf("WSTK: a configuration manager function is missing\n");
        return 0;
    }
    return 1;
}

static int starts(const char *id, const char *prefix)
{
    return _strnicmp(id, prefix, strlen(prefix)) == 0;
}

/* Calls fn for every present devnode whose id starts with prefix; stops
 * when fn returns nonzero, and returns that. */
static int walk(DWORD dn, const char *prefix, int (*fn)(DWORD, const char *))
{
    char id[512];
    DWORD ch;
    int r;

    if (pGetId(dn, id, sizeof(id), 0) == 0 && starts(id, prefix)) {
        r = fn(dn, id);
        if (r) {
            return r;
        }
    }
    if (pChild(&ch, dn, 0) == 0) {
        do {
            r = walk(ch, prefix, fn);
            if (r) {
                return r;
            }
        } while (pSibling(&ch, ch, 0) == 0);
    }
    return 0;
}

static int showCaps(DWORD dn, const char *id)
{
    ULONG st = 0, pr = 0, caps = 0, pol = 0, type, len;
    DWORD cr, crp;

    pStatus(&st, &pr, dn, 0);
    len = sizeof(caps);
    cr = pProp(dn, W_CM_DRP_CAPABILITIES, &type, &caps, &len, 0);
    len = sizeof(pol);
    crp = pProp(dn, W_CM_DRP_REMOVAL_POLICY, &type, &pol, &len, 0);
    printf("device %s: status %08lX problem %lu; capabilities CR %lu value %08lX"
           " (removable %lu, surprise removal OK %lu, eject supported %lu);"
           " removal policy CR %lu value %lu\n",
           id, st, pr, cr, caps, (caps >> 2) & 1, (caps >> 7) & 1, (caps >> 1) & 1,
           crp, crp == 0 ? pol : 0);
    return 0;
}

static HANDLE openVolume(char letter, DWORD access)
{
    char path[16];
    sprintf(path, "\\\\.\\%c:", letter);
    return CreateFileA(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, 0, NULL);
}

static int info(char letter)
{
    char root[8], fs[64], label[64], buf[1024];
    DWORD serial = 0, maxc = 0, flags = 0, got = 0;
    DISK_GEOMETRY g;
    W_STORAGE_PROPERTY_QUERY pq;
    W_STORAGE_DEVICE_DESCRIPTOR *dd;
    W_DISK_CACHE_INFORMATION ci;
    W_IO_STATUS_BLOCK io;
    W_FILE_FS_DEVICE_INFORMATION fsd;
    PF_NQVIF nq;
    HANDLE h;
    DWORD rootDn;

    sprintf(root, "%c:\\", letter);
    printf("drive %c: type %u (2 removable, 3 fixed)\n", letter, GetDriveTypeA(root));
    fs[0] = label[0] = 0;
    if (GetVolumeInformationA(root, label, sizeof(label), &serial, &maxc, &flags, fs, sizeof(fs))) {
        printf("file system %s, flags %08lX, serial %08lX\n", fs, flags, serial);
    } else {
        printf("GetVolumeInformation error %lu\n", GetLastError());
    }
    h = openVolume(letter, GENERIC_READ);
    if (h == INVALID_HANDLE_VALUE) {
        printf("volume open error %lu\n", GetLastError());
        return 2;
    }
    if (DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY, NULL, 0, &g, sizeof(g), &got, NULL)) {
        printf("geometry: media type %d (11 removable, 12 fixed), cylinders %lu, bytes/sector %lu\n",
               (int)g.MediaType, g.Cylinders.LowPart, g.BytesPerSector);
    } else {
        printf("IOCTL_DISK_GET_DRIVE_GEOMETRY error %lu\n", GetLastError());
    }
    memset(&pq, 0, sizeof(pq));
    memset(buf, 0, sizeof(buf));
    if (DeviceIoControl(h, W_IOCTL_STORAGE_QUERY_PROPERTY, &pq, sizeof(pq), buf, sizeof(buf), &got, NULL)) {
        dd = (W_STORAGE_DEVICE_DESCRIPTOR *)buf;
        printf("storage descriptor: device type %u, removable media %u, bus type %lu, vendor '%s', product '%s'\n",
               dd->DeviceType, dd->RemovableMedia, dd->BusType,
               dd->VendorIdOffset && dd->VendorIdOffset < sizeof(buf) ? buf + dd->VendorIdOffset : "",
               dd->ProductIdOffset && dd->ProductIdOffset < sizeof(buf) ? buf + dd->ProductIdOffset : "");
    } else {
        printf("IOCTL_STORAGE_QUERY_PROPERTY error %lu\n", GetLastError());
    }
    memset(&ci, 0, sizeof(ci));
    if (DeviceIoControl(h, W_IOCTL_DISK_GET_CACHE_INFORMATION, NULL, 0, &ci, sizeof(ci), &got, NULL)) {
        printf("cache information: read cache %u, write cache %u, savable %u\n",
               ci.ReadCacheEnabled, ci.WriteCacheEnabled, ci.ParametersSavable);
    } else {
        printf("IOCTL_DISK_GET_CACHE_INFORMATION error %lu\n", GetLastError());
    }
    nq = (PF_NQVIF)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryVolumeInformationFile");
    if (nq) {
        /* FileFsDeviceInformation is class 4. */
        LONG s = nq(h, &io, &fsd, sizeof(fsd), 4);
        printf("volume device information: status %08lX, device type %lu, characteristics %08lX"
               " (removable media %lu)\n", (ULONG)s, fsd.DeviceType, fsd.Characteristics,
               fsd.Characteristics & 1);
    }
    CloseHandle(h);
    if (pLocate(&rootDn, NULL, 0) == 0) {
        walk(rootDn, "USB\\VID_46F4", showCaps);
        walk(rootDn, "USBSTOR\\", showCaps);
    }
    return 0;
}

static int flush(char letter)
{
    HANDLE h;
    DWORD t;
    BOOL ok;

    h = openVolume(letter, GENERIC_READ | GENERIC_WRITE);
    if (h == INVALID_HANDLE_VALUE) {
        printf("volume open error %lu\n", GetLastError());
        return 2;
    }
    t = GetTickCount();
    ok = FlushFileBuffers(h);
    printf("FlushFileBuffers %s (error %lu) in %lu ms\n", ok ? "done" : "failed",
           ok ? 0 : GetLastError(), GetTickCount() - t);
    CloseHandle(h);
    return ok ? 0 : 2;
}

static DWORD ejectDn;
static char ejectId[512];

static int pick(DWORD dn, const char *id)
{
    ejectDn = dn;
    strncpy(ejectId, id, sizeof(ejectId) - 1);
    return 1;
}

static int eject(const char *prefix)
{
    DWORD rootDn, veto = 0, cr;
    char name[512];

    if (!pEject) {
        printf("CM_Request_Device_EjectA missing\n");
        return 2;
    }
    if (pLocate(&rootDn, NULL, 0) != 0 || !walk(rootDn, prefix, pick)) {
        printf("no present device starts with %s\n", prefix);
        return 1;
    }
    name[0] = 0;
    cr = pEject(ejectDn, &veto, name, sizeof(name), 0);
    printf("CM_Request_Device_Eject %s: CR %lu, veto type %lu, veto name '%s'\n",
           ejectId, cr, veto, name);
    return cr == 0 ? 0 : 2;
}

static int off(void)
{
    HANDLE tok;
    TOKEN_PRIVILEGES tp;

    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid);
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL);
        CloseHandle(tok);
    }
    if (!ExitWindowsEx(EWX_POWEROFF | EWX_FORCE, 0)) {
        printf("ExitWindowsEx error %lu\n", GetLastError());
        return 2;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        goto usage;
    }
    if (_stricmp(argv[1], "off") == 0) {
        return off();
    }
    if (argc < 3 || !load()) {
        goto usage;
    }
    if (_stricmp(argv[1], "info") == 0) {
        return info(argv[2][0]);
    }
    if (_stricmp(argv[1], "flush") == 0) {
        return flush(argv[2][0]);
    }
    if (_stricmp(argv[1], "eject") == 0) {
        return eject(argv[2]);
    }
usage:
    printf("usage: WSTK info|flush <letter> | eject <id-prefix> | off\n");
    return 1;
}
