/* Host-only tests. The cut and cut-batch commands use stubbed guest operations. */
#include <windows.h>
#include <assert.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static HANDLE const port = (HANDLE)1;
static HANDLE const file = (HANDLE)2;
static HANDLE const summary = (HANDLE)3;
static HANDLE const report = (HANDLE)4;
static HANDLE const child = (HANDLE)5;
static HANDLE const thread = (HANDLE)6;
static HANDLE const watch = (HANDLE)7;
static HKEY const uas = (HKEY)8;
static HANDLE empty_input;
static HANDLE const summary_writer = (HANDLE)9;
static HANDLE const signal_file = (HANDLE)10;
static int summary_writers, summary_writer_closes, expect_batch;
static int signal_count, guest_error_fd;
static int deny_diagnostic_open, deny_diagnostic_stream;
static char signals[5][4];
static int fail_summary_read, deny_summary_share;
static int watching, copy_started, suspend_count, child_handles_closed;
static int deny_report, fail_report_close, report_opens, report_closes;
static int deny_port, deny_file, deny_get_timeouts, deny_set_timeouts;
static int fail_write, zero_write, port_opens, port_closes, writes;
static int change_size, change_time, show_wizard;
static DWORD tick, output_size;
static char output[2048];
static char payload[600];

static HANDLE fake_open(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                        DWORD disposition, DWORD flags, HANDLE template_file)
{
    if (strcmp(path, "COM1") == 0) {
        ++port_opens;
        return deny_port ? INVALID_HANDLE_VALUE : port;
    }
    if (strcmp(path, "C:\\E0\\FDCUT.PRT") == 0) {
        ++report_opens;
        assert(access == GENERIC_WRITE && share == 0 && disposition == CREATE_ALWAYS);
        return deny_report ? INVALID_HANDLE_VALUE : report;
    }
    if (strncmp(path, "C:\\E0\\FDCUT.", 12) == 0 && disposition == CREATE_NEW) {
        assert(access == GENERIC_WRITE && share == 0 && !sa);
        assert(signal_count < 5 && strlen(path + 12) <= 3);
        if (strcmp(path + 12, "OK") == 0 || strcmp(path + 12, "BAD") == 0) {
            assert(report_opens == report_closes);
            assert(child_handles_closed == ((deny_diagnostic_open || deny_diagnostic_stream) ? 0 : 2));
            /* The diagnostic stream must have been closed before the batch reads it. */
            assert(_lseek(guest_error_fd, 0, SEEK_CUR) == -1);
        }
        if (strcmp(path + 12, "STP") == 0)
            assert(copy_started && !suspend_count);
        strcpy(signals[signal_count++], path + 12);
        return signal_file;
    }
    if (strcmp(path, "C:\\E0\\FDCUT.TXT") == 0 && disposition == CREATE_ALWAYS) {
        assert(access == GENERIC_WRITE && share == FILE_SHARE_READ);
        assert(sa && sa->nLength == sizeof(*sa) && !sa->lpSecurityDescriptor && sa->bInheritHandle);
        ++summary_writers;
        return summary_writer;
    }
    if (deny_file)
        return INVALID_HANDLE_VALUE;
    assert(access == GENERIC_READ && share == (FILE_SHARE_READ | FILE_SHARE_WRITE));
    if (strcmp(path, "C:\\E0\\FDCUT.TXT") == 0) {
        if (deny_summary_share) {
            SetLastError(ERROR_SHARING_VIOLATION);
            return INVALID_HANDLE_VALUE;
        }
        return summary;
    }
    assert(strcmp(path, "C:\\E0\\FDCUT.LOG") == 0);
    return file;
}

static BOOL fake_close(HANDLE handle)
{
    if (handle == summary_writer)
        ++summary_writer_closes;
    if (handle == port)
        ++port_closes;
    if (handle == child || handle == thread) {
        assert(suspend_count == 1);
        ++child_handles_closed;
    }
    if (handle == report) {
        ++report_closes;
        return !fail_report_close;
    }
    return TRUE;
}

static BOOL fake_get_timeouts(HANDLE handle, LPCOMMTIMEOUTS timeouts)
{
    assert(handle == port);
    ZeroMemory(timeouts, sizeof(*timeouts));
    return !deny_get_timeouts;
}

