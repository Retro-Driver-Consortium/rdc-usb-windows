/* Exercise the converter front end on synthetic native x86 and amd64 Windows systems.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <windows.h>
#include <winioctl.h>
#include <setupapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bootflow_fixture.h"

#define CHECK(x) do { ++checks; if (!(x)) { ++failures;     printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
#define VOLUME ((HANDLE)0x7A01)
#define DISK ((HANDLE)0x7A03)
#define INPUT ((HANDLE)0x7A05)
#define OUTPUT ((HANDLE)0x7A07)
#define TOKEN ((HANDLE)0x7A09)
#define SETUPAPI ((HMODULE)0x7A0B)
#define TOP ((HKEY)0x7A0D)
#define RUN_LOCK ((HANDLE)0x7A0F)
#define OTHER_DISK ((HANDLE)0x7A11)
#define WDMHOST ((HANDLE)0x7A13)
#define KEY_COUNT 64
#define VALUE_COUNT 128

typedef struct {
    int InUse;
    char Path[256];
} KEY_ENTRY;

typedef struct {
    HKEY Key;
    char Name[80];
    DWORD Type, Size;
    unsigned char *Bytes;
} VALUE_ENTRY;

static KEY_ENTRY keys[KEY_COUNT];
static VALUE_ENTRY values[VALUE_COUNT];
static char win[MAX_PATH], sys[MAX_PATH], package[MAX_PATH], command[512], replyText[65536];
static unsigned checks, failures, prompts, mutations, diskBus = 3;
static int exitCode, replaceAfterConsent, moveAfterConsent;
static const char *boundService, *boundDriver, *unreadableKey;
static const char *alternateInstance;
static unsigned diskNumber;
static const char *dosDeviceTarget;
static int lockTaken, lockDenied, missingDescriptor, changedPackage;
static const char *lockName = "Global\\RdcuSetupRun";
static unsigned lockCloses;
#ifndef RDCUB_FRONT_W9X
#ifdef _WIN64
#define FIXTURE_NT_VERSION 0x0205
#else
#define FIXTURE_NT_VERSION 5
#endif
static DWORD windowsVersionValue = FIXTURE_NT_VERSION;
#endif
static DWORD diskSignature = 0x12345678;
static DWORD volumeAccess, diskAccess;
static unsigned volumeOpens, volumeCloses, diskOpens, diskCloses;
static unsigned volumeQueries, diskQueries;
static int noExtents, remapVolume, remapDisk, denyVolume, denyPartition;
static DWORD volumeOrdinal = 1;
static DWORD dosMinCapacity, dosCapacity, dosError;
static unsigned dosAttempts;
static int dosCountExcludesNul, dosTruncatedSuccess;
static DRIVE_LAYOUT_INFORMATION legacyLayout;
static DWORD legacyLayoutSize;
static int legacyDiskFixture;
static PSID adminSid;
static HKEY failFlushKey;
static unsigned wdmOpens, wdmCalls, wdmBusy, wdmCloses, wdmMode;
static int wdmOpen, wdmDisk, wdmFullBusy, wdmTreeFull;
static DWORD wdmError, wdmAddressLength = 8;
static unsigned char wdmPath, wdmTarget;
static const char *wdmTree;
static DWORD wdmReply[48];

static HKEY keyAt(unsigned i)
{
    return (HKEY)&keys[i];
}

static const char *keyName(HKEY key)
{
    return ((const KEY_ENTRY *)key)->Path;
}

static int regPath(HKEY parent, const char *name, char out[256])
{
    const char *prefix = parent == HKEY_LOCAL_MACHINE ? "" : keyName(parent);
    if (strlen(prefix) + strlen(name) + 2 > 256) return 0;
    strcpy(out, prefix);
    if (*prefix) strcat(out, "\\");
    strcat(out, name);
    return 1;
}

static LONG WINAPI fakeOpen(HKEY parent, LPCSTR name, DWORD zero, REGSAM access, PHKEY out)
{
    char path[256];
    unsigned i;
    (void)zero; (void)access;
    if (!regPath(parent, name, path)) return ERROR_ACCESS_DENIED;
    if (unreadableKey && !lstrcmpiA(unreadableKey, path)) return ERROR_ACCESS_DENIED;
    for (i = 0; i < KEY_COUNT; ++i)
        if (keys[i].InUse && !lstrcmpiA(keys[i].Path, path)) {
            *out = keyAt(i);
            return ERROR_SUCCESS;
        }
    return ERROR_FILE_NOT_FOUND;
}

static LONG WINAPI fakeCreate(HKEY parent, LPCSTR name, DWORD zero, LPSTR cls, DWORD options,
                              REGSAM access, LPSECURITY_ATTRIBUTES security, PHKEY out, LPDWORD result)
{
    unsigned i;
    (void)cls; (void)options; (void)security;
    if (fakeOpen(parent, name, zero, access, out) == ERROR_SUCCESS) {
        if (result) *result = REG_OPENED_EXISTING_KEY;
        return ERROR_SUCCESS;
    }
    for (i = 0; i < KEY_COUNT; ++i)
        if (!keys[i].InUse && regPath(parent, name, keys[i].Path)) {
            keys[i].InUse = 1;
            *out = keyAt(i);
            if (result) *result = REG_CREATED_NEW_KEY;
            ++mutations;
            return ERROR_SUCCESS;
        }
    return ERROR_ACCESS_DENIED;
}

static VALUE_ENTRY *valueAt(HKEY key, const char *name)
{
    unsigned i;
    for (i = 0; i < VALUE_COUNT; ++i)
        if (values[i].Key == key && !lstrcmpiA(values[i].Name, name)) return &values[i];
    return 0;
}

static LONG WINAPI fakeQuery(HKEY key, LPCSTR name, LPDWORD zero, LPDWORD type,
                             LPBYTE bytes, LPDWORD size)
{
    const VALUE_ENTRY *v = valueAt(key, name);
    (void)zero;
    if (!v) return ERROR_FILE_NOT_FOUND;
    if (type) *type = v->Type;
    if (bytes && *size < v->Size) { *size = v->Size; return ERROR_MORE_DATA; }
    if (bytes) memcpy(bytes, v->Bytes, v->Size);
    *size = v->Size;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeSet(HKEY key, LPCSTR name, DWORD zero, DWORD type,
                           const BYTE *bytes, DWORD size)
{
    VALUE_ENTRY *v = valueAt(key, name);
    unsigned i;
    unsigned char *allocated;
    (void)zero;
    if (!v)
        for (i = 0; i < VALUE_COUNT; ++i)
            if (!values[i].Key) { v = &values[i]; break; }
    allocated = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, size ? size : 1);
    if (!allocated || !v) {
        if (allocated) HeapFree(GetProcessHeap(), 0, allocated);
        return ERROR_ACCESS_DENIED;
    }
    if (v->Bytes) HeapFree(GetProcessHeap(), 0, v->Bytes);
    v->Bytes = allocated;
    memcpy(v->Bytes, bytes, size);
    strcpy(v->Name, name);
    v->Key = key;
    v->Type = type;
    v->Size = size;
    ++mutations;
    return ERROR_SUCCESS;
}

static void asciiName(char name[80], LPCWSTR wide)
{
    unsigned i;
    for (i = 0; i < 79 && wide[i]; ++i) name[i] = (char)wide[i];
    name[i] = 0;
}

static LONG WINAPI fakeQueryWide(HKEY k, LPCWSTR name, LPDWORD zero, LPDWORD type,
                                  LPBYTE bytes, LPDWORD size)
{
    char ascii[80];
    asciiName(ascii, name);
    return fakeQuery(k, ascii, zero, type, bytes, size);
}

static LONG WINAPI fakeSetWide(HKEY k, LPCWSTR name, DWORD zero, DWORD type,
                                const BYTE *bytes, DWORD size)
{
    char ascii[80];
    asciiName(ascii, name);
    return fakeSet(k, ascii, zero, type, bytes, size);
}

static LONG WINAPI fakeInfo(HKEY k, LPSTR cls, LPDWORD clsSize, LPDWORD zero,
                            LPDWORD children, LPDWORD a, LPDWORD b, LPDWORD count,
                            LPDWORD c, LPDWORD d, LPDWORD secSize, PFILETIME written)
{
    unsigned i;
    size_t n = strlen(keyName(k));
    (void)cls; (void)clsSize; (void)zero; (void)a; (void)b; (void)c;
    (void)d; (void)secSize; (void)written;
    *count = *children = 0;
    for (i = 0; i < KEY_COUNT; ++i)
        if (keys[i].InUse && keys[i].Path[n] == '\\' &&
            !strncmp(keys[i].Path, keyName(k), n)) ++*children;
    for (i = 0; i < VALUE_COUNT; ++i)
        if (values[i].Key == k) ++*count;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeDeleteValue(HKEY k, LPCSTR name)
{
    VALUE_ENTRY *v = valueAt(k, name);
    if (!v) return ERROR_FILE_NOT_FOUND;
    HeapFree(GetProcessHeap(), 0, v->Bytes);
    memset(v, 0, sizeof(*v));
    ++mutations;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeDeleteKey(HKEY parent, LPCSTR name)
{
    HKEY k;
    DWORD n, children;
    if (fakeOpen(parent, name, 0, 0, &k)) return ERROR_FILE_NOT_FOUND;
    fakeInfo(k, 0, 0, 0, &children, 0, 0, &n, 0, 0, 0, 0);
    if (children) return ERROR_ACCESS_DENIED;
    if (n) {
        unsigned i;
        for (i = 0; i < VALUE_COUNT; ++i)
            if (values[i].Key == k) fakeDeleteValue(k, values[i].Name);
    }
    memset(k, 0, sizeof(KEY_ENTRY));
    ++mutations;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeClose(HKEY k)
{
    (void)k;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeFlush(HKEY key)
{
    if (key != failFlushKey) return ERROR_SUCCESS;
    failFlushKey = 0;
    return ERROR_WRITE_FAULT;
}

static HDEVINFO WINAPI fakeDevs(const GUID *classId, PCSTR enumerator, HWND hwnd, DWORD flags)
{
    (void)classId; (void)hwnd; (void)flags;
    return enumerator && !strcmp(enumerator, "PCI") ? TOP : INVALID_HANDLE_VALUE;
}

static BOOL WINAPI fakeEnum(HDEVINFO set, DWORD i, PSP_DEVINFO_DATA data)
{
    (void)data;
    if (set == TOP && !i) return TRUE;
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

static BOOL WINAPI fakeProperty(HDEVINFO set, PSP_DEVINFO_DATA data, DWORD property,
                                PDWORD type, PBYTE out, DWORD cap, PDWORD size)
{
    static const char hw[] = "PCI\\VEN_1234&DEV_5678&SUBSYS_00000000&REV_01\0PCI\\VEN_1234&DEV_5678\0";
    static const char compatible[] = "PCI\\CC_0C0330\0";
    DWORD number;
    const void *from;
    (void)set; (void)data;
    if (property == SPDRP_HARDWAREID || property == SPDRP_COMPATIBLEIDS) {
        *type = REG_MULTI_SZ;
        from = property == SPDRP_HARDWAREID ? hw : compatible;
        *size = property == SPDRP_HARDWAREID ? sizeof(hw) : sizeof(compatible);
    } else if (property == 0x15 || property == 0x1c) {
        *type = REG_DWORD;
        number = property == 0x15 ? 0 : 3UL << 16;
        from = &number;
        *size = sizeof(number);
    } else if ((property == 4 && boundService) || (property == 9 && boundDriver)) {
        from = property == 4 ? boundService : boundDriver;
        *type = REG_SZ;
        *size = (DWORD)strlen((const char *)from) + 1;
    } else {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    if (*size > cap) return FALSE;
    memcpy(out, from, *size);
    return TRUE;
}

static BOOL WINAPI fakeInstance(HDEVINFO set, PSP_DEVINFO_DATA data, PSTR out, DWORD cap, PDWORD size)
{
    const char *id = alternateInstance ? alternateInstance : "PCI\\VEN_1234&DEV_5678\\1";
    (void)set; (void)data; (void)size;
    if (cap <= strlen(id)) return FALSE;
    strcpy(out, id);
    return TRUE;
}

static BOOL WINAPI fakeDestroy(HDEVINFO set) { return set == TOP; }

#ifdef RDCUB_FRONT_W9X
#define CFGMGR ((HMODULE)0x7A13)
static int usbParent, missingCfgExport, cfgController, cfgFd, cfgFdUnrelated, cfgFdMultiple;
static const char controller9x[] = "PCI\\VEN_1234&DEV_5678\\BUS_00&DEV_04&FUNC_00";

static const char fdUsb9x[] = "USB\\VID_1234&PID_5678\\FIXTURE";
static const char fdUnit9x[] = "RDCUMS\\GENDISK\\0";
static const char fdOtherUnit9x[] = "RDCUMS\\GENDISK\\1";

static const char *cfgId(DWORD node)
{
    if (node == 5) return fdUsb9x;
    if (node == 6) return fdUnit9x;
    if (node == 7) return "USB\\ROOT_HUB\\FIXTURE";
    if (node == 8) return fdOtherUnit9x;
    if (node == 4) return controller9x;
    if (node == 2) return usbParent ? "USB\\ROOT" : "PCI\\IDE";
    return node == 3 ? "ESDI\\DISK" : "ROOT\\SYSTEM";
}

static DWORD WINAPI cfgLocate(DWORD *node, char *id, ULONG flags)
{
    DWORD i;
    (void)flags;
    for (i = 1; i <= (cfgFd ? (cfgFdMultiple ? 8u : 7u) : cfgController ? 4u : 3u); ++i)
        if ((!id && i == 1) || (id && !strcmp(id, cfgId(i)))) {
            *node = i;
            return 0;
        }
    return 13;
}

static DWORD WINAPI cfgChild(DWORD *out, DWORD node, ULONG flags)
{
    (void)flags;
    if (cfgFd && node == 4) *out = 7;
    else if (cfgFd && node == 7) *out = 5;
    else if (node < 3 || (cfgFd && node == 5)) *out = node + 1;
    else return 13;
    return 0;
}

static DWORD WINAPI cfgSibling(DWORD *out, DWORD node, ULONG flags)
{
    (void)flags;
    if (cfgController && node == 2) *out = 4;
    else if (cfgFdMultiple && node == 6) *out = 8;
    else return 13;
    return 0;
}

static DWORD WINAPI cfgParent(DWORD *out, DWORD node, ULONG flags)
{
    (void)flags;
    if (node <= 1) return 13;
    if (node == 7) *out = cfgFdUnrelated ? 2 : 4;
    else if (node == 5) *out = 7;
    else if (node == 8) *out = 5;
    else *out = node == 4 ? 1 : node - 1;
    return 0;
}

static DWORD WINAPI cfgDeviceId(DWORD node, char *out, ULONG cap, ULONG flags)
{
    const char *id = cfgId(node);
    (void)flags;
    if (strlen(id) >= cap) return 13;
    strcpy(out, id);
    return 0;
}

static DWORD WINAPI cfgStatus(ULONG *status, ULONG *problem, DWORD node, ULONG flags)
{
    (void)node; (void)flags;
    *status = 8;
    *problem = 0;
    return 0;
}
#endif

static HMODULE WINAPI fakeLibrary(LPCSTR path)
{
#ifdef RDCUB_FRONT_W9X
    if (strstr(path, "CFGMGR32.DLL")) return CFGMGR;
#endif
    return strstr(path, "SETUPAPI.DLL") ? SETUPAPI : LoadLibraryA(path);
}

static BOOL WINAPI fakeFree(HMODULE module)
{
#ifdef RDCUB_FRONT_W9X
    if (module == CFGMGR) return TRUE;
#endif
    return module == SETUPAPI || FreeLibrary(module);
}

static DWORD WINAPI fakeDosDevice(LPCSTR name, LPSTR out, DWORD cap)
{
    const char *target = dosDeviceTarget;
    DWORD size;
    if (!strcmp(name, "PhysicalDrive0")) {
        if (!legacyDiskFixture) return 0;
    } else if (!*name || strcmp(name + 1, ":")) return 0;
    ++dosAttempts;
    dosCapacity = cap;
    if (dosError || cap < dosMinCapacity) {
        SetLastError(dosError ? dosError : ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    if (!strcmp(name, "PhysicalDrive0")) {
        target = ++diskQueries == 2 && remapDisk ?
                 "\\Device\\Harddisk1\\Partition0" : "\\Device\\Harddisk0\\Partition0";
    } else {
        if (++volumeQueries == 2 && remapVolume)
            target = "\\Device\\Harddisk0\\Partition2";
    }
    if (!target) return 0;
    size = (DWORD)strlen(target) + 1;
    if (size + !dosCountExcludesNul > cap) {
        if (dosTruncatedSuccess && cap < size) {
            memcpy(out, target, cap);
            return cap;
        }
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    memcpy(out, target, size);
    if (dosCountExcludesNul) return size - 1;
    out[size] = 0;
    return size + 1;
}

#ifdef RDCUB_FRONT_W9X
static OSVERSIONINFOA version9x;
static int noVersionEx9x;

static BOOL WINAPI fakeVersionEx9x(LPOSVERSIONINFOA os)
{
    if (os->dwOSVersionInfoSize != sizeof(*os)) return FALSE;
    *os = version9x;
    return TRUE;
}
#endif

#ifdef _WIN64
static BOOL WINAPI fakeVersionEx64(LPOSVERSIONINFOA version)
{
    OSVERSIONINFOEXA *extended = (OSVERSIONINFOEXA *)version;
    if (version->dwOSVersionInfoSize != sizeof(*extended)) return FALSE;
    extended->wProductType = VER_NT_SERVER;
    return TRUE;
}

static VOID WINAPI fakeNativeInfo(LPSYSTEM_INFO info)
{
    memset(info, 0, sizeof(*info));
    info->wProcessorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
}

static BOOL WINAPI fakeWow64(HANDLE process, PBOOL wow)
{
    (void)process;
    *wow = FALSE;
    return TRUE;
}
#endif

static FARPROC WINAPI fakeExport(HMODULE module, LPCSTR name)
{
#ifdef _WIN64
    if (!strcmp(name, "GetVersionExA")) return (FARPROC)fakeVersionEx64;
    if (!strcmp(name, "GetNativeSystemInfo")) return (FARPROC)fakeNativeInfo;
    if (!strcmp(name, "IsWow64Process")) return (FARPROC)fakeWow64;
#endif
    if (!strcmp(name, "QueryDosDeviceA")) return (FARPROC)fakeDosDevice;
    if (!strcmp(name, "RegQueryValueExW")) return (FARPROC)fakeQueryWide;
    if (!strcmp(name, "RegSetValueExW")) return (FARPROC)fakeSetWide;
#ifdef RDCUB_FRONT_W9X
    if (!strcmp(name, "GetVersionExA"))
        return noVersionEx9x ? 0 : (FARPROC)fakeVersionEx9x;
    if (module == CFGMGR) {
        if (!strcmp(name, "CM_Locate_DevNodeA")) return (FARPROC)cfgLocate;
        if (!strcmp(name, "CM_Get_Child")) return (FARPROC)cfgChild;
        if (!strcmp(name, "CM_Get_Sibling")) return (FARPROC)cfgSibling;
        if (!strcmp(name, "CM_Get_Parent")) return (FARPROC)cfgParent;
        if (!strcmp(name, "CM_Get_Device_IDA")) return (FARPROC)cfgDeviceId;
        if (!missingCfgExport && !strcmp(name, "CM_Get_DevNode_Status")) return (FARPROC)cfgStatus;
        return 0;
    }
#endif
    if (module != SETUPAPI) return GetProcAddress(module, name);
    if (!strcmp(name, "SetupDiGetClassDevsA")) return (FARPROC)fakeDevs;
    if (!strcmp(name, "SetupDiEnumDeviceInfo")) return (FARPROC)fakeEnum;
    if (!strcmp(name, "SetupDiGetDeviceRegistryPropertyA")) return (FARPROC)fakeProperty;
    if (!strcmp(name, "SetupDiGetDeviceInstanceIdA")) return (FARPROC)fakeInstance;
    if (!strcmp(name, "SetupDiDestroyDeviceInfoList")) return (FARPROC)fakeDestroy;
    return 0;
}

static HANDLE WINAPI fakeFile(LPCSTR path, DWORD access, DWORD share,
                               LPSECURITY_ATTRIBUTES attrs, DWORD mode, DWORD flags, HANDLE tmpl)
{
    if (!strncmp(path, "\\\\.\\", 4)) {
        CHECK(share == (FILE_SHARE_READ | FILE_SHARE_WRITE) && mode == OPEN_EXISTING);
        /* Model the granted read-data bit after NT maps generic access. */
        if (access & GENERIC_READ) access |= FILE_READ_DATA;
        if (!strcmp(path + 4, "WDMHOST")) {
            CHECK(access == (GENERIC_READ | FILE_READ_DATA));
            ++wdmOpens;
            return wdmOpen ? WDMHOST : INVALID_HANDLE_VALUE;
        }
        if (!strncmp(path + 4, "PhysicalDrive", 13)) {
            diskAccess = access;
            ++diskOpens;
            return !strcmp(path + 4, "PhysicalDrive0") ? DISK : OTHER_DISK;
        }
        volumeAccess = access;
        ++volumeOpens;
        if (denyVolume) {
            SetLastError(ERROR_ACCESS_DENIED);
            return INVALID_HANDLE_VALUE;
        }
        return VOLUME;
    }
    return CreateFileA(path, access, share, attrs, mode, flags, tmpl);
}

