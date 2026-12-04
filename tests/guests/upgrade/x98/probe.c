/* Guest-only probe. The private startup overlay starts it at logon. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#ifdef _WIN64
#include <shellapi.h>
/* The WDK compiler's API headers omit Toolhelp. Keep the Windows SDK's
 * ANSI PROCESSENTRY32 layout, including the pointer-sized heap ID. */
typedef struct {
    DWORD dwSize, cntUsage, th32ProcessID;
    ULONG_PTR th32DefaultHeapID;
    DWORD th32ModuleID, cntThreads, th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    CHAR szExeFile[MAX_PATH];
} PROCESSENTRY32, *LPPROCESSENTRY32;
#define TH32CS_SNAPPROCESS 2
WINBASEAPI HANDLE WINAPI CreateToolhelp32Snapshot(DWORD, DWORD);
WINBASEAPI BOOL WINAPI Process32First(HANDLE, LPPROCESSENTRY32);
WINBASEAPI BOOL WINAPI Process32Next(HANDLE, LPPROCESSENTRY32);
#else
#include <tlhelp32.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUFSIZE 4096
static char medium, output, win[MAX_PATH];
static int nine;
static FILE *out;
static const char nt[] = "SYSTEM\\CurrentControlSet\\";
static const char cls[] = "SYSTEM\\CurrentControlSet\\Services\\Class";

#ifdef X98_WORKER
static void say(const char *s)
{
    printf("X98 %s\n", s);
    fflush(stdout);
}

#else
static HANDLE serial;
static void say(const char *s)
{
    DWORD n;
    WriteFile(serial, "X98 ", 4, &n, NULL);
    WriteFile(serial, s, (DWORD)strlen(s), &n, NULL);
    WriteFile(serial, "\r\n", 2, &n, NULL);
}

#endif

static int starts(const char *s, const char *p)
{
    return _strnicmp(s, p, strlen(p)) == 0;
}

static int ours(const char *s)
{
    return starts(s, "xhci") || starts(s, "stor98") || starts(s, "rdcu") ||
           !_stricmp(s, "RDC USB Upgrade") || !_stricmp(s, "RDC USB Tree");
}

static void clean(char *s)
{
    for (; *s; ++s)
        if ((unsigned char)*s < 32) *s = ' ';
}

static LONG value(HKEY k, const char *name, char *s)
{
    DWORD size = BUFSIZE - 2, kind, i;
    LONG rc = RegQueryValueExA(k, name, NULL, &kind, (BYTE *)s, &size);
    if (rc != ERROR_SUCCESS) {
        s[0] = 0;
        return rc;
    }
    if (kind == REG_DWORD && size == 4) {
        DWORD n;
        memcpy(&n, s, 4);
        sprintf(s, "%lu", n);
        return ERROR_SUCCESS;
    }
    if (kind == REG_MULTI_SZ)
        for (i = 0; i + 1 < size; ++i)
            if (!s[i] && s[i+1]) s[i] = '|';
    s[size] = 0;
    clean(s);
    return ERROR_SUCCESS;
}

static LONG open_key(HKEY parent, const char *path, HKEY *key)
{
    return RegOpenKeyExA(parent, path, 0, KEY_READ, key);
}

static LONG child(HKEY key, DWORD index, char *name)
{
    DWORD size = 256;
    return RegEnumKeyExA(key, index, name, &size, NULL, NULL, NULL, NULL);
}

static int absent(LONG rc)
{
    return rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND;
}

