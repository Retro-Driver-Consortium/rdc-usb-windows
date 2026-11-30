/* Run the converter callbacks with real files and an in-memory registry.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; \
    printf("line %d: %s\n", __LINE__, #x); } } while (0)

#define PARENT ((HKEY)1)
#define BOOT ((HKEY)2)
#define SERVICE ((HKEY)3)
static int boot, failFlush, queryWide;
static DWORD type, size, serviceType, serviceSize;
static BYTE value[8192], serviceValue[8192];
static unsigned flushes;
#define NATIVE_KEY(i) ((HKEY)&nativeKeys[i])
static const struct {
    const char *path;
    unsigned flag;
} nativeKeys[] = {
    {"Services", 0}, {"Control\\CriticalDeviceDatabase", 0},
    {"Services\\USBSTOR", 1}, {"Services\\rdcuxhci", 2}, {"Services\\rdcuhlpr", 4},
    {"Control\\Class\\{36FC9E60-C465-11CF-8056-444553540000}\\0000", 8},
    {"Control\\CriticalDeviceDatabase\\PCI#VEN_1234", 16},
    {"Control\\Class\\{36FC9E60-C465-11CF-8056-444553540000}", 0}
};
static unsigned nativeMode, nativeFault, nativeSet;
enum {
    STORAGE_GROUP = 6, STORAGE_GROUP_DIFFERS, STORAGE_DEFAULT_ABSENT,
    STORAGE_BAD_ERROR, STORAGE_BAD_TYPE, STORAGE_DEPENDS_SERVICE,
    STORAGE_DEPENDS_GROUP, HELPER_KEY_UNREADABLE, STORAGE_VALUE_UNREADABLE,
    BINDING_INF_PATH_UNREADABLE
};

static LONG WINAPI fakeOpen(HKEY key, LPCSTR name, DWORD reserved, REGSAM access, PHKEY out)
{
    (void)reserved;
    (void)access;
    if (key == HKEY_LOCAL_MACHINE && !strcmp(name, "Software\\RdcUsb")) *out = PARENT;
    else if (boot && ((key == PARENT && !strcmp(name, "Boot")) ||
             (key == HKEY_LOCAL_MACHINE && !strcmp(name, "Software\\RdcUsb\\Boot")))) *out = BOOT;
    else if (!nativeMode && key == HKEY_LOCAL_MACHINE &&
             !strcmp(name, "SYSTEM\\ControlSet001\\Services\\USBSTOR"))
        *out = SERVICE;
    else if (nativeMode && key == HKEY_LOCAL_MACHINE &&
             (!strncmp(name, "SYSTEM\\ControlSet001\\", 21) ||
              !strncmp(name, "SYSTEM\\ControlSet002\\", 21))) {
        unsigned i;
        nativeSet = name[19] - '0';
        for (i = 0; i < sizeof(nativeKeys) / sizeof(nativeKeys[0]); ++i)
            if (!lstrcmpiA(name + 21, nativeKeys[i].path) &&
                (!nativeKeys[i].flag || (nativeKeys[i].flag & nativeMode))) {
                if (i == 2 && nativeSet == 2 && nativeFault == STORAGE_DEFAULT_ABSENT)
                    return ERROR_FILE_NOT_FOUND;
                if (i == 4 && nativeFault == HELPER_KEY_UNREADABLE) return ERROR_ACCESS_DENIED;
                *out = NATIVE_KEY(i);
                return ERROR_SUCCESS;
            }
        return ERROR_FILE_NOT_FOUND;
    } else return ERROR_FILE_NOT_FOUND;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeCreate(HKEY key, LPCSTR name, DWORD reserved, LPSTR className,
                              DWORD options, REGSAM access, LPSECURITY_ATTRIBUTES security,
                              PHKEY out, LPDWORD created)
{
    (void)className;
    (void)options;
    (void)security;
    if (key != HKEY_LOCAL_MACHINE || strcmp(name, "Software\\RdcUsb\\Boot"))
        return ERROR_ACCESS_DENIED;
    if (created) *created = boot ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
    boot = 1;
    return fakeOpen(key, name, reserved, access, out);
}

static LONG WINAPI fakeQuery(HKEY key, LPCSTR name, LPDWORD reserved,
                             LPDWORD kind, LPBYTE data, LPDWORD length)
{
    DWORD n;
    const BYTE *bytes;
    (void)reserved;
    if (key == BOOT && !strcmp(name, "Record")) {
        n = size;
        bytes = value;
        if (kind) *kind = type;
    } else if (key == SERVICE && !strcmp(name, "Start")) {
        n = serviceSize;
        bytes = serviceValue;
        if (kind) *kind = serviceType;
    } else return ERROR_FILE_NOT_FOUND;
    if (!n) return ERROR_FILE_NOT_FOUND;
    if (data && *length < n) {
        *length = n;
        return ERROR_MORE_DATA;
    }
    if (data) memcpy(data, bytes, n);
    if (length) *length = n;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeQueryWide(HKEY key, LPCWSTR name, LPDWORD reserved,
                                 LPDWORD kind, LPBYTE data, LPDWORD length)
{
    static const DWORD one = 1;
    const WCHAR *text = 0;
    if (nativeMode) {
        if ((key == NATIVE_KEY(2) && !lstrcmpW(name, L"ErrorControl")) ||
            ((key == NATIVE_KEY(2) || key == NATIVE_KEY(3)) && !lstrcmpW(name, L"Type"))) {
            DWORD number = key == NATIVE_KEY(3) && nativeFault == 5 ? 16 : one;
            if (key == NATIVE_KEY(2)) {
                if (!lstrcmpW(name, L"Type") && nativeFault == STORAGE_BAD_TYPE) number = 16;
                if (!lstrcmpW(name, L"ErrorControl") && nativeFault == STORAGE_BAD_ERROR) number = 0;
                if (nativeSet == 2 && nativeFault == STORAGE_VALUE_UNREADABLE)
                    return ERROR_ACCESS_DENIED;
            }
            *kind = REG_DWORD;
            memcpy(data, &number, sizeof(number));
            *length = sizeof(number);
            return ERROR_SUCCESS;
        }
        if (key == NATIVE_KEY(2)) {
            if (!lstrcmpW(name, L"ImagePath") && nativeFault == 1 && nativeSet == 2)
                text = L"System32\\drivers\\foreign.sys";
            else if (!lstrcmpW(name, L"Group") &&
                     (nativeFault == STORAGE_GROUP || nativeFault == STORAGE_GROUP_DIFFERS ||
                      nativeFault == STORAGE_DEFAULT_ABSENT))
                text = nativeFault == STORAGE_GROUP_DIFFERS && nativeSet == 2 ?
                    L"System Bus Extender" : L"Boot Bus Extender";
            else if ((!lstrcmpW(name, L"DependOnService") && nativeFault == STORAGE_DEPENDS_SERVICE) ||
                     (!lstrcmpW(name, L"DependOnGroup") && nativeFault == STORAGE_DEPENDS_GROUP)) {
                static const WCHAR dependency[] = L"Example\0";
                *kind = REG_MULTI_SZ;
                *length = sizeof(dependency);
                memcpy(data, dependency, *length);
                return ERROR_SUCCESS;
            }
        } else if (key == NATIVE_KEY(3) && !lstrcmpW(name, L"ImagePath"))
            text = nativeFault == 2 ? L"System32\\drivers\\foreign.sys" :
                                      L"System32\\drivers\\rdcuxhci.sys";
        else if (key == NATIVE_KEY(5) && !lstrcmpW(name, L"InfPath")) {
            if (nativeFault == BINDING_INF_PATH_UNREADABLE) return ERROR_ACCESS_DENIED;
            text = L"oem0.inf";
        } else if (key == NATIVE_KEY(6) && !lstrcmpW(name, L"Service"))
            text = nativeFault == 3 ? L"foreign" : L"rdcuxhci";
        else if (key == NATIVE_KEY(6) && !lstrcmpW(name, L"ClassGUID"))
            text = L"{36FC9E60-C465-11CF-8056-444553540000}";
        else if (key == NATIVE_KEY(7) && !lstrcmpW(name, L"UpperFilters") && nativeFault == 4)
            text = L"foreign";
        if (!text) return ERROR_FILE_NOT_FOUND;
        *kind = REG_SZ;
        *length = (lstrlenW(text) + 1) * sizeof(*text);
        memcpy(data, text, *length);
        return ERROR_SUCCESS;
    }
    if (lstrcmpW(name, L"Start")) return ERROR_FILE_NOT_FOUND;
    return fakeQuery(key, "Start", reserved, kind, data, length);
}

static LONG WINAPI fakeSet(HKEY key, LPCSTR name, DWORD reserved, DWORD kind,
                           const BYTE *data, DWORD length)
{
    (void)reserved;
    if (key == BOOT && !strcmp(name, "Record") && length <= sizeof(value)) {
        size = length;
        type = kind;
        memcpy(value, data, length);
    } else if (key == SERVICE && !strcmp(name, "Start") && length <= sizeof(serviceValue)) {
        serviceSize = length;
        serviceType = kind;
        memcpy(serviceValue, data, length);
    } else return ERROR_ACCESS_DENIED;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeSetWide(HKEY key, LPCWSTR name, DWORD reserved,
                               DWORD kind, const BYTE *data, DWORD length)
{
    if (lstrcmpW(name, L"Start")) return ERROR_FILE_NOT_FOUND;
    return fakeSet(key, "Start", reserved, kind, data, length);
}

static FARPROC WINAPI fakeExport(HMODULE module, LPCSTR name)
{
    if (!strcmp(name, "RegQueryValueExW")) return queryWide ? (FARPROC)fakeQueryWide : 0;
    if (!strcmp(name, "RegSetValueExW")) return (FARPROC)fakeSetWide;
    return GetProcAddress(module, name);
}

static LONG WINAPI fakeDeleteValue(HKEY key, LPCSTR name)
{
    if (key != BOOT || strcmp(name, "Record") || !size) return ERROR_FILE_NOT_FOUND;
    size = 0;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeDeleteKey(HKEY key, LPCSTR name)
{
    if (key != PARENT || strcmp(name, "Boot") || !boot) return ERROR_FILE_NOT_FOUND;
    if (size) return ERROR_ACCESS_DENIED;
    boot = 0;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeInfo(HKEY key, LPSTR lc, LPDWORD cl, LPDWORD r, LPDWORD children,
                            LPDWORD ml, LPDWORD mc, LPDWORD values, LPDWORD mv, LPDWORD mb,
                            LPDWORD sd, PFILETIME time)
{
    (void)lc; (void)cl; (void)r; (void)ml; (void)mc;
    (void)mv; (void)mb; (void)sd; (void)time;
    if (key != BOOT) return ERROR_ACCESS_DENIED;
    *children = 0;
    *values = !!size;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeClose(HKEY key)
{
    (void)key;
    return ERROR_SUCCESS;
}

static LONG WINAPI fakeFlush(HKEY key)
{
    (void)key;
    ++flushes;
    return failFlush ? ERROR_WRITE_FAULT : ERROR_SUCCESS;
}

#undef RegOpenKeyExA
#undef RegCreateKeyExA
#undef RegCloseKey
#undef RegQueryValueExA
#undef RegSetValueExA
#undef RegDeleteKeyA
#undef RegDeleteValueA
#undef RegQueryInfoKeyA
#undef RegFlushKey
#define RegOpenKeyExA fakeOpen
#define RegCreateKeyExA fakeCreate
#define RegCloseKey fakeClose
#define RegQueryValueExA fakeQuery
#define RegSetValueExA fakeSet
#define RegDeleteKeyA fakeDeleteKey
#define RegDeleteValueA fakeDeleteValue
#define RegQueryInfoKeyA fakeInfo
#define RegFlushKey fakeFlush
#define GetProcAddress fakeExport
#define RDCUB_WINDOWS_IO
#define RDCUB_FRONT_NT
#include "../bootconv/rdcubio.c"
#pragma comment(lib, "advapi32.lib")

static RDCUB_JOURNAL record;
static RDCUB_SOURCE source;

static void cleanFile(const RDCUB_WINDOWS *w, const char *relative, int directory)
{
    char path[MAX_PATH];
    if (installedPath(w, relative, path)) {
        if (directory) RemoveDirectoryA(path);
        else DeleteFileA(path);
    }
}

static void workerLaunch(RDCUB_WINDOWS *w)
{
    RDCUB_INPUT worker;
    RDCUB_VIEW view;
    char executable[MAX_PATH], copied[MAX_PATH];
    char command[] = "WORKER.EXE child";
    DWORD n = GetModuleFileNameA(0, executable, sizeof(executable));
    memset(&worker, 0, sizeof(worker));
    worker.Role = RDCUB_WORKER;
    strcpy(worker.Path, "WORKER.EXE");
    if (!n || n >= sizeof(executable) || !installedPath(w, worker.Path, copied) ||
        !CopyFileA(executable, copied, TRUE)) {
        CHECK(0);
        return;
    }
    if (readBlob(w->Source, worker.Path, RDCUB_MAX_IMAGE, &view)) {
        worker.Size = (RDCUB_U32)view.Size;
        RdcubSha256(view.Data, view.Size, worker.Expected);
        releaseBlob(0, view);
        CHECK(RdcubLaunchWorker(w, &worker, command) == RDCUB_DECLINED);
        worker.Expected[0] ^= 1;
        CHECK(RdcubLaunchWorker(w, &worker, command) == RDCUB_REFUSED);
    } else CHECK(0);
    CHECK(DeleteFileA(copied));
}

#include "bootnative_fixture.h"

static void sourceFixture(RDCUB_WINDOWS *w, RDCUB_INPUT *input, unsigned role,
                          const char *path, const void *data, unsigned size)
{
    memset(input, 0, sizeof(*input));
    input->Role = role;
    strcpy(input->Path, path);
    input->Size = size;
    RdcubSha256((const unsigned char *)data, size, input->Expected);
    memcpy(input->Actual, input->Expected, sizeof(input->Actual));
    CHECK(storeFile(w, path, data, size, FILE_ATTRIBUTE_NORMAL, 1));
}

static const char *checkNativeFile(RDCUB_WINDOWS *w, const char *service,
                                   const char *driver, int accepted, unsigned foreign,
                                   const char *expectedFile)
{
    RDCUB_OBSERVATION o;
    CONTROLLER_READ binding;
    unsigned proofs = RDCUB_DEPENDENCIES | RDCUB_RETENTION;
    memset(&o, 0, sizeof(o));
    memset(&binding, 0, sizeof(binding));
    o.ControllerKnown = o.DiskKnown = o.OwnershipKnown = o.SelectKnown = 1;
    o.Current = 1;
    o.Default = 2;
    strcpy(binding.Service, service);
    strcpy(binding.Driver, driver);
    binding.Count = 1;
    binding.Ids[0].Kind = RDCUB_CD_CONTROLLER;
    strcpy(binding.Ids[0].Id, "PCI\\VEN_1234");
    source.Proof = 0;
    observeNative(w, &o, &source, &binding);
    CHECK((source.Proof & proofs) == (accepted ? proofs : 0u));
    CHECK(o.Foreign == foreign);
    CHECK(!!o.NativeFailure == !accepted);
    CHECK(o.ServiceCount == (accepted ? 2u : 0u));
    if (expectedFile)
        CHECK(o.NativeFile && !strcmp(o.NativeFile, expectedFile));
    if (accepted) {
        CHECK(!o.NativeFile);
        CHECK(!strcmp(o.Services[0].Service, "rdcuxhci"));
        CHECK(!strcmp(o.Services[1].Service, "USBSTOR"));
        CHECK(o.IdCount == 5 && !strcmp(o.Ids[4].Service, "USBSTOR"));
        if (nativeFault == STORAGE_GROUP)
            CHECK(stateText(&o.Services[1].Group, "Boot Bus Extender"));
    }
    return o.NativeFailure ? o.NativeFailure : "";
}

static const char *checkNative(RDCUB_WINDOWS *w, const char *service, const char *driver,
                               int accepted, unsigned foreign)
{
    return checkNativeFile(w, service, driver, accepted, foreign, 0);
}

static void amd64Recipes(void)
{
    RDCUB_WINDOWS w;
    const char *media = getenv("RDCUB_TEST_USBSTOR_AMD64_DIR");
    RDCUB_SERVICE service;
    CONTROLLER_READ binding;
    RDCUB_VIEW view;
    char root[MAX_PATH];
    DWORD n = GetCurrentDirectoryA(sizeof(root), root);
    CHECK(n && n < sizeof(root));
    if (!n || n >= sizeof(root)) return;
    memset(&w, 0, sizeof(w));
    memset(&service, 0, sizeof(service));
    if (readBlob(root, "rdcuxhci-amd64.inf", RDCUB_MAX_IMAGE, &view)) {
        CHECK(amd64Inf(&w, view, &service));
        releaseBlob(0, view);
    } else CHECK(0);
    if (readBlob(root, "txtsetup-amd64.oem", RDCUB_MAX_IMAGE, &view)) {
        CHECK(nativeOem(&w, view, 1));
        releaseBlob(0, view);
    } else CHECK(0);
    memset(&binding, 0, sizeof(binding));
    /* A local media INF can replace the synthetic case without bundling it. */
    if (media) {
        n = GetFullPathNameA(media, sizeof(root), root, 0);
        if (n && n < sizeof(root) && readBlob(root, "usbstor.inf", RDCUB_MAX_IMAGE, &view)) {
            puts("Checking amd64 USBSTOR.INF from Windows media");
            CHECK(storageIds(&w, view, &binding, 1) && binding.Count == 3);
            releaseBlob(0, view);
        } else CHECK(0);
    } else {
        view.Data = (const unsigned char *)storage64;
        view.Size = sizeof(storage64) - 1;
        CHECK(storageIds(&w, view, &binding, 1) && binding.Count == 1);
    }
}