static BOOL fake_set_timeouts(HANDLE handle, LPCOMMTIMEOUTS timeouts)
{
    assert(handle == port && timeouts->WriteTotalTimeoutConstant == 5000);
    assert(timeouts->WriteTotalTimeoutMultiplier == 0);
    return !deny_set_timeouts;
}

static BOOL fake_write(HANDLE handle, LPCVOID bytes, DWORD size, LPDWORD written,
                       LPOVERLAPPED overlapped)
{
    assert((handle == port || handle == report) && size <= 512);
    ++writes;
    if (fail_write)
        return FALSE;
    *written = zero_write ? 0 : size > 200 ? 200 : size;
    assert(output_size + *written < sizeof(output));
    memcpy(output + output_size, bytes, *written);
    output_size += *written;
    output[output_size] = 0;
    return TRUE;
}

static DWORD fake_size(HANDLE handle, LPDWORD high)
{
    assert(handle == file || handle == summary);
    return handle == empty_input ? 0 : sizeof(payload);
}

static BOOL fake_read(HANDLE handle, LPVOID bytes, DWORD size, LPDWORD read,
                      LPOVERLAPPED overlapped)
{
    assert(size == fake_size(handle, NULL));
    if (handle == summary && fail_summary_read) {
        SetLastError(ERROR_READ_FAULT);
        return FALSE;
    }
    memcpy(bytes, payload, size);
    *read = size;
    return TRUE;
}

static UINT fake_windows(LPSTR path, UINT length)
{
    const char directory[] = "C:\\WINDOWS";
    assert(length >= sizeof(directory));
    strcpy(path, directory);
    return sizeof(directory) - 1;
}

static HANDLE fake_find(LPCSTR path, LPWIN32_FIND_DATAA data)
{
    assert(strcmp(path, "C:\\WINDOWS\\setupapi.log") == 0);
    ZeroMemory(data, sizeof(*data));
    data->nFileSizeLow = change_size && tick >= 19000 ? 2 : 1;
    data->ftLastWriteTime.dwLowDateTime = change_time && tick >= 19000 ? 2 : 1;
    return file;
}

static BOOL fake_enum(WNDENUMPROC callback, LPARAM context)
{
    assert(callback((HWND)1, context)); /* hidden matching title */
    assert(callback((HWND)2, context)); /* visible unrelated title */
    if (show_wizard && tick == 19000)
        assert(callback((HWND)3, context));
    return TRUE;
}

static BOOL fake_visible(HWND window)
{
    return window != (HWND)1;
}

static int fake_title(HWND window, LPSTR text, int length)
{
    const char *title = window == (HWND)2 ? "Other Window" : "Found New Hardware Wizard";
    assert(strlen(title) < (size_t)length);
    strcpy(text, title);
    return (int)strlen(title);
}

static DWORD fake_ticks(void)
{
    return tick;
}

static void fake_sleep(DWORD delay)
{
    if (delay == INFINITE) {
        fputs("FAIL cut helper slept instead of returning to the batch\n", stderr);
        exit(1);
    }
    assert(delay == 1000);
    tick += delay;
}

static DWORD fake_attributes(LPCSTR path)
{
    assert(strcmp(path, "C:\\RDCUSB\\CLASS\\rdcuas.tmp") == 0 ||
           strcmp(path, "C:\\RDCUSB\\CLASS\\rdcuas.sys") == 0);
    if (copy_started)
        return FILE_ATTRIBUTE_NORMAL;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return 0xFFFFFFFFUL;
}

static HANDLE fake_watch(LPCSTR path, BOOL subtree, DWORD filter)
{
    assert(strcmp(path, "C:\\") == 0 && subtree && filter == FILE_NOTIFY_CHANGE_FILE_NAME);
    assert(!watching);
    watching = 1;
    return watch;
}

static BOOL fake_rearm(HANDLE event)
{
    assert(watching && event == watch && copy_started);
    return TRUE;
}

static BOOL fake_close_watch(HANDLE event)
{
    assert(watching && event == watch && suspend_count == 1);
    watching = 0;
    return TRUE;
}

