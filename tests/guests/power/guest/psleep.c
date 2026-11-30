/*
 * psleep.c - the power reading's sleep tool (tests/guests/power/README.md).
 * Test code, not a driver or program of this project. Win32 console
 * program, built with MSVC 6.0 by build-psleep.cmd.
 *
 *   PSLEEP s3 [file]  standby: SetSuspendState(FALSE, FALSE, FALSE)
 *   PSLEEP s4     hibernation: SetSuspendState(TRUE, FALSE, FALSE)
 *
 * Windows 9x can use SetSystemPowerState when SetSuspendState is absent.
 *
 * The shut down privilege is enabled first (SetSuspendState fails without
 * it). SetSuspendState returns after the wake. powrprof.dll is loaded and
 * the call looked up at run time.
 *
 * With a file, read before S3 and compare data through the same handle
 * after wake. The guest reports PASS for the same data and LOST for a
 * failed read. Both exit 0 after a successful sleep. Different data
 * exits 2.
 *
 * Exit codes: 0 the call succeeded, 1 bad arguments, 2 the call, its
 * preparation or the retained data comparison failed.
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef BOOLEAN (WINAPI *PF_SUSPEND)(BOOLEAN, BOOLEAN, BOOLEAN);

typedef BOOL (WINAPI *PF_OPEN_TOKEN)(HANDLE, DWORD, PHANDLE);
typedef BOOL (WINAPI *PF_LOOKUP_PRIV)(LPCSTR, LPCSTR, PLUID);
typedef BOOL (WINAPI *PF_ADJUST_PRIV)(HANDLE, BOOL, PTOKEN_PRIVILEGES,
                                      DWORD, PTOKEN_PRIVILEGES, PDWORD);

static int privilege(void)
{
    HMODULE advapi;
    PF_OPEN_TOKEN open_token;
    PF_LOOKUP_PRIV lookup_priv;
    PF_ADJUST_PRIV adjust_priv;
    HANDLE tok;
    TOKEN_PRIVILEGES tp;
    if (GetVersion() & 0x80000000UL)
        return 1;  /* Windows 9x has no NT process token to adjust. */
    advapi = LoadLibraryA("advapi32.dll");
    if (!advapi)
        return 0;
    open_token = (PF_OPEN_TOKEN)GetProcAddress(advapi, "OpenProcessToken");
    lookup_priv = (PF_LOOKUP_PRIV)GetProcAddress(advapi, "LookupPrivilegeValueA");
    adjust_priv = (PF_ADJUST_PRIV)GetProcAddress(advapi, "AdjustTokenPrivileges");
    if (!open_token || !lookup_priv || !adjust_priv)
        return 0;
    if (!open_token(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        printf("PSLEEP: OpenProcessToken error %lu\n", GetLastError());
        return 0;
    }
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (!lookup_priv(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid)) {
        printf("PSLEEP: LookupPrivilegeValue error %lu\n", GetLastError());
        CloseHandle(tok);
        return 0;
    }
    adjust_priv(tok, FALSE, &tp, 0, NULL, NULL);
    if (GetLastError() != ERROR_SUCCESS) {
        printf("PSLEEP: AdjustTokenPrivileges error %lu\n", GetLastError());
        CloseHandle(tok);
        return 0;
    }
    CloseHandle(tok);
    return 1;
}

/* Read around standby through one uncached handle. The 4K buffer is
 * aligned by VirtualAlloc for volumes with either 512-byte or 4K sectors. */
typedef BOOL (WINAPI *PF_SYSTEM_POWER)(BOOL, BOOL);

static BOOLEAN enter_standby(PF_SUSPEND sleep, PF_SYSTEM_POWER system_power)
{
    if (sleep != NULL)
        return sleep(FALSE, FALSE, FALSE);
    return (BOOLEAN)(system_power(TRUE, FALSE) != FALSE);
}

static int standby_with_file(PF_SUSPEND sleep, PF_SYSTEM_POWER system_power,
                             const char *path)
{
    BYTE before[4096];
    BYTE *buffer;
    HANDLE file;
    DWORD got;
    DWORD share;
    int rc = 2;

    buffer = (BYTE *)VirtualAlloc(NULL, sizeof(before), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (buffer == NULL) {
        printf("PSLEEP: VirtualAlloc error %lu\n", GetLastError());
        return rc;
    }
    share = FILE_SHARE_READ | FILE_SHARE_WRITE;
    if (!(GetVersion() & 0x80000000UL))
        share |= FILE_SHARE_DELETE;
    file = CreateFileA(path, GENERIC_READ, share,
                       NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        printf("PSLEEP: open before standby error %lu\n", GetLastError());
    } else {
        if (!ReadFile(file, buffer, sizeof(before), &got, NULL) || got != sizeof(before)) {
            printf("PSLEEP: read before standby failed\n");
        } else {
            memcpy(before, buffer, sizeof(before));
            printf("PSLEEP: retained handle opened and read\n");
            fflush(stdout);
            if (!enter_standby(sleep, system_power)) {
                printf("PSLEEP: standby request returned FALSE, error %lu\n", GetLastError());
            } else if (SetFilePointer(file, 0, NULL, FILE_BEGIN) != 0 ||
                       !ReadFile(file, buffer, sizeof(before), &got, NULL)) {
                printf("PSLEEP: retained read LOST, error %lu\n", GetLastError());
                rc = 0;
            } else if (got == sizeof(before) && memcmp(before, buffer, sizeof(before)) == 0) {
                printf("PSLEEP: retained read PASS\n");
                rc = 0;
            } else {
                printf("PSLEEP: retained read returned different data\n");
            }
        }
        CloseHandle(file);
    }
    VirtualFree(buffer, 0, MEM_RELEASE);
    return rc;
}

int main(int argc, char **argv)
{
    HMODULE m;
    PF_SUSPEND f;
    PF_SYSTEM_POWER system_power;
    BOOLEAN hib;
    if ((argc != 2 && argc != 3) || (_stricmp(argv[1], "s3") != 0 && _stricmp(argv[1], "s4") != 0) ||
        (argc == 3 && _stricmp(argv[1], "s3") != 0)) {
        printf("usage: PSLEEP s3 [file] | s4\n");
        return 1;
    }
    hib = (BOOLEAN)(_stricmp(argv[1], "s4") == 0);
    m = LoadLibraryA("powrprof.dll");
    f = m ? (PF_SUSPEND)GetProcAddress(m, "SetSuspendState") : NULL;
    system_power = NULL;
    if (!f && argc == 3)
        system_power = (PF_SYSTEM_POWER)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                                     "SetSystemPowerState");
    if (!f && !system_power) {
        printf("PSLEEP: no suspend entry point\n");
        return 2;
    }
    if (!privilege())
        return 2;
    if (argc == 3)
        return standby_with_file(f, system_power, argv[2]);
    printf("PSLEEP: SetSuspendState(%s, FALSE, FALSE)\n", hib ? "TRUE" : "FALSE");
    fflush(stdout);
    if (!f(hib, FALSE, FALSE)) {
        printf("PSLEEP: SetSuspendState returned FALSE, error %lu\n", GetLastError());
        return 2;
    }
    printf("PSLEEP: SetSuspendState returned TRUE\n");
    return 0;
}