static void nativeObservation(RDCUB_WINDOWS *w)
{
    static const char *const dependencies[] = {
        "SYSTEM32\\DRIVERS\\USBD.SYS", "SYSTEM32\\DRIVERS\\HIDCLASS.SYS",
        "SYSTEM32\\DRIVERS\\HIDPARSE.SYS", "SYSTEM32\\DRIVERS\\USBSTOR.SYS"
    };
    static const char helper[] = "SYSTEM32\\DRIVERS\\RDCUHLPR.SYS";
    static const char driver[] = "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS";
    static const char classDriver[] = NATIVE_USB_CLASS "\\0000";
    static const char stock[] = "INF\\USBSTOR.INF";
    static const char installedInf[] = "INF\\oem0.inf";
    unsigned char image[1024], wrong[1024];
    char variant[sizeof(inf64)], oem[sizeof(oem64) + 40];
    char path[MAX_PATH];
    RDCUB_VIEW pe;
    unsigned i;
    HANDLE locked;
    if (!installedPath(w, "INF", path) || !CreateDirectoryA(path, 0) ||
        !installedPath(w, "SYSTEM32", path) || !CreateDirectoryA(path, 0) ||
        !installedPath(w, "SYSTEM32\\DRIVERS", path) || !CreateDirectoryA(path, 0)) {
        CHECK(0);
        return;
    }
    w->Family = RDCUB_NTX64;
    image64(image);
    memcpy(wrong, image, sizeof(image));
    wrong[68] = 0x4c;
    wrong[69] = 1;
    wrong[89] = 1;
    source.Count = 3;
    sourceFixture(w, &source.Input[0], RDCUB_XHC, "BOOT.SYS", image, sizeof(image));
    sourceFixture(w, &source.Input[1], RDCUB_INF, "BOOT.INF", inf64, sizeof(inf64) - 1);
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem64, sizeof(oem64) - 1);
    CHECK(storeFile(w, stock, storage64, sizeof(storage64) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    for (i = 0; i < sizeof(dependencies) / sizeof(dependencies[0]); ++i)
        CHECK(storeFile(w, dependencies[i], image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
    nativeMode = 32;
    checkNative(w, "", "", 1, 0);
    nativeMode |= 1 | 16;
    checkNative(w, "", "", 1, 0);
    nativeFault = 1;
    checkNative(w, "", "", 0, 0);
    nativeFault = 3;
    checkNative(w, "", "", 0, 1);
    nativeFault = 4;
    checkNative(w, "", "", 0, 1);
    nativeFault = STORAGE_GROUP;
    checkNative(w, "", "", 1, 0);
    for (i = STORAGE_GROUP_DIFFERS; i <= STORAGE_DEPENDS_GROUP; ++i) {
        nativeFault = i;
        checkNative(w, "", "", 0, 0);
    }
    nativeFault = STORAGE_VALUE_UNREADABLE;
    CHECK(strstr(checkNative(w, "", "", 0, 0), "Cannot read") != 0);
    nativeFault = HELPER_KEY_UNREADABLE;
    nativeMode |= 4;
    CHECK(strstr(checkNative(w, "", "", 0, 0), "Cannot read") != 0);
    nativeMode &= ~4u;
    nativeFault = 0;

    for (i = 0; i < sizeof(dependencies) / sizeof(dependencies[0]); ++i) {
        cleanFile(w, dependencies[i], 0);
        CHECK(strstr(checkNativeFile(w, "", "", 0, 0, dependencies[i]), "Cannot read") != 0);
        CHECK(storeFile(w, dependencies[i], wrong, sizeof(wrong), FILE_ATTRIBUTE_NORMAL, 1));
        CHECK(strstr(checkNativeFile(w, "", "", 0, 0, dependencies[i]), "invalid image") != 0);
        CHECK(storeFile(w, dependencies[i], image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
        if (installedPath(w, dependencies[i], path)) {
            locked = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
            CHECK(locked != INVALID_HANDLE_VALUE);
            if (locked != INVALID_HANDLE_VALUE) {
                CHECK(strstr(checkNativeFile(w, "", "", 0, 0, dependencies[i]),
                             "Cannot read") != 0);
                CloseHandle(locked);
            }
        } else CHECK(0);
    }
    checkNative(w, "", "", 1, 0);
    cleanFile(w, stock, 0);
    checkNative(w, "", "", 0, 0);
    strcpy(variant, storage64);
    memcpy(strstr(variant, "[Generic.NTamd64]") + 11, "x86  ", 5);
    CHECK(storeFile(w, stock, variant, (DWORD)strlen(variant), FILE_ATTRIBUTE_NORMAL, 1));
    checkNative(w, "", "", 0, 0);
    CHECK(storeFile(w, stock, storage64, sizeof(storage64) - 1, FILE_ATTRIBUTE_NORMAL, 1));

    cleanFile(w, "BOOT.INF", 0);
    checkNative(w, "", "", 0, 0);
    strcpy(variant, inf64);
    strstr(variant, "AddService=rdcuxhci")[11] = 'f';
    sourceFixture(w, &source.Input[1], RDCUB_INF, "BOOT.INF", variant, (unsigned)strlen(variant));
    checkNative(w, "", "", 0, 0);
    sourceFixture(w, &source.Input[1], RDCUB_INF, "BOOT.INF", inf64, sizeof(inf64) - 1);
    strcpy(oem, oem64);
    *strstr(oem, "scsi=RDCUXHCI") = ';';
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem, (unsigned)strlen(oem));
    checkNative(w, "", "", 0, 0);
    strcpy(oem, oem64);
    *strstr(oem, "inf=d1") = ';';
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem, (unsigned)strlen(oem));
    checkNative(w, "", "", 0, 0);
    strcpy(oem, oem64);
    *strstr(oem, "catalog=d1") = ';';
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem, (unsigned)strlen(oem));
    checkNative(w, "", "", 0, 0);
    strcpy(oem, oem64);
    strcat(oem, "[Files.scsi.RDCUXHCI]\n");
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem, (unsigned)strlen(oem));
    checkNative(w, "", "", 0, 0);
    strcpy(oem, oem64);
    strcat(oem, "[HardwareIds.scsi.RDCUXHCI]\n");
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem, (unsigned)strlen(oem));
    checkNative(w, "", "", 0, 0);
    strcpy(oem, oem64);
    strcat(oem, "#id=\"USB\\FOREIGN\",\"foreign\"\n");
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem, (unsigned)strlen(oem));
    checkNative(w, "", "", 0, 0);
    sourceFixture(w, &source.Input[2], RDCUB_OEM, "BOOT.OEM", oem64, sizeof(oem64) - 1);

    for (i = 0; i < 4; ++i) {
        static const unsigned offsets[] = {560, 594, 640, 800};
        memcpy(wrong, image, sizeof(image));
        wrong[offsets[i]] = 0;
        sourceFixture(w, &source.Input[0], RDCUB_XHC, "BOOT.SYS", wrong, sizeof(wrong));
        checkNative(w, "", "", 0, 0);
    }
    memcpy(wrong, image, sizeof(image));
    /* Keep the low RVA so ignoring the ordinal flag would match the name. */
    fixture32(wrong + 580, 0x80000000u);
    pe.Data = wrong;
    pe.Size = sizeof(wrong);
    CHECK(!nativeResolver(pe));
    fixture32(wrong + 584, 0x1050);
    CHECK(nativeResolver(pe));
    fixture32(wrong + 584, 0);
    sourceFixture(w, &source.Input[0], RDCUB_XHC, "BOOT.SYS", wrong, sizeof(wrong));
    checkNative(w, "", "", 0, 0);
    memcpy(wrong, image, sizeof(image));
    memset(wrong + 560, 0, sizeof("ntoskrnl.exe"));
    memcpy(wrong + 560, "hal.dll", sizeof("hal.dll"));
    sourceFixture(w, &source.Input[0], RDCUB_XHC, "BOOT.SYS", wrong, sizeof(wrong));
    checkNative(w, "", "", 0, 0);
    memcpy(wrong, image, sizeof(image));
    pe.Size = 528;
    CHECK(!nativeResolver(pe));
    pe.Size = sizeof(wrong);
    fixture32(wrong + 64 + 24 + 124, 19);
    sourceFixture(w, &source.Input[0], RDCUB_XHC, "BOOT.SYS", wrong, sizeof(wrong));
    checkNative(w, "", "", 0, 0);
    fixture32(wrong + 64 + 24 + 124, 40);
    wrong[68] = 0x4c;
    wrong[69] = 1;
    wrong[89] = 1;
    CHECK(RdcubSourceMachine(0, RDCUB_XHC, pe) == RDCUB_X86);
    CHECK(!nativeResolver(pe));
    sourceFixture(w, &source.Input[0], RDCUB_XHC, "BOOT.SYS", wrong, sizeof(wrong));
    checkNative(w, "", "", 0, 0);
    sourceFixture(w, &source.Input[0], RDCUB_XHC, "BOOT.SYS", image, sizeof(image));

    nativeMode |= 4;
    checkNative(w, "", "", 0, 1);
    nativeMode &= ~4u;
    CHECK(storeFile(w, helper, image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
    checkNative(w, "", "", 0, 1);
    CHECK(installedPath(w, helper, path));
    locked = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    CHECK(locked != INVALID_HANDLE_VALUE);
    if (locked != INVALID_HANDLE_VALUE) {
        CHECK(strstr(checkNative(w, "", "", 0, 0), "Cannot read") != 0);
        CloseHandle(locked);
    }
    cleanFile(w, helper, 0);
    nativeMode |= 2 | 8;
    checkNative(w, "rdcuxhci", classDriver, 0, 1);
    CHECK(storeFile(w, installedInf, inf64, sizeof(inf64) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    checkNative(w, "rdcuxhci", classDriver, 0, 1);
    CHECK(storeFile(w, driver, image, sizeof(image), FILE_ATTRIBUTE_NORMAL, 1));
    checkNative(w, "rdcuxhci", classDriver, 1, 0);
    checkNative(w, "foreign", classDriver, 0, 1);
    checkNative(w, "", "", 0, 1);
    w->Committed = 1;
    checkNative(w, "rdcuxhci", "", 1, 0);
    checkNative(w, "rdcuxhci", classDriver, 1, 0);
    CHECK(installedPath(w, installedInf, path));
    locked = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    CHECK(locked != INVALID_HANDLE_VALUE);
    if (locked != INVALID_HANDLE_VALUE) {
        CHECK(strstr(checkNative(w, "rdcuxhci", classDriver, 0, 0), "Cannot read") != 0);
        CloseHandle(locked);
    }
    nativeFault = BINDING_INF_PATH_UNREADABLE;
    CHECK(strstr(checkNative(w, "rdcuxhci", classDriver, 0, 0), "Cannot read") != 0);
    nativeFault = 0;
    w->Committed = 0;
    CHECK(storeFile(w, installedInf, variant, (DWORD)strlen(variant), FILE_ATTRIBUTE_NORMAL, 1));
    checkNative(w, "rdcuxhci", classDriver, 0, 1);
    CHECK(storeFile(w, installedInf, inf64, sizeof(inf64) - 1, FILE_ATTRIBUTE_NORMAL, 1));
    nativeFault = 2;
    checkNative(w, "rdcuxhci", classDriver, 0, 1);
    nativeFault = 5;
    checkNative(w, "rdcuxhci", classDriver, 0, 1);
    nativeFault = 0;
    CHECK(storeFile(w, driver, wrong, sizeof(wrong), FILE_ATTRIBUTE_NORMAL, 1));
    checkNative(w, "rdcuxhci", classDriver, 0, 1);
    nativeMode = 0;
    cleanFile(w, driver, 0);
    cleanFile(w, installedInf, 0);
    cleanFile(w, stock, 0);
    cleanFile(w, "INF", 1);
    for (i = 0; i < sizeof(dependencies) / sizeof(dependencies[0]); ++i)
        cleanFile(w, dependencies[i], 0);
    cleanFile(w, "SYSTEM32\\DRIVERS", 1);
    cleanFile(w, "SYSTEM32", 1);
    cleanFile(w, "BOOT.SYS", 0);
    cleanFile(w, "BOOT.INF", 0);
    cleanFile(w, "BOOT.OEM", 0);
}

/* Exercise the worker's refusal output with a synthetic observation and
 * the real planner. The incomplete source triggers RDCUB_SOURCE_BAD. */
static const char *consoleFailure, *consoleFile;
static char consoleOutput[1024];
static size_t consoleSize;

static unsigned consoleObserve(RDCUB_WINDOWS *w, const char *controller,
                               RDCUB_OBSERVATION *o, RDCUB_SOURCE *input,
                               RDCUB_JOURNAL *file, RDCUB_JOURNAL *mirror)
{
    (void)controller;
    (void)file;
    (void)mirror;
    memset(o, 0, sizeof(*o));
    memset(input, 0, sizeof(*input));
    o->Os = RDCUB_OS_2003;
    o->Width = RDCUB_AMD64;
    o->JournalKnown = o->Running = o->SafeTarget = o->DiskKnown = 1;
    o->ControllerKnown = o->Eligible = o->OwnershipKnown = o->Admin = o->SelectKnown = 1;
    o->Controller = RDCUB_XHCI;
    o->Current = o->Default = o->LastKnownGood = 1;
    o->Volume[0] = o->Disk[0] = o->PathIdentity[0] = 1;
    strcpy(o->DiskId, "disk");
    strcpy(o->ControllerId, "PCI\\VEN_1234");
    o->Read = RdcubReadTarget;
    o->Snapshot = w;
    input->Family = RDCUB_NTX64;
    o->Sources = input;
    o->SourceCount = 1;
    o->NativeFailure = consoleFailure;
    o->NativeFile = consoleFile;
    return 0;
}

static BOOL WINAPI consoleWrite(HANDLE handle, LPCVOID data, DWORD size,
                                LPDWORD written, LPOVERLAPPED overlapped)
{
    (void)handle;
    (void)overlapped;
    if (size >= sizeof(consoleOutput) - consoleSize) return FALSE;
    memcpy(consoleOutput + consoleSize, data, size);
    consoleSize += size;
    consoleOutput[consoleSize] = 0;
    *written = size;
    return TRUE;
}

#undef RDCUB_FRONT_NT
#define RdcubObserve consoleObserve
#define WriteFile consoleWrite
#define main workerMain
#include "../bootconv/rdcuboot.c"
#undef main
#undef WriteFile
#undef RdcubObserve

static void refusalOutput(void)
{
    static const char fallback[] =
        "Cannot verify the installed boot dependencies and USBSTOR retention.\r\n";
    static const char detail[] = "Cannot read the installed boot dependency.";
    static const char dependency[] = "SYSTEM32\\DRIVERS\\USBD.SYS";
    char expected[160];
    OPTIONS options;
    RDCUB_WINDOWS w;
    unsigned scenario;
    memset(&options, 0, sizeof(options));
    options.List = 1;
    memset(&w, 0, sizeof(w));
    w.Family = RDCUB_NTX64;
    for (scenario = 0; scenario < 3; ++scenario) {
        consoleSize = 0;
        consoleFailure = scenario ? detail : 0;
        consoleFile = scenario == 2 ? dependency : 0;
        CHECK(execute(&w, &options) == RDCUB_REFUSED);
        CHECK(outputOk);
        CHECK(!!strstr(consoleOutput, fallback) == (scenario == 0));
        if (scenario) {
            sprintf(expected, "%s\r\n%s", detail, scenario == 2 ? dependency : "");
            CHECK(strstr(consoleOutput, expected) != 0);
            CHECK(!!strstr(consoleOutput, dependency) == (scenario == 2));
        } else {
            CHECK(!strstr(consoleOutput, detail));
        }
    }
}

int main(int argc, char **argv)
{
    static const unsigned char old[] = "abc", new[] = "xyz";
    RDCUB_WINDOWS w;
    RDCUB_TRANSACTION_IO io;
    RDCUB_VIEW readback;
    RDCUB_OP op;
    RDCUB_STATE read;
    char backup[RDCUB_PATH];
    DWORD n;
    if (argc == 2 && !strcmp(argv[1], "child")) return RDCUB_DECLINED;
    memset(&w, 0, sizeof(w));
    n = GetCurrentDirectoryA(sizeof(w.Windows), w.Windows);
    if (!n || n + 18 >= sizeof(w.Windows)) return 1;
    sprintf(w.Windows + n, "\\BC%06lX.TST", GetCurrentProcessId() & 0xffffffUL);
    if (!CreateDirectoryA(w.Windows, 0)) return 1;
    strcpy(w.Source, w.Windows);
    w.Family = RDCUB_NTX86;
    w.TransactionSource = &source;
    RdcubWindowsTransaction(&w, &io);

    CHECK(io.Reserve(io.Context) == RDCUB_OK);
    CHECK(io.Reserve(io.Context) == RDCUB_REFUSED);
    CHECK(io.Save(io.Context, RDCUB_COPY_FILE, old, sizeof(old)));
    CHECK(io.Save(io.Context, RDCUB_COPY_FILE, new, sizeof(new)));
    if (readBlob(w.Windows, RDCUB_RESTORE_PATH, RDCUB_MAX_WIRE, &readback)) {
        CHECK(readback.Size == sizeof(new) && !memcmp(readback.Data, new, sizeof(new)));
        releaseBlob(0, readback);
    } else CHECK(0);
    CHECK(io.Save(io.Context, RDCUB_COPY_MIRROR, old, sizeof(old)));
    CHECK(size == sizeof(old) && !memcmp(value, old, sizeof(old)) && flushes == 1);
    failFlush = 1;
    CHECK(!io.Save(io.Context, RDCUB_COPY_MIRROR, new, sizeof(new)));
    failFlush = 0;
    record.Plan.BootAbsent = 1;
    CHECK(io.RemoveMirror(io.Context, &record) && !boot);

    memset(&op, 0, sizeof(op));
    op.Target.Kind = RDCUB_VALUE;
    strcpy(op.Target.Path, "SYSTEM\\ControlSet001\\Services\\USBSTOR");
    strcpy(op.Target.Name, "Start");
    serviceSize = sizeof(old);
    serviceType = RDCUB_BINARY;
    memcpy(serviceValue, old, sizeof(old));
    CHECK(!io.Read(io.Context, &op.Target, &read));
    queryWide = 1;
    CHECK(io.Read(io.Context, &op.Target, &op.Old));
    CHECK(op.Old.Present && op.Old.Size == sizeof(old));
    serviceSize = sizeof(serviceValue);
    CHECK(io.Read(io.Context, &op.Target, &read) && read.Size == sizeof(serviceValue));
    serviceSize = sizeof(old);
    op.New = op.Old;
    memcpy(op.New.Bytes, new, sizeof(new));
    CHECK(io.Write(io.Context, &op, 0));
    CHECK(!memcmp(serviceValue, new, sizeof(new)));
    CHECK(io.Write(io.Context, &op, 1));
    CHECK(!memcmp(serviceValue, old, sizeof(old)));

    memset(&op, 0, sizeof(op));
    op.Target.Kind = RDCUB_FILE;
    strcpy(op.Target.Path, "TARGET.SYS");
    CHECK(storeFile(&w, op.Target.Path, old, sizeof(old), FILE_ATTRIBUTE_NORMAL, 0));
    CHECK(io.Read(io.Context, &op.Target, &op.Old) && op.Old.Present);
    op.Backup = 1;
    CHECK(io.SaveBackup(io.Context, &op));
    CHECK(!io.SaveBackup(io.Context, &op));
    CHECK(io.CheckBackup(io.Context, &op));
    CHECK(storeFile(&w, "SOURCE.SYS", new, sizeof(new), FILE_ATTRIBUTE_NORMAL, 0));
    strcpy(source.Input[0].Path, "SOURCE.SYS");
    source.Count = 1;
    source.Input[0].Role = op.SourceRole = RDCUB_XHC;
    source.Input[0].Size = sizeof(new);
    RdcubSha256(new, sizeof(new), source.Input[0].Expected);
    op.New = op.Old;
    memcpy(op.New.Bytes, source.Input[0].Expected, sizeof(RDCUB_HASH));
    CHECK(io.CheckSource(io.Context, &source.Input[0]));
    CHECK(io.Write(io.Context, &op, 0));
    CHECK(io.Write(io.Context, &op, 1));
    CHECK(io.Read(io.Context, &op.Target, &read) &&
          !memcmp(read.Bytes, op.Old.Bytes, sizeof(RDCUB_HASH)));
    CHECK(storeFile(&w, "SOURCE.SYS", old, sizeof(old), FILE_ATTRIBUTE_NORMAL, 1));
    CHECK(!io.CheckSource(io.Context, &source.Input[0]));
    CHECK(!io.Write(io.Context, &op, 0));
    if (backupPath(&op, backup)) cleanFile(&w, backup, 0);
    cleanFile(&w, "SOURCE.SYS", 0);
    cleanFile(&w, "TARGET.SYS", 0);
    cleanFile(&w, RDCUB_RESTORE_PATH, 0);
    cleanFile(&w, RDCUB_RESTORE_FILES, 1);
    cleanFile(&w, "RDCUBAK", 1);
    memset(&op, 0, sizeof(op));
    op.Target.Kind = RDCUB_INI;
    strcpy(op.Target.Path, "SYSTEM.INI");
    CHECK(storeFile(&w, op.Target.Path, old, sizeof(old), FILE_ATTRIBUTE_ARCHIVE, 0));
    CHECK(io.Read(io.Context, &op.Target, &op.Old) &&
          op.Old.Present && op.Old.Type == FILE_ATTRIBUTE_ARCHIVE);
    op.New = op.Old;
    memcpy(op.New.Bytes, new, sizeof(new));
    CHECK(io.Write(io.Context, &op, 0));
    CHECK(io.Write(io.Context, &op, 1));
    CHECK(io.Read(io.Context, &op.Target, &read) && read.Type == FILE_ATTRIBUTE_ARCHIVE &&
          read.Size == sizeof(old) && !memcmp(read.Bytes, old, sizeof(old)));
    cleanFile(&w, op.Target.Path, 0);
    workerLaunch(&w);
    amd64Recipes();
    refusalOutput();
    nativeObservation(&w);
    CHECK(RemoveDirectoryA(w.Windows));
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
