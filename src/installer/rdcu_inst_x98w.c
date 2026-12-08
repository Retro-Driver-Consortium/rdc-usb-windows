/* rdcu_inst_x98w.c - the guard on an installed xHCI98: the system read for
 * rdcu_inst_x98.c, through X98_IO (design record 0002, section 6.2, the
 * reading contract). Each read answers present, absent (a missing key, a
 * missing value, a missing file: ERROR_FILE_NOT_FOUND or
 * ERROR_PATH_NOT_FOUND) or unreadable (anything else: a key that exists
 * and does not open, a value of a type its X98_V_ does not take, a value
 * longer than the buffer, an enumeration that ends with anything but
 * ERROR_NO_MORE_ITEMS). The guard reads only: nothing is opened for
 * writing but by inst_x98_old_run, which deletes the one Run value under
 * xHCI98's name when it starts this project's Tree (section 6.2). */

#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "rdcu_inst_x98.h"

#define X98W_PATH   600
#define X98W_RUN_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Run"

typedef struct X98W {
    void (*Log)(const char *line);
} X98W;

static int w_key(void *ctx, const char *path)
{
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k);
    if (e == ERROR_SUCCESS) {
        RegCloseKey(k);
        return X98_PRESENT;
    }
    return e == ERROR_FILE_NOT_FOUND ? X98_ABSENT : X98_UNREADABLE;
}

/* The bytes of a value as the text rdcu_inst_x98.h describes. */
static int w_text(DWORD type, const BYTE *b, DWORD n, int value, char *buf,
                  size_t cap)
{
    DWORD i;
    size_t o = 0;
    int list = value == X98_V_UPPERFILTERS || value == X98_V_LOWERFILTERS ||
               value == X98_V_NTMPDRIVER;

    if (value == X98_V_DELETEFLAG) {
        if (type != REG_DWORD || n != 4 || cap < 12) {
            return X98_UNREADABLE;
        }
        sprintf(buf, "%lu", (unsigned long)*(const DWORD *)b);
        return X98_PRESENT;
    }
    if (value == X98_V_TRAYAPPROVED) {
        if (type != REG_BINARY || 2 * (size_t)n + 1 > cap) {
            return X98_UNREADABLE;
        }
        for (i = 0; i < n; i++) {
            sprintf(buf + 2 * i, "%02x", (unsigned)b[i]);
        }
        buf[2 * n] = '\0';
        return X98_PRESENT;
    }
    if (!(type == REG_SZ || type == REG_EXPAND_SZ ||
          (list && (type == REG_MULTI_SZ || type == REG_BINARY)))) {
        return X98_UNREADABLE;
    }
    for (i = 0; i < n; i++) {
        char c = (char)b[i];

        if (c == '\0') {
            if (type == REG_SZ || type == REG_EXPAND_SZ) {
                break;
            }
            if (o == 0 || buf[o - 1] == '\n') {
                continue;
            }
            c = '\n';
        }
        if (o + 1 >= cap) {
            return X98_UNREADABLE;
        }
        buf[o++] = c;
    }
    buf[o] = '\0';
    return X98_PRESENT;
}

/* Each value by its own name, so that every name read is written out
 * here. */
