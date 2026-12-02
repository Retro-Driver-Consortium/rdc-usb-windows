#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#define DIALOG_LIMIT_MS 480000UL
#define FOREGROUND_LIMIT_MS 250UL

static const char *mode;
static char reportRoot[MAX_PATH] = "C:\\USBTEST\\Reports";
static CRITICAL_SECTION serialLock;
static HANDLE endClock;
static DWORD started;
static DWORD treePid;

static void emit(const char *format, ...)
{
    char line[1024];
    DWORD count;
    va_list args;
    va_start(args, format);
    _vsnprintf(line, sizeof(line) - 3, format, args);
    va_end(args);
    line[sizeof(line) - 3] = 0;
    strcat(line, "\r\n");
    EnterCriticalSection(&serialLock);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, strlen(line), &count, NULL);
    LeaveCriticalSection(&serialLock);
}

static void dialog_diagnostic(const char *reason, const char *title)
{
    char line[160];
    HANDLE file;
    DWORD count, written;

    count = (DWORD)sprintf(line, "E0 TREE DIALOG RIG %s %s%s\r\n", mode, reason, title);
    for (;;) {
        file = CreateFileA("C:\\E0\\SDM.TXT", GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() != ERROR_SHARING_VIOLATION && GetLastError() != ERROR_LOCK_VIOLATION)
            ExitProcess(90);
        Sleep(25);
    }
    if (SetFilePointer(file, 0, NULL, FILE_END) == (DWORD)-1 ||
        !WriteFile(file, line, count, &written, NULL) || written != count) {
        CloseHandle(file);
        ExitProcess(90);
    }
    CloseHandle(file);
}

static void capture_report(void)
{
    FILE *file;
    unsigned char bytes[4096];
    size_t count;
    DWORD written;
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);

    file = fopen("C:\\E0\\HUBTREE.TXT", "rb");
    if (file == NULL) {
        emit("E0 LOG-MISSING tree-report C:\\E0\\HUBTREE.TXT");
        return;
    }
    emit("E0 LOG-BEGIN tree-report");
    while ((count = fread(bytes, 1, sizeof(bytes), file)) != 0) {
        if (!WriteFile(output, bytes, (DWORD)count, &written, NULL) || written != count)
            break;
    }
    fclose(file);
    emit("\r\nE0 LOG-END tree-report");
}

static int file_size(const char *path, int final)
{
    WIN32_FIND_DATAA data;
    HANDLE h = FindFirstFileA(path, &data);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    FindClose(h);
    emit("E0 TREE %s %lu %s", final ? "FILE" : "PARTIAL",
         data.nFileSizeLow, path);
    return data.nFileSizeLow != 0;
}

static int list_files(const char *dir, int final, int testQuick)
{
    char path[MAX_PATH + 32];
    WIN32_FIND_DATAA data;
    HANDLE h;
    int good = 0;
    sprintf(path, "%s\\*.*", dir);
    h = FindFirstFileA(path, &data);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        sprintf(path, "%s\\%s", dir, data.cFileName);
        if (file_size(path, final))
            ++good;
        if (testQuick && !_stricmp(data.cFileName, "README.TXT") && final) {
            FILE *file = fopen(path, "rt");
            char line[512];
            if (file != NULL) {
                while (fgets(line, sizeof(line), file) != NULL) {
                    line[strcspn(line, "\r\n")] = 0;
                    emit("E0 TREE MANIFEST %s", line);
                }
                fclose(file);
            }
        }
    } while (FindNextFileA(h, &data));
    FindClose(h);
    return good;
}

static int quick_files(int final)
{
    char path[MAX_PATH + 32], folder[MAX_PATH + 32];
    WIN32_FIND_DATAA data;
    HANDLE h;
    int ready = 0;
    sprintf(path, "%s\\*.*", reportRoot);
    h = FindFirstFileA(path, &data);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || data.cFileName[0] == '.')
            continue;
        sprintf(folder, "%s\\%s", reportRoot, data.cFileName);
        if (final == -1) {
            int complete;
            FILE *readme;
            sprintf(path, "%s\\README.TXT", folder);
            readme = fopen(path, "rt");
            if (readme != NULL) {
                char line[512];
                int lines = 0;
                while (fgets(line, sizeof(line), readme) != NULL) {
                    if (strstr(line, "REPORT.TXT") || strstr(line, "the driver's snapshots") ||
                        strstr(line, "RDCUSET.TXT"))
                        ++lines;
                }
                complete = lines == 3;
                fclose(readme);
                ready |= complete;
            }
        } else {
            list_files(folder, final, 1);
        }
    } while (FindNextFileA(h, &data));
    FindClose(h);
    return ready;
}