static BOOL WINAPI fakeCloseHandle(HANDLE h)
{
    if (h == RUN_LOCK) {
        ++lockCloses;
        return TRUE;
    }
    if (h == WDMHOST) {
        ++wdmCloses;
        return TRUE;
    }
    if (h == VOLUME) ++volumeCloses;
    if (h == DISK || h == OTHER_DISK) ++diskCloses;
    return h == VOLUME || h == DISK || h == OTHER_DISK || h == TOKEN || CloseHandle(h);
}

static HANDLE WINAPI fakeEvent(LPSECURITY_ATTRIBUTES attrs, BOOL manual, BOOL initial, LPCSTR name)
{
    CHECK(!attrs && manual && !initial && !strcmp(name, lockName));
    if (lockDenied || strcmp(name, lockName)) {
        SetLastError(lockDenied ? ERROR_ACCESS_DENIED : ERROR_INVALID_NAME);
        return NULL;
    }
    SetLastError(lockTaken ? ERROR_ALREADY_EXISTS : ERROR_SUCCESS);
    return RUN_LOCK;
}

static BOOL WINAPI fakeDeviceIo(HANDLE h, DWORD code, LPVOID in, DWORD inSize,
                                  LPVOID out, DWORD size, LPDWORD got, LPOVERLAPPED async)
{
    DWORD *words = (DWORD *)out;
    (void)in; (void)inSize; (void)async;
    memset(out, 0, size);
    if (h == WDMHOST) {
        CHECK(!in && !inSize && !async);
        if (code == 0x00226430UL) {
            ++wdmCalls;
            if (wdmError) {
                SetLastError(wdmError);
                return FALSE;
            }
            if (wdmBusy && (!wdmFullBusy || size != 32)) {
                --wdmBusy;
                SetLastError(ERROR_BUSY);
                *got = 0;
                return FALSE;
            }
            CHECK(size == 32 || size == wdmReply[0]);
            *got = size < wdmReply[0] || wdmReply[0] > sizeof(wdmReply) ? 32 : wdmReply[0];
            if (wdmMode == 1) *got = 31;
            if (wdmMode == 2 && size != 32) *got = 32;
            memcpy(out, wdmReply, *got);
        } else {
            CHECK(code == 0x00222410UL);
            CHECK(size == 64UL * 1024UL);
            *got = wdmTreeFull ? size : (DWORD)strlen(wdmTree);
            if (wdmTreeFull) memset(out, 'x', size);
            else memcpy(out, wdmTree, *got);
        }
    } else if (h == DISK && code == 0x00041018UL && wdmDisk) {
        CHECK(size == 8 && (diskAccess & FILE_READ_DATA));
        words[0] = wdmAddressLength;
        ((unsigned char *)out)[4] = 5;
        ((unsigned char *)out)[5] = wdmPath;
        ((unsigned char *)out)[6] = wdmTarget;
        *got = 8;
    } else if (h == VOLUME && code == 0x00560000UL && size == 32) {
        if (noExtents) {
            SetLastError(ERROR_INVALID_FUNCTION);
            return FALSE;
        }
        words[0] = 1; words[2] = diskNumber; words[4] = 32256; words[6] = 4194304;
        *got = size;
    } else if (h == VOLUME && code == IOCTL_DISK_GET_PARTITION_INFO &&
               size == sizeof(PARTITION_INFORMATION)) {
        PARTITION_INFORMATION *partition = (PARTITION_INFORMATION *)out;
        if (denyPartition || !(volumeAccess & FILE_READ_DATA)) {
            SetLastError(ERROR_ACCESS_DENIED);
            return FALSE;
        }
        partition->PartitionNumber = volumeOrdinal;
        partition->RecognizedPartition = TRUE;
        partition->StartingOffset.QuadPart = 32256;
        partition->PartitionLength.QuadPart = 4194304;
        *got = size;
    } else if ((h == DISK || h == OTHER_DISK) && code == IOCTL_DISK_GET_DRIVE_LAYOUT) {
        if (!(diskAccess & FILE_READ_DATA)) {
            SetLastError(ERROR_ACCESS_DENIED);
            return FALSE;
        }
        if (legacyDiskFixture) {
            memcpy(out, &legacyLayout, sizeof(legacyLayout));
            *got = legacyLayoutSize;
        } else {
            ((DRIVE_LAYOUT_INFORMATION *)out)->Signature = diskSignature;
            *got = sizeof(DRIVE_LAYOUT_INFORMATION);
        }
    } else if ((h == DISK || h == OTHER_DISK) && code == 0x002d1400UL && size >= 32 &&
               !missingDescriptor) {
        words[0] = words[1] = 32;
        words[7] = diskBus;
        *got = 32;
    } else return FALSE;
    return TRUE;
}

#ifndef RDCUB_FRONT_W9X
static DWORD WINAPI fakeVersion(void) { return windowsVersionValue; }
#endif
static VOID WINAPI fakeSystemInfo(LPSYSTEM_INFO info)
{
    memset(info, 0, sizeof(*info));
    info->wProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
}
static UINT directory(LPSTR out, UINT cap, const char *path)
{
    UINT n = (UINT)strlen(path);
    if (cap > n) strcpy(out, path);
    return n;
}
static UINT WINAPI fakeWin(LPSTR out, UINT cap) { return directory(out, cap, win); }
static UINT WINAPI fakeSys(LPSTR out, UINT cap) { return directory(out, cap, sys); }
static LPSTR WINAPI fakeCommand(void) { return command; }
static VOID WINAPI fakeExit(UINT rc) { exitCode = (int)rc; }
static HANDLE WINAPI fakeStd(DWORD which) { return which == STD_INPUT_HANDLE ? INPUT : OUTPUT; }
static BOOL WINAPI fakeMode(HANDLE h, LPDWORD mode)
{
    *mode = 1;
    return h == INPUT;
}

static BOOL WINAPI fakeRead(HANDLE h, LPVOID out, DWORD cap, LPDWORD got, LPOVERLAPPED async)
{
    char path[MAX_PATH];
    if (h != INPUT) return ReadFile(h, out, cap, got, async);
    ++prompts;
    if (moveAfterConsent) ++diskSignature;
    if (replaceAfterConsent) {
        sprintf(path, "%s\\BOOT\\SETUP-NT\\X86\\RDCUXHCI.SYS", package);
        CHECK(DeleteFileA(path));
    }
    memcpy(out, "y\r\n", 3);
    *got = 3;
    return TRUE;
}

static BOOL WINAPI fakeWrite(HANDLE h, LPCVOID data, DWORD size, LPDWORD got, LPOVERLAPPED async)
{
    size_t used = strlen(replyText);
    if (h != OUTPUT) return WriteFile(h, data, size, got, async);
    if (used + size >= sizeof(replyText)) return FALSE;
    memcpy(replyText + used, data, size);
    replyText[used + size] = 0;
    *got = size;
    return TRUE;
}

static BOOL WINAPI fakeToken(HANDLE process, DWORD access, PHANDLE token)
{
    (void)process; (void)access;
    *token = TOKEN;
    return TRUE;
}

static BOOL WINAPI fakeGroups(HANDLE token, TOKEN_INFORMATION_CLASS cls, LPVOID out,
                               DWORD cap, PDWORD required)
{
    TOKEN_GROUPS *groups = (TOKEN_GROUPS *)out;
    (void)token; (void)cls;
    *required = sizeof(*groups);
    if (cap < sizeof(*groups)) return FALSE;
    groups->GroupCount = 1;
    groups->Groups[0].Sid = adminSid;
    groups->Groups[0].Attributes = SE_GROUP_ENABLED;
    return TRUE;
}

#ifdef RDCUB_FRONT_W9X
static LONG WINAPI fakeEnumKey(HKEY key, DWORD index, LPSTR name, LPDWORD length,
                              LPDWORD zero, LPSTR cls, LPDWORD clsLen, PFILETIME stamp)
{
    const char *root = keyName(key);
    size_t size = strlen(root);
    unsigned i;
    (void)zero; (void)cls; (void)clsLen; (void)stamp;
    for (i = 0; i < KEY_COUNT; ++i) {
        const char *child = keys[i].Path + size + 1;
        if (!keys[i].InUse || strlen(keys[i].Path) <= size ||
            keys[i].Path[size] != '\\' || strncmp(keys[i].Path, root, size) ||
            strchr(child, '\\')) continue;
        if (index--) continue;
        if (strlen(child) >= *length) return ERROR_MORE_DATA;
        strcpy(name, child);
        *length = (DWORD)strlen(child);
        return ERROR_SUCCESS;
    }
    return ERROR_NO_MORE_ITEMS;
}
#define RegEnumKeyExA fakeEnumKey
#endif
#define RegOpenKeyExA fakeOpen
#define RegCreateKeyExA fakeCreate
#define RegCloseKey fakeClose
#define RegFlushKey fakeFlush
#define RegQueryValueExA fakeQuery
#define RegSetValueExA fakeSet
#define RegDeleteValueA fakeDeleteValue
#define RegDeleteKeyA fakeDeleteKey
#define RegQueryInfoKeyA fakeInfo
#define LoadLibraryA fakeLibrary
#define FreeLibrary fakeFree
#define GetProcAddress fakeExport
#define CreateEventA fakeEvent
#define CreateFileA fakeFile
#define CloseHandle fakeCloseHandle
#define DeviceIoControl fakeDeviceIo
#define OpenProcessToken fakeToken
#define GetTokenInformation fakeGroups
#ifndef RDCUB_FRONT_W9X
#define GetVersion fakeVersion
#endif
#define GetSystemInfo fakeSystemInfo
#define GetWindowsDirectoryA fakeWin
#define GetSystemDirectoryA fakeSys
#define GetCommandLineA fakeCommand
#define ExitProcess fakeExit
#define GetStdHandle fakeStd
#define GetConsoleMode fakeMode
#define ReadFile fakeRead
#define WriteFile fakeWrite

#define RDCUB_WINDOWS_IO
#ifdef RDCUB_FRONT_W9X
#include "../bootconv/rdcubio.h"
static void sha9xFixture(const unsigned char *, size_t, RDCUB_HASH);
#define RdcubSha256 sha9xFixture
#endif
#include "../bootconv/rdcubio.c"
#ifdef RDCUB_FRONT_W9X
#undef RdcubSha256
#include "../installer/rdcu_inst_bdkw.c"

static const unsigned char renamedNusbInf[] =
    "[Manufacturer]\r\nMicrosoft=Models\r\n[Install]\r\nCopyFiles=USBSTOR.SYS\r\n";

/* Synthetic image files with the inbox digests from frameworks.csv. */
static const struct {
    const char *Name, *Digest;
} meInbox[] = {
    {"SYSTEM32\\DRIVERS\\USBSTOR.SYS", "B92A6A1582287867D4950495C0A746F0F5D8831BC311061423F8645073E42D8C"},
    {"SYSTEM32\\DRIVERS\\USBNTMAP.SYS", "D1595CDBFDC22925C4E47D1720F117FE6C9BEDA36417BA41A1FD7398878CC6E4"},
    {"SYSTEM32\\DRIVERS\\USBD.SYS", "9B3BFFAE3C2109B8629622A3E2080A728921CC311D2D74D443B5EE4140DBBEA7"},
    {"SYSTEM32\\DRIVERS\\USBHUB.SYS", "8B85B5C0ACA452C0F5A92DABE2220A57AC392977434C070CE878B8713FC9D116"},
    {"SYSTEM32\\DRIVERS\\UHCD.SYS", "F11594EFB7215699DD030D02589A97CFB063BADFA11BC0D69DAD91CF5BC262E2"},
    {"SYSTEM32\\DRIVERS\\OPENHCI.SYS", "3649946306C554813AB1F1F1DB997D0929B414AC43BFB566554AE07B1ED6A5D1"},
    {"SYSTEM\\IOSUBSYS\\USBMPHLP.PDR",
     "0CF971891BAE64EE35E90181B3659DA0A6A4DC0556BA09BEAAFB5790EBBCA836"},
    {"SYSTEM32\\DRIVERS\\USBCCGP.SYS",
     "731061FC288DC9358FC38DEA1A463B5F4407B09B69BB3842C2A7A6941E4626CA"},
    {"SYSTEM32\\DRIVERS\\NTMAP.SYS",
     "1CD2624D70034C5968CD41969EE2AB0C9E74596A5CE0BEAD782772EA536A43CB"}
};
static void sha9xFixture(const unsigned char *data, size_t size, RDCUB_HASH out)
{
    unsigned i;
    if (size == sizeof(renamedNusbInf) - 1 && !memcmp(data, renamedNusbInf, size)) {
        CHECK(decodeHash(instNusbFile[inst_nusb_index("USBSTOR.INF")].Hash[0], out));
        return;
    }
    if (size == 2 && data[0] == 'M' && (i = data[1]) < sizeof(meInbox) / sizeof(meInbox[0])) {
        CHECK(decodeHash(meInbox[i].Digest, out));
        return;
    }
    RdcubSha256(data, size, out);
}
#endif
#define main converterMain
#include "../bootconv/rdcuboot.c"
#undef main
#pragma comment(lib, "advapi32.lib")
#ifdef _WIN64
#include "bootnative_fixture.h"
#endif

static void put(unsigned char *bytes, unsigned offset, unsigned value)
{
    unsigned i;
    for (i = 0; i < 4; ++i) bytes[offset + i] = (unsigned char)(value >> (i * 8));
}

static void wideFixture(unsigned char *out, const char *text)
{
    while (*text) {
        *out = (unsigned char)*text++;
        out += 2;
    }
}

static void makeImage(unsigned char data[1024], unsigned subsystem, const char *name)
{
    memset(data, 0, 1024);
    put(data, 0, 0x5a4d);
    put(data, 60, 64);
    put(data, 64, 0x4550);
    put(data, 68, 0x1014c);
    put(data, 84, 0x010200e0);
    put(data, 88, 0x10b);
    put(data, 104, 0x1000);
    put(data, 108, 0x1000);
    put(data, 116, 0x400000);
    put(data, 120, 0x1000);
    put(data, 124, 0x200);
    put(data, 144, 0x2000);
    put(data, 148, 0x200);
    put(data, 156, subsystem);
    put(data, 180, 16);
    memcpy(data + 312, ".text", 5);
    put(data, 320, 1);
    put(data, 324, 0x1000);
    put(data, 328, 0x200);
    put(data, 332, 0x200);
    put(data, 348, 0x60000020);
    data[512] = 0xc3;
    if (!strcmp(name, "RDCUXHCI.SYS")) {
        wideFixture(data + 520, "\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Services\\usbstor");
        wideFixture(data + 700, "IoRegisterShutdownNotification");
    } else if (!strcmp(name, "RDCUHLPR.SYS")) wideFixture(data + 520, "\\Device\\RdcuHelper");
    data[1023] = (unsigned char)strlen(name);
}

static void hashString(const unsigned char *data, size_t n, char out[65])
{
    static const char digits[] = "0123456789abcdef";
    RDCUB_HASH hash;
    unsigned i;
    RdcubSha256(data, n, hash);
    for (i = 0; i < sizeof(hash); ++i) {
        out[2 * i] = digits[hash[i] >> 4];
        out[2 * i + 1] = digits[hash[i] & 15];
    }
    out[64] = 0;
}

static void makeSource(RDCUB_WINDOWS *w, int replace, unsigned family)
{
    char manifest[2048], sums[2048] = "";
    char path[RDCUB_PATH], relative[RDCUB_PATH], hash[65], *p;
    unsigned role;
    sprintf(manifest, "RDCU-SOURCES 1\r\n[%s]\r\n", family == RDCUB_NTX64 ? "X64" : "X86");
    for (role = 1; role <= RDCUB_WORKER; ++role) {
        unsigned char image[1024];
        const unsigned char *data = image;
        const char *leaf;
        size_t length = sizeof(image);
        if (role == RDCUB_MANIFEST || !RdcubSourcePath(family, role, path)) continue;
        leaf = strrchr(path, '/') + 1;
        switch (role) {
        case RDCUB_INF: data = (const unsigned char *)rdcInf; length = sizeof(rdcInf) - 1; break;
        case RDCUB_OEM: data = (const unsigned char *)rdcOem; length = sizeof(rdcOem) - 1; break;
        case RDCUB_CAT: data = generatedCatalog; length = sizeof(generatedCatalog); break;
        default: makeImage(image, role == RDCUB_FRONT || role == RDCUB_WORKER ? 3 : 1, leaf); break;
        }
        if (role == RDCUB_WORKER && changedPackage) image[sizeof(image) - 1] ^= 1;
#ifdef _WIN64
        if (family == RDCUB_NTX64) {
            switch (role) {
            case RDCUB_INF: data = (const unsigned char *)inf64; length = sizeof(inf64) - 1; break;
            case RDCUB_OEM: data = (const unsigned char *)oem64; length = sizeof(oem64) - 1; break;
            case RDCUB_CAT: data = generatedCatalog64; length = sizeof(generatedCatalog64); break;
            case RDCUB_XHC: image64(image); break;
            case RDCUB_WORKER:
                image64(image);
                fixture32(image + 156, 3);
                break;
            }
        }
#endif
        strcpy(relative, path);
        for (p = relative; *p; ++p) if (*p == '/') *p = '\\';
        CHECK(storeFile(w, relative, data, (DWORD)length, FILE_ATTRIBUTE_NORMAL, replace));
        if (role == RDCUB_FRONT) leaf = "LAUNCHER";
        if (role == RDCUB_WORKER) leaf = "WORKER";
        hashString(data, length, hash);
        sprintf(manifest + strlen(manifest), "file %s %s %s\r\n", leaf, hash, path);
        sprintf(sums + strlen(sums), "%s  %s\r\n", hash, path);
    }
    hashString((const unsigned char *)manifest, strlen(manifest), hash);
    sprintf(sums + strlen(sums), "%s  BOOT/CONVERT/SOURCES.TXT\r\n", hash);
    CHECK(storeFile(w, "BOOT\\CONVERT\\SOURCES.TXT", (const unsigned char *)manifest,
                    (DWORD)strlen(manifest), FILE_ATTRIBUTE_NORMAL, replace));
    CHECK(storeFile(w, "SHA256.TXT", (const unsigned char *)sums,
                    (DWORD)strlen(sums), FILE_ATTRIBUTE_NORMAL, replace));
}