static BOOL fake_create_process(LPCSTR app, LPSTR command, LPSECURITY_ATTRIBUTES psa,
                                LPSECURITY_ATTRIBUTES tsa, BOOL inherit, DWORD flags,
                                LPVOID env, LPCSTR dir, LPSTARTUPINFOA si,
                                LPPROCESS_INFORMATION pi)
{
    assert(!app && strcmp(command, "mock setup /yes") == 0);
    assert(watching && inherit && flags == CREATE_SUSPENDED && !suspend_count);
    assert(si->dwFlags == STARTF_USESTDHANDLES);
    if (expect_batch)
        assert(si->hStdOutput == summary_writer && summary_writer_closes == 0);
    pi->hProcess = child;
    pi->hThread = thread;
    suspend_count = 1;
    return TRUE;
}

static BOOL fake_priority(HANDLE handle, int priority)
{
    assert(handle == GetCurrentThread() && priority == THREAD_PRIORITY_ABOVE_NORMAL);
    return TRUE;
}

static DWORD fake_resume(HANDLE handle)
{
    assert(handle == thread && suspend_count == 1 && !copy_started);
    return suspend_count--;
}

static DWORD fake_wait(DWORD count, const HANDLE *events, BOOL all, DWORD timeout)
{
    assert(count == 2 && events[0] == child && events[1] == watch && !all);
    assert(timeout && watching && !suspend_count && !copy_started);
    copy_started = 1;
    return WAIT_OBJECT_0 + 1;
}

static LONG fake_open_key(HKEY parent, LPCSTR path, DWORD options, REGSAM access, PHKEY key)
{
    assert(parent == HKEY_LOCAL_MACHINE && !options && access == KEY_READ);
    assert(strcmp(path, "SOFTWARE\\RdcUsb\\Class\\Drivers\\rdcuas") == 0);
    assert(copy_started && !suspend_count);
    *key = uas;
    return ERROR_SUCCESS;
}

static LONG fake_query_value(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type,
                             LPBYTE data, LPDWORD size)
{
    assert(key == uas && !data);
    if (strcmp(name, "Intent") == 0)
        return ERROR_SUCCESS;
    assert(strcmp(name, "Selection") == 0 && suspend_count == 1);
    return ERROR_FILE_NOT_FOUND;
}

static LONG fake_close_key(HKEY key)
{
    assert(key == uas && suspend_count == 1);
    return ERROR_SUCCESS;
}

static DWORD fake_suspend(HANDLE handle)
{
    assert(handle == thread && !suspend_count && copy_started);
    return suspend_count++;
}

static BOOL fake_terminate(HANDLE handle, UINT code)
{
    fputs("FAIL helper tried to terminate the suspended child\n", stderr);
    exit(1);
    return FALSE;
}

static int fake_crt_open(const char *path, int flags, int mode)
{
    assert(strcmp(path, "C:\\E0\\FDCUT.ERR") == 0 && (flags & _O_NOINHERIT));
    guest_error_fd = deny_diagnostic_open ? -1 : _open("cut-errors.tmp", flags, mode);
    return guest_error_fd;
}

static FILE *fake_fdopen(int fd, const char *mode)
{
    assert(fd == guest_error_fd && strcmp(mode, "w") == 0);
    return deny_diagnostic_stream ? NULL : _fdopen(fd, mode);
}

static BOOL fake_delete_file(LPCSTR path)
{
    assert(strcmp(path, "C:\\E0\\FDCUT.ERR") == 0 && deny_diagnostic_stream);
    assert(_lseek(guest_error_fd, 0, SEEK_CUR) == -1);
    return remove("cut-errors.tmp") == 0;
}