static void inventory(int final)
{
    if (!strcmp(mode, "capture"))
        file_size("C:\\E0\\HUBTREE.TXT", final);
    else if (!strcmp(mode, "report"))
        file_size("C:\\E0\\SAVEREP.TXT", final);
    else if (!strcmp(mode, "snapshot"))
        list_files("C:\\E0\\SNAP", final, 0);
    else
        quick_files(final);
}

static void clock_line(void)
{
    SYSTEMTIME now;
    GetLocalTime(&now);
    emit("E0 TREE CLOCK %04u-%02u-%02uT%02u:%02u:%02u tick=%lu",
         now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond,
         GetTickCount());
}

static DWORD WINAPI heartbeat(LPVOID unused)
{
    (void)unused;
    while (WaitForSingleObject(endClock, 4000) == WAIT_TIMEOUT)
        clock_line();
    return 0;
}

static DWORD WINAPI file_poll(LPVOID unused)
{
    (void)unused;
    while (WaitForSingleObject(endClock, 8000) == WAIT_TIMEOUT)
        inventory(0);
    return 0;
}

static HANDLE launch(const char *exe, const char *args, int hidden)
{
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE redirected = INVALID_HANDLE_VALUE;
    char command[1024];

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = hidden ? SW_HIDE : SW_SHOWNORMAL;
    if (!strcmp(mode, "snapshot") || !strcmp(mode, "eject") ||
        !strcmp(mode, "restart")) {
        const char *output = "C:\\E0\\SNAP.OUT";
        if (!strcmp(mode, "eject"))
            output = "C:\\E0\\EJECT.OUT";
        else if (!strcmp(mode, "restart"))
            output = "C:\\E0\\RESTART.OUT";
        sa.nLength = sizeof(sa);
        sa.lpSecurityDescriptor = NULL;
        sa.bInheritHandle = TRUE;
        redirected = CreateFileA(output, GENERIC_WRITE,
                                 FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, NULL);
        if (redirected == INVALID_HANDLE_VALUE)
            return NULL;
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = redirected;
        si.hStdError = redirected;
    }
    sprintf(command, "\"%s\"%s%s", exe, args[0] ? " " : "", args);
    if (!CreateProcessA(NULL, command, NULL, NULL, redirected != INVALID_HANDLE_VALUE,
                        0, NULL, NULL, &si, &pi)) {
        emit("E0 TREE ERROR CreateProcess %lu", GetLastError());
        pi.hProcess = NULL;
    } else {
        treePid = pi.dwProcessId;
        CloseHandle(pi.hThread);
    }
    if (redirected != INVALID_HANDLE_VALUE)
        CloseHandle(redirected);
    return pi.hProcess;
}

static HWND tree_window(const char *className, const char *title)
{
    DWORD pid;
    HWND window = NULL;
    while ((window = FindWindowExA(NULL, window, className, title)) != NULL) {
        if (GetWindowThreadProcessId(window, &pid) != 0 && pid == treePid)
            return window;
    }
    return NULL;
}

static HWND wait_window(const char *className, const char *title, HANDLE child)
{
    HWND w;
    for (;;) {
        w = tree_window(className, title);
        if (w != NULL)
            return w;
        if (WaitForSingleObject(child, 100) != WAIT_TIMEOUT)
            return NULL;
    }
}

static int responsive(HWND w)
{
    DWORD result;
    return SendMessageTimeoutA(w, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 500, &result) != 0;
}

struct filename_control {
    HWND edit;
    LONG bottom;
};

static BOOL CALLBACK find_filename_edit(HWND w, LPARAM parameter)
{
    struct filename_control *candidate = (struct filename_control *)parameter;
    char cls[32];
    RECT bounds;
    if (IsWindowVisible(w) && IsWindowEnabled(w) &&
        GetClassNameA(w, cls, sizeof(cls)) > 0 && !_stricmp(cls, "Edit") &&
        GetWindowRect(w, &bounds) && bounds.bottom > candidate->bottom) {
        candidate->edit = w;
        candidate->bottom = bounds.bottom;
    }
    return TRUE;
}