static BOOL WINAPI fixtureSipHash(HANDLE h, LPDWORD size, BYTE *hash, DWORD flags)
{
    (void)h; (void)flags;
    if (*size != 20) return FALSE;
    memset(hash, 0xab, *size);
    return TRUE;
}

static void checkSip(const RDCUB_WINDOWS *w)
{
    static const unsigned char data[] = "test";
    RDCUB_INPUT input;
    SIP_CONTEXT sip;
    RDCUB_VIEW tag;
    unsigned char wide[82];
    unsigned i;

    memset(&input, 0, sizeof(input));
    strcpy(input.Path, "TEST.SYS");
    input.Size = sizeof(data);
    RdcubSha256(data, sizeof(data), input.Actual);
    CHECK(storeFile(w, input.Path, data, sizeof(data), FILE_ATTRIBUTE_NORMAL, 0));
    for (i = 0; i < 80; i += 4) {
        wide[i] = 'a'; wide[i + 1] = 0;
        wide[i + 2] = 'b'; wide[i + 3] = 0;
    }
    wide[80] = wide[81] = 0;
    tag.Data = wide;
    tag.Size = sizeof(wide);
    sip.Windows = w;
    sip.Hash = fixtureSipHash;
    CHECK(sipMember(&sip, &input, tag));
    wide[0] = 'c';
    CHECK(!sipMember(&sip, &input, tag));
}

static void checkTemplates(const char *root)
{
    RDCUB_VIEW view;
    RDCUB_SERVICE service;
    RDCUB_WINDOWS w;
    char value[128];
    const char *media = getenv("RDCUB_TEST_USBSTOR_DIR");
    static const char *const paths[] = {"w2k\\usbstor.inf", "xp\\usbstor.inf"};
    CONTROLLER_READ binding;
    unsigned i;
    memset(&service, 0, sizeof(service));
    memset(&w, 0, sizeof(w));
    if (readBlob(root, "TXTSETUP.OEM", RDCUB_MAX_IMAGE, &view)) {
        CHECK(nativeOem(&w, view, 0));
        releaseBlob(0, view);
    } else CHECK(0);
    if (readBlob(root, "RDCUXHCI.INF", RDCUB_MAX_IMAGE, &view)) {
        CHECK(infProof(&w, "INF/OEM catalog binding", view, "[Version]", "ClassGUID", NATIVE_USB_CLASS, value));
        CHECK(rdcTemplate(&w, view, "[Xhci.AddService]", "rdcuxhci", "%12%\\rdcuxhci.sys", "3", &service));
        CHECK(rdcTemplate(&w, view, "[XhciHlpr.AddService]", "rdcuhlpr", "%12%\\rdcuhlpr.sys", "0", &service));
        releaseBlob(0, view);
    } else CHECK(0);
    if (!media) return;
    for (i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        memset(&binding, 0, sizeof(binding));
        if (readBlob(media, paths[i], RDCUB_MAX_IMAGE, &view)) {
            CHECK(storageIds(&w, view, &binding, 0) && binding.Count == 3);
            releaseBlob(0, view);
        } else CHECK(0);
    }
}

static void checkHosted(const RDCUB_WINDOWS *w)
{
    RDCUB_WINDOWS hosted = *w;
    RDCUB_OBSERVATION observation;
    RDCUB_SOURCE source;
    HKEY key;
    const char *host = "SYSTEM\\ControlSet001\\Services\\WDMHOST";
    const char *provider = "SYSTEM\\ControlSet001\\Services\\rdcuboot";

    hosted.Family = RDCUB_NT4;
    memset(&source, 0, sizeof(source));
    memset(&observation, 0, sizeof(observation));
    observation.SelectKnown = observation.Current = observation.Default = 1;
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, host, 0, 0, 0, 0, 0, &key, 0) == 0);
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, provider, 0, 0, 0, 0, 0, &key, 0) == 0);
    observeHosted(&hosted, &observation, &source);
    CHECK(observation.Foreign);
    observation.Foreign = 0;
    hosted.Committed = 1;
    observeHosted(&hosted, &observation, &source);
    CHECK(!observation.Foreign);
    CHECK(!fakeDeleteKey(HKEY_LOCAL_MACHINE, provider));
    CHECK(!fakeDeleteKey(HKEY_LOCAL_MACHINE, host));
}

static void fixtureDir(const RDCUB_WINDOWS *w, const char *relative)
{
    char path[MAX_PATH];
    CHECK(installedPath(w, relative, path) && CreateDirectoryA(path, 0));
}

static int invokeRaw(const char *options)
{
    if (!strncmp(options, "/restore", 8)) sprintf(command, "RDCUBOOT.EXE %s", options);
    else sprintf(command, "RDCUBOOT.EXE /source:\"%s\" %s", package, options);
    replyText[0] = 0;
    converterMain();
    return exitCode;
}

static int invoke(const char *options)
{
    int result = invokeRaw(options);
    if (result == RDCUB_RECOVERY || result == RDCUB_ROLLED_BACK)
        printf("FAIL %s: transaction exited %d\n", options, result);
    return result;
}

static void setNumber(HKEY key, const char *name, DWORD value)
{
    CHECK(fakeSet(key, name, 0, REG_DWORD, (const BYTE *)&value, sizeof(value)) == ERROR_SUCCESS);
}

static HKEY installedRdc(const RDCUB_WINDOWS *w, const RDCUB_WINDOWS *packageRoot)
{
    static const char ownInf[] =
        "[Version]\r\nClassGUID=" NATIVE_USB_CLASS "\r\nProvider=%Provider%\r\n"
        "[Xhci.AddService]\r\nServiceBinary=%12%\\rdcuxhci.sys\r\n"
        "[Strings]\r\nProvider=\"Retro Driver Consortium\"\r\n";
    static const char *const names[] = {"rdcuxhci", "rdcuhlpr"};
    char path[MAX_PATH], from[MAX_PATH], relative[RDCUB_PATH];
    char keyPath[RDCUB_PATH], image[RDCUB_PATH];
    HKEY key = 0, controller = 0;
    RDCUB_STATE text;
    unsigned i;
    CHECK(storeFile(w, "INF\\OEM1.INF", (const unsigned char *)ownInf, sizeof(ownInf) - 1,
                    FILE_ATTRIBUTE_ARCHIVE, 0));
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Control\\Class\\" NATIVE_USB_CLASS "\\0000",
                     0, 0, 0, 0, 0, &key, 0) == 0);
    nativeText(&text, "OEM1.INF");
    CHECK(fakeSet(key, "InfPath", 0, text.Type, text.Bytes, text.Size) == 0);
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        sprintf(keyPath, "SYSTEM\\ControlSet001\\Services\\%s", names[i]);
        CHECK(fakeCreate(HKEY_LOCAL_MACHINE, keyPath, 0, 0, 0, 0, 0, &key, 0) == 0);
        setNumber(key, "Type", 1);
        setNumber(key, "Start", i ? 0 : 3);
        sprintf(image, "System32\\DRIVERS\\%s.sys", names[i]);
        nativeText(&text, image);
        CHECK(fakeSet(key, "ImagePath", 0, text.Type, text.Bytes, text.Size) == 0);
        sprintf(relative, "BOOT\\SETUP-NT\\X86\\%s.sys", names[i]);
        CHECK(installedPath(packageRoot, relative, from) && installedPath(w, image, path) &&
              CopyFileA(from, path, TRUE) && SetFileAttributesA(path, FILE_ATTRIBUTE_ARCHIVE));
        if (!i) controller = key;
    }
    return controller;
}

static int removeFixture(const char *root)
{
    WIN32_FIND_DATAA entry;
    char path[MAX_PATH];
    HANDLE search;
    int ok = 1;
    if (strlen(root) + 3 >= sizeof(path)) return 0;
    sprintf(path, "%s\\*", root);
    search = FindFirstFileA(path, &entry);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(entry.cFileName, ".") || !strcmp(entry.cFileName, "..")) continue;
            if (strlen(root) + strlen(entry.cFileName) + 2 > sizeof(path) ||
                (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                ok = 0;
                break;
            }
            sprintf(path, "%s\\%s", root, entry.cFileName);
            if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok = removeFixture(path);
            else ok = DeleteFileA(path);
        } while (ok && FindNextFileA(search, &entry));
        if (ok && GetLastError() != ERROR_NO_MORE_FILES) ok = 0;
        FindClose(search);
    } else if (GetLastError() != ERROR_FILE_NOT_FOUND) return 0;
    return RemoveDirectoryA(root) && ok;
}

#ifdef RDCUB_FRONT_W9X
static void regTextFixture9x(const char *key, const char *name, const char *text)
{
    HKEY entry;
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, key, 0, 0, 0, 0, 0, &entry, 0) == 0);
    CHECK(fakeSet(entry, name, 0, REG_SZ, (const BYTE *)text, (DWORD)strlen(text) + 1) == 0);
}

static void ownImageFixture9x(unsigned char image[256])
{
    static const char resident[] = "\010RDCUMSBV\0\0\0";
    static const char nonresident[] = "\001X\0\0\015_RDCUMSBV_DDB\001\0\0";
    memset(image, 0, 256);
    image[0] = 'M'; image[1] = 'Z'; image[60] = 64;
    image[64] = 'L'; image[65] = 'E'; image[72] = 2; image[74] = 4;
    put(image, 64 + 0x58, 0x90);
    put(image, 64 + 0x5c, 0x90 + sizeof(resident) - 1);
    put(image, 64 + 0x88, 220);
    put(image, 64 + 0x8c, sizeof(nonresident) - 1);
    memcpy(image + 64 + 0x90, resident, sizeof(resident) - 1);
    memcpy(image + 220, nonresident, sizeof(nonresident) - 1);
    memcpy(image + 242, "unknown edge", sizeof("unknown edge"));
}