#define GetFileAttributesA fake_attributes
#define FindFirstChangeNotificationA fake_watch
#define FindNextChangeNotification fake_rearm
#define FindCloseChangeNotification fake_close_watch
#define CreateProcessA fake_create_process
#define SetThreadPriority fake_priority
#define ResumeThread fake_resume
#define WaitForMultipleObjects fake_wait
#define RegOpenKeyExA fake_open_key
#define RegQueryValueExA fake_query_value
#define RegCloseKey fake_close_key
#define SuspendThread fake_suspend
#define TerminateProcess fake_terminate
#define _open fake_crt_open
#define _fdopen fake_fdopen
#define DeleteFileA fake_delete_file
#define CreateFileA fake_open
#define CloseHandle fake_close
#define GetCommTimeouts fake_get_timeouts
#define SetCommTimeouts fake_set_timeouts
#define WriteFile fake_write
#define GetFileSize fake_size
#define ReadFile fake_read
#define GetWindowsDirectoryA fake_windows
#define FindFirstFileA fake_find
#define FindClose fake_close
#define EnumWindows fake_enum
#define IsWindowVisible fake_visible
#define GetWindowTextA fake_title
#define GetTickCount fake_ticks
#define Sleep fake_sleep
#define main guest_main
#include "fdsnap.c"
#undef main
#undef _open
#undef _fdopen
#undef DeleteFileA

static void test_cut_reporting(void)
{
    port_opens = port_closes = writes = 0;
    output_size = 0;
    output[0] = 0;
    deny_port = 1;
    cut_checkpoint("helper entry");
    cut_marker();
    assert(port_opens == 2 && port_closes == 0 && writes == 0);
    deny_port = 0;
    deny_get_timeouts = 1;
    cut_checkpoint("file watch armed");
    deny_get_timeouts = 0;
    deny_set_timeouts = 1;
    cut_checkpoint("child launched");
    deny_set_timeouts = 0;
    assert(port_closes == 2 && writes == 0);
    zero_write = 1;
    cut_checkpoint("child suspended");
    zero_write = 0;
    fail_write = 1;
    cut_marker();
    fail_write = 0;
    assert(port_closes == 4 && writes == 2 && output_size == 0);
    deny_file = 1;
    cut_marker();
    deny_file = 0;
    assert(port_closes == 5 && writes == 2 && output_size == 0);
    cut_marker();
    assert(port_closes == 6 && writes == 13);
    assert(strstr(output, "E0 LOG-BEGIN cut-log\r\n") == output + 2);
    assert(memcmp(output + strlen("\r\nE0 LOG-BEGIN cut-log\r\n"),
                  payload, sizeof(payload)) == 0);
    assert(strstr(output, "E0 LOG-END cut-log\r\n\r\nE0 LOG-BEGIN cut-summary\r\n"));
    assert(strstr(output, "E0 LOG-END cut-summary\r\nE0 CUT UAS INTENT\r\n"));
}

static void test_cut_summary_read_failure(void)
{
    int closes_before = port_closes;
    output_size = 0;
    fail_summary_read = 1;
    cut_marker();
    fail_summary_read = 0;

    assert(port_closes == closes_before + 1);
    assert(strstr(output, "E0 LOG-BEGIN cut-log\r\n"));
    assert(strstr(output, "E0 LOG-END cut-log\r\n"));
    assert(!strstr(output, "cut-summary"));
    assert(!strstr(output, "E0 CUT UAS INTENT"));
}

static void test_pnp_quiet(void)
{
    int opens_before = port_opens;
    deny_port = 1;
    pnp_quiet();
    assert(tick == 30000);
    tick = 0;
    change_size = 1;
    pnp_quiet();
    assert(tick == 49000);
    tick = 0;
    change_size = 0;
    change_time = 1;
    pnp_quiet();
    assert(tick == 49000);
    tick = 0;
    change_time = 0;
    show_wizard = 1;
    pnp_quiet();
    assert(tick == 49000 && port_opens == opens_before);
    show_wizard = deny_port = 0;
    tick = 0;
}

