/*
 * psleep.c - the power reading's sleep tool (tests/guests/power/README.md).
 * Test code, not a driver or program of this project. Win32 console
 * program, built with MSVC 6.0 by build-psleep.cmd.
 *
 *   PSLEEP s3 [file [uas-file prun-pid]]  standby: SetSuspendState(FALSE, FALSE, FALSE)
 *   PSLEEP s4     hibernation: SetSuspendState(TRUE, FALSE, FALSE)
 *
 * Windows 9x can use SetSystemPowerState when SetSuspendState is absent.
 *
 * The shut down privilege is enabled first (SetSuspendState fails without
 * it). SetSuspendState returns after the wake. powrprof.dll is loaded and
 * the call looked up at run time.
 *
 * With a file, read before S3 and compare data through the same handle
 * after wake. With both files, read again after the wake settles.
 * The guest reports PASS for the same data and LOST for a
 * failed read. Both exit 0 after a successful sleep. Different data
 * exits 2.
 *
 * Exit codes: 0 the call succeeded, 1 bad arguments, 2 the call, its
 * preparation, wake marker or retained data comparison failed.
 */

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef BOOLEAN (WINAPI *PF_SUSPEND)(BOOLEAN, BOOLEAN, BOOLEAN);

typedef BOOL (WINAPI *PF_OPEN_TOKEN)(HANDLE, DWORD, PHANDLE);
typedef BOOL (WINAPI *PF_LOOKUP_PRIV)(LPCSTR, LPCSTR, PLUID);
typedef BOOL (WINAPI *PF_ADJUST_PRIV)(HANDLE, BOOL, PTOKEN_PRIVILEGES,
                                      DWORD, PTOKEN_PRIVILEGES, PDWORD);

/* Win32 user mode, no caller-held lock. */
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

/* Win32 user mode, no caller-held lock. */
static BOOLEAN enter_standby(PF_SUSPEND sleep, PF_SYSTEM_POWER system_power)
{
    if (sleep != NULL)
        return sleep(FALSE, FALSE, FALSE);
    return (BOOLEAN)(system_power(TRUE, FALSE) != FALSE);
}

typedef struct held_file {
    HANDLE file;
    BYTE before[4096];
} HELD_FILE;

/* Win32 user mode, no caller-held lock. */
static int open_held(HELD_FILE *held, const char *path, BYTE *buffer)
{
    DWORD got;
    DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;
    if (!(GetVersion() & 0x80000000UL))
        share |= FILE_SHARE_DELETE;
    held->file = CreateFileA(path, GENERIC_READ, share, NULL, OPEN_EXISTING,
                             FILE_FLAG_NO_BUFFERING, NULL);
    if (held->file == INVALID_HANDLE_VALUE) {
        printf("PSLEEP: open before standby error %lu (%s)\n", GetLastError(), path);
        return 0;
    }
    if (!ReadFile(held->file, buffer, sizeof(held->before), &got, NULL) ||
        got != sizeof(held->before)) {
        printf("PSLEEP: read before standby failed (%s)\n", path);
        return 0;
    }
    memcpy(held->before, buffer, sizeof(held->before));
    return 1;
}

/* Win32 user mode, no caller-held lock. */
static int read_held(const HELD_FILE *held, BYTE *buffer, const char *label)
{
    DWORD got;
    if (SetFilePointer(held->file, 0, NULL, FILE_BEGIN) != 0 ||
        !ReadFile(held->file, buffer, sizeof(held->before), &got, NULL)) {
        printf("PSLEEP: %s LOST, error %lu\n", label, GetLastError());
        return 0;
    }
    if (got == sizeof(held->before) && memcmp(held->before, buffer, sizeof(held->before)) == 0) {
        printf("PSLEEP: %s PASS\n", label);
        return 0;
    }
    printf("PSLEEP: %s returned different data\n", label);
    return 2;
}