static int save_report(HANDLE child)
{
    static const char path[] = "C:\\E0\\SAVEREP.TXT";
    HWND main = wait_window("RdcuTrMain", NULL, child);
    HWND dialog;
    struct filename_control candidate;
    DWORD dialogStart;
    DWORD saveStart;
    if (main == NULL)
        return 91;
    Sleep(1500);
    while (!responsive(main)) {
        if (WaitForSingleObject(child, 100) != WAIT_TIMEOUT)
            return 92;
    }
    if (GetFileAttributesA(path) != (DWORD)-1) {
        emit("E0 TREE ERROR Save Report target already exists");
        return 96;
    }
    emit("E0 TREE ACTION File Save Report");
    PostMessageA(main, WM_COMMAND, 40002, 0);
    dialog = wait_window("#32770", "Save As", child);
    if (dialog == NULL)
        return 93;
    emit("E0 TREE DIALOG Save As opened");
    dialogStart = GetTickCount();
    do {
        candidate.edit = NULL;
        candidate.bottom = -1;
        EnumChildWindows(dialog, find_filename_edit, (LPARAM)&candidate);
        if (candidate.edit != NULL && GetDlgItem(dialog, IDOK) != NULL)
            break;
        Sleep(100);
    } while (IsWindow(dialog) && GetTickCount() - dialogStart < 10000);
    if (candidate.edit == NULL || GetDlgItem(dialog, IDOK) == NULL) {
        emit("E0 TREE ERROR Save As filename control missing");
        return 94;
    }
    if (!SendMessageA(candidate.edit, WM_SETTEXT, 0, (LPARAM)path) ||
        !PostMessageA(dialog, WM_COMMAND, IDOK, (LPARAM)GetDlgItem(dialog, IDOK))) {
        emit("E0 TREE ERROR could not submit Save As");
        return 94;
    }
    emit("E0 TREE WRITE Save As submitted");
    saveStart = GetTickCount();
    do {
        /* Save As can create an empty file before Tree opens it to write.
         * Tree's writer denies sharing until the full report is closed. */
        HANDLE report = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ,
                                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (report != INVALID_HANDLE_VALUE) {
            DWORD size = GetFileSize(report, NULL);
            CloseHandle(report);
            if (size != 0 && size != INVALID_FILE_SIZE) {
                emit("E0 TREE WRITE report closed, %lu bytes", size);
                return 0;
            }
        }
        if (WaitForSingleObject(child, 100) != WAIT_TIMEOUT)
            return 95;
    } while (GetTickCount() - saveStart < 120000);
    emit("E0 TREE ERROR Save Report did not produce a closed non-empty file");
    return 96;
}

static int quick_save(HANDLE child)
{
    HWND tray = wait_window("RdcuTrTray", NULL, child);
    HWND done;
    HWND ok;
    if (tray == NULL)
        return 97;
    while (!responsive(tray)) {
        if (WaitForSingleObject(child, 100) != WAIT_TIMEOUT)
            return 98;
    }
    emit("E0 TREE ACTION Quick save hotkey handler");
    PostMessageA(tray, WM_HOTKEY, 0x5153, 0);
    while (!quick_files(-1)) {
        if (WaitForSingleObject(child, 100) != WAIT_TIMEOUT)
            return 99;
    }
    Sleep(1000);
    while ((done = tree_window("#32770", "RDC USB Tree - quick save")) == NULL &&
           !responsive(tray)) {
        if (WaitForSingleObject(child, 100) != WAIT_TIMEOUT)
            return 101;
    }
    /* A topmost completion box would retain focus for the next step. */
    if (done != NULL) {
        ok = GetDlgItem(done, IDOK);
        if (ok != NULL)
            PostMessageA(done, WM_COMMAND, IDOK, (LPARAM)ok);
    }
    return 0;
}

