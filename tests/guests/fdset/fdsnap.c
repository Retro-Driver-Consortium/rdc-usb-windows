/* Read the disposable guest's installed files and ownership records. */
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define PRODUCT "SOFTWARE\\RdcUsb"
#define SERVICES "SYSTEM\\CurrentControlSet\\Services"
#define UAS_KEY PRODUCT "\\Class\\Drivers\\rdcuas"
#define CUT_IMAGE "C:\\RDCUSB\\CLASS\\rdcuas"
#define CUT_PREFIX "C:\\E0\\FDCUT."
#define CUT_SUMMARY CUT_PREFIX "TXT"

void inst_sha256(const unsigned char *data, size_t len, char *hex);

static const char *diagnostic_phase;
static FILE *diagnostic_error;
static HANDLE cut_child;
static int cut_via_batch;

static HANDLE diagnostic_open(void);
static int write_all(HANDLE output, const void *bytes, DWORD size);

static void batch_signal(const char *path)
{
    HANDLE marker = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    if (marker != INVALID_HANDLE_VALUE)
        CloseHandle(marker);
}

static int finish_batch_cut(int result)
{
    /* Publish only once the batch can open the report or diagnostic. */
    if (diagnostic_error) {
        if (fclose(diagnostic_error) != 0)
            result = 2;
        diagnostic_error = NULL;
    }
    batch_signal(result == 0 ? CUT_PREFIX "OK" : CUT_PREFIX "BAD");
    return result;
}

static void fail(const char *what, long status)
{
    fprintf(diagnostic_error ? diagnostic_error : stderr, "%s: %ld\n", what, status);
    if (diagnostic_error)
        fflush(diagnostic_error);
    if (cut_child != NULL)
        TerminateProcess(cut_child, 2);
    if (diagnostic_phase && !cut_via_batch) {
        HANDLE port = diagnostic_open();
        if (port != INVALID_HANDLE_VALUE) {
            char line[MAX_PATH + 64];
            sprintf(line, "\r\nE0 %s ERROR %s: %ld\r\n", diagnostic_phase, what, status);
            write_all(port, line, (DWORD)strlen(line));
            CloseHandle(port);
        }
    }
    if (cut_via_batch)
        finish_batch_cut(2);
    exit(2);
}

static int absent(LONG status)
{
    return status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
}

static void join_path(char path[MAX_PATH], const char *dir, const char *name)
{
    if (strlen(dir) + strlen(name) + 2 > MAX_PATH)
        fail(dir, ERROR_BUFFER_OVERFLOW);
    sprintf(path, "%s\\%s", dir, name);
}

static unsigned char *try_read_file(const char *path, DWORD *size, DWORD *status)
{
    DWORD got;
    unsigned char *bytes = NULL;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        *status = GetLastError();
        return NULL;
    }
    *size = GetFileSize(file, NULL);
    if (*size == INVALID_FILE_SIZE)
        *status = GetLastError();
    else if (*size > 32UL * 1024 * 1024)
        *status = ERROR_BUFFER_OVERFLOW;
    else if (!(bytes = (unsigned char *)malloc(*size + 1)))
        *status = ERROR_NOT_ENOUGH_MEMORY;
    else if (!ReadFile(file, bytes, *size, &got, NULL))
        *status = GetLastError();
    else if (got != *size)
        *status = ERROR_HANDLE_EOF;
    else
        *status = ERROR_SUCCESS;
    if (!CloseHandle(file) && *status == ERROR_SUCCESS)
        *status = GetLastError();
    if (*status != ERROR_SUCCESS) {
        free(bytes);
        return NULL;
    }
    return bytes;
}

static unsigned char *read_file(const char *path, DWORD *size)
{
    DWORD status;
    unsigned char *bytes = try_read_file(path, size, &status);
    if (!bytes)
        fail(path, status);
    return bytes;
}

static int rdc_inf(unsigned char *bytes, DWORD size)
{
    DWORD j, n = 0;
    /* SetupAPI may publish the INF as UTF-16. The provider is ASCII. */
    for (j = 0; j < size; ++j) {
        unsigned char ch = bytes[j];
        if (ch != 0)
            bytes[n++] = (ch >= 'A' && ch <= 'Z' ? ch + 'a' - 'A' : ch);
    }
    bytes[n] = 0;
    return strstr((const char *)bytes, "retro driver consortium") != NULL ||
           strstr((const char *)bytes, "rdcuas.sys") != NULL;
}

