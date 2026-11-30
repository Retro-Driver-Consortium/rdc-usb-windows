/* Guest runner for record 0065. No runtime imports: NT 3.1 has no later
 * runtime bindings. The host retains each phase and closes the window.
 * Every output belongs to the disposable floppy and system overlay.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static HANDLE exits;
static DWORD child;
static HANDLE captions;
static char devices[65536];

static void clear(void *p, unsigned int n)
{
    volatile BYTE *b = (volatile BYTE *)p;
    while (n--) *b++ = 0;
}

static void put(HANDLE h, const char *s)
{
    DWORD n;
    WriteFile(h, s, lstrlenA(s), &n, NULL);
    FlushFileBuffers(h);
}

static HANDLE file(const char *name)
{
    return CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}

static void phase(const char *name)
{
    HANDLE h = file("A:\\PHASE.TXT");
    put(h, name);
    CloseHandle(h);
}

static BOOL CALLBACK caption(HWND w, LPARAM unused)
{
    char s[1024];
    DWORD got = 0;
    (void)unused;
    s[0] = 0;
    /* GetWindowText cannot read another process's control text. */
    if (SendMessageTimeoutA(w, WM_GETTEXT, sizeof(s), (LPARAM)s,
                            SMTO_ABORTIFHUNG, 2000, &got) && got) {
        put(captions, s);
        put(captions, "\r\n");
    }
    return TRUE;
}

static BOOL CALLBACK window(HWND w, LPARAM unused)
{
    DWORD pid;
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    if (pid == child) {
        caption(w, 0);
        EnumChildWindows(w, caption, 0);
    }
    return TRUE;
}

static BOOL CALLBACK close_hidden(HWND w, LPARAM unused)
{
    DWORD pid;
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    /* Alt+F4 closes the visible window; on a taskbar shell the icon keeps
     * the process alive. Close its hidden owner only after that reading.
     */
    if (pid == child && !IsWindowVisible(w)) PostMessageA(w, WM_CLOSE, 0, 0);
    return TRUE;
}

static void run(const char *step, const char *args, const char *output, int gui)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    HANDLE h;
    DWORD code;
    int interactive = gui || step[0] == 'e';
    char cmd[2048], line[80];
    clear(&si, sizeof(si));
    clear(&pi, sizeof(pi));
    clear(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    h = CreateFileA(output, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = h;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    wsprintfA(cmd, "C:\\RDCUTR32.EXE %s", args);
    wsprintfA(line, "launch-%s", step);
    phase(interactive ? line : step);
    /* Leave every phase visible to the host's conservative polling. */
    Sleep(10000);
    code = 0xffffffff;
    if (CreateProcessA(NULL, cmd, NULL, NULL, TRUE, 0, NULL, "C:\\", &si, &pi)) {
        child = pi.dwProcessId;
        if (interactive) phase(step);
        if (gui) {
            Sleep(5000);
            captions = h;
            EnumWindows(window, 0);
            if (WaitForSingleObject(pi.hProcess, 65000) == WAIT_TIMEOUT)
                EnumWindows(close_hidden, 0);
        }
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(h);
    wsprintfA(line, "%s %ld\r\n", step, code);
    put(exits, line);
    Sleep(10000);
}

static int prefix(const char *s, const char *part)
{
    while (*part) {
        if (*s++ != *part++) return 0;
    }
    return 1;
}

static char *find(char *s, const char *part)
{
    while (*s) {
        if (prefix(s, part)) return s;
        ++s;
    }
    return NULL;
}

/* Select only this rig's stick and only when its own entry offers it.
 * The host independently parses the saved list and checks the chosen id.
 */
static void eject_stick(void)
{
    HANDLE h;
    DWORD n;
    char *p, *end, *id, *stop;
    char arg[1600];
    h = CreateFileA("A:\\DEVICES.TXT", GENERIC_READ, FILE_SHARE_READ,
                    NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    if (!ReadFile(h, devices, sizeof(devices) - 1, &n, NULL)) n = 0;
    CloseHandle(h);
    devices[n] = 0;
    p = devices;
    while ((p = find(p, "    id=")) != NULL) {
        id = p + 7;
        end = find(id, "\r\n");
        if (!end) return;
        *end = 0;
        stop = end + 2;
        if (find(id, "VID_46F4&PID_0001") &&
            prefix(stop, "    can be stopped now\r\n") &&
            lstrlenA(id) < 1000 && !find(id, "\"")) {
            h = file("A:\\EJECT.ID");
            put(h, id);
            CloseHandle(h);
            wsprintfA(arg, "/eject \"id=%s\"", id);
            run("eject", arg, "A:\\EJECT.TXT", 0);
            run("after", "/devices", "A:\\AFTER.TXT", 0);
            return;
        }
        p = stop;
    }
}

void __cdecl entry(void)
{
    char *cmd = GetCommandLineA();
    int old = find(cmd, "nt31") != NULL || find(cmd, "nt35-report") != NULL;
    int nt = find(cmd, "nt") != NULL;
    HANDLE h;
    /* Free space for reports after taking the executable off the medium. */
    if (!CopyFileA("A:\\RDCUTR32.EXE", "C:\\RDCUTR32.EXE", FALSE)) ExitProcess(2);
    DeleteFileA("A:\\RDCUTR32.EXE");
    exits = file("A:\\EXITS.TXT");
    run("report", "/report A:\\REPORT.TXT", "A:\\REPLOG.TXT", 0);
    if (!old) {
        run("devices", "/devices", "A:\\DEVICES.TXT", 0);
        run("settings", "/set /show", "A:\\SETTINGS.TXT", 0);
        if (!nt) eject_stick();
    }
    run("gui1", "", "A:\\GUI1.TXT", 1);
    if (find(cmd, "nt351")) run("gui2", "/tray", "A:\\GUI2.TXT", 1);
    CloseHandle(exits);
    phase("done");
    h = file("A:\\DONE.TXT");
    put(h, "DONE\r\n");
    CloseHandle(h);
    ExitProcess(0);
}