static int w_value(void *ctx, const char *path, int value, char *buf,
                   size_t cap)
{
    static BYTE b[8192];
    DWORD n = sizeof(b);
    DWORD type = 0;
    HKEY k;
    LONG e;

    (void)ctx;
    if (cap == 0) {
        return X98_UNREADABLE;
    }
    buf[0] = '\0';
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        return e == ERROR_FILE_NOT_FOUND ? X98_ABSENT : X98_UNREADABLE;
    }
    switch (value) {
    case X98_V_DELETEFLAG:
        e = RegQueryValueExA(k, "DeleteFlag", NULL, &type, b, &n);
        break;
    case X98_V_IMAGEPATH:
        e = RegQueryValueExA(k, "ImagePath", NULL, &type, b, &n);
        break;
    case X98_V_SERVICE:
        e = RegQueryValueExA(k, "Service", NULL, &type, b, &n);
        break;
    case X98_V_UPPERFILTERS:
        e = RegQueryValueExA(k, "UpperFilters", NULL, &type, b, &n);
        break;
    case X98_V_LOWERFILTERS:
        e = RegQueryValueExA(k, "LowerFilters", NULL, &type, b, &n);
        break;
    case X98_V_DRIVER:
        e = RegQueryValueExA(k, "Driver", NULL, &type, b, &n);
        break;
    case X98_V_NTMPDRIVER:
        e = RegQueryValueExA(k, "NTMPDriver", NULL, &type, b, &n);
        break;
    case X98_V_STATICVXD:
        e = RegQueryValueExA(k, "StaticVxD", NULL, &type, b, &n);
        break;
    case X98_V_UNINSTALLSTRING:
        e = RegQueryValueExA(k, "UninstallString", NULL, &type, b, &n);
        break;
    case X98_V_INSTALLDIR:
        e = RegQueryValueExA(k, "InstallDir", NULL, &type, b, &n);
        break;
    case X98_V_TRAYRUN:
    case X98_V_TRAYAPPROVED:
        e = RegQueryValueExA(k, "xHCI98 USB Tree", NULL, &type, b, &n);
        break;
    case X98_V_TRAYCMD:
        e = RegQueryValueExA(k, "command", NULL, &type, b, &n);
        break;
    default:
        e = ERROR_INVALID_PARAMETER;
        break;
    }
    RegCloseKey(k);
    if (e == ERROR_FILE_NOT_FOUND) {
        return X98_ABSENT;
    }
    if (e != ERROR_SUCCESS || n > sizeof(b)) {
        return X98_UNREADABLE;
    }
    return w_text(type, b, n, value, buf, cap);
}

static int w_subkey(void *ctx, const char *path, unsigned long index,
                    char *name, size_t cap)
{
    DWORD n = (DWORD)cap;
    FILETIME ft;
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_ENUMERATE_SUB_KEYS,
                      &k);
    if (e != ERROR_SUCCESS) {
        return e == ERROR_FILE_NOT_FOUND ? X98_ABSENT : X98_UNREADABLE;
    }
    e = RegEnumKeyExA(k, (DWORD)index, name, &n, NULL, NULL, NULL, &ft);
    RegCloseKey(k);
    if (e == ERROR_SUCCESS) {
        return X98_PRESENT;
    }
    return e == ERROR_NO_MORE_ITEMS ? X98_ABSENT : X98_UNREADABLE;
}

static int w_file(void *ctx, const char *path)
{
    DWORD e;

    (void)ctx;
    if (GetFileAttributesA(path) != 0xFFFFFFFFUL) {
        return X98_PRESENT;
    }
    e = GetLastError();
    return (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
               ? X98_ABSENT : X98_UNREADABLE;
}

static int w_each(void *ctx, const char *dir, const char *pattern,
                  void (*fn)(void *arg, const char *name), void *arg)
{
    char p[X98W_PATH];
    WIN32_FIND_DATAA d;
    HANDLE h;
    DWORD e;

    (void)ctx;
    if (strlen(dir) + strlen(pattern) + 2 > sizeof(p)) {
        return X98_UNREADABLE;
    }
    sprintf(p, "%s\\%s", dir, pattern);
    h = FindFirstFileA(p, &d);
    if (h == INVALID_HANDLE_VALUE) {
        e = GetLastError();
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_NO_MORE_FILES) {
            return X98_PRESENT;     /* the folder is there, none match */
        }
        return e == ERROR_PATH_NOT_FOUND ? X98_ABSENT : X98_UNREADABLE;
    }
    do {
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            fn(arg, d.cFileName);
        }
    } while (FindNextFileA(h, &d));
    e = GetLastError();
    FindClose(h);
    return e == ERROR_NO_MORE_FILES ? X98_PRESENT : X98_UNREADABLE;
}