static void scan(const char *dir, const char *pattern, const char *label,
                 int recurse, int oem)
{
    WIN32_FIND_DATAA f;
    char path[MAX_PATH], search[MAX_PATH], key[MAX_PATH], hash[65];
    DWORD size, status;
    HANDLE h;
    unsigned char *bytes;

    join_path(search, dir, pattern);
    h = FindFirstFileA(search, &f);
    if (h == INVALID_HANDLE_VALUE) {
        status = GetLastError();
        if (!absent(status))
            fail(search, status);
        return;
    }
    do {
        if (strcmp(f.cFileName, ".") == 0 || strcmp(f.cFileName, "..") == 0)
            continue;
        join_path(path, dir, f.cFileName);
        join_path(key, label, f.cFileName);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (recurse) {
                printf("dir|%s|present\n", key);
                scan(path, "*", key, 1, 0);
            }
            continue;
        }
        bytes = read_file(path, &size);
        inst_sha256(bytes, size, hash);
        if (!oem || rdc_inf(bytes, size))
            printf("file|%s|%s\n", key, hash);
        free(bytes);
    } while (FindNextFileA(h, &f));
    status = GetLastError();
    FindClose(h);
    if (status != ERROR_NO_MORE_FILES)
        fail(search, status);
}

static void reg_tree(const char *path, int services)
{
    HKEY key;
    char name[260], sub[MAX_PATH], hash[65];
    BYTE data[16384];
    DWORD i, n, size, type;
    LONG status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key);
    if (absent(status))
        return;
    if (status != ERROR_SUCCESS)
        fail(path, status);
    if (!services) {
        printf("key|%s|present\n", path);
        for (i = 0;; ++i) {
            n = sizeof(name);
            size = sizeof(data);
            status = RegEnumValueA(key, i, name, &n, NULL, &type, data, &size);
            if (status == ERROR_NO_MORE_ITEMS)
                break;
            if (status != ERROR_SUCCESS)
                fail(path, status);
            inst_sha256(data, size, hash);
            printf("reg|%s\\%s|%lu:%s\n", path, name, type, hash);
            if (_stricmp(path, UAS_KEY) == 0 && _stricmp(name, "Selection") == 0 &&
                type == REG_SZ && size && data[size - 1] == 0)
                printf("selection|rdcuas|%s\n", data);
        }
    }
    for (i = 0;; ++i) {
        status = RegEnumKeyA(key, i, name, sizeof(name));
        if (status == ERROR_NO_MORE_ITEMS)
            break;
        if (status != ERROR_SUCCESS)
            fail(path, status);
        if (!services || _strnicmp(name, "rdcu", 4) == 0 ||
            _stricmp(name, "USBSTOR") == 0 || _stricmp(name, "usbhub") == 0 ||
            _stricmp(name, "usbuhci") == 0 || _stricmp(name, "usbehci") == 0) {
            join_path(sub, path, name);
            reg_tree(sub, 0);
        }
    }
    RegCloseKey(key);
}

static int value_exists(HKEY key, const char *name)
{
    DWORD size = 0;
    LONG status = RegQueryValueExA(key, name, NULL, NULL, NULL, &size);
    if (status != ERROR_SUCCESS && !absent(status))
        fail(name, status);
    return status == ERROR_SUCCESS;
}

static void device_path(void)
{
    static const char *parents[] = {
        "SOFTWARE\\Microsoft\\Windows\\CurrentVersion",
        "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"
    };
    HKEY key;
    BYTE data[16384];
    char hash[65];
    DWORD i, size, type;
    LONG status;
    for (i = 0; i < sizeof(parents) / sizeof(parents[0]); ++i) {
        status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, parents[i], 0, KEY_READ, &key);
        if (absent(status))
            continue;
        if (status != ERROR_SUCCESS)
            fail(parents[i], status);
        size = sizeof(data);
        status = RegQueryValueExA(key, "DevicePath", NULL, &type, data, &size);
        RegCloseKey(key);
        if (absent(status))
            continue;
        if (status != ERROR_SUCCESS)
            fail("DevicePath", status);
        inst_sha256(data, size, hash);
        printf("reg|%s\\DevicePath|%lu:%s\n", parents[i], type, hash);
    }
}

static int write_all(HANDLE output, const void *bytes, DWORD size)
{
    const unsigned char *next = (const unsigned char *)bytes;
    while (size != 0) {
        DWORD written, chunk = size > 512 ? 512 : size;
        if (!WriteFile(output, next, chunk, &written, NULL))
            return 0;
        if (written == 0) {
            SetLastError(ERROR_WRITE_FAULT);
            return 0;
        }
        next += written;
        size -= written;
    }
    return 1;
}