static void test_batch_cut_reporting(void)
{
    int opens_before = port_opens;
    report_opens = report_closes = 0;
    deny_port = 1;
    output_size = 0;
    output[0] = 0;
    deny_report = 1;
    assert(!write_batch_cut_report());
    if (report_opens != 1 || report_closes != 0 || output_size != 0) {
        fputs("FAIL cut report did not attempt to open FDCUT.PRT\n", stderr);
        exit(1);
    }
    deny_report = 0;
    fail_summary_read = 1;
    assert(!write_batch_cut_report());
    assert(report_opens == 2 && report_closes == 1);
    assert(!strstr(output, "E0 CUT UAS INTENT"));
    fail_summary_read = 0;
    output_size = 0;
    output[0] = 0;
    fail_write = 1;
    assert(!write_batch_cut_report() && output_size == 0);
    fail_write = 0;
    fail_report_close = 1;
    assert(!write_batch_cut_report());
    fail_report_close = 0;
    output_size = 0;
    assert(write_batch_cut_report());
    assert(report_opens == 5 && report_closes == 4 && port_opens == opens_before);
    assert(strstr(output, "E0 LOG-END cut-log\r\n\r\nE0 LOG-BEGIN cut-summary\r\n"));
    assert(strstr(output, "E0 LOG-END cut-summary\r\nE0 CUT UAS INTENT\r\n"));
    deny_port = 0;
}

static void test_empty_batch_input(void)
{
    HANDLE inputs[] = {file, summary};
    const char *expected[] = {"empty C:\\E0\\FDCUT.LOG\n", "empty C:\\E0\\FDCUT.TXT\n"};
    char line[128];
    unsigned i;

    diagnostic_error = fopen("cut-errors.tmp", "w+");
    assert(diagnostic_error);
    for (i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
        output_size = 0;
        output[0] = 0;
        empty_input = inputs[i];
        assert(!write_batch_cut_report() && !strstr(output, "E0 CUT UAS INTENT"));
    }
    rewind(diagnostic_error);
    for (i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
        assert(fgets(line, sizeof(line), diagnostic_error));
        if (strcmp(line, expected[i]) != 0) {
            fprintf(stderr, "FAIL expected %s, got %s", expected[i], line);
            exit(1);
        }
    }
    assert(!fgets(line, sizeof(line), diagnostic_error));
    fclose(diagnostic_error);
    remove("cut-errors.tmp");
    diagnostic_error = NULL;
    empty_input = NULL;
}

static void test_batch_cut_exit(int sharing_violation)
{
    char *argv[] = {"fdsnap-selftest", "cut-batch", "mock setup /yes", NULL};
    FILE *errors;
    int opens_before = port_opens;
    int result;
    char diagnostics[512];
    size_t size;

    copy_started = suspend_count = child_handles_closed = 0;
    report_opens = report_closes = 0;
    output_size = 0;
    output[0] = 0;
    deny_port = 1;
    deny_summary_share = sharing_violation;
    summary_writers = summary_writer_closes = signal_count = 0;
    expect_batch = 1;
    result = guest_main(3, argv);
    expect_batch = 0;
    assert(summary_writers == 1 && summary_writer_closes == 1);
    assert(signal_count == 5);
    assert(strcmp(signals[0], "IN") == 0 && strcmp(signals[1], "RUN") == 0 &&
           strcmp(signals[2], "STP") == 0 && strcmp(signals[3], "VER") == 0);
    assert(strcmp(signals[4], sharing_violation ? "BAD" : "OK") == 0);
    assert(port_opens == opens_before && report_opens == 1 && report_closes == 1);
    assert(suspend_count == 1 && child_handles_closed == 2 && !watching && !cut_child);
    errors = fopen("cut-errors.tmp", "r");
    assert(errors);
    size = fread(diagnostics, 1, sizeof(diagnostics) - 1, errors);
    diagnostics[size] = 0;
    assert(strstr(diagnostics, "CUT child suspended\n"));
    if (sharing_violation) {
        assert(result > 0 && !strstr(output, "E0 CUT UAS INTENT"));
        assert(strstr(diagnostics, "read C:\\E0\\FDCUT.TXT: 32"));
    } else {
        assert(result == 0);
        assert(strstr(output, "E0 LOG-END cut-log\r\n\r\nE0 LOG-BEGIN cut-summary\r\n"));
        assert(strstr(output, "E0 LOG-END cut-summary\r\nE0 CUT UAS INTENT\r\n"));
    }
    fclose(errors);
    remove("cut-errors.tmp");
    assert(!diagnostic_error);
    diagnostic_phase = NULL;
    cut_via_batch = deny_port = deny_summary_share = 0;
}

