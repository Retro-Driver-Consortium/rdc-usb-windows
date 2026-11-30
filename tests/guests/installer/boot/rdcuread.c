/*
 * Read native NT BOOT operation paths. Use the plan only to select targets.
 * RdcubSha256 is the shared digest primitive; all observations are made here.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdcubcp.h"

static int absent(DWORD status)
{
    if (status != ERROR_FILE_NOT_FOUND && status != ERROR_PATH_NOT_FOUND)
        return 0;
    return printf("absent\n") >= 0;
}

static int dataState(DWORD type, DWORD size, const BYTE *data, int file)
{
    DWORD i, count = file ? sizeof(RDCUB_HASH) : size;

    if (printf("type %lu, size %lu", type, size) < 0) return 0;
    if (count && fputs(file ? ", SHA-256 " : ", bytes ", stdout) == EOF) return 0;
    for (i = 0; i < count; ++i)
        if (printf("%02x", (unsigned)data[i]) < 0) return 0;
    return putchar('\n') != EOF;
}

static int readRegistry(char *target, int keyOnly)
{
    HKEY key;
    char *name = strrchr(target, '\\');
    WCHAR wide[RDCUB_NAME];
    BYTE data[RDCUB_DATA];
    DWORD type = 0, size = 0;
    LONG status;

    if (!keyOnly) {
        if (!name || !name[1] ||
            !MultiByteToWideChar(CP_ACP, 0, name + 1, -1, wide, RDCUB_NAME))
            return 0;
        *name = 0;
    }
    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, target, 0, KEY_QUERY_VALUE, &key);
    if (status != ERROR_SUCCESS) return absent(status);
    if (!keyOnly) {
        size = sizeof(data);
        status = RegQueryValueExW(key, wide, NULL, &type, data, &size);
    }
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) return absent(status);
    return dataState(type, size, data, 0);
}

static int readFile(const char *target)
{
    char path[MAX_PATH];
    UINT len = GetWindowsDirectoryA(path, MAX_PATH);
    HANDLE handle;
    BY_HANDLE_FILE_INFORMATION info;
    BYTE *data;
    DWORD got;
    RDCUB_HASH hash;
    int ok = 0;

    if (!len || len >= MAX_PATH || len + 1 + strlen(target) >= MAX_PATH) return 0;
    if (path[len - 1] != '\\') strcat(path, "\\");
    strcat(path, target);
    handle = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (handle == INVALID_HANDLE_VALUE) return absent(GetLastError());
    if (GetFileInformationByHandle(handle, &info) && !info.nFileSizeHigh &&
        info.nFileSizeLow <= RDCUB_MAX_IMAGE) {
        data = (BYTE *)malloc(info.nFileSizeLow ? info.nFileSizeLow : 1);
        if (data) {
            if (ReadFile(handle, data, info.nFileSizeLow, &got, NULL) &&
                got == info.nFileSizeLow) {
                RdcubSha256(data, got, hash);
                ok = dataState(info.dwFileAttributes, got, hash, 1);
            }
            free(data);
        }
    }
    CloseHandle(handle);
    return ok;
}

static int snapshot(FILE *plan)
{
    static char line[RDCUB_PATH + RDCUB_NAME + 4 * RDCUB_DATA + 128];
    char *separator, *end;
    unsigned count = 0;
    int registry, keyOnly;

    while (fgets(line, sizeof(line), plan)) {
        end = strchr(line, '\n');
        if (!end) return 0;
        *end = 0;
        separator = strstr(line, "  ");
        if (!separator || !strstr(separator + 2, " -> ")) continue;
        *separator = 0;
        registry = !_strnicmp(line, "SYSTEM\\ControlSet", 17);
        if ((!registry && _strnicmp(line, "System32\\drivers\\", 17) &&
             _strnicmp(line, "INF\\", 4)) || strchr(line, ':') ||
            strchr(line, '/') || strstr(line, ".."))
            return 0;
        /* All planned keys are creations. The plan never creates a
         * REG_NONE value with no data. */
        keyOnly = !strcmp(separator + 2, "absent -> type 0, size 0");
        if (++count > RDCUB_MAX_OPS || printf("%s  ", line) < 0 ||
            !(registry ? readRegistry(line, keyOnly) : readFile(line))) {
            fputs("state read failed\n", stderr);
            return 0;
        }
    }
    return count != 0 && !ferror(plan);
}