static int devices(HKEY parent, const char *prefix, int depth)
{
    char name[256], path[800], a[BUFSIZE], b[BUFSIZE], id[BUFSIZE], inf[BUFSIZE];
    DWORD i;
    HKEY k, d;
    LONG rc;
    int ok = 1;
    for (i = 0; (rc = child(parent, i, name)) == ERROR_SUCCESS; ++i) {
        if (strlen(prefix) + strlen(name) + 2 > sizeof(path)) return 0;
        sprintf(path, "%s%s%s", prefix, *prefix ? "\\" : "", name);
        if (open_key(parent, name, &k) != ERROR_SUCCESS) {
            ok = 0;
            continue;
        }
#ifdef X98_WORKER
        if (!nine) {
            const char *previous = strrchr(prefix, '\\');
            if ((starts(name, "rdcu") || starts(name, "LEGACY_RDCU") ||
                 (previous && starts(previous + 1, "LEGACY_RDCU"))) &&
                fprintf(out, "rdc-key\t%sEnum\\%s\n", nt, path) < 0)
                ok = 0;
        }
#endif
        if (depth < 2) {
            if (!devices(k, path, depth + 1)) ok = 0;
        } else {
            rc = value(k, nine ? "Driver" : "Service", a);
            if (rc != ERROR_SUCCESS && !absent(rc)) ok = 0;
#ifdef X98_WORKER
            if (!nine && rc == ERROR_SUCCESS && starts(a, "rdcu") &&
                fprintf(out, "rdc-binding\t%sEnum\\%s\t%s\n", nt, path, a) < 0)
                ok = 0;
#endif
            value(k, "CompatibleIDs", id);
            value(k, "HardwareID", b);
            fprintf(out, "dev\t%s\t%s\t%s\t%s", path, a, id, b);
            if (!nine) value(k, "Driver", a);
            sprintf(path, "%s\\", cls);
            if (!nine) strcpy(path, "SYSTEM\\CurrentControlSet\\Control\\Class\\");
            inf[0] = b[0] = id[0] = 0;
            if (*a && strlen(a) + strlen(path) < sizeof(path)) {
                strcat(path, a);
                rc = open_key(HKEY_LOCAL_MACHINE, path, &d);
                if (rc == ERROR_SUCCESS) {
                    value(d, "NTMPDriver", b);
#ifndef _WIN64
                    /* IOS disk bridges use PortDriver under their class
                     * key. They have no WDM NTMPDriver value. */
                    if (nine && !*b) value(d, "PortDriver", b);
#endif
                    value(d, "DevLoader", id);
                    value(d, "InfPath", inf);
                    RegCloseKey(d);
                } else if (!absent(rc)) ok = 0;
            }
            fprintf(out, "\t%s\t%s\t%s\n", b, id, inf);
        }
        RegCloseKey(k);
    }
    return ok && rc == ERROR_NO_MORE_ITEMS;
}

static int services(const char *path, int optional)
{
    HKEY root, k;
    DWORD i;
    LONG rc = open_key(HKEY_LOCAL_MACHINE, path, &root);
    char name[256], start[BUFSIZE], image[BUFSIZE];
    int ok = 1;
    if (rc != ERROR_SUCCESS) return optional && absent(rc);
    for (i = 0; (rc = child(root, i, name)) == ERROR_SUCCESS; ++i) {
        if (!ours(name)) continue;
        if (open_key(root, name, &k) != ERROR_SUCCESS) {
            ok = 0;
            continue;
        }
        value(k, "Start", start);
        value(k, nine ? "StaticVxD" : "ImagePath", image);
        fprintf(out, "svc\t%s\t%s\t%s\n", name, start, image);
#ifdef X98_WORKER
        if (!nine && starts(name, "rdcu") &&
            fprintf(out, "rdc-key\t%s\\%s\n", path, name) < 0)
            ok = 0;
#endif
        RegCloseKey(k);
    }
    RegCloseKey(root);
    return ok && rc == ERROR_NO_MORE_ITEMS;
}

static int run_values(HKEY hive, const char *view, const char *path)
{
    HKEY k;
    DWORD i, n;
    LONG rc;
    char name[256], s[BUFSIZE];
    rc = open_key(hive, path, &k);
    if (rc != ERROR_SUCCESS) return absent(rc);
    for (i = 0;; ++i) {
        n = sizeof(name);
        rc = RegEnumValueA(k, i, name, &n, NULL, NULL, NULL, NULL);
        if (rc != ERROR_SUCCESS) break;
        value(k, name, s);
        clean(name);
        fprintf(out, "run\t%s\t%s\t%s\t%s\n", view, path, name, s);
    }
    RegCloseKey(k);
    return rc == ERROR_NO_MORE_ITEMS;
}

static int processes(void)
{
    PROCESSENTRY32 e;
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    BOOL more;
    DWORD error;
    if (h == INVALID_HANDLE_VALUE) return 0;
    e.dwSize = sizeof(e);
    more = Process32First(h, &e);
    while (more) {
        clean(e.szExeFile);
        fprintf(out, "process\t%s\n", e.szExeFile);
        more = Process32Next(h, &e);
    }
    error = GetLastError();
    CloseHandle(h);
    return error == ERROR_NO_MORE_FILES;
}