static int run_dialog(const char *exe, const char *verb, const char *id)
{
    const char *title = "RDC USB Tree";
    char args[512];
    HANDLE child;
    HWND dialog, previous = NULL;
    DWORD elapsed, wait, rc = 90, dialogStart, focusStart;
    int activationFailed = 0, focusMissing = 0;

    if (!strcmp(verb, "/eject")) {
        title = "Stop a USB device";
        mode = "eject";
    } else if (strcmp(verb, "/restart")) {
        return 89;
    } else {
        mode = "restart";
    }
    if (strlen(id) + strlen(verb) + 4 > sizeof(args) || strchr(id, '"') != NULL ||
        strlen(exe) + sizeof(args) + 4 > 1024) {
        return 89;
    }
    sprintf(args, "%s \"%s\"", verb, id);
    child = launch(exe, args, 0);
    if (child == NULL)
        return (int)rc;
    /* The DOS serial poller can be full screen. Bring forward only a
       visible dialog of the Tree instance launched here. The host still
       has to match the screen before it can answer. */
    dialogStart = GetTickCount();
    for (;;) {
        elapsed = GetTickCount() - dialogStart;
        if (elapsed >= DIALOG_LIMIT_MS) {
            dialog_diagnostic("timed out waiting for Tree", "");
            TerminateProcess(child, 90);
            break;
        }
        wait = DIALOG_LIMIT_MS - elapsed;
        wait = WaitForSingleObject(child, wait < 1000 ? wait : 1000);
        if (wait != WAIT_TIMEOUT) {
            if (wait == WAIT_OBJECT_0)
                GetExitCodeProcess(child, &rc);
            break;
        }
        dialog = tree_window("#32770", title);
        if (dialog != NULL && (!IsWindowVisible(dialog) || !IsWindowEnabled(dialog)))
            dialog = NULL;
        if (dialog != previous) {
            activationFailed = focusMissing = 0;
            previous = dialog;
        }
        if (dialog == NULL || GetForegroundWindow() == dialog)
            continue;
        if (!SetForegroundWindow(dialog)) {
            if (!activationFailed)
                dialog_diagnostic("SetForegroundWindow returned FALSE for ", title);
            activationFailed = 1;
            continue;
        }
        focusStart = GetTickCount();
        while (GetForegroundWindow() != dialog && IsWindowVisible(dialog) &&
               GetTickCount() - focusStart < FOREGROUND_LIMIT_MS &&
               GetTickCount() - dialogStart < DIALOG_LIMIT_MS)
            Sleep(25);
        if (!focusMissing && GetForegroundWindow() != dialog && IsWindowVisible(dialog)) {
            dialog_diagnostic("foreground did not change to ", title);
            focusMissing = 1;
        }
    }
    CloseHandle(child);
    return (int)rc;
}

int main(int argc, char **argv)
{
    HANDLE child, thread, files;
    const char *args = "";
    DWORD rc = 90;
    int hidden = 0;
    if (argc == 5 && !strcmp(argv[1], "dialog")) {
        InitializeCriticalSection(&serialLock);
        rc = run_dialog(argv[2], argv[3], argv[4]);
        DeleteCriticalSection(&serialLock);
        return (int)rc;
    }
    if (argc != 3)
        return 89;
    mode = argv[1];
    InitializeCriticalSection(&serialLock);
    if (!strcmp(mode, "capture")) {
        args = "/report C:\\E0\\HUBTREE.TXT";
        hidden = 1;
    } else if (!strcmp(mode, "snapshot")) {
        CreateDirectoryA("C:\\E0\\SNAP", NULL);
        SetCurrentDirectoryA("C:\\E0\\SNAP");
        args = "/snapshot TESNAP";
        hidden = 1;
    } else if (!strcmp(mode, "quick")) {
        HKEY key;
        char installed[MAX_PATH];
        DWORD size = sizeof(installed);
        DWORD type;
        args = "/tray";
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RdcUsb", 0,
                          KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
            if (RegQueryValueExA(key, "InstallDir", NULL, &type,
                                 (BYTE *)installed, &size) == ERROR_SUCCESS &&
                type == REG_SZ && strlen(installed) < sizeof(reportRoot) - 9)
                sprintf(reportRoot, "%s%sReports", installed,
                        installed[strlen(installed) - 1] == '\\' ? "" : "\\");
            RegCloseKey(key);
        }
    }
    endClock = CreateEventA(NULL, TRUE, FALSE, NULL);
    clock_line();
    started = GetTickCount();
    emit("E0 TREE BEGIN %s", mode);
    thread = CreateThread(NULL, 0, heartbeat, NULL, 0, NULL);
    files = CreateThread(NULL, 0, file_poll, NULL, 0, NULL);
    child = launch(argv[2], args, hidden);
    if (child != NULL) {
        if (!strcmp(mode, "report"))
            rc = save_report(child);
        else if (!strcmp(mode, "quick"))
            rc = quick_save(child);
        else if (WaitForSingleObject(child, INFINITE) == WAIT_OBJECT_0)
            GetExitCodeProcess(child, &rc);
        CloseHandle(child);
    }
    emit("E0 TREE RETURN %lu %lu", rc, GetTickCount() - started);
    SetEvent(endClock);
    if (thread != NULL) {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
    if (files != NULL) {
        WaitForSingleObject(files, 2000);
        CloseHandle(files);
    }
    clock_line();
    inventory(1);
    emit("E0 TREE END");
    if (!strcmp(mode, "capture"))
        capture_report();
    return (int)rc;
}