static void test_batch_cut_without_diagnostic(int stream_failure)
{
    char *argv[] = {"fdsnap-selftest", "cut-batch", "mock setup /yes", NULL};
    int opens_before = port_opens;

    copy_started = suspend_count = child_handles_closed = 0;
    report_opens = report_closes = signal_count = 0;
    summary_writers = summary_writer_closes = 0;
    guest_error_fd = -1;
    deny_diagnostic_open = !stream_failure;
    deny_diagnostic_stream = stream_failure;

    assert(guest_main(3, argv) == 2);
    assert(signal_count == 2 && strcmp(signals[0], "IN") == 0 && strcmp(signals[1], "BAD") == 0);
    assert(!diagnostic_error && !watching && !cut_child && !copy_started && !suspend_count);
    assert(port_opens == opens_before && !report_opens && !summary_writers);
    assert(_access("cut-errors.tmp", 0) == -1);

    cut_via_batch = deny_diagnostic_open = deny_diagnostic_stream = 0;
}

static void test_nt_empty_cut_exit(void)
{
    char command[] = "mock setup /yes";
    char *argv[] = {"fdsnap-selftest", "cut", command, NULL};
    char line[128];
    FILE *errors = fopen("cut-errors.tmp", "w+");
    int stderr_fd = _fileno(stderr);
    int saved_stderr = _dup(stderr_fd);
    int result;

    assert(errors && saved_stderr >= 0);
    fflush(stderr);
    assert(_dup2(_fileno(errors), stderr_fd) == 0);
    copy_started = suspend_count = child_handles_closed = 0;
    output_size = 0;
    output[0] = 0;
    empty_input = summary;
    result = guest_main(3, argv);
    empty_input = NULL;
    fflush(stderr);
    assert(_dup2(saved_stderr, stderr_fd) == 0);
    _close(saved_stderr);

    assert(result > 0 && !strstr(output, "E0 CUT UAS INTENT"));
    assert(strstr(output, "E0 LOG-END cut-log\r\n") && !strstr(output, "cut-summary"));
    assert(suspend_count == 1 && child_handles_closed == 2 && !watching && !cut_child);
    rewind(errors);
    assert(fgets(line, sizeof(line), errors));
    assert(strcmp(line, "empty C:\\E0\\FDCUT.TXT\n") == 0);
    assert(!fgets(line, sizeof(line), errors));
    fclose(errors);
    remove("cut-errors.tmp");
    diagnostic_phase = NULL;
}

static int temp_path_matches_output(void)
{
    char image_path[MAX_PATH], temp_path[MAX_PATH];
    char *image_name;
    DWORD length;

    length = GetModuleFileNameA(NULL, image_path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        return 0;
    image_name = strrchr(image_path, '\\');
    if (!image_name)
        return 0;
    image_name[1] = '\0';

    length = GetTempPathA(MAX_PATH, temp_path);
    return length != 0 && length < MAX_PATH &&
           lstrcmpiA(temp_path, image_path) == 0;
}

int main(void)
{
    DWORD i;
    for (i = 0; i < sizeof(payload); ++i)
        payload[i] = (char)('a' + i % 26);
    if (!temp_path_matches_output()) {
        fputs("FAIL temporary path does not resolve to the output directory\n", stderr);
        return 1;
    }
    puts("PASS temporary path resolves to the output directory");
    test_cut_reporting();
    puts("PASS cut reporting");
    test_cut_summary_read_failure();
    puts("PASS cut summary read failure");
    test_batch_cut_reporting();
    puts("PASS batch cut reporting without Win32 COM1");
    test_batch_cut_exit(0);
    puts("PASS cut-batch returns success with Setup suspended");
    test_batch_cut_exit(1);
    puts("PASS cut-batch returns failure with Setup suspended and reports sharing violation");
    test_batch_cut_without_diagnostic(0);
    puts("PASS cut-batch publishes failure without a diagnostic file after _open fails");
    test_batch_cut_without_diagnostic(1);
    puts("PASS cut-batch closes and removes the diagnostic file after _fdopen fails");
    test_empty_batch_input();
    puts("PASS empty batch inputs suppress the marker and identify the empty path");
    test_nt_empty_cut_exit();
    puts("PASS NT cut returns failure with Setup suspended and reports empty input");
    test_pnp_quiet();
    puts("PASS PnP quiet");
    return 0;
}