static int infs(const char *folder, const char *pattern, int optional)
{
    WIN32_FIND_DATAA e;
    char path[MAX_PATH], line[BUFSIZE], lower[BUFSIZE];
    FILE *f;
    HANDLE h;
    int ok = 1, matched, own, utf16;
    DWORD error;
    if (strlen(folder) + strlen(pattern) + 2 > sizeof(path)) return 0;
    sprintf(path, "%s\\%s", folder, pattern);
    h = FindFirstFileA(path, &e);
    if (h == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || (optional && absent(error));
    }
    do {
        if (e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (strlen(folder) + strlen(e.cFileName) + 2 > sizeof(path)) {
            ok = 0;
            continue;
        }
        sprintf(path, "%s\\%s", folder, e.cFileName);
        f = fopen(path, "rb");
        if (!f) {
            ok = 0;
            continue;
        }
        utf16 = fgetc(f) == 255 && fgetc(f) == 254;
        if (!utf16) rewind(f);
        matched = own = 0;
        fprintf(out, "inf-file\t%s\t%s\n", folder, e.cFileName);
        for (;;) {
            int ch = 0, i = 0;
            while ((ch = fgetc(f)) != EOF) {
                if (utf16 && fgetc(f) == EOF) { ok = 0; break; }
                if (ch == '\n') break;
                if (i + 1 < sizeof(line)) line[i++] = (char)ch;
            }
            if (!i && ch == EOF) break;
            line[i] = 0;
            if (line[0] == ';') continue;
            clean(line);
            strcpy(lower, line);
            _strlwr(lower);
            if (strstr(lower, "xhci98") || strstr(lower, "xhciuas") ||
                strstr(lower, "xhcicm") || strstr(lower, "stor98")) {
                matched = 1;
                fprintf(out, "inf-match\t%s\t%s\n", path, line);
            }
            if (strstr(lower, "retro driver consortium")) own = 1;
            if (starts(lower, "provider") || starts(lower, "driverver") ||
                strstr(lower, "vid_46f4") || strstr(lower, "class_08") ||
                strstr(lower, "rdcuas") || strstr(lower, "rdcuxhci"))
                fprintf(out, "inf-line\t%s\t%s\n", path, line);
        }
        fprintf(out, "inf-owner\t%s\t%d\t%d\n", path, matched, own);
        if (ferror(f)) ok = 0;
        fclose(f);
    } while (FindNextFileA(h, &e));
    error = GetLastError();
    FindClose(h);
    return ok && error == ERROR_NO_MORE_FILES;
}

/* 1 for a string, 0 for an absent key/value, -1 for unread evidence. */
static int registry_string(const char *key, const char *name, char *buf, DWORD size)
{
    HKEY k;
    DWORD type;
    LONG rc = open_key(HKEY_LOCAL_MACHINE, key, &k);
    if (rc == ERROR_SUCCESS) {
        --size;
        rc = RegQueryValueExA(k, name, NULL, &type, (BYTE *)buf, &size);
        RegCloseKey(k);
        if (rc == ERROR_SUCCESS) {
            buf[size] = 0;
            if (type != REG_SZ && type != REG_EXPAND_SZ) return -1;
            clean(buf);
            return 1;
        }
    }
    *buf = 0;
    return absent(rc) ? 0 : -1;
}

static int x98_infs(const char *previous_dir)
{
    static const char default_dir[] = "C:\\XHCI98";
    char dir[MAX_PATH], path[BUFSIZE];
    int installed, devicepath, ok;
    installed = registry_string("Software\\xhci98", "InstallDir", dir, sizeof(dir));
    fprintf(out, "x98-install\t%s\t%s\n",
            installed < 0 ? "unread" : installed ? "present" : "absent",
            installed == 1 ? dir : "");
    devicepath = registry_string("Software\\Microsoft\\Windows\\CurrentVersion",
                                 "DevicePath", path, sizeof(path));
    fprintf(out, "devicepath\t%s\n", devicepath == 1 ? path : "");
    fprintf(out, "windows-dir\t%s\n", win);
    ok = infs(default_dir, "*.INF", 1);
    if (installed == 1 && (!_stricmp(dir, default_dir) || !*dir))
        installed = *dir ? 0 : -1;
    if (installed == 1 && !infs(dir, "*.INF", 1)) ok = 0;
    if (*previous_dir && _stricmp(previous_dir, default_dir) &&
        (installed != 1 || _stricmp(previous_dir, dir)) &&
        !infs(previous_dir, "*.INF", 1)) ok = 0;
    return ok && installed >= 0 && devicepath >= 0;
}

static void snapshot(const char *previous_dir)
{
    static const char *names[] = {"Run", "RunOnce", "RunServices", "RunServicesOnce"};
    char path[MAX_PATH], csd[BUFSIZE];
    OSVERSIONINFOA os;
    HKEY k;
    unsigned i;
    int ok = 1, svc, proc, inf;
    os.dwOSVersionInfoSize = sizeof(os);
    if (GetVersionExA(&os)) {
        strcpy(csd, os.szCSDVersion);
        fprintf(out, "version\t%lu.%lu.%lu\t%s\n", os.dwMajorVersion,
                os.dwMinorVersion, os.dwBuildNumber & 65535, csd);
    }
    fprintf(out, "desktop\t%d\n", FindWindowA("Shell_TrayWnd", NULL) != NULL);
    sprintf(path, "%sEnum", nine ? "" : nt);
    if (open_key(HKEY_LOCAL_MACHINE, path, &k) == ERROR_SUCCESS) {
        ok = devices(k, "", 0);
        RegCloseKey(k);
    } else ok = 0;
    fprintf(out, "read\tenum\t%d\n", ok);
    sprintf(path, "%sServices", nt);
    svc = services(path, 0);
    if (nine && !services("SYSTEM\\CurrentControlSet\\Services\\VxD", 1)) svc = 0;
    fprintf(out, "read\tservices\t%d\n", svc);
    ok = 1;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        sprintf(path, "Software\\Microsoft\\Windows\\CurrentVersion\\%s", names[i]);
        if (!run_values(HKEY_LOCAL_MACHINE, "HKLM", path)) ok = 0;
        if (!run_values(HKEY_CURRENT_USER, "HKCU", path)) ok = 0;
#ifdef _WIN64
        sprintf(path, "Software\\Wow6432Node\\Microsoft\\Windows\\CurrentVersion\\%s", names[i]);
        if (!run_values(HKEY_LOCAL_MACHINE, "HKLM32", path)) ok = 0;
#endif
    }
    fprintf(out, "read\trun\t%d\n", ok);
    proc = processes();
    fprintf(out, "read\tprocess\t%d\n", proc);
    sprintf(path, "%s\\INF", win);
    inf = infs(path, "OEM*.INF", 0);
    if (nine) {
        sprintf(path, "%s\\INF\\OTHER", win);
        if (!infs(path, "*.INF", 1)) inf = 0;
        if (!x98_infs(previous_dir)) inf = 0;
    }
    fprintf(out, "read\tinf\t%d\n", inf);
}