static int w_read(void *ctx, const char *path, char *buf, size_t cap)
{
    HANDLE h;
    DWORD size;
    DWORD got = 0;
    DWORD e;

    (void)ctx;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        e = GetLastError();
        return (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
                   ? X98_ABSENT : X98_UNREADABLE;
    }
    size = GetFileSize(h, NULL);
    if (size == 0xFFFFFFFFUL || (size_t)size + 1 > cap ||
        !ReadFile(h, buf, size, &got, NULL) || got != size) {
        CloseHandle(h);
        return X98_UNREADABLE;
    }
    CloseHandle(h);
    buf[got] = '\0';
    /* A Unicode INF (2000 and later write some): its ASCII bytes kept. */
    if (got >= 2 && (unsigned char)buf[0] == 0xFF &&
        (unsigned char)buf[1] == 0xFE) {
        DWORD i;
        DWORD o = 0;

        for (i = 2; i + 1 < got; i += 2) {
            buf[o++] = buf[i + 1] == 0 ? buf[i] : '?';
        }
        buf[o] = '\0';
    }
    return X98_PRESENT;
}

static void w_log(void *ctx, const char *line)
{
    X98W *w = (X98W *)ctx;

    if (w->Log != NULL) {
        w->Log(line);
    }
}

void inst_x98_run(X98_RESULT *r, void (*log)(const char *line))
{
    static char windir[MAX_PATH];
    static char drive[4];
    X98_IO io;
    X98W w;
    UINT n;

    memset(&io, 0, sizeof(io));
    w.Log = log;
    n = GetWindowsDirectoryA(windir, sizeof(windir));
    if (n == 0 || n >= sizeof(windir) || windir[1] != ':') {
        memset(r, 0, sizeof(*r));
        r->Verdict = X98_UNREAD;
        strcpy(r->Unread, "the Windows folder");
        if (log != NULL) {
            log("xhci98: could not be read: the Windows folder");
        }
        return;
    }
    while (n > 3 && windir[n - 1] == '\\') {
        windir[--n] = '\0';
    }
    drive[0] = windir[0];
    drive[1] = ':';
    drive[2] = '\0';
    io.Ctx = &w;
    io.Nt = (GetVersion() & 0x80000000UL) == 0;
    io.Windir = windir;
    io.SysDrive = drive;
    io.Key = w_key;
    io.Value = w_value;
    io.Subkey = w_subkey;
    io.File = w_file;
    io.Each = w_each;
    io.Text = w_read;
    io.Log = w_log;
    inst_x98_check(&io, r);
}

/* ---- this project's Tree under xHCI98's Run value ----------------------- */

static int o_value(void *ctx, char *buf, size_t cap)
{
    return w_value(ctx, X98W_RUN_KEY, X98_V_TRAYRUN, buf, cap);
}

static int o_delete(void *ctx)
{
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, X98W_RUN_KEY, 0, KEY_SET_VALUE,
                      &k);
    if (e == ERROR_FILE_NOT_FOUND) {
        return 1;
    }
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    e = RegDeleteValueA(k, "xHCI98 USB Tree");
    RegCloseKey(k);
    return e == ERROR_SUCCESS || e == ERROR_FILE_NOT_FOUND;
}

typedef struct X98W_OWN {
    int (*Own)(const char *path);
} X98W_OWN;

static int o_own(void *ctx, const char *path)
{
    return ((X98W_OWN *)ctx)->Own(path);
}

int inst_x98_old_run(int listOnly, int (*own)(const char *path),
                     char *path, size_t cap)
{
    static char windir[MAX_PATH];
    static char drive[4];
    X98_RUNIO io;
    X98W_OWN o;
    UINT n;

    n = GetWindowsDirectoryA(windir, sizeof(windir));
    if (n == 0 || n >= sizeof(windir) || windir[1] != ':') {
        return X98_OLDRUN_FAILED;
    }
    while (n > 3 && windir[n - 1] == '\\') {
        windir[--n] = '\0';
    }
    drive[0] = windir[0];
    drive[1] = ':';
    drive[2] = '\0';
    o.Own = own;
    io.Ctx = &o;
    io.Windir = windir;
    io.SysDrive = drive;
    io.Value = o_value;
    io.Own = o_own;
    io.Delete = o_delete;
    return inst_x98_old_run_clear(&io, listOnly, path, cap);
}