static void makeSource9x(RDCUB_WINDOWS *src, const unsigned char image[256],
                         const unsigned char *driver, size_t size)
{
    static const char *const paths[] = {
        "BOOT/W9X/RDCUMSBV.VXD", "BOOT/W9X/RDCUMSBV.INF", "BOOT/W9X/SETUP.EXE"
    };
    static const unsigned char inf[] = "[Version]\r\nSignature=\"$CHICAGO$\"\r\n";
    char manifest[600] = "RDCU-SOURCES 1\r\n[W9X]\r\n", sums[600] = "";
    char relative[RDCUB_PATH], hash[65], *p;
    unsigned char setup[1024];
    const unsigned char *data[] = {image, inf, setup};
    const size_t sizes[] = {256, sizeof(inf) - 1, sizeof(setup)};
    unsigned i;
    makeImage(setup, 3, "SETUP.EXE");
    fixtureDir(src, "BOOT\\CONVERT");
    for (i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        strcpy(relative, paths[i]);
        for (p = relative; *p; ++p) if (*p == '/') *p = '\\';
        CHECK(storeFile(src, relative, data[i], (DWORD)sizes[i], FILE_ATTRIBUTE_NORMAL, i == 0));
        hashString(data[i], sizes[i], hash);
        sprintf(manifest + strlen(manifest), "file %s %s %s\r\n",
                strrchr(paths[i], '/') + 1, hash, paths[i]);
        sprintf(sums + strlen(sums), "%s  %s\r\n", hash, paths[i]);
    }
    hashString((const unsigned char *)manifest, strlen(manifest), hash);
    sprintf(sums + strlen(sums), "%s  BOOT/CONVERT/SOURCES.TXT\r\n", hash);
    fixtureDir(src, "98-me");
    CHECK(storeFile(src, "98-me\\RDCUEHCI.SYS", driver, (DWORD)size, FILE_ATTRIBUTE_NORMAL, 0));
    hashString(driver, size, hash);
    sprintf(sums + strlen(sums), "%s  98-me/RDCUEHCI.SYS\r\n", hash);
    CHECK(storeFile(src, "BOOT\\CONVERT\\SOURCES.TXT", (const BYTE *)manifest,
                    (DWORD)strlen(manifest), FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(storeFile(src, "SHA256.TXT", (const BYTE *)sums,
                    (DWORD)strlen(sums), FILE_ATTRIBUTE_NORMAL, 0));
}

static const char *const fdInstalled9x[FD_RECEIPT] = {
    "SYSTEM32\\DRIVERS\\RDCUMSC.SYS", "SYSTEM\\IOSUBSYS\\RDCUMSIO.PDR",
    "INF\\OTHER\\AppliedSys.INF", "INF\\AppliedPdr.INF"
};

static void makeFdReceipt9x(char receipt[512], const RDCUB_VIEW files[FD_RECEIPT],
                            unsigned bridge, unsigned handoff)
{
    unsigned i;
    char hash[65];
    sprintf(receipt, "RDCU9XFD 1\r\nFD 09cf75a538db81301bbc908b9a1d222f899e5c59\r\n"
                     "BRIDGE %u\r\nHANDOFF %u\r\n", bridge, handoff);
    for (i = 0; i < FD_RECEIPT; ++i) {
        hashString(files[i].Data, files[i].Size, hash);
        sprintf(receipt + strlen(receipt), "%s %s\r\n", fdNames9x[i], hash);
    }
}

static void stageFdFixture9x(const RDCUB_WINDOWS *w, RDCUB_WINDOWS *src,
                             const RDCUB_VIEW files[FD_RECEIPT], RDCUB_VIEW receipt,
                             const char *original, int replaceFiles, unsigned omit)
{
    char sums[1400], path[RDCUB_PATH], hash[65];
    unsigned i;
    strcpy(sums, original);
    for (i = 0; i < FD_FILES; ++i) {
        RDCUB_VIEW view = i == FD_RECEIPT ? receipt : files[i];
        sprintf(path, "98-me\\%s", fdNames9x[i]);
        CHECK(storeFile(src, path, view.Data, (DWORD)view.Size,
                        FILE_ATTRIBUTE_NORMAL, replaceFiles));
        if (i < FD_RECEIPT)
            CHECK(storeFile(w, fdInstalled9x[i], view.Data, (DWORD)view.Size,
                            FILE_ATTRIBUTE_NORMAL, replaceFiles || i <= FD_PDR));
        hashString(view.Data, view.Size, hash);
        if (i != omit)
            sprintf(sums + strlen(sums), "%s  98-me/%s\r\n", hash, fdNames9x[i]);
    }
    CHECK(storeFile(src, "SHA256.TXT", (const BYTE *)sums,
                    (DWORD)strlen(sums), FILE_ATTRIBUTE_NORMAL, 1));
}

static void checkFd9x(RDCUB_WINDOWS *w, RDCUB_WINDOWS *src)
{
    unsigned char sys[64] = "prefixRDCU9XFD", pdr[64];
    unsigned char *desc = sys + 6;
    static const unsigned char sysInf[] = "[RdcuMsc]\r\n";
    static const unsigned char pdrInf[] = "[Child]\r\n";
    RDCUB_VIEW files[FD_RECEIPT], receipt, sums;
    RDCUB_OBSERVATION obs;
    RDCUB_SOURCE source;
    OPTIONS options;
    char line[512], saved[512], original[600], path[RDCUB_PATH], *token;
    char keys9x[2][RDCUB_PATH];
    HKEY enumKey;
    unsigned i, j, proof;
    int ok;
    static const struct {
        unsigned Key;
        const char *Name, *Value;
    } bindings[] = {
        { 0, "DevLoader", "*NTKERN" }, { 0, "NTMPDriver", "RDCUMSC.SYS" },
        { 0, "InfSection", "RdcuMsc" }, { 0, "InfPath", "AppliedSys.INF" },
        { 1, "DevLoader", "*IOS" }, { 1, "PortDriver", "RDCUMSIO.PDR" },
        { 1, "PreloadDrivers", "" }, { 1, "InfSection", "Child" },
        { 1, "InfPath", "INF\\AppliedPdr.INF" }
    };
    static const char *const enumIds[] = { fdUsb9x, fdUnit9x };
    static const char *const filters[] = { "UpperFilters", "LowerFilters" };

    desc[8] = 28;
    desc[12] = desc[16] = 1;
    memcpy(pdr, sys, sizeof(sys));
    pdr[6 + 16] = 2;
    files[FD_SYS].Data = sys; files[FD_SYS].Size = sizeof(sys);
    files[FD_PDR].Data = pdr; files[FD_PDR].Size = sizeof(pdr);
    files[FD_SYS_INF].Data = sysInf; files[FD_SYS_INF].Size = sizeof(sysInf) - 1;
    files[FD_PDR_INF].Data = pdrInf; files[FD_PDR_INF].Size = sizeof(pdrInf) - 1;
    receipt.Data = (const unsigned char *)line;
    makeFdReceipt9x(line, files, 0, 0);
    receipt.Size = strlen(line);
    CHECK(fdProof9x(files, receipt, &proof) && !proof);

    desc[0] = 'x';
    makeFdReceipt9x(line, files, 0, 0);
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    desc[0] = 'R';
    memcpy(sys + 34, desc, 28);
    makeFdReceipt9x(line, files, 0, 0);
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    memset(sys + 34, 0, 28);
    memcpy(sys + 56, desc, 8);
    makeFdReceipt9x(line, files, 0, 0);
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    memset(sys + 56, 0, 8);
    files[FD_SYS].Size = 33;
    makeFdReceipt9x(line, files, 0, 0);
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    files[FD_SYS].Size = sizeof(sys);
    for (i = 8; i <= 24; i += 4) {
        unsigned char old = desc[i];
        desc[i] = 2;
        makeFdReceipt9x(line, files, 0, 0);
        CHECK(!fdProof9x(files, receipt, &proof) && !proof);
        desc[i] = old;
    }
    pdr[6 + 16] = 1;
    makeFdReceipt9x(line, files, 0, 0);
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    pdr[6 + 16] = 2;
    pdr[6 + 20] = 1;
    makeFdReceipt9x(line, files, 0, 0);
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    pdr[6 + 20] = 0;
    pdr[6 + 24] = 1;
    makeFdReceipt9x(line, files, 0, 0);
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    pdr[6 + 24] = 0;
    makeFdReceipt9x(line, files, 0, 0);
    strcpy(saved, line);
    for (i = 0; i < 7; ++i) {
        strcpy(line, saved);
        switch (i) {
        case 0: line[8] = '\t'; break;
        case 1: line[9] = '2'; break;
        case 2: line[10] = '\n'; break;
        case 3: strstr(line, "\r\nFD ")[7] = 'C'; break;
        case 4: strstr(line, "BRIDGE 0")[7] = '1'; break;
        case 5: strstr(line, "HANDOFF 0")[8] = '2'; break;
        case 6: strstr(line, "RDCUMSIO.INF")[0] = 0; break;
        }
        CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    }
    strcpy(line, saved);
    --receipt.Size;
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    receipt.Size += 2;
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    --receipt.Size;
    token = strstr(line, "RDCUMSC.SYS ") + sizeof("RDCUMSC.SYS ") - 1;
    *token = *token == '0' ? '1' : '0';
    CHECK(!fdProof9x(files, receipt, &proof) && !proof);
    desc[20] = pdr[6 + 20] = 1;
    makeFdReceipt9x(line, files, 1, 0);
    CHECK(fdProof9x(files, receipt, &proof) && proof == RDCUB_BRIDGE);
    desc[20] = pdr[6 + 20] = 0;
    desc[24] = pdr[6 + 24] = 1;
    makeFdReceipt9x(line, files, 0, 1);
    CHECK(fdProof9x(files, receipt, &proof) && proof == RDCUB_HANDOFF);
    desc[24] = pdr[6 + 24] = 0;
    makeFdReceipt9x(line, files, 0, 0);

    ok = openSource(w, "SHA256.TXT", &sums);
    CHECK(ok);
    if (!ok) return;
    ok = sums.Size < sizeof(original);
    CHECK(ok);
    if (!ok) {
        releaseBlob(0, sums);
        return;
    }
    memcpy(original, sums.Data, sums.Size);
    original[sums.Size] = 0;
    releaseBlob(0, sums);
    stageFdFixture9x(w, src, files, receipt, original, 0, FD_FILES);
    CHECK(fdPackage9x(w, fdInstalled9x[FD_SYS_INF], fdInstalled9x[FD_PDR_INF], &proof) && !proof);

    CHECK(enumPath9x(fdUsb9x, path));
    regTextFixture9x(path, "CompatibleIDs", "USB\\Class_08&SubClass_06&Prot_50");
    regTextFixture9x(path, "Driver", "USB\\0001");
    CHECK(enumPath9x(fdUnit9x, path));
    regTextFixture9x(path, "HardwareID", "RDCUMS\\GenDisk");
    regTextFixture9x(path, "Driver", "DiskDrive\\0000");
    CHECK(enumPath9x(fdOtherUnit9x, path));
    regTextFixture9x(path, "HardwareID", "RDCUMS\\GenDisk");
    regTextFixture9x(path, "Driver", "DiskDrive\\0000");
    CHECK(enumPath9x("USB\\ROOT_HUB\\FIXTURE", path));
    regTextFixture9x(path, "HardwareID", "USB\\ROOT_HUB");
    CHECK(driverKey9x("USB\\0001", keys9x[0]));
    CHECK(driverKey9x("DiskDrive\\0000", keys9x[1]));
    for (i = 0; i < sizeof(bindings) / sizeof(bindings[0]); ++i)
        regTextFixture9x(keys9x[bindings[i].Key], bindings[i].Name, bindings[i].Value);

    ok = RdcubWindowsSources(w, 0, &source);
    CHECK(ok);
    if (!ok) return;
    cfgController = cfgFd = 1;
    memset(&obs, 0, sizeof(obs));
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(!(source.Proof & (RDCUB_BRIDGE | RDCUB_HANDOFF)));
    CHECK((w->W9xMissing & (RDCUB9X_BRIDGE | RDCUB9X_HANDOFF |
                           RDCUB9X_FD_RECEIPT | RDCUB9X_IOS)) ==
          (RDCUB9X_BRIDGE | RDCUB9X_HANDOFF));
    memset(&options, 0, sizeof(options));
    options.List = 1;
    strcpy(options.Controller, "00:04.0");
    replyText[0] = 0;
    CHECK(execute(w, &options) == RDCUB_REFUSED);
    CHECK(strstr(replyText, "The installed USB storage drivers do not support starting Windows from USB."));
    CHECK(strstr(replyText, "The installed USB storage drivers do not support handing the USB boot disk back to the firmware."));

    desc[20] = desc[24] = pdr[6 + 20] = pdr[6 + 24] = 1;
    makeFdReceipt9x(line, files, 1, 1);
    CHECK(fdProof9x(files, receipt, &proof) && proof == (RDCUB_BRIDGE | RDCUB_HANDOFF));
    stageFdFixture9x(w, src, files, receipt, original, 1, FD_FILES);
    observe9x(w, &obs, &source, "00:04.0");
    CHECK((source.Proof & (RDCUB_BRIDGE | RDCUB_HANDOFF)) == RDCUB_BRIDGE);
    CHECK(w->W9xMissing & RDCUB9X_WINDOWS_HANDOFF);

    for (i = 0; i < sizeof(bindings) / sizeof(bindings[0]); ++i) {
        const char *key = keys9x[bindings[i].Key];
        regTextFixture9x(key, bindings[i].Name, "wrong");
        observe9x(w, &obs, &source, "00:04.0");
        CHECK(!(source.Proof & (RDCUB_BRIDGE | RDCUB_HANDOFF)) &&
              (w->W9xMissing & (RDCUB9X_IOS | RDCUB9X_FD_RECEIPT)) == RDCUB9X_IOS);
        regTextFixture9x(key, bindings[i].Name, bindings[i].Value);
    }

    for (i = 0; i < sizeof(enumIds) / sizeof(enumIds[0]); ++i) {
        CHECK(enumPath9x(enumIds[i], path));
        for (j = 0; j < sizeof(filters) / sizeof(filters[0]); ++j) {
            regTextFixture9x(path, filters[j], "Foreign");
            observe9x(w, &obs, &source, "00:04.0");
            CHECK(!(source.Proof & (RDCUB_BRIDGE | RDCUB_HANDOFF)) &&
                  (w->W9xMissing & (RDCUB9X_IOS | RDCUB9X_FD_RECEIPT |
                                   RDCUB9X_STORAGE_ROUTE)) == RDCUB9X_STORAGE_ROUTE);
            if (fakeOpen(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &enumKey) == 0)
                CHECK(fakeDeleteValue(enumKey, filters[j]) == 0);
            else
                CHECK(0);
        }
    }

    cfgFdUnrelated = 1;
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(!(source.Proof & RDCUB_BRIDGE) &&
          (w->W9xMissing & (RDCUB9X_IOS | RDCUB9X_FD_RECEIPT |
                           RDCUB9X_STORAGE_ROUTE)) == RDCUB9X_STORAGE_ROUTE);
    replyText[0] = 0;
    CHECK(execute(w, &options) == RDCUB_REFUSED);
    CHECK(strstr(replyText, "Setup could not verify that the USB boot disk is connected to the selected controller and has no extra storage drivers."));
    CHECK(!strstr(replyText, "Setup could not verify the installed RDC USB storage drivers and their device bindings."));
    cfgFdUnrelated = 0;

    cfgFdMultiple = 1;
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(!(source.Proof & RDCUB_BRIDGE) &&
          (w->W9xMissing & (RDCUB9X_STORAGE_MULTIPLE | RDCUB9X_IOS | RDCUB9X_FD_RECEIPT)) ==
          RDCUB9X_STORAGE_MULTIPLE);
    cfgFdMultiple = 0;

    regTextFixture9x(keys9x[1], "InfPath", fdInstalled9x[FD_SYS_INF]);
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(!(source.Proof & RDCUB_BRIDGE) && (w->W9xMissing & RDCUB9X_IOS));
    regTextFixture9x(keys9x[1], "InfPath", "INF\\AppliedPdr.INF");
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(source.Proof & RDCUB_BRIDGE);

    for (i = FD_SYS; i <= FD_PDR; ++i) {
        CHECK(storeFile(w, fdInstalled9x[i], sysInf, sizeof(sysInf) - 1,
                        FILE_ATTRIBUTE_NORMAL, 1));
        observe9x(w, &obs, &source, "00:04.0");
        CHECK(!(source.Proof & RDCUB_BRIDGE) && (w->W9xMissing & RDCUB9X_FD_RECEIPT));
        CHECK(storeFile(w, fdInstalled9x[i], files[i].Data, (DWORD)files[i].Size,
                        FILE_ATTRIBUTE_NORMAL, 1));
    }

    stageFdFixture9x(w, src, files, receipt, original, 1, FD_PDR);
    CHECK(!fdPackage9x(w, fdInstalled9x[FD_SYS_INF], fdInstalled9x[FD_PDR_INF], &proof) && !proof);
    stageFdFixture9x(w, src, files, receipt, original, 1, FD_FILES);
    CHECK(fdPackage9x(w, fdInstalled9x[FD_SYS_INF], fdInstalled9x[FD_PDR_INF], &proof) &&
          proof == (RDCUB_BRIDGE | RDCUB_HANDOFF));

    CHECK(storeFile(w, "INF\\AppliedSys.INF", sysInf, sizeof(sysInf) - 1,
                    FILE_ATTRIBUTE_NORMAL, 0));
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(!(source.Proof & (RDCUB_BRIDGE | RDCUB_HANDOFF)) &&
          (w->W9xMissing & RDCUB9X_IOS));
    CHECK(installedPath(w, "INF\\AppliedSys.INF", path) && DeleteFileA(path));

    CHECK(storeFile(w, fdInstalled9x[FD_PDR_INF], sysInf, sizeof(sysInf) - 1,
                    FILE_ATTRIBUTE_NORMAL, 1));
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(!(source.Proof & (RDCUB_BRIDGE | RDCUB_HANDOFF)) &&
          (w->W9xMissing & RDCUB9X_FD_RECEIPT));
    CHECK(storeFile(w, fdInstalled9x[FD_PDR_INF], pdrInf, sizeof(pdrInf) - 1,
                    FILE_ATTRIBUTE_NORMAL, 1));
    CHECK(installedPath(src, "98-me\\RDCUMSBT.TXT", path) && DeleteFileA(path));
    observe9x(w, &obs, &source, "00:04.0");
    CHECK(!(source.Proof & (RDCUB_BRIDGE | RDCUB_HANDOFF)) &&
          (w->W9xMissing & (RDCUB9X_IOS | RDCUB9X_FD_RECEIPT |
                           RDCUB9X_STORAGE_ROUTE)) == RDCUB9X_FD_RECEIPT);
    CHECK(storeFile(src, "98-me\\RDCUMSBT.TXT", sysInf, sizeof(sysInf) - 1,
                    FILE_ATTRIBUTE_NORMAL, 1));
    CHECK(!fdPackage9x(w, fdInstalled9x[FD_SYS_INF], fdInstalled9x[FD_PDR_INF], &proof) && !proof);
    cfgController = cfgFd = 0;
}

static void check9xPredicates(RDCUB_WINDOWS *w)
{
    static W9X_DEVICES_READ read;
    static const unsigned char ini[] = "[386Enh]\r\n";
    static const unsigned char alias[] =
        "[386Enh] ; comment\r\n device = \"C:\\WINDOWS\\SYSTEM\\RDCUMSBV.VXD\"\r\n";
    static const unsigned char duplicate[] =
        "[386Enh]\r\ndevice=rdcumsbv.vxd\r\ndevice=SYSTEM\\RDCUMSBV.VXD\r\n";
    static const unsigned char one[] = "[386Enh]\r\ndevice=RDCUMSBV.VXD\r\n";
    static const unsigned char driver[] = "driver";
    static const unsigned char inf[] =
        "[Version]\r\nSignature=\"$CHICAGO$\"\r\nProvider=%Provider%\r\n"
        "[Ehci.Dev]\r\nAddReg=Ehci.AddReg\r\n"
        "[Ehci.AddReg]\r\nHKR,,NTMPDriver,,rdcuehci.sys\r\n"
        "[Strings]\r\nProvider=\"Retro Driver Consortium\"\r\n";

    RDCUB_WINDOWS src = *w;
    RDCUB_OBSERVATION obs;
    RDCUB_STATE state;
    RDCUB_SOURCE source;
    RDCUB_INPUT *v = &source.Input[0];
    unsigned char image[256];
    int foreign;
    char path[ENUM9X_PATH], installed[MAX_PATH];
    unsigned bus, device, function, i;
    static const unsigned altered[] = {64, 72, 74, 64 + 0x74, 209, 225, 242};
    static unsigned char largeIni[RDCUB_DATA + 1];
    static RDCUB_JOURNAL journal, mirror;
    HANDLE locked;

    memset(&state, 0, sizeof(state));
    memcpy(state.Bytes, alias, sizeof(alias) - 1);
    state.Size = sizeof(alias) - 1;
    CHECK(Rdcub9xIniLoads(&state, 0, &foreign) == 0 && foreign);
    memcpy(state.Bytes, duplicate, sizeof(duplicate) - 1);
    state.Size = sizeof(duplicate) - 1;
    CHECK(Rdcub9xIniLoads(&state, 1, &foreign) == 2 && !foreign &&
          state.Size == sizeof(duplicate) - 1);
    memcpy(state.Bytes, one, sizeof(one) - 1);
    state.Size = sizeof(one) - 1;
    CHECK(Rdcub9xIniLoads(&state, 1, &foreign) == 1 && !foreign &&
          state.Size == sizeof(ini) - 1 && !memcmp(state.Bytes, ini, state.Size));
    CHECK(pciLocation9x(controller9x, &bus, &device, &function) &&
          !bus && device == 4 && !function);
    CHECK(pciLocation9x("PCI\\V\\BUS_01&DEV_04&FUNC_00", &bus, &device, &function) &&
          bus == 1 && device == 4 && !function);
    CHECK(!pciLocation9x("PCI\\V\\BUS_00&DEV_04&FUNC_08", &bus, &device, &function));
    CHECK(!pciLocation9x("PCI\\V\\BUS_00&DEV_04&FUNC_0", &bus, &device, &function));

    strcpy(src.Windows, w->Source);
    fixtureDir(w, "INF");
    fixtureDir(w, "INF\\OTHER");
    fixtureDir(w, "SYSTEM32");
    fixtureDir(w, "SYSTEM32\\DRIVERS");
    fixtureDir(w, "SYSTEM\\IOSUBSYS");
    CHECK(CreateDirectoryA(src.Windows, 0));
    fixtureDir(&src, "BOOT");
    fixtureDir(&src, "BOOT\\W9X");
    ownImageFixture9x(image);
    memset(&source, 0, sizeof(source));
    source.Count = 1;
    source.Proof = RDCUB_VERIFIED;
    v->Role = RDCUB_VXD;
    strcpy(v->Path, "BOOT/W9X/RDCUMSBV.VXD");
    v->Size = sizeof(image);
    RdcubSha256(image, sizeof(image), v->Actual);
    memcpy(v->Expected, v->Actual, sizeof(v->Expected));
    CHECK(storeFile(&src, "BOOT\\W9X\\RDCUMSBV.VXD", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(storeFile(w, "SYSTEM.INI", ini, sizeof(ini) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    memset(&obs, 0, sizeof(obs));
    observe9xStatic(w, &obs, &source);
    CHECK(obs.StaticLoadKnown && !obs.ForeignStaticLoad && (source.Proof & RDCUB_OWN_BUILD));
    source.Proof = RDCUB_VERIFIED;
    w->W9xMissing = 0;
    CHECK(storeFile(w, "SYSTEM.INI", one, sizeof(one) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    observe9xStatic(w, &obs, &source);
    CHECK(!obs.ForeignStaticLoad && !obs.OwnedIniLoad && !(source.Proof & RDCUB_OWN_BUILD));
    CHECK(w->W9xMissing == RDCUB9X_OWN);
    image[255] = 1;
    CHECK(storeFile(w, "SYSTEM\\RDCUMSBV.VXD", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));
    w->W9xMissing = 0;
    observe9xStatic(w, &obs, &source);
    CHECK(w->W9xMissing == RDCUB9X_OWN && !(source.Proof & RDCUB_OWN_BUILD));
    image[255] = 0;
    CHECK(storeFile(w, "SYSTEM\\RDCUMSBV.VXD", image, sizeof(image) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    w->W9xMissing = 0;
    observe9xStatic(w, &obs, &source);
    CHECK(w->W9xMissing == RDCUB9X_OWN && !(source.Proof & RDCUB_OWN_BUILD));
    CHECK(storeFile(w, "SYSTEM\\RDCUMSBV.VXD", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
    observe9xStatic(w, &obs, &source);
    CHECK(!obs.ForeignStaticLoad && obs.OwnedIniLoad == 1 && (source.Proof & RDCUB_OWN_BUILD));
    {
        HKEY key;
        static const BYTE start = 0;
        regTextFixture9x(RDCUB_MSBV_KEY, "StaticVxD", "RDCUMSBV.VXD");
        CHECK(fakeOpen(HKEY_LOCAL_MACHINE, RDCUB_MSBV_KEY, 0, 0, &key) == 0);
        CHECK(fakeSet(key, "Start", 0, REG_BINARY, &start, sizeof(start)) == 0);
        observe9xStatic(w, &obs, &source);
        CHECK(obs.ForeignStaticLoad);
        CHECK(storeFile(w, "SYSTEM.INI", ini, sizeof(ini) - 1, FILE_ATTRIBUTE_NORMAL, 1));
        observe9xStatic(w, &obs, &source);
        CHECK(obs.StaticLoadKnown && !obs.ForeignStaticLoad && !obs.OwnedIniLoad);
        CHECK(fakeDeleteValue(key, "StaticVxD") == 0);
        CHECK(fakeDeleteValue(key, "Start") == 0);
        CHECK(fakeDeleteKey(HKEY_LOCAL_MACHINE, RDCUB_MSBV_KEY) == 0);
    }
    for (i = 0; i < sizeof(altered) / sizeof(altered[0]); ++i) {
        image[altered[i]] ^= 2;
        CHECK(storeFile(&src, "BOOT\\W9X\\RDCUMSBV.VXD", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
        CHECK(!ownPackage9x(w, &source));
        RdcubSha256(image, sizeof(image), v->Actual);
        memcpy(v->Expected, v->Actual, sizeof(v->Expected));
        CHECK(!ownPackage9x(w, &source));
        image[altered[i]] ^= 2;
    }
    {
        static const char residentDdb[] = "\010RDCUMSBV\0\0\015_RDCUMSBV_DDB\001\0\0";
        static const char extraName[] = "\001X\0\0\015_RDCUMSBV_DDB\001\0\001Y\002\0\0";
        static const char description[] = "\001X\0\0\0";
        for (i = 0; i < 3; ++i) {
            ownImageFixture9x(image);
            memcpy(image + 16, "unknown edge", sizeof("unknown edge"));
            if (i == 0) {
                put(image, 64 + 0x5c, 0x90 + sizeof(residentDdb) - 1);
                memcpy(image + 208, residentDdb, sizeof(residentDdb) - 1);
                put(image, 64 + 0x88, 236);
                put(image, 64 + 0x8c, sizeof(description) - 1);
                memcpy(image + 236, description, sizeof(description) - 1);
            } else if (i == 1) {
                put(image, 64 + 0x8c, sizeof(extraName) - 1);
                memcpy(image + 220, extraName, sizeof(extraName) - 1);
            } else {
                put(image, 64 + 0x8c, get32(image + 64 + 0x8c) - 1);
            }
            CHECK(storeFile(&src, "BOOT\\W9X\\RDCUMSBV.VXD", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
            RdcubSha256(image, sizeof(image), v->Actual);
            memcpy(v->Expected, v->Actual, sizeof(v->Expected));
            CHECK(!ownPackage9x(w, &source));
        }
        ownImageFixture9x(image);
    }
    memset(largeIni, ' ', sizeof(largeIni));
    CHECK(storeFile(w, "SYSTEM.INI", largeIni, sizeof(largeIni), FILE_ATTRIBUTE_NORMAL, 1));
    w->W9xMissing = 0;
    observe9xStatic(w, &obs, 0);
    CHECK(w->W9xMissing == (RDCUB9X_PACKAGE | RDCUB9X_INI_SIZE));
    CHECK(storeFile(w, "SYSTEM.INI", ini, sizeof(ini) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    w->W9xMissing = 0;
    observe9xStatic(w, &obs, 0);
    CHECK(w->W9xMissing == (RDCUB9X_PACKAGE | RDCUB9X_OWN));

    read.Win = w;
    read.Count = 0;
    CHECK(observeNusb9x(w, &read));
    CHECK(storeFile(w, "SYSTEM32\\DRIVERS\\USBPORT.SYS", driver, sizeof(driver), FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(!observeNusb9x(w, &read));
    w->Os = RDCUB_OS_ME;
    CHECK(!observeNusb9x(w, &read));
    CHECK(installedPath(w, "SYSTEM32\\DRIVERS\\USBPORT.SYS", path) && DeleteFileA(path));
    for (i = 0; i < sizeof(meInbox) / sizeof(meInbox[0]); ++i) {
        unsigned char bytes[2] = {'M', (unsigned char)i};
        CHECK(storeFile(w, meInbox[i].Name, bytes, sizeof(bytes), FILE_ATTRIBUTE_NORMAL, 0));
    }
    CHECK(storeFile(w, "INF\\USBSTOR.INF", inf, sizeof(inf) - 1, FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(observeNusb9x(w, &read));
    CHECK(storeFile(w, "INF\\OTHER\\RENAMED.INF", renamedNusbInf,
                    sizeof(renamedNusbInf) - 1, FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(installedPath(w, "INF\\OTHER\\RENAMED.INF", installed));
    CHECK(!observeNusb9x(w, &read) && DeleteFileA(installed));
    CHECK(observeNusb9x(w, &read));
    CHECK(storeFile(w, "INF\\OTHER\\USB2.INF", inf, sizeof(inf) - 1, FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(installedPath(w, "INF\\OTHER\\USB2.INF", installed));
    CHECK(!observeNusb9x(w, &read) && DeleteFileA(installed));
    CHECK(installedPath(w, "INF\\USBSTOR.INF", installed));
    locked = CreateFileA(installed, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    CHECK(locked != INVALID_HANDLE_VALUE);
    w->W9xMissing = 0;
    CHECK(!observeNusb9x(w, &read) && w->W9xMissing == RDCUB9X_NUSB_INF);
    CHECK(CloseHandle(locked));
    w->W9xMissing = 0;
    CHECK(observeNusb9x(w, &read) && !w->W9xMissing && DeleteFileA(installed));
    for (i = 0; i < sizeof(meInbox) / sizeof(meInbox[0]); ++i)
        CHECK(installedPath(w, meInbox[i].Name, installed) && DeleteFileA(installed));
    w->Os = RDCUB_OS_98SE;

    CHECK(enumPath9x(controller9x, path));
    regTextFixture9x(path, "CompatibleIDs", "PCI\\VEN_1234&DEV_5678,PCI\\CC_0C0320");
    regTextFixture9x(path, "Driver", "USB\\0000");
    CHECK(visit9x(&read, controller9x, "PCI\\BUS", 8, 0));
    CHECK(read.Count == 1 && read.Devices[0].Type == RDCUB_EHCI);
    regTextFixture9x(read.Devices[0].Key, "DevLoader", "*NTKERN");
    regTextFixture9x(read.Devices[0].Key, "NTMPDriver", "RDCUEHCI.SYS");
    regTextFixture9x(read.Devices[0].Key, "InfPath", "RDCUEHCI.INF");
    regTextFixture9x(read.Devices[0].Key, "InfSection", "Ehci.Dev");
    CHECK(storeFile(w, "INF\\RDCUEHCI.INF", inf, sizeof(inf) - 1, FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(storeFile(w, "SYSTEM32\\DRIVERS\\RDCUEHCI.SYS", driver, sizeof(driver), FILE_ATTRIBUTE_NORMAL, 0));
    makeSource9x(&src, image, driver, sizeof(driver));
    CHECK(RdcubWindowsSources(w, 0, &source));
    CHECK((source.Proof & RDCUB_VERIFIED) && ownPackage9x(w, &source));
    source.Proof |= RDCUB_BRIDGE | RDCUB_HANDOFF;
    memset(&obs, 0, sizeof(obs));
    observe9x(w, &obs, &source, "00:04.0");
    CHECK((source.Proof & (RDCUB_VERIFIED | RDCUB_OWN_BUILD |
                         RDCUB_BRIDGE | RDCUB_HANDOFF)) == (RDCUB_VERIFIED | RDCUB_OWN_BUILD));
    CHECK((w->W9xMissing & (RDCUB9X_IOS | RDCUB9X_FD_RECEIPT)) == RDCUB9X_IOS);

    cfgController = 1;
    w->W9xMissing = 0;
    CHECK(!RdcubObserve(w, "00:04.0", &obs, &source, &journal, &mirror));
    CHECK(obs.ControllerKnown && obs.GroupComplete && obs.OwnershipKnown && obs.NusbCoherent);
    CHECK(obs.Sources == &source && obs.SourceCount == 1 &&
          source.Proof == (RDCUB_VERIFIED | RDCUB_OWN_BUILD));
    CHECK(w->W9xMissing == RDCUB9X_IOS);
    CHECK(obs.RowCount == 1 && obs.Rows[0].Target.Kind == RDCUB_GIVEBACK &&
          !strcmp(obs.Rows[0].Target.Path, "INF\\RDCUEHCI.INF"));

    CHECK(installedPath(&src, "BOOT\\W9X\\RDCUMSBV.VXD", installed) && DeleteFileA(installed));
    observe9x(w, &obs, &source, "00:04.0");
    CHECK((w->W9xMissing & RDCUB9X_PACKAGE) && !(source.Proof & RDCUB_OWN_BUILD));
    CHECK(storeFile(&src, "BOOT\\W9X\\RDCUMSBV.VXD", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));

    CHECK(enumPath9x(controller9x, path));
    regTextFixture9x(path, "Driver", "invalid");
    CHECK(!RdcubObserve(w, "00:04.0", &obs, &source, &journal, &mirror));
    CHECK(!obs.NusbCoherent && (w->W9xMissing & (RDCUB9X_BINDING | RDCUB9X_IOS)) ==
          (RDCUB9X_BINDING | RDCUB9X_IOS));
    {
        OPTIONS options;
        memset(&options, 0, sizeof(options));
        options.List = 1;
        strcpy(options.Controller, "00:04.0");
        replyText[0] = 0;
        CHECK(execute(w, &options) == RDCUB_REFUSED);
        CHECK(strstr(replyText, "Setup could not read a device binding needed for USB boot."));
        CHECK(strstr(replyText, "Setup could not verify the installed RDC USB storage drivers and their device bindings."));
        CHECK(!strstr(replyText, "Setup could not establish a coherent NUSB state."));
    }
    regTextFixture9x(path, "Driver", "USB\\0000");
    cfgController = 0;

    CHECK(enumPath9x("PCI\\VEN_1234&DEV_5678\\BUS_00&DEV_05&FUNC_00", path));
    regTextFixture9x(path, "HardwareID", "PCI\\VEN_1234&DEV_5678");
    CHECK(visit9x(&read, "PCI\\VEN_1234&DEV_5678\\BUS_00&DEV_05&FUNC_00", "PCI\\BUS", 8, 0));
    CHECK(read.Count == 2 && read.Devices[1].UnknownPci);
    CHECK(enumPath9x("PCI\\VEN_1234&DEV_5678\\BUS_01&DEV_04&FUNC_00", path));
    regTextFixture9x(path, "HardwareID", "PCI\\VEN_1234&DEV_5678");
    CHECK(visit9x(&read, "PCI\\VEN_1234&DEV_5678\\BUS_01&DEV_04&FUNC_00", "PCI\\BUS", 8, 0));
    CHECK(read.Count == 2 && !read.PciUnread && observeNusb9x(w, &read));
    CHECK(visit9x(&read, "PCI\\VEN_1234&DEV_5678\\BUS_01&DEV_04&FUNC_01", "PCI\\BUS", 8, 0));
    CHECK(read.Count == 2 && read.PciUnread && !observeNusb9x(w, &read));
    read.PciUnread = 0;
    CHECK(enumPath9x("PCI\\VEN_1234&DEV_5678\\BUS_00&DEV_04&FUNC_01", path));
    regTextFixture9x(path, "CompatibleIDs", "PCI\\CC_0C0300");
    regTextFixture9x(path, "Driver", "USB\\0001");
    CHECK(visit9x(&read, "PCI\\VEN_1234&DEV_5678\\BUS_00&DEV_04&FUNC_01", "PCI\\BUS", 8, 0));
    CHECK(read.Count == 3 && read.Devices[2].Type == RDCUB_UHCI);
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    w->W9xMissing = 0;
    observeController9x(w, &read, "00:04.0", &obs);
    CHECK(obs.ControllerKnown && obs.GroupComplete && !obs.OwnershipKnown &&
          w->W9xMissing == RDCUB9X_COMPANIONS);
    regTextFixture9x(read.Devices[2].Key, "DevLoader", "*NTKERN");
    regTextFixture9x(read.Devices[2].Key, "NTMPDriver", "RDCUEHCI.SYS");
    regTextFixture9x(read.Devices[2].Key, "ProviderName", "Retro Driver Consortium");
    regTextFixture9x(read.Devices[2].Key, "InfPath", "Retro Driver ConsortiumRDCUEHCC.INF");
    regTextFixture9x(read.Devices[2].Key, "InfSection", "RootHub.Dev");
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    w->W9xMissing = 0;
    observeController9x(w, &read, "00:04.0", &obs);
    CHECK(!obs.OwnershipKnown && w->W9xMissing == RDCUB9X_GIVEBACK);
    regTextFixture9x(read.Devices[2].Key, "InfSection", "Ehci.Dev");
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    w->W9xMissing = 0;
    observeController9x(w, &read, "00:04.0", &obs);
    CHECK(obs.ControllerKnown && obs.GroupComplete && obs.OwnershipKnown && !w->W9xMissing);
    CHECK(obs.RowCount == 1 && !strcmp(obs.Rows[0].Target.Path, "INF\\RDCUEHCI.INF"));

    CHECK(visit9x(&read, "PCI\\VEN_1234&DEV_5678\\BUS_00&DEV_04&FUNC_02", "PCI\\BUS", 8, 0));
    CHECK(read.Count == 4 && read.Devices[3].UnknownPci);
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    observeController9x(w, &read, "00:04.0", &obs);
    CHECK(obs.ControllerKnown && !obs.OwnershipKnown && w->W9xMissing == RDCUB9X_COMPANIONS);
    --read.Count;
    CHECK(visit9x(&read, "PCI\\VEN_1234&DEV_5678\\UNKNOWN", "PCI\\BUS", 8, 0));
    CHECK(read.PciUnread && !observeNusb9x(w, &read));
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    observeController9x(w, &read, "00:04.0", &obs);
    CHECK(!obs.ControllerKnown && !obs.OwnershipKnown);
    read.PciUnread = 0;

    CHECK(storeFile(&src, "98-me\\RDCUEHCI.SYS", (const BYTE *)"wrong!", sizeof(driver),
                    FILE_ATTRIBUTE_NORMAL, 1));
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    w->W9xMissing = 0;
    observeController9x(w, &read, "00:04.0", &obs);
    CHECK(obs.ControllerKnown && !obs.OwnershipKnown && w->W9xMissing == RDCUB9X_CONTROLLER);
    CHECK(storeFile(&src, "98-me\\RDCUEHCI.SYS", driver, sizeof(driver), FILE_ATTRIBUTE_NORMAL, 1));

    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    observeController9x(w, &read, "00:04.1", &obs);
    CHECK(obs.ControllerKnown && !obs.GroupComplete);
    read.Devices[0].Type = RDCUB_UHCI;
    read.Devices[2].Type = RDCUB_OHCI;
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    observeController9x(w, &read, "00:04.1", &obs);
    CHECK(obs.ControllerKnown && obs.GroupComplete && obs.OwnershipKnown && obs.RowCount == 0);
    CHECK(storeFile(w, "SYSTEM32\\DRIVERS\\RDCUEHCI.SYS", ini, sizeof(ini) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    memset(&obs, 0, sizeof(obs));
    obs.Explicit = 1;
    w->W9xMissing = 0;
    observeController9x(w, &read, "00:04.1", &obs);
    CHECK(obs.ControllerKnown && obs.GroupComplete && !obs.OwnershipKnown &&
          w->W9xMissing == RDCUB9X_CONTROLLER);
    CHECK(storeFile(w, "SYSTEM\\IOSUBSYS\\RDCUMSIO.PDR", driver, sizeof(driver), FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(storeFile(w, "SYSTEM32\\DRIVERS\\RDCUMSC.SYS", driver, sizeof(driver), FILE_ATTRIBUTE_NORMAL, 0));
    checkFd9x(w, &src);
}

static void check9xVersions(void)
{
    RDCUB_WINDOWS init;

    version9x.dwOSVersionInfoSize = sizeof(version9x);
    version9x.dwMajorVersion = 4;
    version9x.dwMinorVersion = 90;
    version9x.dwBuildNumber = 0x045a0bb8UL;
    version9x.dwPlatformId = VER_PLATFORM_WIN32_WINDOWS;
    strcpy(sys, win);
    CHECK(RdcubWindowsInit(&init, 1, win) && init.Os == RDCUB_OS_ME &&
          init.Width == RDCUB_X86 && init.Family == RDCUB_W9X);
    version9x.dwMinorVersion = 10;
    CHECK(RdcubWindowsInit(&init, 1, win) && init.Os == RDCUB_OS_ME &&
          init.Width == RDCUB_X86 && init.Family == RDCUB_W9X);
    version9x.dwBuildNumber = 0x040a0bb8UL;
    CHECK(RdcubWindowsInit(&init, 1, win) && init.Os == RDCUB_OS_ME &&
          init.Width == RDCUB_X86 && init.Family == RDCUB_W9X);
    version9x.dwBuildNumber = 0x045a07ceUL;
    CHECK(!RdcubWindowsInit(&init, 1, win));
    version9x.dwBuildNumber = 0x040a08aeUL;
    CHECK(RdcubWindowsInit(&init, 1, win) && init.Os == RDCUB_OS_98SE);
    version9x.dwBuildNumber = 0x040a07ceUL;
    CHECK(!RdcubWindowsInit(&init, 1, win));
    version9x.dwMinorVersion = 90;
    version9x.dwBuildNumber = 0x045a0bb8UL;
    version9x.dwPlatformId = VER_PLATFORM_WIN32_NT;
    CHECK(!RdcubWindowsInit(&init, 1, win));
    version9x.dwPlatformId = VER_PLATFORM_WIN32_WINDOWS;
    noVersionEx9x = 1;
    CHECK(!RdcubWindowsInit(&init, 1, win));
    noVersionEx9x = 0;
}

static int check9x(RDCUB_WINDOWS *w)
{
    static const unsigned char ini[] = "[386Enh]\r\n";
    static RDCUB_JOURNAL file, mirror;
    static RDCUB_PLAN plan;
    RDCUB_OBSERVATION observation;
    RDCUB_SOURCE source;
    RDCUB_DIAG diag;
    HKEY key;

    check9xVersions();
    w->Family = RDCUB_W9X;
    w->Os = RDCUB_OS_98SE;
    w->Width = RDCUB_X86;
    strcpy(w->System, w->Windows);
    strcat(w->System, "\\SYSTEM");
    fixtureDir(w, "SYSTEM");
    CHECK(storeFile(w, "SYSTEM.INI", ini, sizeof(ini) - 1, FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "Enum\\ESDI\\DISK", 0, 0, 0, 0, 0, &key, 0) == 0);
    CHECK(fakeSet(key, "CurrentDriveLetterAssignment", 0, REG_SZ, (const BYTE *)win, 1) == 0);
    CHECK(!RdcubObserve(w, "", &observation, &source, &file, &mirror));
    CHECK(observation.DiskKnown && !strcmp(observation.DiskId, "ESDI\\DISK") && w->AlternateBoot);
    CHECK(observation.StaticLoadKnown && !observation.ForeignStaticLoad && !observation.ControllerKnown);
    CHECK(!observation.OwnershipKnown);
    CHECK(RdcubPlan(&observation, 0, &plan, &diag) == RDCUB_REFUSED && diag.Reason == RDCUB_CONTROLLER);
    CHECK((w->W9xMissing & (RDCUB9X_FD_RECEIPT | RDCUB9X_IOS)) ==
          RDCUB9X_IOS);
    CHECK(!RdcubWindowsSources(w, 0, 0));
    strcpy(w->Source, w->Windows);
    strcat(w->Source, "\\PACKAGE");
    check9xPredicates(w);
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\VxD\\RDCUMSBV",
                     0, 0, 0, 0, 0, &key, 0) == 0);
    {
        static const char root[] = "System\\CurrentControlSet\\Services\\VxD";
        int foreign;
        CHECK(fakeCreate(HKEY_LOCAL_MACHINE, root, 0, 0, 0, 0, 0, &key, 0) == 0);
        CHECK(staticAliases9x(w, &foreign) && !foreign);
        CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\VxD\\Vendor",
                         0, 0, 0, 0, 0, &key, 0) == 0);
        CHECK(fakeSet(key, "StaticVxD", 0, REG_BINARY, ini, sizeof(ini)) == 0);
        CHECK(staticAliases9x(w, &foreign) && !foreign);
        regTextFixture9x("System\\CurrentControlSet\\Services\\VxD\\Alias",
                         "StaticVxD", "C:\\WINDOWS\\SYSTEM\\RDCUMSBV.VXD");
        CHECK(staticAliases9x(w, &foreign) && foreign);
    }
    usbParent = 1;
    RdcubObserve(w, "", &observation, &source, &file, &mirror);
    CHECK(observation.DiskKnown && observation.UpgradeGuard && !w->AlternateBoot);
    CHECK(observation.StaticLoadKnown && observation.ForeignStaticLoad);
    missingCfgExport = 1;
    RdcubObserve(w, "", &observation, &source, &file, &mirror);
    CHECK(!observation.DiskKnown && !w->AlternateBoot);
    CHECK(removeFixture(win));
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
#endif

static void checkDiskPartition(void)
{
    static const struct {
        const char *Target;
        int Valid;
    } cases[] = {
        {"\\Device\\Harddisk12\\Partition0123456789", 1},
        {"\\Device\\Harddisk12\\Partition", 0},
        {"\\Device\\Harddisk12\\Partitionx1", 0},
        {"\\Device\\Harddisk12\\Partition1x", 0}
    };
    unsigned i;
    DWORD disk;
    LARGE_INTEGER start, length;
    int ok;
    HANDLE volume = fakeFile("\\\\.\\C:", FILE_READ_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             0, OPEN_EXISTING, 0, 0);

    /* The fake volume falls back to QueryDosDeviceA for its disk number. */
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        dosDeviceTarget = cases[i].Target;
        ok = diskPartition("\\\\.\\C:", volume, &disk, &start, &length);
        CHECK(ok == cases[i].Valid);
        if (ok && cases[i].Valid)
            CHECK(disk == 12 && start.QuadPart == 32256 && length.QuadPart == 4194304);
    }
    fakeCloseHandle(volume);
    dosDeviceTarget = 0;
}

static void resetDiskReads(void)
{
    volumeOpens = volumeCloses = diskOpens = diskCloses = volumeQueries = diskQueries = 0;
    dosAttempts = 0;
}

static void checkDosMappingBoundary(void)
{
    static char link[32768];
    char *target;
    DWORD count;

    memset(link, 'x', sizeof(link) - 1);
    dosDeviceTarget = link;
    dosTruncatedSuccess = 1;
    link[254] = 0;
    dosAttempts = 0;
    target = queryDosMapping(fakeDosDevice, "C:", &count);
    CHECK(target && count == 256 && !target[255] && dosAttempts == 1);
    if (target) HeapFree(GetProcessHeap(), 0, target);

    link[254] = 'x';
    link[255] = 0;
    dosCountExcludesNul = 1;
    dosAttempts = 0;
    target = queryDosMapping(fakeDosDevice, "C:", &count);
    CHECK(target && count == 256 && !target[255] && dosAttempts == 1);
    if (target) HeapFree(GetProcessHeap(), 0, target);

    link[255] = 'x';
    link[256] = 0;
    dosAttempts = 0;
    SetLastError(ERROR_ACCESS_DENIED);
    target = queryDosMapping(fakeDosDevice, "C:", &count);
    CHECK(target && count == 257 && !target[256] && dosAttempts == 2 && dosCapacity == 512);
    if (target) HeapFree(GetProcessHeap(), 0, target);

    link[256] = 'x';
    dosAttempts = 0;
    target = queryDosMapping(fakeDosDevice, "C:", &count);
    CHECK(!target && dosAttempts == 8 && dosCapacity == 32767);
    if (target) HeapFree(GetProcessHeap(), 0, target);

    dosCountExcludesNul = dosTruncatedSuccess = 0;
    dosDeviceTarget = 0;
}

static void checkLegacyDisk(const RDCUB_WINDOWS *root)
{
    static const unsigned systems[] = {RDCUB_OS_NT31, RDCUB_OS_NT35, RDCUB_OS_NT351, RDCUB_OS_NT4};
    static const unsigned char identity[] = {
        0x78, 0x56, 0x34, 0x12, 0x00, 0x7e, 0, 0, 0, 0, 0, 0, 0, 0, 0x40, 0, 0, 0, 0, 0
    };
    const DWORD header = (DWORD)offsetof(DRIVE_LAYOUT_INFORMATION, PartitionEntry);
    unsigned char data[sizeof(DRIVE_LAYOUT_INFORMATION) + sizeof(PARTITION_INFORMATION)];
    PARTITION_INFORMATION *entry = &legacyLayout.PartitionEntry[0];
    RDCUB_WINDOWS w = *root;
    RDCUB_OBSERVATION o;
    RDCUB_HASH hash;
    OPTIONS options;
    unsigned i, before = mutations;
    char refusal[64];

    strcpy(w.System, sys);
    w.Width = RDCUB_X86;
    w.Os = RDCUB_OS_W2K;
    w.Family = RDCUB_NTX86;
    dosDeviceTarget = "\\Device\\Harddisk0\\Partition1";
    dosMinCapacity = 512;
    noExtents = 1;
    resetDiskReads();
    CHECK(observeDisk(&w, &o, 0) && !strcmp(o.DiskId, "PhysicalDrive0"));
    CHECK(volumeOpens == 2 && volumeCloses == 2 && diskOpens == 1 && diskCloses == 1);
    CHECK(dosAttempts == 2 && dosCapacity == 512);
    noExtents = 0;
    dosCountExcludesNul = 1;

    legacyDiskFixture = missingDescriptor = 1;
    legacyLayout.PartitionCount = 1;
    legacyLayout.Signature = diskSignature;
    legacyLayoutSize = header + sizeof(*entry);
    entry->PartitionNumber = 1;
    entry->RecognizedPartition = TRUE;
    entry->StartingOffset.QuadPart = 32256;
    entry->PartitionLength.QuadPart = 4194304;
    RdcubSha256(identity, sizeof(identity), hash);
    memset(&options, 0, sizeof(options));
    options.Convert = options.List = 1;
    /* Even a selector matching the SetupAPI fixture cannot supply older NT evidence. */
    strcpy(options.Controller, "00:03.0");
    sprintf(refusal, "Boot operation refused. Reason %u, item 0.", RDCUB_CONTROLLER);
    for (i = 0; i < sizeof(systems) / sizeof(systems[0]); ++i) {
        w.Os = systems[i];
        w.Family = RdcubFamily(w.Os, w.Width);
        resetDiskReads();
        CHECK(observeDisk(&w, &o, 0) && !strcmp(o.DiskId, "PhysicalDrive0"));
        CHECK(!memcmp(o.Disk, hash, sizeof(hash)) && !w.AlternateBoot && !o.UpgradeGuard);
        CHECK(volumeOpens == 1 && volumeCloses == 1 && diskOpens == 1 && diskCloses == 1);
        CHECK(volumeQueries == 2 && diskQueries == 2);
        CHECK(dosAttempts == 8 && dosCapacity == 512);
        resetDiskReads();
        replyText[0] = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && mutations == before && !prompts);
        CHECK(strstr(replyText, refusal) &&
              strstr(replyText, "The WDMHOST controller inventory was not requested"));
        CHECK(!wdmOpens && !wdmCalls);
    }

#if !defined(_WIN64) && !defined(RDCUB_FRONT_NT) && !defined(RDCUB_FRONT_W9X)
    /* Older NT uses the x86 worker entry point. */
    lockName = "RdcuSetupRun";
    windowsVersionValue = 4;
    CHECK(invoke("/convert /list") == RDCUB_REFUSED && strstr(replyText, refusal));
    CHECK(strstr(replyText, "The WDMHOST controller inventory was not requested"));
    windowsVersionValue = FIXTURE_NT_VERSION;
    lockName = "Global\\RdcuSetupRun";
#endif

    {
        static const DWORD snapshot[] = {
            120, 1, 36, 1, 52, 1, 32, 0, 0xcccccccc,
            7, 0, 3, 0, 0x1b36, 0x000d, 12, 3, 48, 4, 2, 0xcccccccc, 0xcccccccc,
            7, 14, 5, ~0UL, ~0UL, ~0UL, ~0UL, 0xcccccccc
        };
        static const char validTree[] =
            "7 started rdcuxhci PCI\\VEN_1B36\r\n  14 started rdcuas USB\\VID_0001\r\n";
        unsigned calls;
        missingDescriptor = 0;
        diskBus = 3;
        replyText[0] = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_SKIPPED &&
              w.AlternateBoot && !wdmOpens && !wdmCalls &&
              strstr(replyText, "The WDMHOST controller inventory was not requested"));
        diskBus = 7;
        replyText[0] = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED &&
              w.OlderController == RDCUB_OLD_UNAVAILABLE && wdmOpens == 1 && !wdmCalls &&
              strstr(replyText, "The WDMHOST controller inventory could not be opened."));
        memcpy(wdmReply, snapshot, sizeof(snapshot));
        wdmOpen = 1;
        wdmTree = validTree;
        wdmBusy = 1;
        memset(&o, 0, sizeof(o));
        wdmDisk = 1;
        CHECK(observeDisk(&w, &o, "00:03.0") && !w.OlderController);
        CHECK(o.ControllerKnown && o.OwnershipKnown && o.Controller == RDCUB_XHCI &&
              o.Eligible == 1 && o.UpgradeGuard &&
              !strcmp(o.ControllerId, "0000:00:03.0-1B36000D"));
        CHECK(wdmCalls == 3 && wdmCloses == 1);
        wdmBusy = 6;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY &&
              !wdmBusy && wdmCalls == 9 && wdmCloses == 2);
        wdmBusy = 6;
        wdmFullBusy = 1;
        calls = wdmCalls;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY &&
              wdmBusy == 1 && wdmCalls == calls + 6 && wdmCloses == 3);
        wdmBusy = wdmFullBusy = 0;
        wdmError = ERROR_INVALID_FUNCTION;
        calls = wdmCalls;
        replyText[0] = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_UNSUPPORTED &&
              wdmCalls == calls + 1 && wdmCloses == 4 &&
              strstr(replyText, "The installed WDMHOST does not provide the controller inventory."));
        wdmError = 0;
        options.List = 0;
        replyText[0] = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && !w.OlderController &&
              w.Observation->DiskKnown && w.Observation->OwnershipKnown &&
              w.Observation->UpgradeGuard && !w.AlternateBoot && mutations == before && !prompts);
        CHECK(strstr(replyText, "The Windows disk was linked to a dedicated RDC storage port") &&
              !strstr(replyText, "\r\nController "));
        {
            static RDCUB_PLAN refusedPlan;
            RDCUB_DIAG diag;
            CHECK(RdcubPlan(w.Observation, 0, &refusedPlan, &diag) == RDCUB_REFUSED &&
                  diag.Reason == RDCUB_OWNERSHIP && !refusedPlan.Count);
        }
        options.List = 1;
        replyText[0] = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && !w.OlderController &&
              w.Observation->OwnershipKnown && w.Observation->UpgradeGuard &&
              mutations == before && !prompts);
        CHECK(strstr(replyText, "Boot operation refused. Reason 6, item 0.") &&
              strstr(replyText, "The Windows disk was linked to a dedicated RDC storage port") &&
              !strstr(replyText, "\r\nController "));
        wdmMode = 1;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        wdmMode = 2;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        wdmMode = 0;
        wdmReply[1] = 2;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        wdmReply[1] = 1;
        wdmReply[4] = 43;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        wdmReply[4] = 52;
        wdmReply[7] = 2; /* port records lost */
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        wdmReply[7] = 0;
        wdmReply[2] = RDCUB_INV_LIMIT;
        wdmReply[0] = wdmReply[2] + wdmReply[4] + wdmReply[6];
        calls = wdmCalls;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY &&
              wdmCalls == calls + 1);
        wdmReply[0] = snapshot[0];
        wdmReply[2] = snapshot[2];
        wdmReply[10] = ~0UL;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        wdmReply[10] = 0;
        wdmReply[11] = 4;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_SELECTION);
        wdmReply[11] = 3;
        wdmReply[17] = 32; /* EHCI programming interface with xHCI kind */
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        wdmReply[17] = 48;
        wdmReply[0] += wdmReply[4];
        ++wdmReply[3];
        memcpy(wdmReply + 22, snapshot + 9, 52);
        memcpy(wdmReply + 35, snapshot + 22, 32);
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_SELECTION);
        wdmReply[24] = 4; /* malformed controller at a non-matching BDF */
        wdmReply[29] = 2;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_INVENTORY);
        memcpy(wdmReply, snapshot, sizeof(snapshot));
        wdmReply[9] = ~0UL;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_HOSTING);
        wdmReply[9] = 7;
        wdmTree = "7 started foreign upper:rdcuxhci PCI\\VEN_1B36\r\n";
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_HOSTING);
        wdmTree = "14 started rdcuas USB\\VID_0001\r\n";
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_HOSTING);
        wdmTree = "7 started rdcuxhci PCI\\VEN_1B36\r\n7 started rdcuxhci PCI\\VEN_1B36\r\n";
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_HOSTING);
        wdmTree = "7 started rdcuxhci upper:foreign PCI\\VEN_1B36\r\n  14 started rdcuas USB\\VID_0001\r\n";
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_HOSTING);
        wdmTree = validTree;
        wdmTreeFull = 1;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_TREE);
        wdmTreeFull = 0;

        wdmTree = "7 started rdcuehci PCI\\VEN_1B36\r\n  14 started rdcuas USB\\VID_0001\r\n";
        for (i = 1; i <= 3; ++i) {
            static const unsigned kinds[] = {RDCUB_UHCI, RDCUB_OHCI, RDCUB_EHCI};
            wdmReply[17] = (i - 1) * 16;
            wdmReply[18] = i;
            memset(&o, 0, sizeof(o));
            CHECK(observeDisk(&w, &o, "00:03.0") && !w.OlderController && o.OwnershipKnown &&
                  o.Controller == kinds[i - 1] && o.UpgradeGuard);
        }
        memcpy(wdmReply, snapshot, sizeof(snapshot));
        wdmTree = validTree;
        wdmAddressLength = 7;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_DISK_PORT);
        wdmAddressLength = 8;
        wdmPath = 1;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_DISK_PORT);
        wdmPath = 0;
        wdmTarget = 1;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_DISK_PORT);
        wdmTarget = 0;
        wdmDisk = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_DISK_PORT);
        wdmDisk = 1;
        wdmReply[22] = wdmReply[23] = ~0UL; /* shared port */
        replyText[0] = 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_ANCESTRY);
        CHECK(strstr(replyText, refusal) && strstr(replyText, "could not be linked to a dedicated RDC storage port"));
        CHECK(mutations == before && !prompts);
        wdmReply[22] = 7;
        wdmReply[23] = 14;
        wdmReply[28] = 0; /* DiskNumber is unknown in v1. */
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_ANCESTRY);
        wdmReply[28] = ~0UL;
        wdmTree = "7 started rdcuxhci PCI\\VEN_1B36\r\n  14 started rdcumsnp USB\\VID_0001\r\n";
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_ANCESTRY);
        wdmTree = "7 started rdcuxhci PCI\\VEN_1B36\r\n  14 started rdcuas lower:foreign USB\\VID_0001\r\n";
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_ANCESTRY);
        wdmTree = validTree;
        wdmReply[22] = 8;
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_ANCESTRY);
        wdmReply[22] = 7;
        wdmReply[0] += wdmReply[6];
        ++wdmReply[5];
        memcpy(wdmReply + 30, snapshot + 22, 32);
        CHECK(execute(&w, &options) == RDCUB_REFUSED && w.OlderController == RDCUB_OLD_ANCESTRY);
        {
            /* NT 4.0 HOSTCTL capture, re-encoded in the v1 IOCTL layout.
             * HOSTCTL stdout adds a CR to the tree IOCTL's CRLF. */
            static const DWORD captured[] = {
                76, 1, 32, 1, 44, 0, 28, 0,
                0, 0, 5, 0, 6966, 13, 12, 3, 48, 4, 2
            };
            static const char capturedTree[] =
                "0 started rdcuxhci PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01 [0] "
                "\\Device\\WdmPdo0 caps:00000020\r\n"
                "  1 started rdcuxhci USB\\RDCUXHCI_ROOT_HUB [0] "
                "\\Device\\RDCURH1 caps:00000000\r\n";
            memcpy(wdmReply, captured, sizeof(captured));
            wdmTree = capturedTree;
            memset(&o, 0, sizeof(o));
            CHECK(observeDisk(&w, &o, "00:05.0") && w.OlderController == RDCUB_OLD_ANCESTRY &&
                  !strcmp(o.DiskId, "PhysicalDrive0") && !o.ControllerKnown && !o.OwnershipKnown);
            wdmReply[18] = 3; /* stopped, with the captured started tree row */
            CHECK(observeDisk(&w, &o, "00:05.0") && w.OlderController == RDCUB_OLD_HOSTING);
            wdmReply[18] = captured[18];
            wdmTree = strstr(capturedTree, "\n") + 1;
            CHECK(observeDisk(&w, &o, "00:05.0") && w.OlderController == RDCUB_OLD_HOSTING);
        }
        wdmOpen = wdmDisk = 0;
        missingDescriptor = 1;
        diskBus = 3;
    }
    dosCountExcludesNul = 0;
    dosMinCapacity = 0;

    sprintf(refusal, "Boot operation refused. Reason %u, item 0.", RDCUB_DISK);
    denyVolume = 1;
    resetDiskReads();
    replyText[0] = 0;
    CHECK(execute(&w, &options) == RDCUB_REFUSED && strstr(replyText, refusal));
    CHECK(volumeOpens == 1 && !volumeCloses && !diskOpens);
    denyVolume = 0;
    denyPartition = 1;
    resetDiskReads();
    CHECK(!observeDisk(&w, &o, 0) && volumeCloses == 1 && !diskOpens);
    denyPartition = 0;
    dosDeviceTarget = "\\Device\\Harddisk0\\Partition0";
    resetDiskReads();
    CHECK(!observeDisk(&w, &o, 0) && !volumeOpens && !diskOpens);
    dosDeviceTarget = "\\Device\\Harddisk0\\Partition1";
    volumeOrdinal = 2;
    resetDiskReads();
    CHECK(!observeDisk(&w, &o, 0) && volumeCloses == 1 && !diskOpens);
    volumeOrdinal = 1;

    dosError = ERROR_INSUFFICIENT_BUFFER;
    resetDiskReads();
    CHECK(!observeDisk(&w, &o, 0) && !volumeOpens);
    CHECK(dosAttempts == 8 && dosCapacity == 32767);
    dosError = ERROR_ACCESS_DENIED;
    resetDiskReads();
    CHECK(!observeDisk(&w, &o, 0) && !volumeOpens && dosAttempts == 1);
    dosError = 0;

    /* The layout parser must reject malformed bounds, geometry and duplicate ordinals. */
    memcpy(data, &legacyLayout, legacyLayoutSize);
    memcpy(data + legacyLayoutSize, entry, sizeof(*entry));
    CHECK(!ntDiskLayout(data, header - 1, 1, entry->StartingOffset, entry->PartitionLength));
    CHECK(!ntDiskLayout(data, legacyLayoutSize - 1, 1, entry->StartingOffset, entry->PartitionLength));
    put(data, 0, 2);
    CHECK(!ntDiskLayout(data, legacyLayoutSize, 1, entry->StartingOffset, entry->PartitionLength));
    CHECK(!ntDiskLayout(data, sizeof(data), 1, entry->StartingOffset, entry->PartitionLength));
    put(data + legacyLayoutSize, 0, 32257);
    CHECK(!ntDiskLayout(data, sizeof(data), 1, entry->StartingOffset, entry->PartitionLength));

    ++entry->PartitionLength.QuadPart;
    resetDiskReads();
    replyText[0] = 0;
    CHECK(execute(&w, &options) == RDCUB_REFUSED && strstr(replyText, refusal));
    CHECK(volumeCloses == 1 && diskCloses == 1);
    --entry->PartitionLength.QuadPart;
    resetDiskReads();
    remapVolume = 1;
    CHECK(!observeDisk(&w, &o, 0) && volumeQueries == 2 && diskCloses == 1);
    resetDiskReads();
    remapVolume = 0;
    remapDisk = 1;
    CHECK(!observeDisk(&w, &o, 0) && diskQueries == 2 && diskCloses == 1);
    resetDiskReads();
    remapDisk = 0;
    legacyLayout.Signature = 0;
    CHECK(!observeDisk(&w, &o, 0) && diskCloses == 1);

    dosDeviceTarget = 0;
    legacyDiskFixture = missingDescriptor = 0;
}

static void checkBoundInf(const RDCUB_WINDOWS *w, HKEY key)
{
    static const struct {
        const char *Name;
        int Valid;
    } cases[] = {
        {"oEm0123456789.InF", 1},
        {"OEM.INF", 0},
        {"OEMX1.INF", 0},
        {"OEM1X.INF", 0},
        {"OEM12", 0}
    };
    CONTROLLER_READ binding;
    RDCUB_WINDOWS reporting = *w;
    RDCUB_STATE text;
    char original[MAX_PATH], copy[MAX_PATH], relative[RDCUB_PATH];
    unsigned i;
    int missing;

    memset(&binding, 0, sizeof(binding));
    reporting.Report = reportProof;
    strcpy(binding.Driver, NATIVE_USB_CLASS "\\0000");
    CHECK(installedPath(w, "INF\\OEM1.INF", original));
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        /* Give every name valid contents so a missing file cannot hide a parse error. */
        sprintf(relative, "INF\\%s", cases[i].Name);
        CHECK(installedPath(w, relative, copy) && CopyFileA(original, copy, TRUE));
        nativeText(&text, cases[i].Name);
        CHECK(fakeSet(key, "InfPath", 0, text.Type, text.Bytes, text.Size) == 0);
        missing = 0;
        replyText[0] = 0;
        CHECK(boundInf(&reporting, &binding, 1, &missing) == cases[i].Valid && !missing);
        if (!cases[i].Valid) CHECK(strstr(replyText, "expected oem<number>.inf"));
    }
    nativeText(&text, "oem7.inf");
    text.Bytes[0] = 0;
    CHECK(fakeSet(key, "InfPath", 0, text.Type, text.Bytes, text.Size) == 0);
    replyText[0] = 0;
    CHECK(!boundInf(&reporting, &binding, 1, &missing) && strstr(replyText, "invalid string"));
    nativeText(&text, "OEM1.INF");
    CHECK(fakeSet(key, "InfPath", 0, text.Type, text.Bytes, text.Size) == 0);
}

static void checkClosedBinding(void)
{
    static RDCUB_JOURNAL file, mirror;
    static RDCUB_OBSERVATION o;
    static RDCUB_SOURCE source;
    RDCUB_WINDOWS w;
    RDCUB_VIEW raw;
    CONTROLLER_READ binding;
    unsigned i, tested = 0, before;

    CHECK(RdcubWindowsInit(&w, 0, package));
    CHECK(RdcubObserve(&w, "", &o, &source, &file, &mirror) == RDCUB_COPY_FILE);
    CHECK(w.Archive && !o.Foreign);
    memset(&binding, 0, sizeof(binding));
    strcpy(binding.Service, "rdcuxhci");
    CHECK(restoredController(&w, &o, &binding, &file));
    ++o.Current;
    CHECK(!restoredController(&w, &o, &binding, &file));
    --o.Current;
    ++o.Default;
    CHECK(!restoredController(&w, &o, &binding, &file));
    --o.Default;
    o.Volume[0] ^= 1;
    CHECK(!restoredController(&w, &o, &binding, &file));
    o.Volume[0] ^= 1;
    /* Isolate the proof for each created object from journal validation. */
    for (i = 0; i < file.Plan.Count; ++i) {
        RDCUB_OP *op = &file.Plan.Op[i];
        const char *path = op->Target.Path;
        if ((op->Target.Kind == RDCUB_KEY && caseEqual(path + 21, "Services\\rdcuxhci")) ||
            (op->Target.Kind == RDCUB_FILE && caseEqual(path, "System32\\drivers\\rdcuxhci.sys"))) {
            op->New.Present = 0;
            CHECK(!restoredController(&w, &o, &binding, &file));
            op->New.Present = RDCUB_PRESENT;
            ++tested;
        }
    }
    CHECK(tested == (o.Current == o.Default ? 2u : 3u));

    if (!readBlob(w.Windows, RDCUB_RESTORE_PATH, RDCUB_MAX_WIRE, &raw)) {
        CHECK(0);
        return;
    }
    CHECK(saveWindows(&w, RDCUB_COPY_MIRROR, raw.Data, raw.Size));
    releaseBlob(0, raw);
    before = mutations;
    CHECK(RdcubObserve(&w, "", &o, &source, &file, &mirror) ==
          (RDCUB_COPY_FILE | RDCUB_COPY_MIRROR));
    CHECK(!w.Archive && o.Foreign);
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(removeWindowsMirror(&w, &file) && noMirror());
}

static int checkNative(const RDCUB_WINDOWS *root)
{
    static const char storageInf[] =
        "[Version]\r\nClassGUID=" NATIVE_USB_CLASS "\r\n"
        "[Manufacturer]\r\n%manufacturer%=Generic\r\n"
        "[Generic]\r\n%description%=USBSTOR_BULK,USB\\Class_08&SubClass_06&Prot_50\r\n"
        "[USBSTOR_BULK.NT.Services]\r\nAddService=USBSTOR,0x00000002,USBSTOR.AddService\r\n"
        "[USBSTOR.AddService]\r\nServiceType=1\r\nServiceBinary=%12%\\USBSTOR.SYS\r\n";
    static const char *const files[] = {RDCUB_NT_DEPENDENCIES("")};
    static char originalListing[sizeof(replyText)];
    SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    RDCUB_WINDOWS w, sourceRoot;
    unsigned char image[1024];
    unsigned i, before;
    HKEY key, storage, disposable, controller, select, driverKey;
    char path[MAX_PATH], relative[RDCUB_PATH];
    DWORD size, start;
    w = *root;
    memset(&sourceRoot, 0, sizeof(sourceRoot));
    sprintf(sys, "%s\\SYSTEM32", win);
    sprintf(package, "%s\\MEDIA", win);
    fixtureDir(&w, "SYSTEM32");
    fixtureDir(&w, "SYSTEM32\\DRIVERS");
    fixtureDir(&w, "INF");
    fixtureDir(&w, "MEDIA");
    strcpy(sourceRoot.Windows, package);
    fixtureDir(&sourceRoot, "BOOT");
    fixtureDir(&sourceRoot, "BOOT\\SETUP-NT");
    fixtureDir(&sourceRoot, "BOOT\\SETUP-NT\\X86");
    fixtureDir(&sourceRoot, "BOOT\\CONVERT");
    fixtureDir(&sourceRoot, "BOOT\\CONVERT\\X86");
    makeSource(&sourceRoot, 0, RDCUB_NTX86);
    strcpy(sourceRoot.Source, package);
    checkSip(&sourceRoot);
    strcpy(path, win);
    *strrchr(path, '\\') = 0;
    *strrchr(path, '\\') = 0;
    strcat(path, "\\wdm");
    checkTemplates(path);
    CHECK(storeFile(&w, "INF\\USBSTOR.INF", (const unsigned char *)storageInf,
                    sizeof(storageInf) - 1, FILE_ATTRIBUTE_NORMAL, 0));
    if (!AllocateAndInitializeSid(&authority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                   DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminSid)) return 1;
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\Select", 0, 0, 0, 0, 0, &select, 0) == 0);
    setNumber(select, "Current", 1); setNumber(select, "Default", 1); setNumber(select, "LastKnownGood", 2);
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "Software\\RdcUsb", 0, 0, 0, 0, 0, &key, 0) == 0);
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services",
                     0, 0, 0, 0, 0, &key, 0) == 0);
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Control\\CriticalDeviceDatabase",
                     0, 0, 0, 0, 0, &key, 0) == 0);
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before && !prompts);
    CHECK(strstr(replyText, "USBSTOR template failed: SYSTEM\\ControlSet001\\Services\\USBSTOR"));
    CHECK(strstr(replyText, "Let Windows install its USB storage driver"));
    for (i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        sprintf(relative, "Dependency failed: SYSTEM32\\DRIVERS\\%s (file missing)", files[i]);
        CHECK(strstr(replyText, relative));
    }
    for (i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        makeImage(image, 1, files[i]);
        sprintf(relative, "SYSTEM32\\DRIVERS\\%s", files[i]);
        CHECK(storeFile(&w, relative, image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));
    }
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services\\USBSTOR",
                     0, 0, 0, 0, 0, &storage, 0) == 0);
    setNumber(storage, "Type", 1); setNumber(storage, "ErrorControl", 1); setNumber(storage, "Start", 3);
    setNumber(select, "Default", 0);
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "Control set failed: SYSTEM\\Select\\Default") &&
          strstr(replyText, "bytes 00000000"));
    setNumber(select, "Default", 1);
    setNumber(select, "Current", 1000);
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "Control set failed: SYSTEM\\Select\\Current") &&
          strstr(replyText, "bytes e8030000"));
    setNumber(select, "Current", 1);
    {
        static const char *const names[] = {"Group", "DependOnService", "DependOnGroup", "ImagePath"};
        for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            setNumber(storage, names[i], 2);
        before = mutations;
        CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
        for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
            sprintf(relative, "USBSTOR template failed: SYSTEM\\ControlSet001\\Services\\USBSTOR\\%s", names[i]);
            CHECK(strstr(replyText, relative));
            CHECK(!fakeDeleteValue(storage, names[i]));
        }
    }
    {
        HKEY other;
        CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet002\\Services\\USBSTOR",
                         0, 0, 0, 0, 0, &other, 0) == 0);
        setNumber(other, "Type", 1);
        setNumber(other, "ErrorControl", 2);
        setNumber(select, "Default", 2);
        before = mutations;
        CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
        CHECK(strstr(replyText, "ErrorControl (differs from the current set; observed type 4, size 4, bytes 02000000)"));
        setNumber(select, "Default", 1);
    }
    diskSignature = 0;
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "Boot disk failed: system volume (disk identity unavailable)"));
    diskSignature = 0x12345678;
    CHECK(invoke("/list /controller:00:09.0") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "Controller selection failed:") && strstr(replyText, "eligible count"));
    setNumber(storage, "Type", 2);
    setNumber(storage, "ErrorControl", 4);
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "Services\\USBSTOR\\Type (expected driver Type 1; observed type 4, size 4, bytes 02000000)"));
    CHECK(strstr(replyText, "Services\\USBSTOR\\ErrorControl (expected ErrorControl 0 to 3; observed type 4, size 4, bytes 04000000)"));
    setNumber(storage, "Type", 1);
    setNumber(storage, "ErrorControl", 1);
    makeImage(image, 1, "USBD.SYS");
    put(image, 68, 0x18664);
    CHECK(storeFile(&w, "SYSTEM32\\DRIVERS\\USBD.SYS", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "Dependency failed: SYSTEM32\\DRIVERS\\USBD.SYS") &&
          strstr(replyText, "bytes 64860b010100"));
    makeImage(image, 2, "USBD.SYS");
    CHECK(storeFile(&w, "SYSTEM32\\DRIVERS\\USBD.SYS", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
    CHECK(invoke("/list") == RDCUB_REFUSED && strstr(replyText, "bytes 4c010b010200"));
    CHECK(installedPath(&w, "SYSTEM32\\DRIVERS\\USBD.SYS", path) && DeleteFileA(path));
    fixtureDir(&w, "SYSTEM32\\DRIVERS\\USBD.SYS");
    CHECK(invoke("/list") == RDCUB_REFUSED && strstr(replyText, "file unreadable or unsafe; attributes"));
    CHECK(RemoveDirectoryA(path));
    makeImage(image, 1, "USBD.SYS");
    CHECK(storeFile(&w, "SYSTEM32\\DRIVERS\\USBD.SYS", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services\\rdcuxhci",
                     0, 0, 0, 0, 0, &disposable, 0) == 0);
    CHECK(storeFile(&w, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "no owned controller binding; observed present key"));
    CHECK(strstr(replyText, "File ownership failed: SYSTEM32\\DRIVERS\\RDCUXHCI.SYS") &&
          strstr(replyText, "SHA-256"));
    unreadableKey = "SYSTEM\\ControlSet001\\Services\\rdcuxhci";
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "Services\\rdcuxhci (unreadable)") &&
          !strstr(replyText, "File ownership failed: SYSTEM32\\DRIVERS\\RDCUXHCI.SYS"));
    unreadableKey = 0;
    CHECK(!fakeDeleteKey(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services\\rdcuxhci"));
    CHECK(installedPath(&w, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS", path) && DeleteFileA(path));
    {
        static const unsigned char invalid[] = "[Version]\r\nClassGUID=wrong\r\n";
        static const unsigned char wrongCat[] = "[Version]\r\nCatalogFile=wrong.cat\r\n";
        static const unsigned char duplicateCat[] =
            "[Version]\r\nCatalogFile=rdcuxhci.cat\r\nCatalogFile=rdcuxhci.cat\r\n";
        static const char *const markers[] = {"IoRegisterShutdownNotification", 0};
        RDCUB_SOURCE verified;
        RDCUB_INPUT *driver = &verified.Input[0];
        RDCUB_VIEW view;
        CONTROLLER_READ binding;
        RDCUB_WINDOWS media = sourceRoot;
        media.Report = reportProof;
        memset(&verified, 0, sizeof(verified));
        memset(&binding, 0, sizeof(binding));
        verified.Count = 1;
        driver->Role = RDCUB_XHC;
        strcpy(driver->Path, "TEST.SYS");
        driver->Size = sizeof("test");
        RdcubSha256((const unsigned char *)"test", driver->Size, driver->Expected);
        replyText[0] = 0;
        CHECK(!retentionMarkers(&media, &verified, RDCUB_XHC, "RDCUXHCI.SYS", markers));
        CHECK(strstr(replyText, "Retention marker failed: RDCUXHCI.SYS IoRegisterShutdownNotification (required in verified image; observed absent"));
        view.Data = invalid;
        view.Size = sizeof(invalid) - 1;
        CHECK(!nativeOem(&media, view, 0));
        CHECK(strstr(replyText, "INF/OEM catalog binding failed: driver=d1,rdcuxhci.sys,rdcuxhci (OEM row absent)"));
        view.Data = wrongCat;
        view.Size = sizeof(wrongCat) - 1;
        driver->Role = RDCUB_INF;
        strcpy(driver->Path, "RDCUXHCI.INF");
        CHECK(!catalogSource(&media, &verified, &view));
        CHECK(strstr(replyText, "INF/OEM catalog binding failed: RDCUXHCI.INF (wrong.cat)"));
        view.Data = duplicateCat;
        view.Size = sizeof(duplicateCat) - 1;
        CHECK(!catalogSource(&media, &verified, &view));
        CHECK(strstr(replyText, "duplicate catalog reference"));
        driver->Role = RDCUB_CAT;
        strcpy(driver->Path, "RDCUXHCI.CAT");
        CHECK(!catalogSource(&media, &verified, &view));
        CHECK(strstr(replyText, "catalog member digests do not match the package"));
        view.Data = invalid;
        view.Size = sizeof(invalid) - 1;
        CHECK(!storageIds(&media, view, &binding, 0));
        CHECK(strstr(replyText, "USBSTOR template failed: [Version] ClassGUID (wrong)"));
    }
    boundDriver = "malformed\r\nsecond line";
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "malformed??second line") && !strstr(replyText, "malformed\r\n"));
    boundDriver = 0;
    checkDiskPartition();
    checkDosMappingBoundary();
    checkLegacyDisk(&w);
    checkHosted(&w);
    before = mutations;
    lockTaken = 1;
    CHECK(invoke("/list") == RDCUB_REFUSED && strstr(replyText, "shared run lock") && mutations == before);
    lockTaken = 0;
    fixtureDir(&w, "RDCUBAK");
    fixtureDir(&w, "RDCUBAK\\FILES");
    CHECK(invoke("/convert /yes") == RDCUB_REFUSED && mutations == before && !prompts);
    CHECK(strstr(replyText, "only empty folders") && !strstr(replyText, "Check the recovery record"));
    CHECK(invoke("/restore /list") == RDCUB_REFUSED && strstr(replyText, "only empty folders"));
    CHECK(installedPath(&w, "RDCUBAK", path) && removeFixture(path));
    boundService = "rdcuxhci";
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    boundService = 0;
    CHECK(invoke("/list") == RDCUB_OK && mutations == before && !prompts);
    strcpy(originalListing, replyText);
    diskBus = 7;
    CHECK(invoke("/convert /yes") == RDCUB_REFUSED && mutations == before && !prompts);
    missingDescriptor = 1;
    CHECK(invoke("/list") == RDCUB_OK && mutations == before && !prompts);
    CHECK(invoke("/convert") == RDCUB_RESTART && prompts == 1);
    CHECK(strstr(replyText, "Cannot verify an alternate boot path for recovery"));
    missingDescriptor = 0;
    CHECK(strstr(replyText, "PCI#VEN_1234&DEV_5678") && strstr(replyText, "USB#CLASS_08"));
    size = sizeof(start);
    CHECK(fakeQuery(storage, "Start", 0, 0, (LPBYTE)&start, &size) == 0 && start == 0);
    before = mutations;
    CHECK(invoke("/convert /yes") == RDCUB_OK && mutations == before);
    boundService = "rdcuxhci";
    diskNumber = 1;
    CHECK(invoke("/convert /yes") == RDCUB_OK && mutations == before);
    boundDriver = NATIVE_USB_CLASS "\\0000";
    CHECK(fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Control\\Class\\" NATIVE_USB_CLASS "\\0000",
                     0, 0, 0, 0, 0, &driverKey, 0) == 0);
    before = mutations;
    diskBus = 7;
    CHECK(invoke("/convert /yes") == RDCUB_OK && mutations == before && prompts == 1);
    diskBus = 3;
    {
        static const WCHAR otherInf[] = L"oem7.inf";
        CHECK(fakeSetWide(driverKey, L"InfPath", 0, REG_SZ,
                          (const BYTE *)otherInf, sizeof(otherInf)) == 0);
        before = mutations;
        CHECK(invoke("/convert /yes") == RDCUB_REFUSED && mutations == before);
        CHECK(strstr(replyText, "Installed INF binding failed: INF\\oem7.inf (missing or unreadable)"));
        CHECK(!fakeDeleteValue(driverKey, "InfPath"));
        before = mutations;
    }
    boundService = "foreign";
    CHECK(invoke("/convert /yes") == RDCUB_REFUSED && mutations == before);
    boundService = "rdcuxhci";
    setNumber(select, "LastKnownGood", 3);
    before = mutations;
    CHECK(invoke("/convert /yes") == RDCUB_OK && mutations == before);
    setNumber(storage, "Start", 3);
    before = mutations;
    CHECK(invoke("/convert /yes") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "/restore to undo the saved plan"));
    setNumber(storage, "Start", 0);
    changedPackage = 1;
    makeSource(&sourceRoot, 1, RDCUB_NTX86);
    {
        RDCUB_WINDOWS media;
        RDCUB_SOURCE verified;
        CHECK(RdcubWindowsInit(&media, 0, package) &&
              RdcubWindowsSources(&media, RDCUB_XHCI, &verified));
    }
    before = mutations;
    CHECK(invoke("/convert /yes") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "/restore to undo the saved plan"));
    CHECK(installedPath(&sourceRoot, "SHA256.TXT", path) && DeleteFileA(path));
    CHECK(invoke("/convert /yes") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "/restore to undo the saved plan"));
    CHECK(strstr(replyText, "BOOT source inventory failed: SOURCES.TXT / SHA256.TXT"));
    changedPackage = 0;
    diskBus = 7;
    CHECK(invoke("/restore /list") == RDCUB_REFUSED && mutations == before && prompts == 1);
    CHECK(strstr(replyText, "USBSTOR") && strstr(replyText, "saved non-USB path"));
    diskBus = 3;
    moveAfterConsent = 1;
    CHECK(invoke("/restore") == RDCUB_REFUSED && mutations == before && prompts == 2);
    moveAfterConsent = 0;
    --diskSignature;
    {
        static const char xhc[] = "SYSTEM\\ControlSet001\\Services\\rdcuxhci";
        static const char helper[] = "SYSTEM\\ControlSet001\\Services\\rdcuhlpr";
        static const char controllerId[] = "PCI\\VEN_1234&DEV_5678\\1";
        static const char otherId[] = "PCI\\VEN_1234&DEV_5678\\2";
        static const char hubId[] = "USB\\RDCUXHCI_ROOT_HUB\\1&1234&0";
        static const char helperId[] = "ROOT\\LEGACY_RDCUHLPR\\0000";
        HKEY service, enumeration, child;
        static RDCUB_PLAN wrongPlan;
        RDCUB_OP op;
        memset(&op, 0, sizeof(op));
        op.Target.Kind = RDCUB_KEY;
        op.New.Present = RDCUB_PRESENT;
        strcpy(op.Target.Path, helper);
        wrongPlan.Family = RDCUB_NTX64;
        CHECK(!undoEnumService(&wrongPlan, &op));
        strcpy(op.Target.Path, "SYSTEM\\CurrentControlSet\\Services\\rdcuxhci");
        CHECK(!undoEnumService(&wrongPlan, &op));
        strcpy(op.Target.Path, xhc);
        CHECK(!undoEnumService(0, &op));
        CHECK(!fakeOpen(HKEY_LOCAL_MACHINE, helper, 0, 0, &service));
        CHECK(!fakeCreate(service, "Enum", 0, 0, 0, 0, 0, &enumeration, 0));
        setNumber(enumeration, "Count", 0);
        CHECK(!serviceEnumOwned(enumeration, RDCUB_HELPER, controllerId));
        setNumber(enumeration, "NextInstance", 0);
        CHECK(serviceEnumOwned(enumeration, RDCUB_HELPER, controllerId));
        setNumber(enumeration, "Count", 1);
        CHECK(!serviceEnumOwned(enumeration, RDCUB_HELPER, controllerId));
        setNumber(enumeration, "NextInstance", 1);
        CHECK(!serviceEnumOwned(enumeration, RDCUB_HELPER, controllerId));
        CHECK(!fakeSet(enumeration, "0", 0, REG_SZ, (const BYTE *)helperId, sizeof(helperId)));
        CHECK(!fakeOpen(HKEY_LOCAL_MACHINE, xhc, 0, 0, &service));
        CHECK(!fakeCreate(service, "Enum", 0, 0, 0, 0, 0, &enumeration, 0));
        setNumber(enumeration, "Count", 2);
        setNumber(enumeration, "NextInstance", 2);
        CHECK(!fakeSet(enumeration, "0", 0, REG_SZ, (const BYTE *)otherId, sizeof(otherId)));
        CHECK(!fakeSet(enumeration, "1", 0, REG_SZ, (const BYTE *)hubId, sizeof(hubId)));
        CHECK(invokeRaw("/restore") == RDCUB_RECOVERY && prompts == 3);
        CHECK(!noMirror());
        CHECK(fakeOpen(HKEY_LOCAL_MACHINE, helper, 0, 0, &disposable) == ERROR_FILE_NOT_FOUND);
        CHECK(!fakeOpen(service, "Enum", 0, 0, &disposable) && disposable == enumeration);
        CHECK(installedPath(&w, "SYSTEM32\\DRIVERS\\rdcuxhci.sys", path) &&
              GetFileAttributesA(path) != (DWORD)-1);
        CHECK(serviceEnumOwned(enumeration, RDCUB_XHC, otherId));
        setNumber(enumeration, "NextInstance", 3);
        CHECK(!serviceEnumOwned(enumeration, RDCUB_XHC, otherId));
        CHECK(!fakeSet(enumeration, "NextInstance", 0, REG_SZ, (const BYTE *)"2", 2));
        CHECK(!serviceEnumOwned(enumeration, RDCUB_XHC, otherId));
        setNumber(enumeration, "NextInstance", 2);
        CHECK(!fakeSet(enumeration, "0", 0, REG_SZ, (const BYTE *)controllerId, sizeof(controllerId) - 1));
        CHECK(!serviceEnumOwned(enumeration, RDCUB_XHC, controllerId));
        CHECK(!fakeSet(enumeration, "0", 0, REG_BINARY, (const BYTE *)controllerId, sizeof(controllerId)));
        CHECK(!serviceEnumOwned(enumeration, RDCUB_XHC, controllerId));
        CHECK(!fakeSet(enumeration, "0", 0, REG_SZ, (const BYTE *)controllerId, sizeof(controllerId)));
        CHECK(!fakeCreate(enumeration, "Foreign", 0, 0, 0, 0, 0, &child, 0));
        CHECK(!serviceEnumOwned(enumeration, RDCUB_XHC, controllerId));
        CHECK(!fakeDeleteKey(enumeration, "Foreign"));
        CHECK(!fakeCreate(service, "Foreign", 0, 0, 0, 0, 0, &child, 0));
        CHECK(invokeRaw("/restore /yes") == RDCUB_RECOVERY);
        CHECK(!fakeOpen(service, "Foreign", 0, 0, &disposable));
        CHECK(!fakeDeleteKey(service, "Foreign"));
        setNumber(enumeration, "Foreign", 1);
        CHECK(invokeRaw("/restore /yes") == RDCUB_RECOVERY);
        size = sizeof(start);
        CHECK(!fakeQuery(enumeration, "Foreign", 0, 0, (LPBYTE)&start, &size) && start == 1);
        CHECK(!fakeDeleteValue(enumeration, "Foreign"));
        failFlushKey = service;
        CHECK(invokeRaw("/restore /yes") == RDCUB_RECOVERY && !failFlushKey && !noMirror());
        CHECK(fakeOpen(service, "Enum", 0, 0, &disposable) == ERROR_FILE_NOT_FOUND);
        CHECK(invoke("/restore /yes") == RDCUB_OK && prompts == 3);
    }
    size = sizeof(start);
    CHECK(fakeQuery(storage, "Start", 0, 0, (LPBYTE)&start, &size) == 0 && start == 3);
    CHECK(noMirror());
    CHECK(fakeOpen(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services\\rdcuxhci",
                   0, 0, &disposable) == ERROR_FILE_NOT_FOUND);
    makeSource(&sourceRoot, 1, RDCUB_NTX86);
    before = mutations;
    boundDriver = 0;
    diskNumber = 0;
    CHECK(invoke("/list") == RDCUB_OK && mutations == before);
    CHECK(!strcmp(originalListing, replyText));
    checkClosedBinding();
    before = mutations;
    diskBus = 17;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    diskBus = 3;
    ++diskSignature;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    --diskSignature;
    alternateInstance = "PCI\\VEN_1234&DEV_5678\\2";
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    alternateInstance = 0;
    boundDriver = NATIVE_USB_CLASS "\\0000";
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    boundDriver = 0;
    CHECK(!fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services\\rdcuxhci",
                      0, 0, 0, 0, 0, &disposable, 0));
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(!fakeDeleteKey(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services\\rdcuxhci"));
    CHECK(storeFile(&w, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(installedPath(&w, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS", path) && DeleteFileA(path));
    boundService = "foreign";
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    controller = installedRdc(&w, &sourceRoot);
    checkBoundInf(&w, driverKey);
    boundDriver = NATIVE_USB_CLASS "\\0000";
    boundService = "rdcuxhci";
    ++diskSignature;
    diskBus = 17; /* An unrecognized bus limits restore, but consent allows conversion. */
    CHECK(invoke("/convert /yes") == RDCUB_RESTART);
    CHECK(strstr(replyText, "Previous recovery directory: ") && strstr(replyText, "\\RDCB0000"));
    CHECK(installedPath(&w, "RDCB0000\\BOOT.RST", path) && GetFileAttributesA(path) != (DWORD)-1);
    before = mutations;
    CHECK(invoke("/convert /yes") == RDCUB_OK && mutations == before);
    CHECK(invoke("/restore /yes") == RDCUB_REFUSED && mutations == before);
    diskBus = 3;
    CHECK(installedPath(&sourceRoot, "SHA256.TXT", path) && DeleteFileA(path));
    CHECK(invoke("/restore /yes") == RDCUB_OK);
    size = sizeof(start);
    CHECK(fakeQuery(controller, "Start", 0, 0, (LPBYTE)&start, &size) == 0 && start == 3);
    /* Re-create sums and test source replacement after a real prompt. */
    {
        static const char *const packageFiles[] = {
            "BOOT\\CONVERT\\SOURCES.TXT", "BOOT\\CONVERT\\RDCUBOOT.EXE",
            "BOOT\\CONVERT\\X86\\RDCUBOOT.EXE", "BOOT\\SETUP-NT\\X86\\RDCUXHCI.INF",
            "BOOT\\SETUP-NT\\X86\\TXTSETUP.OEM", "BOOT\\SETUP-NT\\X86\\RDCUXHCI.CAT",
            "BOOT\\SETUP-NT\\X86\\RDCUXHCI.SYS", "BOOT\\SETUP-NT\\X86\\RDCUHLPR.SYS"
        };
        for (i = 0; i < sizeof(packageFiles) / sizeof(packageFiles[0]); ++i)
            CHECK(installedPath(&sourceRoot, packageFiles[i], path) && DeleteFileA(path));
    }
    makeSource(&sourceRoot, 0, RDCUB_NTX86);
    before = mutations;
    replaceAfterConsent = 1;
    CHECK(invoke("/convert") == RDCUB_REFUSED && mutations == before && prompts == 4);
    CHECK(noMirror());
    FreeSid(adminSid);
    for (i = 0; i < VALUE_COUNT; ++i)
        if (values[i].Bytes) HeapFree(GetProcessHeap(), 0, values[i].Bytes);
    CHECK(removeFixture(win));
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}


#ifdef _WIN64
static int checkNative64(const RDCUB_WINDOWS *root)
{
    static const char xhc[] = "SYSTEM\\ControlSet001\\Services\\rdcuxhci";
    static const char controllerId[] = "PCI\\VEN_1234&DEV_5678\\1";
    static const char otherId[] = "PCI\\VEN_1234&DEV_5678\\2";
    static const char hubId[] = "USB\\RDCUXHCI_ROOT_HUB\\1&1234&0";
    static const char *const files[] = { RDCUB_NT_DEPENDENCIES("SYSTEM32\\DRIVERS\\") };
    static char originalListing[sizeof(replyText)];
    SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    RDCUB_WINDOWS w = *root, media;
    unsigned char image[1024];
    char path[MAX_PATH];
    HKEY key, select, service, enumeration;
    unsigned i, before;

    sprintf(sys, "%s\\SYSTEM32", win);
    sprintf(package, "%s\\MEDIA", win);
    fixtureDir(&w, "SYSTEM32");
    fixtureDir(&w, "SYSTEM32\\DRIVERS");
    fixtureDir(&w, "INF");
    fixtureDir(&w, "MEDIA");
    memset(&media, 0, sizeof(media));
    strcpy(media.Windows, package);
    fixtureDir(&media, "BOOT");
    fixtureDir(&media, "BOOT\\SETUP-NT");
    fixtureDir(&media, "BOOT\\SETUP-NT\\X64");
    fixtureDir(&media, "BOOT\\CONVERT");
    fixtureDir(&media, "BOOT\\CONVERT\\X64");
    makeSource(&media, 0, RDCUB_NTX64);

    if (!AllocateAndInitializeSid(&authority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                  DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminSid)) return 1;
    CHECK(!fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\Select", 0, 0, 0, 0, 0, &select, 0));
    setNumber(select, "Current", 1); setNumber(select, "Default", 1);
    setNumber(select, "LastKnownGood", 2);
    CHECK(!fakeCreate(HKEY_LOCAL_MACHINE, "Software\\RdcUsb", 0, 0, 0, 0, 0, &key, 0));
    CHECK(!fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Services", 0, 0, 0, 0, 0, &key, 0));
    CHECK(!fakeCreate(HKEY_LOCAL_MACHINE, "SYSTEM\\ControlSet001\\Control\\CriticalDeviceDatabase",
                      0, 0, 0, 0, 0, &key, 0));
    CHECK(storeFile(&w, "INF\\USBSTOR.INF", storage64, sizeof(storage64) - 1, FILE_ATTRIBUTE_NORMAL, 0));
    image64(image);
    for (i = 0; i < sizeof(files) / sizeof(files[0]); ++i)
        CHECK(storeFile(&w, files[i], image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));

    checkDiskPartition();
    checkDosMappingBoundary();
    checkLegacyDisk(&w);

    before = mutations;
    CHECK(invoke("/list") == RDCUB_OK && mutations == before);
    strcpy(originalListing, replyText);
    boundService = "rdcuxhci";
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(strstr(replyText, "The installed xHCI binding conflicts with the package."));
    diskSignature = 0;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(!strstr(replyText, "The installed xHCI binding conflicts with the package."));
    diskSignature = 0x12345678;
    boundService = 0;
    CHECK(invoke("/convert /yes") == RDCUB_RESTART);
    CHECK(!noMirror());
    boundService = "rdcuxhci";
    CHECK(!fakeOpen(HKEY_LOCAL_MACHINE, xhc, 0, 0, &service));
    CHECK(!fakeCreate(service, "Enum", 0, 0, 0, 0, 0, &enumeration, 0));
    setNumber(enumeration, "Count", 2);
    setNumber(enumeration, "NextInstance", 2);
    CHECK(!fakeSet(enumeration, "0", 0, REG_SZ, (const BYTE *)otherId, sizeof(otherId)));
    CHECK(!fakeSet(enumeration, "1", 0, REG_SZ, (const BYTE *)hubId, sizeof(hubId)));
    CHECK(invokeRaw("/restore /yes") == RDCUB_RECOVERY && !noMirror());
    CHECK(!fakeOpen(service, "Enum", 0, 0, &key) && key == enumeration);
    CHECK(!fakeSet(enumeration, "0", 0, REG_SZ, (const BYTE *)controllerId, sizeof(controllerId)));
    CHECK(invoke("/restore /yes") == RDCUB_OK && noMirror());
    CHECK(fakeOpen(HKEY_LOCAL_MACHINE, xhc, 0, 0, &key) == ERROR_FILE_NOT_FOUND);
    CHECK(installedPath(&w, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS", path) &&
          GetFileAttributesA(path) == (DWORD)-1);

    before = mutations;
    CHECK(invoke("/list") == RDCUB_OK && mutations == before);
    CHECK(!strcmp(originalListing, replyText));
    checkClosedBinding();
    before = mutations;
    diskBus = 17;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    diskBus = 3;
    ++diskSignature;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    --diskSignature;
    alternateInstance = otherId;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    alternateInstance = 0;
    boundDriver = NATIVE_USB_CLASS "\\0000";
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    boundDriver = 0;
    CHECK(!fakeCreate(HKEY_LOCAL_MACHINE, xhc, 0, 0, 0, 0, 0, &key, 0));
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(!fakeDeleteKey(HKEY_LOCAL_MACHINE, xhc));
    CHECK(storeFile(&w, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS", image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 0));
    before = mutations;
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);
    CHECK(DeleteFileA(path));
    boundService = "foreign";
    CHECK(invoke("/list") == RDCUB_REFUSED && mutations == before);

    FreeSid(adminSid);
    for (i = 0; i < VALUE_COUNT; ++i)
        if (values[i].Bytes) HeapFree(GetProcessHeap(), 0, values[i].Bytes);
    CHECK(removeFixture(win));
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
#endif
static void checkRunLock(RDCUB_WINDOWS *w)
{
    static const struct {
        unsigned Family;
        const char *Name;
    } cases[] = {
        {RDCUB_W9X, "RdcuSetupRun"},
        {RDCUB_NT31, "RdcuSetupRun"},
        {RDCUB_NT35, "RdcuSetupRun"},
        {RDCUB_NT4, "RdcuSetupRun"},
        {RDCUB_NTX86, "Global\\RdcuSetupRun"},
        {RDCUB_NTX64, "Global\\RdcuSetupRun"}
    };
    unsigned i;
    HANDLE lock;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        w->Family = cases[i].Family;
        lockName = cases[i].Name;
        lockCloses = 0;
        lock = RdcubRunLock(w);
        CHECK(lock == RUN_LOCK && !lockCloses);
        if (lock) fakeCloseHandle(lock);
        lockTaken = 1;
        CHECK(!RdcubRunLock(w) && lockCloses == 2);
        lockTaken = 0;
        lockDenied = 1;
        CHECK(!RdcubRunLock(w) && lockCloses == 2);
        lockDenied = 0;
    }
    w->Family = 0;
}

/* Real handles are multiples of 4 and these mock values are odd, so a real
   handle (a lock file, a find handle) can never equal one of them; the
   earlier small even mocks (12, 16, 20) collided with real handles now and
   then. Open a spread of real handles and check none matches. */
static void checkMockHandlesApart(void)
{
    HANDLE mocks[10];
    HANDLE real[64];
    int i, j, hit = 0, got = 0;
    mocks[0] = VOLUME; mocks[1] = DISK; mocks[2] = INPUT; mocks[3] = OUTPUT;
    mocks[4] = TOKEN; mocks[5] = (HANDLE)SETUPAPI; mocks[6] = (HANDLE)TOP;
    mocks[7] = RUN_LOCK; mocks[8] = OTHER_DISK; mocks[9] = WDMHOST;
    /* The low bits of the handle's first byte (x86 and amd64 are little-endian). */
    for (i = 0; i < 10; ++i) {
        union { HANDLE h; unsigned char b[sizeof(HANDLE)]; } u;
        u.h = mocks[i];
        CHECK((u.b[0] & 3) != 0);
    }
    for (i = 0; i < 64; ++i) real[i] = CreateMutexA(0, FALSE, 0);
    for (i = 0; i < 64; ++i) {
        for (j = 0; j < 10; ++j) if (real[i] == mocks[j]) ++hit;
        if (real[i]) {
            ++got;
            CloseHandle(real[i]);
        }
    }
    CHECK(got == 64 && hit == 0);
}

int main(void)
{
    RDCUB_WINDOWS w;
    DWORD cwd = GetCurrentDirectoryA(sizeof(win), win);
    if (!cwd || cwd + 52 >= sizeof(win)) return 1;
    sprintf(win + cwd, "\\BF%06lX.TST", GetCurrentProcessId() & 0xffffffUL);
    if (!CreateDirectoryA(win, 0)) return 1;
    memset(&w, 0, sizeof(w));
    strcpy(w.Windows, win);
    checkMockHandlesApart();
    checkRunLock(&w);
#ifdef RDCUB_FRONT_W9X
    return check9x(&w);
#elif defined(RDCUB_FRONT_NT)
    sprintf(sys, "%s\\SYSTEM32", win);
    strcpy(package, win);
    fixtureDir(&w, "SYSTEM32");
    CHECK(invoke("/convert /yes") == RDCUB_REFUSED && !mutations && !prompts);
    CHECK(strstr(replyText, "Cannot verify the worker") && strstr(replyText, "use /restore"));
    CHECK(removeFixture(win));
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
#elif defined(_WIN64)
    return checkNative64(&w);
#else
    return checkNative(&w);
#endif
}
