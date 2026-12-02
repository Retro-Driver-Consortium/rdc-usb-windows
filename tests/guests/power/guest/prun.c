/* Program-from-drive probe for the Windows 7 standby fixture. */
#include <windows.h>
#include <stdio.h>

#define DATA_SIZE (32UL * 1024 * 1024)
#define HOLD_SIZE 4096
#define MISSING_ATTRIBUTES ((DWORD)-1)
#define ROOT "C:\\E0\\"

enum { OPEN_FAILED = 10, MAP_FAILED, HOLD_READ_FAILED, HOLD_DATA_FAILED,
       PAGE_DATA_FAILED, TRIM_FAILED, LOG_FAILED, NO_WAKE_PASS };

/* Win32 user mode, no caller-held lock. */
static DWORD pages(const volatile BYTE *view, DWORD stride)
{
    DWORD offset;
    __try {
        for (offset = 0; offset < DATA_SIZE; offset += stride) {
            if (view[offset] != (BYTE)(0x5a ^ (offset >> 12) ^ (offset >> 20)))
                return PAGE_DATA_FAILED;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
    return 0;
}

/* Win32 user mode, no caller-held lock. */
static DWORD read_hold(HANDLE file, BYTE *buffer)
{
    DWORD i, got;
    if (SetFilePointer(file, 0, NULL, FILE_BEGIN) != 0 ||
        !ReadFile(file, buffer, HOLD_SIZE, &got, NULL) || got != HOLD_SIZE)
        return HOLD_READ_FAILED;
    for (i = 0; i < HOLD_SIZE; ++i) {
        if (buffer[i] != (BYTE)(i ^ 0xa5))
            return HOLD_DATA_FAILED;
    }
    return 0;
}

/* Win32 user mode, no caller-held lock. */
static DWORD probe(FILE *log)
{
    HANDLE data, hold, map = NULL;
    BYTE *view = NULL, *buffer = NULL;
    SYSTEM_INFO sys;
    DWORD rc = OPEN_FAILED, page_rc, hold_rc, pass = 0;
    int wake_pass = 0;
    FILE *ready;

    data = CreateFileA("PRUNDATA.BIN", GENERIC_READ, FILE_SHARE_READ, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    hold = CreateFileA("UASHOLD.BIN", GENERIC_READ, FILE_SHARE_READ, NULL,
                       OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
    buffer = (BYTE *)VirtualAlloc(NULL, HOLD_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (data == INVALID_HANDLE_VALUE || hold == INVALID_HANDLE_VALUE || buffer == NULL)
        goto done;
    rc = MAP_FAILED;
    if (GetFileSize(data, NULL) != DATA_SIZE)
        goto done;
    map = CreateFileMappingA(data, NULL, PAGE_READONLY, 0, 0, NULL);
    if (map == NULL)
        goto done;
    view = (BYTE *)MapViewOfFile(map, FILE_MAP_READ, 0, 0, DATA_SIZE);
    if (view == NULL)
        goto done;

    GetSystemInfo(&sys);
    rc = 0;
    while (GetFileAttributesA(ROOT "PRUN.STOP") == MISSING_ATTRIBUTES) {
        /* PnP can remove the drive after the suspend call returns. */
        if (GetFileAttributesA(ROOT "PRUN.WAKE") != MISSING_ATTRIBUTES) {
            if (!SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1)) {
                fprintf(log, "trim failed error %lu\n", GetLastError());
                if (rc == 0)
                    rc = TRIM_FAILED;
            } else if (!wake_pass) {
                fprintf(log, "trim PASS\n");
            }
            wake_pass = 1;
        }
        page_rc = pages(view, sys.dwPageSize);
        if (page_rc != 0) {
            fprintf(log, "pages failed 0x%08lX\n", page_rc);
            if (page_rc >= 0x80000000UL) {
                rc = page_rc;
                break;
            }
        }
        hold_rc = read_hold(hold, buffer);
        if (rc == 0)
            rc = page_rc != 0 ? page_rc : hold_rc;
        fprintf(log, "heartbeat %lu pages 0x%08lX uncached %lu\n", ++pass, page_rc, hold_rc);
        fflush(log);
        if (pass == 1) {
            if (rc != 0)
                break;
            ready = fopen(ROOT "PRUN.READY", "w");
            if (ready == NULL) {
                rc = LOG_FAILED;
                break;
            }
            fprintf(ready, "%lu\n", GetCurrentProcessId());
            fclose(ready);
        }
        Sleep(200);
    }
    if (rc == 0 && !wake_pass)
        rc = NO_WAKE_PASS;

done:
    if (view != NULL)
        UnmapViewOfFile(view);
    if (map != NULL)
        CloseHandle(map);
    if (buffer != NULL)
        VirtualFree(buffer, 0, MEM_RELEASE);
    if (hold != INVALID_HANDLE_VALUE)
        CloseHandle(hold);
    if (data != INVALID_HANDLE_VALUE)
        CloseHandle(data);
    return rc;
}

/* Win32 user mode, no caller-held lock. */
int main(void)
{
    DWORD rc;
    FILE *log;

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    log = fopen(ROOT "PRUN.LOG", "w");
    if (log == NULL)
        return LOG_FAILED;
    rc = probe(log);
    fprintf(log, "exit 0x%08lX\n", rc);
    fclose(log);
    return (int)rc;
}