static HANDLE diagnostic_open(void)
{
    COMMTIMEOUTS timeouts;
    DWORD status;
    HANDLE port = CreateFileA("COM1", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (port == INVALID_HANDLE_VALUE)
        return port;
    if (GetCommTimeouts(port, &timeouts)) {
        timeouts.WriteTotalTimeoutMultiplier = 0;
        timeouts.WriteTotalTimeoutConstant = 5000;
        if (SetCommTimeouts(port, &timeouts))
            return port;
    }
    status = GetLastError();
    CloseHandle(port);
    SetLastError(status);
    return INVALID_HANDLE_VALUE;
}

static void cut_checkpoint(const char *point)
{
    HANDLE port;
    if (cut_via_batch) {
        if (diagnostic_error) {
            fprintf(diagnostic_error, "CUT %s\n", point);
            fflush(diagnostic_error);
        }
        return;
    }
    port = diagnostic_open();
    if (port != INVALID_HANDLE_VALUE) {
        char line[80];
        sprintf(line, "\r\nE0 CUT %s\r\n", point);
        write_all(port, line, (DWORD)strlen(line));
        CloseHandle(port);
    }
}

static BOOL CALLBACK hardware_wizard(HWND window, LPARAM context)
{
    static const char title[] = "Found New Hardware";
    char text[80];
    if (IsWindowVisible(window) && GetWindowTextA(window, text, sizeof(text)) &&
        strncmp(text, title, sizeof(title) - 1) == 0)
        *(BOOL *)context = TRUE;
    return TRUE;
}

static void pnp_quiet(void)
{
    char win[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAA previous, current;
    DWORD begin, stable, now;
    HANDLE log;
    BOOL wizard;

    diagnostic_phase = "PNP";
    if (!GetWindowsDirectoryA(win, sizeof(win)))
        fail("Windows directory", GetLastError());
    join_path(path, win, "setupapi.log");
    begin = stable = GetTickCount();
    ZeroMemory(&previous, sizeof(previous));
    for (;;) {
        log = FindFirstFileA(path, &current);
        if (log == INVALID_HANDLE_VALUE)
            fail(path, GetLastError());
        FindClose(log);
        wizard = FALSE;
        if (!EnumWindows(hardware_wizard, (LPARAM)&wizard))
            fail("EnumWindows", GetLastError());
        now = GetTickCount();
        if (wizard || CompareFileTime(&previous.ftLastWriteTime, &current.ftLastWriteTime) != 0 ||
            previous.nFileSizeLow != current.nFileSizeLow ||
            previous.nFileSizeHigh != current.nFileSizeHigh)
            stable = now;
        if (now - stable >= 30000UL)
            break;
        if (now - begin >= 180000UL)
            fail("Windows 2000 PnP did not settle", WAIT_TIMEOUT);
        previous = current;
        Sleep(1000);
    }
}

static int cut_report_error(const char *operation, const char *target, DWORD status)
{
    FILE *error = diagnostic_error ? diagnostic_error : stderr;
    fprintf(error, "%s %s: %lu\n", operation, target, status);
    fflush(error);
    return 0;
}

static int cut_block(HANDLE output, const char *label, const char *path)
{
    char line[80];
    DWORD size, status;
    int sent;
    unsigned char *bytes = try_read_file(path, &size, &status);
    if (!bytes)
        return cut_report_error("read", path, status);
    if (size == 0) {
        free(bytes);
        fprintf(diagnostic_error ? diagnostic_error : stderr, "empty %s\n", path);
        return 0;
    }
    sprintf(line, "\r\nE0 LOG-BEGIN %s\r\n", label);
    sent = write_all(output, line, (DWORD)strlen(line)) && write_all(output, bytes, size);
    if (!sent)
        status = GetLastError();
    free(bytes);
    if (!sent)
        return cut_report_error("write", label, status);
    sprintf(line, "\r\nE0 LOG-END %s\r\n", label);
    if (!write_all(output, line, (DWORD)strlen(line)))
        return cut_report_error("write", label, GetLastError());
    return 1;
}

static int write_cut_report(HANDLE output)
{
    static const char marker[] = "E0 CUT UAS INTENT\r\n";
    if (!cut_block(output, "cut-log", "C:\\E0\\FDCUT.LOG") ||
        !cut_block(output, "cut-summary", CUT_SUMMARY))
        return 0;
    if (!write_all(output, marker, sizeof(marker) - 1))
        return cut_report_error("write", "cut marker", GetLastError());
    return 1;
}

static int write_batch_cut_report(void)
{
    static const char path[] = "C:\\E0\\FDCUT.PRT";
    int wrote_report;
    HANDLE report = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    if (report == INVALID_HANDLE_VALUE)
        return cut_report_error("open", path, GetLastError());
    wrote_report = write_cut_report(report);
    /* Exit releases any remaining handle. The batch must skip this report. */
    if (!CloseHandle(report))
        return cut_report_error("close", path, GetLastError());
    return wrote_report;
}

static int cut_marker(void)
{
    int wrote_report;
    HANDLE port = diagnostic_open();
    if (port == INVALID_HANDLE_VALUE)
        return cut_report_error("open", "COM1", GetLastError());
    wrote_report = write_cut_report(port);
    CloseHandle(port);
    return wrote_report;
}

static int cut_file_exists(const char *path)
{
    DWORD attrs = GetFileAttributesA(path);
    DWORD status;

    if (attrs != 0xFFFFFFFFUL)
        return !(attrs & FILE_ATTRIBUTE_DIRECTORY);
    status = GetLastError();
    if (!absent(status))
        fail(path, status);
    return 0;
}

static int cut_copy_started(void)
{
    return cut_file_exists(CUT_IMAGE ".tmp") || cut_file_exists(CUT_IMAGE ".sys");
}

/* A cut is valid only if the main installer thread was stopped with
 * Intent present and Selection absent, and that intent survives reboot. */
static int cut(char *command)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE events[2], summary = INVALID_HANDLE_VALUE;
    LONG status;
    DWORD begin, elapsed, wake, code;
    BOOL created;
    const DWORD limit = 180000UL;

    /* The CLASS copy starts only after Setup flushes and reads back Intent.
     * Watch the drive since the CLASS directory does not exist at launch. */
    if (cut_copy_started())
        fail("UAS CLASS image is already present", ERROR_ALREADY_EXISTS);
    events[1] = FindFirstChangeNotificationA("C:\\", TRUE, FILE_NOTIFY_CHANGE_FILE_NAME);
    if (events[1] == INVALID_HANDLE_VALUE)
        fail("watch for UAS CLASS copy", GetLastError());
    cut_checkpoint("file watch armed");
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    if (cut_via_batch) {
        SECURITY_ATTRIBUTES inherit;
        ZeroMemory(&inherit, sizeof(inherit));
        inherit.nLength = sizeof(inherit);
        inherit.bInheritHandle = TRUE;
        summary = CreateFileA(CUT_SUMMARY, GENERIC_WRITE, FILE_SHARE_READ, &inherit,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (summary == INVALID_HANDLE_VALUE)
            fail(CUT_SUMMARY, GetLastError());
        si.hStdOutput = summary;
    }
    created = CreateProcessA(NULL, command, NULL, NULL, TRUE, CREATE_SUSPENDED,
                             NULL, NULL, &si, &pi);
    code = created ? ERROR_SUCCESS : GetLastError();
    if (created)
        cut_child = pi.hProcess;
    if (summary != INVALID_HANDLE_VALUE && !CloseHandle(summary) && created)
        fail("close parent handle for " CUT_SUMMARY, GetLastError());
    if (!created)
        fail("CreateProcess", code);
    cut_checkpoint("child launched");
    events[0] = pi.hProcess;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    if (ResumeThread(pi.hThread) == (DWORD)-1)
        fail("ResumeThread", GetLastError());
    if (cut_via_batch)
        batch_signal(CUT_PREFIX "RUN");
    begin = GetTickCount();
    for (;;) {
        HKEY key;
        elapsed = GetTickCount() - begin;
        if (elapsed >= limit)
            break;
        wake = WaitForMultipleObjects(2, events, FALSE, limit - elapsed);
        if (wake == WAIT_OBJECT_0) {
            if (!GetExitCodeProcess(pi.hProcess, &code))
                fail("read installer exit", GetLastError());
            fail("installer exited before the UAS intent cut", code);
        }
        if (wake == WAIT_TIMEOUT)
            break;
        if (wake != WAIT_OBJECT_0 + 1)
            fail("wait for UAS intent notification", GetLastError());
        if (!FindNextChangeNotification(events[1]))
            fail("rearm UAS CLASS watch", GetLastError());
        if (!cut_copy_started())
            continue;
        status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, UAS_KEY, 0, KEY_READ, &key);
        if (absent(status))
            continue;
        if (status != ERROR_SUCCESS)
            fail(UAS_KEY, status);
        if (value_exists(key, "Intent")) {
            if (cut_via_batch)
                batch_signal(CUT_PREFIX "STP");
            if (SuspendThread(pi.hThread) == (DWORD)-1)
                fail("SuspendThread", GetLastError());
            if (value_exists(key, "Intent") && !value_exists(key, "Selection")) {
                int wrote_report;
                cut_checkpoint("child suspended");
                RegCloseKey(key);
                FindCloseChangeNotification(events[1]);
                if (cut_via_batch) {
                    batch_signal(CUT_PREFIX "VER");
                    wrote_report = write_batch_cut_report();
                } else {
                    wrote_report = cut_marker();
                    if (wrote_report)
                        Sleep(INFINITE);
                }
                /* The suspend count survives closing these handles. */
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                cut_child = NULL;
                return wrote_report ? 0 : 2;
            }
            if (ResumeThread(pi.hThread) == (DWORD)-1)
                fail("ResumeThread", GetLastError());
        }
        RegCloseKey(key);
    }
    fail("timed out waiting for the UAS intent cut", WAIT_TIMEOUT);
    return 2;
}

int main(int argc, char **argv)
{
    char win[MAX_PATH], path[MAX_PATH], inf[MAX_PATH];
    static const char *inbox[] = {
        "usbd.sys", "usbstor.sys", "usbhub.sys", "usbuhci.sys",
        "usbehci.sys", "usbport.sys", "uhcd.sys", "openhci.sys", "usbntmap.sys"
    };
    unsigned i;
    if (argc == 2 && strcmp(argv[1], "pnp-quiet") == 0) {
        pnp_quiet();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "cut-batch") == 0) {
        int fd;
        cut_via_batch = 1;
        batch_signal(CUT_PREFIX "IN");
        /* Setup must inherit stdout without keeping the diagnostic open. */
        fd = _open(CUT_PREFIX "ERR", _O_WRONLY | _O_CREAT | _O_TRUNC | _O_TEXT | _O_NOINHERIT,
                   _S_IREAD | _S_IWRITE);
        if (fd >= 0) {
            diagnostic_error = _fdopen(fd, "w");
            if (!diagnostic_error) {
                _close(fd);
                /* An empty file would hide the batch's missing-diagnostic reason. */
                DeleteFileA(CUT_PREFIX "ERR");
            }
        }
        if (!diagnostic_error)
            return finish_batch_cut(2);
        cut_checkpoint("helper entry");
        return finish_batch_cut(cut(argv[2]));
    }
    if (argc == 3 && strcmp(argv[1], "cut") == 0) {
        diagnostic_phase = "CUT";
        cut_checkpoint("helper entry");
        return cut(argv[2]);
    }
    if (argc != 2 || strcmp(argv[1], "snap") != 0)
        return 2;
    if (!GetWindowsDirectoryA(win, sizeof(win)))
        fail("Windows directory", GetLastError());
    join_path(path, win, "SYSTEM32\\DRIVERS");
    scan(path, "rdcu*", "drivers", 0, 0);
    scan(path, "hidclass.sys", "drivers", 0, 0);
    for (i = 0; i < sizeof(inbox) / sizeof(inbox[0]); ++i)
        scan(path, inbox[i], "inbox", 0, 0);
    join_path(path, win, "SYSTEM\\IOSUBSYS");
    scan(path, "rdcu*", "ios", 0, 0);
    scan(path, "usbmphlp.pdr", "inbox-ios", 0, 0);
    join_path(inf, win, "INF");
    scan(inf, "rdcu*", "inf", 0, 0);
    scan(inf, "oem*.inf", "oem", 0, 1);
    join_path(path, inf, "OTHER");
    scan(path, "*.inf", "other-inf", 0, 1);
    if (GetVersion() & 0x80000000UL) {
        scan(inf, "*.inf", "published-root", 0, 1);
        scan(path, "*.inf", "published-other", 0, 1);
        scan(inf, "*.pnf", "pnf-root", 0, 0);
        scan(path, "*.pnf", "pnf-other", 0, 0);
    }
    scan(inf, "usb.inf", "inbox-inf", 0, 0);
    scan(inf, "usbstor.inf", "inbox-inf", 0, 0);
    scan(inf, "usbntmap.inf", "inbox-inf", 0, 0);
    scan("C:\\RDCUSB", "*", "tool", 1, 0);
    join_path(path, win, "RDCUSB");
    scan(path, "*", "local", 1, 0);
    device_path();
    reg_tree(PRODUCT, 0);
    reg_tree(SERVICES, 1);
    reg_tree("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RdcUsb", 0);
    puts("complete");
    return 0;
}