/* regdump: every value under HKLM\<key>, one per line "key<TAB>name<TAB>type<TAB>data",
 * recursively (the single-run uninstall's journal and result are read this way). */
static void regdump_key(const char *path, int depth)
{
    HKEY k;
    DWORD i, n, kind, size;
    char name[256], data[BUFSIZE], sub[BUFSIZE];
    LONG rc = open_key(HKEY_LOCAL_MACHINE, path, &k);
    if (rc != ERROR_SUCCESS) {
        fprintf(out, "%s\t\tabsent\t%ld\n", path, rc);
        return;
    }
    for (i = 0;; ++i) {
        n = sizeof(name);
        size = sizeof(data) - 2;
        rc = RegEnumValueA(k, i, name, &n, NULL, &kind, (BYTE *)data, &size);
        if (rc == ERROR_MORE_DATA) {
            fprintf(out, "%s\t%s\tmore\t%lu\n", path, name, (unsigned long)size);
            continue;
        }
        if (rc != ERROR_SUCCESS) break;
        if (kind == REG_DWORD && size == 4) {
            DWORD v;
            memcpy(&v, data, 4);
            fprintf(out, "%s\t%s\tdword\t%lu\n", path, name, (unsigned long)v);
        } else if (kind == REG_SZ || kind == REG_EXPAND_SZ || kind == REG_MULTI_SZ) {
            DWORD j;
            data[size] = data[size + 1] = 0;
            for (j = 0; j + 1 < size; ++j)
                if (data[j] == 0) data[j] = '|';
            clean(data);
            fprintf(out, "%s\t%s\tsz\t%s\n", path, name, data);
        } else {
            fprintf(out, "%s\t%s\tother\t%lu\n", path, name, (unsigned long)size);
        }
    }
    for (i = 0; depth < 4; ++i) {
        n = sizeof(name);
        if (RegEnumKeyExA(k, i, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        if (strlen(path) + n + 2 < sizeof(sub)) {
            sprintf(sub, "%s\\%s", path, name);
            regdump_key(sub, depth + 1);
        }
    }
    RegCloseKey(k);
}

static char drive(const char *name)
{
    char path[80], letter;
    DWORD map = GetLogicalDrives();
    for (letter = 'D'; letter <= 'Z'; ++letter) {
        if (!(map & (1UL << (letter - 'A')))) continue;
        sprintf(path, "%c:\\%s", letter, name);
        if (GetFileAttributesA(path) != (DWORD)-1) return letter;
    }
    return 0;
}

#ifdef X98_WORKER
/* Windows 9x VWIN32 DOS IOCTL register block (DIOC_REGISTERS). */
typedef struct {
    DWORD ebx, edx, ecx, eax, edi, esi, flags;
} DosRegisters;

static BOOL bot_volume_ioctl(HANDLE vwin32, char letter, DWORD function)
{
    DosRegisters r;
    DWORD bytes;
    ZeroMemory(&r, sizeof(r));
    r.eax = 0x440D; /* IOCTL for a logical volume */
    r.ebx = (DWORD)(letter - 'A' + 1); /* BH = 0, level-zero lock */
    r.ecx = function;
    /* Seed carry as failure, as in the stor98 cm9xctl 9x flush.
     * The returned DOS carry is the result of this register call. */
    r.flags = 1;
    return DeviceIoControl(vwin32, 1 /* VWIN32_DIOC_DOS_IOCTL */,
                           &r, sizeof(r), &r, sizeof(r), &bytes, NULL) &&
           !(r.flags & 1);
}

static int flush_and_remove_bot(void)
{
    HANDLE vwin32;
    BOOL locked, unlocked;
    char letter = drive("BOT.TAG"), msg[32];
    unsigned wait, error_mode;
    if (!nine || !letter || letter == medium || letter == output) {
        say("bot-flush no eligible volume");
        return 0;
    }
    vwin32 = CreateFileA("\\\\.\\vwin32", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (vwin32 == INVALID_HANDLE_VALUE) {
        sprintf(msg, "bot-flush VWIN32 %lu", GetLastError());
        say(msg);
        return 0;
    }
    /* The level-zero lock writes back the filesystem cache and requires
     * closed files. Unlock before QMP removes the disposable fixture. */
    locked = bot_volume_ioctl(vwin32, letter, 0x084A);
    unlocked = locked && bot_volume_ioctl(vwin32, letter, 0x086A);
    if (!CloseHandle(vwin32)) {
        say("bot-flush VWIN32 close failed");
        return 0;
    }
    if (!unlocked) {
        say(locked ? "bot-flush unlock failed" : "bot-flush lock failed");
        return 0;
    }
    sprintf(msg, "bot-flushed %c", letter);
    say(msg);
    error_mode = SetErrorMode(SEM_FAILCRITICALERRORS);
    for (wait = 0; wait < 60; ++wait) {
        if (!drive("BOT.TAG"))
            break;
        Sleep(1000);
    }
    SetErrorMode(error_mode);
    if (wait == 60) {
        say("bot-remove marker still mounted");
        return 0;
    }
    sprintf(msg, "bot-unmounted %c", letter);
    say(msg);
    return 1;
}
#endif

static int equal_files(const char *a, const char *b)
{
    FILE *f = fopen(a, "rb"), *g = fopen(b, "rb");
    char x[4096], y[4096];
    size_t n, m;
    int ok = f && g;
    while (ok) {
        n = fread(x, 1, sizeof(x), f);
        m = fread(y, 1, sizeof(y), g);
        ok = n == m && memcmp(x, y, n) == 0 && !ferror(f) && !ferror(g);
        if (n < sizeof(x)) break;
    }
    if (f) fclose(f);
    if (g) fclose(g);
    return ok;
}

static void transfer(const char *name, const char *tag)
{
    char marker[16], source[32], dest[32], back[32], letter = 0, name8[16];
    unsigned wait;
    int ok = 0;
    sprintf(marker, "%s.TAG", name);
    for (wait = 0; wait < 45; ++wait) {
        letter = drive(marker);
        if (letter) break;
        Sleep(1000);
    }
    if (letter) {
        sprintf(name8, "%.2s%s.BIN", tag, marker[0] == 'U' ? "U" : "B");
        sprintf(source, "%c:\\RAND.BIN", medium);
        sprintf(dest, "%c:\\%s", letter, name8);
        sprintf(back, "%c:\\%s", output, name8);
        ok = CopyFileA(source, dest, FALSE) && equal_files(source, dest) &&
             CopyFileA(dest, back, FALSE);
    }
    fprintf(out, "rw\t%.3s\t%c\t%d\n", name, letter ? letter : '-', ok);
}

static DWORD execute(char *cmd, const char *name
#ifdef X98_WORKER
                     , const char *tree_role
#endif
                     )
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    char log[64];
    HANDLE file;
    DWORD code = 999;
#ifdef X98_WORKER
    char marker[32];
    DWORD started, waited, bytes, prefixLen;
    HANDLE reader;
    char prefix[32], head[32];
#endif
    sprintf(log, "%c:\\%s", output, name);
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;
    file = CreateFileA(log, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return code;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = si.hStdError = file;
    if (CreateProcessA(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
#ifdef X98_WORKER
        if (tree_role) {
            sprintf(prefix, "X98 TREE %s menu ", tree_role);
            prefixLen = (DWORD)strlen(prefix);
            reader = CreateFileA(log, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 NULL, OPEN_EXISTING, 0, NULL);
            started = GetTickCount();
            do {
                waited = WaitForSingleObject(pi.hProcess, 100);
                if (waited != WAIT_TIMEOUT)
                    break;
                if (reader != INVALID_HANDLE_VALUE &&
                    SetFilePointer(reader, 0, NULL, FILE_BEGIN) == 0 &&
                    ReadFile(reader, head, prefixLen, &bytes, NULL) &&
                    bytes == prefixLen && !memcmp(head, prefix, prefixLen)) {
                    sprintf(marker, "tree-%s", tree_role);
                    say(marker);
                    waited = WaitForSingleObject(pi.hProcess, 20000);
                    break;
                }
            } while (GetTickCount() - started < 420000);
            if (reader != INVALID_HANDLE_VALUE)
                CloseHandle(reader);
        } else {
            waited = WaitForSingleObject(pi.hProcess, 420000);
        }
        if (waited == WAIT_OBJECT_0)
            GetExitCodeProcess(pi.hProcess, &code);
#else
        if (WaitForSingleObject(pi.hProcess, 420000) == WAIT_OBJECT_0)
            GetExitCodeProcess(pi.hProcess, &code);
#endif
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
#ifdef X98_WORKER
    if (code == 0 && strlen(name) >= 8 && !strcmp(name + strlen(name) - 8, "TREE.TXT")) {
        static const char footer[] = "X98 tree complete\r\n";
        DWORD size = SetFilePointer(file, 0, NULL, FILE_END);
        if (!size || size == 0xffffffffUL ||
            !WriteFile(file, footer, sizeof(footer) - 1, &bytes, NULL) ||
            bytes != sizeof(footer) - 1 || !FlushFileBuffers(file))
            code = 999;
    }
#endif
    if (!CloseHandle(file)) code = 999;
    return code;
}

#ifdef X98_WORKER
static void read_tree_menu(const char *role)
{
    char install[MAX_PATH], exe[MAX_PATH + 16], cmd[BUFSIZE], evidence[16], copy[MAX_PATH];
    /* The native Setup front and worker use the same HKLM view. */
    if ((strcmp(role, "disk") && strcmp(role, "device")) ||
        registry_string("Software\\RdcUsb", "InstallDir", install, sizeof(install)) != 1)
        return;
#ifdef _WIN64
    sprintf(exe, "%s\\RDCUTR64.EXE", install);
#else
    sprintf(exe, "%s\\RDCUTR32.EXE", install);
#endif
    sprintf(copy, "%c:\\RDTREE.EXE", output);
    if (!CopyFileA(exe, copy, FALSE))
        return;
    sprintf(evidence, "TE%s.TXT", role);
    sprintf(cmd, "%c:\\X98TREE.EXE \"%s\" %c:\\A1TREE.TXT %s", medium, exe, output, role);
    execute(cmd, evidence, role);
}

#else
/* Use the same shutdown privilege and API as RDCUDEV. On the non-ACPI
 * 2000 base the host stops QEMU after Windows reaches its power-off screen. */
static void shutdown_guest(void)
{
    HANDLE tok;
    TOKEN_PRIVILEGES tp;
    if (!nine && OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid))
            AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL);
        CloseHandle(tok);
    }
    if (!ExitWindowsEx(EWX_POWEROFF | EWX_SHUTDOWN | EWX_FORCE, 0))
        say("shutdown failed");
}

#endif

#ifndef X98_WORKER
static int launch_helper(void)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    char directory[] = "@:\\", exe[] = "@:\\X98HB.EXE";
    char command[] = "\"@:\\X98HB.EXE\" --upgrade";
    char note[] = "bootstrap medium @:\\X98HB.EXE";
    char failure[sizeof("bootstrap launch failed 4294967295")];
    directory[0] = exe[0] = medium;
    command[1] = medium; /* The executable path starts after the opening quote. */
    note[sizeof("bootstrap medium ") - 1] = medium;
    say(note);
    /* Only the path note uses this flush. The worker supplies the boot receipt. */
    if (!FlushFileBuffers(serial))
        say("bootstrap warning flushing COM1");
    /* The child opens COM1 exclusively as soon as it starts. */
    if (!CloseHandle(serial)) {
        say("bootstrap launch failed closing COM1");
        return 1;
    }
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessA(exe, command, NULL, NULL, FALSE, 0, NULL, directory, &si, &pi)) {
        DWORD error = GetLastError();
        serial = CreateFileA("COM1", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (serial != INVALID_HANDLE_VALUE) {
            if (sprintf(failure, "bootstrap launch failed %lu", error) > 0)
                say(failure);
            CloseHandle(serial);
        }
        return 1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
#endif

int main(int argc, char **argv)
{
    char path[MAX_PATH], line[BUFSIZE], *arg, *cmd, *p, msg[100], command[BUFSIZE];
    FILE *recipe;
    unsigned tries;
    DWORD code;
#ifdef X98_WORKER
    OSVERSIONINFOA os;
    (void)argc;
    (void)argv;
    for (tries = 0; tries < 90; ++tries) {
        medium = drive("X98RUN.INI");
        output = drive("X98OUT.TAG");
        if (medium && output) break;
        Sleep(1000);
    }
    if (!medium || !output) return 1;
    sprintf(path, "%c:\\X98RUN.INI", medium);
    recipe = fopen(path, "r");
    if (!recipe) return 1;
    os.dwOSVersionInfoSize = sizeof(os);
    if (!GetVersionExA(&os) || !GetWindowsDirectoryA(win, sizeof(win))) return 1;
    nine = os.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS;
    sprintf(msg, "medium %c", medium);
    say(msg);
    if (nine) {
        char letter;
        for (letter = 'D'; letter <= 'Z'; ++letter) {
            char root[4];
            sprintf(root, "%c:\\", letter);
            if (GetDriveTypeA(root) != DRIVE_CDROM)
                continue;
            sprintf(path, "%c:\\WIN98\\PRECOPY1.CAB", letter);
            if (GetFileAttributesA(path) != (DWORD)-1) {
                sprintf(msg, "CD %c:\\WIN98", letter);
                say(msg);
            }
        }
    }
#else
    DCB dcb;
    OSVERSIONINFOA os;
#ifdef _WIN64
    if (argc != 2 || strcmp(argv[1], "elevated")) {
        HINSTANCE status = ShellExecuteA(NULL, "runas", "C:\\X98BOOT.EXE",
                                         "elevated", NULL, SW_SHOWMINIMIZED);
        return (INT_PTR)status <= 32;
    }
#else
    (void)argc;
    (void)argv;
#endif
    for (tries = 0; tries < 90; ++tries) {
        medium = drive("X98LEG.INI");
        output = drive("X98OUT.TAG");
        if (medium && output) break;
        Sleep(1000);
    }
    if (!medium || !output) return 1;
    sprintf(path, "%c:\\X98LEG.INI", medium);
    recipe = fopen(path, "r");
    if (!recipe) return 1;
    os.dwOSVersionInfoSize = sizeof(os);
    if (!GetVersionExA(&os) || !GetWindowsDirectoryA(win, sizeof(win))) return 1;
    nine = os.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS;
    serial = CreateFileA("COM1", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (serial == INVALID_HANDLE_VALUE) return 1;
    ZeroMemory(&dcb, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (GetCommState(serial, &dcb)) {
        dcb.BaudRate = CBR_115200;
        SetCommState(serial, &dcb);
    }
#endif
    while (fgets(line, sizeof(line), recipe)) {
        p = strpbrk(line, "\r\n");
        if (p) *p = 0;
        arg = strchr(line, ' ');
        if (!arg) break;
        *arg++ = 0;
        if (!strcmp(line, "say")) say(arg);
        else if (!strcmp(line, "sleep")) Sleep(1000 * atoi(arg));
        else if (!strcmp(line, "cwd")) {
            sprintf(path, "%c:\\%s", medium, arg);
            if (!SetCurrentDirectoryA(path)) break;
        } else if (!strcmp(line, "state")) {
            p = strchr(arg, ' ');
            if (p) *p++ = 0;
            sprintf(path, "%c:\\%s", output, arg);
            out = fopen(path, "w");
            if (!out) break;
            snapshot(p ? p : "");
            code = ferror(out);
            if (fclose(out) || code) break;
        } else if (!strcmp(line, "regdump")) {
            p = strchr(arg, ' ');
            if (!p) break;
            *p++ = 0;
            sprintf(path, "%c:\\%s", output, arg);
            out = fopen(path, "w");
            if (!out) break;
            regdump_key(p, 0);
            code = ferror(out);
            if (fclose(out) || code) break;
        } else if (!strcmp(line, "rw")) {
            p = strchr(arg, ' ');
            if (!p) break;
            *p++ = 0;
            sprintf(path, "%c:\\%sRW.TXT", output, p);
            out = fopen(path, "a");
            if (!out) break;
            transfer(arg, p);
            if (fclose(out)) break;
#ifdef X98_WORKER
        } else if (!strcmp(line, "flush-bot")) {
            if (strcmp(arg, "remove") || !flush_and_remove_bot()) break;
        } else if (!strcmp(line, "treemenu")) {
            read_tree_menu(arg);
#else
        } else if (!strcmp(line, "launch")) {
            if (strcmp(arg, "helper")) break;
            if (fclose(recipe)) {
                say("bootstrap launch failed closing recipe");
                CloseHandle(serial);
                return 1;
            }
            return launch_helper();
#endif
        } else if (!strcmp(line, "exec")) {
            cmd = strchr(arg, ' ');
            if (!cmd) break;
            *cmd++ = 0;
            for (p = cmd; *p; ++p) if (*p == '@') *p = medium;
            if (cmd[0] == '!') {
                p = getenv("COMSPEC");
                if (!p || strlen(p) + strlen(cmd) + 8 >= sizeof(command)) break;
                sprintf(command, "%s /c %s", p, cmd + 1);
                cmd = command;
            }
#ifdef X98_WORKER
            code = execute(cmd, arg, NULL);
#else
            code = execute(cmd, arg);
#endif
            sprintf(msg, "exit %s %lu", arg, code);
            say(msg);
            if (code == 999) break;
        } else if (!strcmp(line, "log")) {
            sprintf(path, "%c:\\%s", output, arg);
            say(CopyFileA("C:\\RDCUINST.LOG", path, FALSE) ? "setup-log copied" : "setup-log missing");
        } else if (!strcmp(line, "x98log")) {
            if (strcmp(arg, "X98INST.LOG") && strcmp(arg, "X98UNIN.LOG")) break;
            sprintf(path, "%c:\\%s", output, arg);
            sprintf(command, "C:\\%s", arg);
            say(CopyFileA(command, path, FALSE) ? "x98-log copied" : "x98-log missing");
        } else if (!strcmp(line, "off")) {
            fclose(recipe);
            say(arg);
#ifndef X98_WORKER
            shutdown_guest();
#endif
            return 0;
        } else break;
    }
    fclose(recipe);
    say("recipe stopped");
    return 1;
}