static int usbStorageService(void)
{
    HKEY key;
    DWORD type, value, size = sizeof(value);
    LONG status;
    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                          "SYSTEM\\CurrentControlSet\\Services\\USBSTOR", 0, KEY_QUERY_VALUE, &key);
    if (status != ERROR_SUCCESS) return 0;
    status = RegQueryValueExA(key, "Type", NULL, &type, (LPBYTE)&value, &size);
    RegCloseKey(key);
    return status == ERROR_SUCCESS && type == REG_DWORD && size == sizeof(value) && value == 1;
}

static BOOL CALLBACK closeStickWindow(HWND window, LPARAM drive)
{
    char kind[32], title[MAX_PATH], suffix[] = "(D:)";
    int len;
    const char *root = (const char *)drive;
    if (!GetClassNameA(window, kind, sizeof(kind)) ||
        (strcmp(kind, "CabinetWClass") && strcmp(kind, "ExploreWClass"))) return TRUE;
    len = GetWindowTextA(window, title, sizeof(title));
    suffix[1] = root[0];
    if (!_stricmp(title, root) ||
        (len >= 5 && title[len - 5] == ' ' && !_stricmp(title + len - 4, suffix)))
        PostMessageA(window, WM_CLOSE, 0, 0);
    return TRUE;
}

static int prepareWindows(const char *marker, DWORD seconds)
{
    static const char *const drivers[] = {
        RDCUB_NT_DEPENDENCIES("")
    };
    char path[MAX_PATH], drive[] = "D:\\P0000000.TAG", driveRoot[] = "D:\\";
    unsigned i, root, present = 0;
    unsigned all = (1u << (sizeof(drivers) / sizeof(drivers[0]))) - 1;
    DWORD started, elapsed;
    int service = 0, volume = 0, announced = 0;
    if (strlen(marker) != strlen(drive + 3) ||
        strspn(marker, "0123456789abcdefP.TAG") != strlen(marker)) return 0;
    strcpy(drive + 3, marker);
    root = GetSystemDirectoryA(path, sizeof(path));
    if (!root || root + sizeof("\\drivers\\HIDCLASS.SYS") > sizeof(path)) return 0;
    strcat(path, "\\drivers\\");
    root = (unsigned)strlen(path);
    started = GetTickCount();
    for (;;) {
        present = 0;
        volume = 0;
        service = usbStorageService();
        for (i = 0; i < sizeof(drivers) / sizeof(drivers[0]); ++i) {
            DWORD attrs;
            strcpy(path + root, drivers[i]);
            attrs = GetFileAttributesA(path);
            if (attrs != (DWORD)-1 && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
                present |= 1u << i;
        }
        for (drive[0] = 'D'; drive[0] <= 'Z'; ++drive[0]) {
            driveRoot[0] = drive[0];
            if (GetDriveTypeA(driveRoot) == DRIVE_REMOVABLE &&
                GetFileAttributesA(drive) != (DWORD)-1) {
                volume = 1;
                EnumWindows(closeStickWindow, (LPARAM)driveRoot);
                break;
            }
        }
        if (volume && !announced) {
            printf("GR1 PREP MOUNTED %s\n", marker);
            fflush(stdout);
            announced = 1;
        }
        elapsed = GetTickCount() - started;
        if ((service && volume && present == all) || elapsed >= seconds * 1000)
            break;
        Sleep(1000);
    }
    printf("Preparation wait: %lu ms\n", elapsed);
    printf("USBSTOR service: %s\n", service ? "kernel driver" : "missing or invalid");
    printf("Preparation stick: %s\n", volume ? "mounted" : "not mounted");
    for (i = 0; i < sizeof(drivers) / sizeof(drivers[0]); ++i)
        printf("%s: %s\n", drivers[i], present & (1u << i) ? "present" : "missing");
    return service && volume && present == all;
}

int main(int argc, char **argv)
{
    FILE *plan;
    int ok;

    if (argc == 2 && !strcmp(argv[1], "/close-startup")) {
        HWND window = FindWindowA(NULL, "Manage Your Server");
        return window && !PostMessageA(window, WM_CLOSE, 0, 0) ? 1 : 0;
    }
    if (argc == 4 && !strcmp(argv[1], "/prepare")) {
        char *end;
        unsigned long seconds = strtoul(argv[3], &end, 10);
        if (!seconds || seconds > 1200 || *end) return 1;
        SetErrorMode(SEM_FAILCRITICALERRORS);
        return prepareWindows(argv[2], seconds) ? 0 : 1;
    }
    if (argc != 2) return 1;
    plan = fopen(argv[1], "r");
    if (!plan) return 1;
    ok = snapshot(plan);
    fclose(plan);
    return ok && fflush(stdout) == 0 ? 0 : 1;
}