/* Win32 user mode, no caller-held lock. */
static int standby_with_files(PF_SUSPEND sleep, PF_SYSTEM_POWER system_power,
                              const char *bot_path, const char *uas_path, DWORD pid)
{
    HELD_FILE bot, uas;
    HANDLE prun = NULL;
    FILE *wake;
    BYTE *buffer;
    int rc = 2;

    bot.file = uas.file = INVALID_HANDLE_VALUE;
    buffer = (BYTE *)VirtualAlloc(NULL, sizeof(bot.before), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (buffer == NULL) {
        printf("PSLEEP: VirtualAlloc error %lu\n", GetLastError());
        return rc;
    }
    if (!open_held(&bot, bot_path, buffer))
        goto done;
    if (uas_path != NULL) {
        if (!open_held(&uas, uas_path, buffer))
            goto done;
        prun = OpenProcess(SYNCHRONIZE, FALSE, pid);
        if (prun == NULL || WaitForSingleObject(prun, 0) != WAIT_TIMEOUT) {
            printf("PSLEEP: PRUN did not stay alive until standby\n");
            goto done;
        }
    }
    printf("PSLEEP: retained handle opened and read\n");
    fflush(stdout);
    if (!enter_standby(sleep, system_power)) {
        printf("PSLEEP: standby request returned FALSE, error %lu\n", GetLastError());
        goto done;
    }
    if (prun != NULL) {
        DWORD state = WaitForSingleObject(prun, 0);
        printf("PSLEEP: PRUN at wake %s\n", state == WAIT_TIMEOUT ? "alive" :
               (state == WAIT_OBJECT_0 ? "gone" : "unknown"));
        wake = fopen("C:\\E0\\PRUN.WAKE", "w");
        if (wake == NULL || fclose(wake) != 0) {
            printf("PSLEEP: wake marker FAIL\n");
            goto done;
        }
        printf("PSLEEP: wake marker PASS\n");
    }
    if (uas_path == NULL) {
        rc = read_held(&bot, buffer, "retained read");
    } else {
        /* The grid grades handle retention from the reads themselves. */
        read_held(&bot, buffer, "retained read");
        read_held(&uas, buffer, "UAS retained read");
        /* Surprise removal can finish seconds after SetSuspendState returns. */
        Sleep(45000);
        read_held(&bot, buffer, "settled retained read");
        read_held(&uas, buffer, "UAS settled retained read");
        rc = 0;
    }

done:
    if (prun != NULL)
        CloseHandle(prun);
    if (uas.file != INVALID_HANDLE_VALUE)
        CloseHandle(uas.file);
    if (bot.file != INVALID_HANDLE_VALUE)
        CloseHandle(bot.file);
    VirtualFree(buffer, 0, MEM_RELEASE);
    return rc;
}

/* Win32 user mode, no caller-held lock. */
int main(int argc, char **argv)
{
    HMODULE m;
    PF_SUSPEND f;
    PF_SYSTEM_POWER system_power;
    BOOLEAN hib;
    if ((argc != 2 && argc != 3 && argc != 5) || (_stricmp(argv[1], "s3") != 0 && _stricmp(argv[1], "s4") != 0) ||
        (argc > 2 && _stricmp(argv[1], "s3") != 0)) {
        printf("usage: PSLEEP s3 [file [uas-file prun-pid]] | s4\n");
        return 1;
    }
    /* A lost volume must return a read error to the unattended probe. */
    SetErrorMode(SEM_FAILCRITICALERRORS);
    hib = (BOOLEAN)(_stricmp(argv[1], "s4") == 0);
    m = LoadLibraryA("powrprof.dll");
    f = m ? (PF_SUSPEND)GetProcAddress(m, "SetSuspendState") : NULL;
    system_power = NULL;
    if (!f && argc > 2)
        system_power = (PF_SYSTEM_POWER)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                                     "SetSystemPowerState");
    if (!f && !system_power) {
        printf("PSLEEP: no suspend entry point\n");
        return 2;
    }
    if (!privilege())
        return 2;
    if (argc > 2)
        return standby_with_files(f, system_power, argv[2], argc == 5 ? argv[3] : NULL,
                                  argc == 5 ? strtoul(argv[4], NULL, 10) : 0);
    printf("PSLEEP: SetSuspendState(%s, FALSE, FALSE)\n", hib ? "TRUE" : "FALSE");
    fflush(stdout);
    if (!f(hib, FALSE, FALSE)) {
        printf("PSLEEP: SetSuspendState returned FALSE, error %lu\n", GetLastError());
        return 2;
    }
    printf("PSLEEP: SetSuspendState returned TRUE\n");
    return 0;
}
