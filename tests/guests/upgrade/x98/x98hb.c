#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>

#define HOME "C:\\E0\\"
#define HB_MS 400
#define HEARTBEAT_WAIT_MS 100
#define QUEUE_DEPTH 64

typedef struct Line {
    struct Line *next;
    DWORD length;
    BOOL terminal;
    char text[1];
} Line;

typedef BOOL (WINAPI *OpenToken)(HANDLE, DWORD, PHANDLE);

static HANDLE serial = INVALID_HANDLE_VALUE;
static HANDLE ready, slots;
static CRITICAL_SECTION queue_lock;
static Line *first, *last;
static BOOL use_e9, nt;
static char drive;

static void port_byte(unsigned char value)
{
    __asm {
        mov dx, 0e9h
        mov al, value
        out dx, al
    }
}

static BOOL e9_present(void)
{
    /* isa-debugcon's configured default readback is 0xe9. */
    unsigned char value;
    __try {
        __asm {
            mov dx, 0e9h
            in al, dx
            mov value, al
        }
        if (value == 0xe9)
            port_byte(0xfe);
    } __except (GetExceptionCode() == EXCEPTION_PRIV_INSTRUCTION ?
                EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return FALSE;
    }
    return value == 0xe9;
}

static BOOL open_serial(void)
{
    DCB dcb;
    COMMTIMEOUTS timeout;
    serial = CreateFileA("COM1", GENERIC_READ | GENERIC_WRITE, 0, NULL,
                         OPEN_EXISTING, 0, NULL);
    if (serial == INVALID_HANDLE_VALUE)
        return FALSE;
    ZeroMemory(&dcb, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (GetCommState(serial, &dcb)) {
        dcb.BaudRate = CBR_115200;
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;
        dcb.fBinary = TRUE;
        dcb.fParity = FALSE;
        dcb.fOutxCtsFlow = dcb.fOutxDsrFlow = dcb.fDsrSensitivity = FALSE;
        dcb.fOutX = dcb.fInX = dcb.fAbortOnError = FALSE;
        dcb.fNull = dcb.fErrorChar = FALSE;
        dcb.fDtrControl = DTR_CONTROL_ENABLE;
        dcb.fRtsControl = RTS_CONTROL_ENABLE;
        ZeroMemory(&timeout, sizeof(timeout));
        timeout.WriteTotalTimeoutConstant = 250;
        if (SetCommState(serial, &dcb) && SetCommTimeouts(serial, &timeout))
            return TRUE;
    }
    CloseHandle(serial);
    serial = INVALID_HANDLE_VALUE;
    return FALSE;
}

static void send_line(const char *line, DWORD length)
{
    DWORD i, sent;
    if (use_e9) {
        /* Driver diagnostics use ASCII on E9 and may interrupt any byte.
           Reserved high bytes keep a helper record intact across those writes. */
        port_byte(0xfe);
        for (i = 0; i < length; ++i) {
            unsigned char value = (unsigned char)line[i];
            port_byte((unsigned char)(0x80 | (value >> 4)));
            port_byte((unsigned char)(0x80 | (value & 15)));
        }
        port_byte(0xff);
    } else {
        for (i = 0; i < length; i += sent) {
            sent = 0;
            WriteFile(serial, line + i, length - i, &sent, NULL);
            if (!sent)
                Sleep(10);
        }
    }
}

static void enqueue(const char *text, DWORD length, BOOL terminal)
{
    Line *line;
    WaitForSingleObject(slots, INFINITE);
    while ((line = (Line *)malloc(sizeof(*line) + length + 1)) == NULL)
        Sleep(100);
    line->next = NULL;
    line->length = length + 1;
    line->terminal = terminal;
    memcpy(line->text, text, length);
    line->text[length] = '\n';
    line->text[length + 1] = '\0';
    EnterCriticalSection(&queue_lock);
    if (last)
        last->next = line;
    else
        first = line;
    last = line;
    LeaveCriticalSection(&queue_lock);
    ReleaseSemaphore(ready, 1, NULL);
}

static void say(const char *text)
{
    enqueue(text, (DWORD)strlen(text), FALSE);
}

static BOOL exists(const char *path)
{
    return GetFileAttributesA(path) != (DWORD)-1;
}

static BOOL on_medium(const char *name)
{
    char path[MAX_PATH];
    wsprintfA(path, "%c:\\%s", drive, name);
    return exists(path);
}

static HANDLE launch(char *command, const char *output)
{
    SECURITY_ATTRIBUTES security = {sizeof(security), NULL, TRUE};
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    HANDLE file = INVALID_HANDLE_VALUE, input = INVALID_HANDLE_VALUE;
    BOOL ok;
    ZeroMemory(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    if (output) {
        file = CreateFileA(output, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           &security, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        input = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            &security, OPEN_EXISTING, 0, NULL);
        if (file == INVALID_HANDLE_VALUE || input == INVALID_HANDLE_VALUE) {
            if (file != INVALID_HANDLE_VALUE)
                CloseHandle(file);
            if (input != INVALID_HANDLE_VALUE)
                CloseHandle(input);
            return NULL;
        }
        startup.dwFlags |= STARTF_USESTDHANDLES;
        startup.hStdInput = input;
        startup.hStdOutput = startup.hStdError = file;
    }
    ok = CreateProcessA(NULL, command, NULL, NULL, output != NULL, 0,
                        NULL, NULL, &startup, &process);
    if (output) {
        CloseHandle(file);
        CloseHandle(input);
    }
    if (!ok)
        return NULL;
    CloseHandle(process.hThread);
    return process.hProcess;
}

typedef struct Tail {
    DWORD position, length, capacity;
    char *line;
} Tail;

/* The reader never renames or truncates an active producer's file. A transient
   sharing violation leaves the byte offset and any partial line intact. */
static void drain(const char *path, Tail *tail, BOOL finished)
{
    HANDLE file;
    DWORD i, count, size;
    char chunk[4096], *larger;
    for (;;) {
        file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE) {
            if (!finished || GetLastError() == ERROR_FILE_NOT_FOUND)
                break;
            Sleep(25);
            continue;
        }
        if (SetFilePointer(file, (LONG)tail->position, NULL, FILE_BEGIN) == (DWORD)-1 ||
            !ReadFile(file, chunk, sizeof(chunk), &count, NULL)) {
            CloseHandle(file);
            Sleep(25);
            continue;
        }
        CloseHandle(file);
        tail->position += count;
        if (!count)
            break;
        for (i = 0; i < count; ++i) {
            if (chunk[i] == '\n') {
                if (tail->length && tail->line[tail->length - 1] == '\r')
                    --tail->length;
                enqueue(tail->length ? tail->line : "", tail->length, FALSE);
                tail->length = 0;
                continue;
            }
            if (tail->length == tail->capacity) {
                size = tail->capacity ? tail->capacity * 2 : 256;
                while ((larger = (char *)realloc(tail->line, size)) == NULL)
                    Sleep(100);
                tail->line = larger;
                tail->capacity = size;
            }
            tail->line[tail->length++] = chunk[i];
        }
    }
    if (finished && tail->length) {
        enqueue(tail->line, tail->length, FALSE);
        tail->length = 0;
    }
}

static void request(const char *rq, const char *dn, const char *mode, Tail *markers)
{
    Tail output = {0, 0, 0, NULL};
    HANDLE child, done;
    char command[256], marker[48];
    /* The producer wrote the request after the corresponding marker. */
    drain(HOME "SDM.TXT", markers, TRUE);
    wsprintfA(marker, "E0 SD TL %s", mode);
    say(marker);
    wsprintfA(command, "%c:\\TREELEG.EXE %s %c:\\PKG\\TOOLS\\RDCUTREE\\RDCUTR32.EXE",
              drive, mode, drive);
    DeleteFileA(HOME "TL.OUT");
    child = launch(command, HOME "TL.OUT");
    if (child) {
        WaitForSingleObject(child, INFINITE);
        CloseHandle(child);
        drain(HOME "TL.OUT", &output, TRUE);
        free(output.line);
    } else {
        say("E0 SD HELPER TREELEG launch failed");
    }
    while (!DeleteFileA(rq) && GetLastError() != ERROR_FILE_NOT_FOUND)
        Sleep(25);
    do {
        done = CreateFileA(dn, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (done == INVALID_HANDLE_VALUE)
            Sleep(25);
    } while (done == INVALID_HANDLE_VALUE);
    CloseHandle(done);
}

static unsigned WINAPI work(void *unused)
{
    static const char *stale[] = {"SDM.TXT", "SDM1.TXT", "VBSDONE", "SDRUN.OUT",
                                  "RQ_CAPT", "RQ_SNAP", "RQ_QUICK",
                                  "DN_CAPT", "DN_SNAP", "DN_QUICK"};
    Tail marker = {0, 0, 0, NULL}, output = {0, 0, 0, NULL};
    HANDLE child, done;
    DWORD i, code = 0;
    char command[160], message[64];
    (void)unused;
    for (i = 'D'; i <= 'M' && !nt; ++i) {
        wsprintfA(command, "%c:\\WIN98\\PRECOPY1.CAB", i);
        if (!exists(command))
            wsprintfA(command, "%c:\\WIN9X\\PRECOPY1.CAB", i);
        if (exists(command)) {
            wsprintfA(message, "E0 CD %c", i);
            say(message);
        }
    }
    say("E0 SD SETTLE");
    Sleep(nt ? 150000 : 225000);
    for (i = 0; i < sizeof(stale) / sizeof(stale[0]); ++i) {
        wsprintfA(command, HOME "%s", stale[i]);
        while (!DeleteFileA(command) && GetLastError() != ERROR_FILE_NOT_FOUND)
            Sleep(25);
    }
    say("E0 SD GO");
    wsprintfA(command, "cscript.exe //nologo %c:\\SDRUN.VBS %c", drive, drive);
    child = launch(command, HOME "SDRUN.OUT");
    if (child) {
        do {
            drain(HOME "SDM1.TXT", &output, FALSE);
            drain(HOME "SDM.TXT", &marker, FALSE);
            if (exists(HOME "RQ_CAPT"))
                request(HOME "RQ_CAPT", HOME "DN_CAPT", "capture", &marker);
            if (exists(HOME "RQ_SNAP"))
                request(HOME "RQ_SNAP", HOME "DN_SNAP", "snapshot", &marker);
            if (exists(HOME "RQ_QUICK"))
                request(HOME "RQ_QUICK", HOME "DN_QUICK", "quick", &marker);
        } while (!exists(HOME "VBSDONE") && WaitForSingleObject(child, 100) == WAIT_TIMEOUT);
        WaitForSingleObject(child, INFINITE);
        if (!GetExitCodeProcess(child, &code))
            code = 2;
        CloseHandle(child);
    }
    drain(HOME "SDM1.TXT", &output, TRUE);
    drain(HOME "SDM.TXT", &marker, TRUE);
    free(output.line);
    free(marker.line);
    if (!child) {
        say("E0 SD HELPER worker launch failed");
    } else if (code) {
        wsprintfA(message, "E0 SD HELPER worker exit %lu", code);
        say(message);
    }
    say("E0 SD VBSEND");
    done = CreateFileA(HOME "VBSDONE", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (done != INVALID_HANDLE_VALUE)
        CloseHandle(done);
    ZeroMemory(&output, sizeof(output));
    drain(HOME "SDRUN.OUT", &output, TRUE);
    free(output.line);
    enqueue("E0 POWEROFF", sizeof("E0 POWEROFF") - 1, TRUE);
    return 0;
}

static DWORD worker_status;

static unsigned WINAPI upgrade_work(void *unused)
{
    static const char journal[] = "C:\\X98WIRE.TXT";
    Tail output = {0, 0, 0, NULL};
    char command[MAX_PATH];
    HANDLE child;
    (void)unused;
    wsprintfA(command, "%c:\\X98WORK.EXE", drive);
    child = launch(command, journal);
    worker_status = 1;
    if (child) {
        do {
            drain(journal, &output, FALSE);
        } while (WaitForSingleObject(child, 100) == WAIT_TIMEOUT);
        GetExitCodeProcess(child, &worker_status);
        CloseHandle(child);
        drain(journal, &output, TRUE);
        free(output.line);
    }
    if (!worker_status)
        enqueue("E0 POWEROFF", sizeof("E0 POWEROFF") - 1, TRUE);
    else
        enqueue("E0 NOTE upgrade-worker-failed", sizeof("E0 NOTE upgrade-worker-failed") - 1, TRUE);
    return 0;
}

static void note_elevation(void)
{
    typedef BOOL (WINAPI *TokenInfo)(HANDLE, int, LPVOID, DWORD, PDWORD);
    OSVERSIONINFOA version;
    HMODULE security;
    OpenToken open_token;
    TokenInfo token_info;
    HANDLE token;
    DWORD size, buffer[32];
    SID *label;
    const char *message;

    ZeroMemory(&version, sizeof(version));
    version.dwOSVersionInfoSize = sizeof(version);
    if (!nt || !GetVersionExA(&version) || version.dwMajorVersion < 6)
        return;
    security = LoadLibraryA("advapi32.dll");
    if (!security)
        return;
    open_token = (OpenToken)GetProcAddress(security, "OpenProcessToken");
    token_info = (TokenInfo)GetProcAddress(security, "GetTokenInformation");
    message = "E0 NOTE elevation not-high\n";
    if (open_token && token_info && open_token(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        /* TokenIntegrityLevel (25) was added after the VC6 SDK. */
        if (token_info(token, 25, buffer, sizeof(buffer), &size)) {
            label = (SID *)((SID_AND_ATTRIBUTES *)buffer)->Sid;
            if (label->SubAuthorityCount &&
                label->SubAuthority[label->SubAuthorityCount - 1] >= 0x3000)
                message = "E0 NOTE elevation high\n";
        }
        CloseHandle(token);
    }
    FreeLibrary(security);
    send_line(message, (DWORD)strlen(message));
}

static void poweroff(void)
{
    typedef BOOL (WINAPI *FindPrivilege)(LPCSTR, LPCSTR, PLUID);
    typedef BOOL (WINAPI *AdjustToken)(HANDLE, BOOL, PTOKEN_PRIVILEGES, DWORD,
                                      PTOKEN_PRIVILEGES, PDWORD);
    HMODULE security;
    OpenToken open_token;
    FindPrivilege find_privilege;
    AdjustToken adjust_token;
    HANDLE token;
    TOKEN_PRIVILEGES privileges;
    char note[64];
    if (nt && (security = LoadLibraryA("advapi32.dll")) != NULL) {
        open_token = (OpenToken)GetProcAddress(security, "OpenProcessToken");
        find_privilege = (FindPrivilege)GetProcAddress(security, "LookupPrivilegeValueA");
        adjust_token = (AdjustToken)GetProcAddress(security, "AdjustTokenPrivileges");
        if (open_token && find_privilege && adjust_token &&
            open_token(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
            privileges.PrivilegeCount = 1;
            privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            if (find_privilege(NULL, SE_SHUTDOWN_NAME, &privileges.Privileges[0].Luid))
                adjust_token(token, FALSE, &privileges, 0, NULL, NULL);
            CloseHandle(token);
        }
        FreeLibrary(security);
    }
    /* The 9x setup boot uses SHExitWindowsEx 5 (SHUTDOWN | FORCE). */
    if (ExitWindowsEx((nt ? EWX_POWEROFF : EWX_SHUTDOWN) | EWX_FORCE, 0))
        lstrcpyA(note, "E0 NOTE exitwindows ok\n");
    else
        wsprintfA(note, "E0 NOTE exitwindows failed %lu\n", GetLastError());
    send_line(note, (DWORD)strlen(note));
}

static BOOL start_queue(unsigned (__stdcall *producer)(void *))
{
    HANDLE thread;
    unsigned id;
    InitializeCriticalSection(&queue_lock);
    ready = CreateSemaphoreA(NULL, 0, QUEUE_DEPTH, NULL);
    slots = CreateSemaphoreA(NULL, QUEUE_DEPTH, QUEUE_DEPTH, NULL);
    if (!ready || !slots)
        return FALSE;
    thread = (HANDLE)_beginthreadex(NULL, 0, producer, NULL, 0, &id);
    if (!thread)
        return FALSE;
    CloseHandle(thread);
    return TRUE;
}

static void pump(void (*send)(const char *, DWORD))
{
    DWORD tick, last_hb, age, wait;
    SYSTEMTIME local;
    Line *line;
    char buffer[64];
    BOOL terminal;
    last_hb = GetTickCount() - HB_MS;
    for (;;) {
        tick = GetTickCount();
        age = tick - last_hb;
        if (age >= HB_MS) {
            GetLocalTime(&local);
            wsprintfA(buffer, "E0 HB %lu %02u:%02u:%02u\n", tick,
                      (unsigned)local.wHour, (unsigned)local.wMinute, (unsigned)local.wSecond);
            send(buffer, (DWORD)strlen(buffer));
            last_hb = tick;
            age = 0;
        }
        wait = HB_MS - age;
        if (wait > HEARTBEAT_WAIT_MS)
            wait = HEARTBEAT_WAIT_MS;
        if (WaitForSingleObject(ready, wait) != WAIT_OBJECT_0)
            continue;
        EnterCriticalSection(&queue_lock);
        line = first;
        first = line->next;
        if (!first)
            last = NULL;
        LeaveCriticalSection(&queue_lock);
        ReleaseSemaphore(slots, 1, NULL);
        send(line->text, line->length);
        terminal = line->terminal;
        free(line);
        if (terminal)
            return;
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    HANDLE child, mutex;
    char buffer[256];
    const char *leg;
    char candidate, stress_drive;
    BOOL upgrade = !lstrcmpiA(command, "--upgrade");
    (void)instance;
    (void)previous;
    (void)show;
    nt = !(GetVersion() & 0x80000000UL);
    leg = nt ? "E0LEG.CMD" : "E0LEG.BAT";
    mutex = CreateMutexA(NULL, FALSE, upgrade ? "X98HB" : "E0HELP");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS)
        return 1;
    for (;;) {
        candidate = stress_drive = 0;
        for (drive = 'D'; drive <= (upgrade ? 'Z' : 'M'); ++drive) {
            if (on_medium(upgrade ? "X98RUN.INI" : "E0STRESS.FLG"))
                stress_drive = drive;
            else if (on_medium(leg))
                candidate = drive;
        }
        drive = (char)(stress_drive ? stress_drive : upgrade ? 0 : candidate);
        if (drive)
            break;
        Sleep(1000);
    }
    if (!stress_drive) {
        /* Install and other workloads still own their COM1 payload. */
        while (!open_serial())
            Sleep(100);
        wsprintfA(buffer, "E0 BOOT %s\n", nt ? "nt" : "9x");
        send_line(buffer, (DWORD)strlen(buffer));
        note_elevation();
        FlushFileBuffers(serial);
        CloseHandle(serial);
        wsprintfA(buffer, "%s /c %c:\\%s %c", nt ? "cmd.exe" : "command.com", drive, leg, drive);
        child = launch(buffer, NULL);
        if (!child)
            return 2;
        WaitForSingleObject(child, INFINITE);
        CloseHandle(child);
        return 0;
    }

    use_e9 = !nt && on_medium("E0E9.FLG") && e9_present();
    if (!use_e9) {
        while (!open_serial())
            Sleep(100);
    }
    wsprintfA(buffer, "E0 BOOT %s\n", nt ? "nt" : "9x");
    send_line(buffer, (DWORD)strlen(buffer));
    note_elevation();
    if (!start_queue(upgrade ? upgrade_work : work))
        return 3;
    pump(send_line);
    if (upgrade && !use_e9)
        FlushFileBuffers(serial);
    if (!upgrade || !worker_status)
        poweroff();
    if (!use_e9) {
        FlushFileBuffers(serial);
        CloseHandle(serial);
    }
    return upgrade ? (int)worker_status : 0;
}
