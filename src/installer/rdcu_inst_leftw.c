/* rdcu_inst_leftw.c - the removal of what an uninstalled xHCI98 leaves
 * behind, on the system (design record 0051, section 2, item 1; task
 * 11.18): LEFT_IO for rdcu_inst_left.c. The reads answer as the guard's
 * do (rdcu_inst_x98w.c): present, absent (a missing key, value, file or
 * folder: ERROR_FILE_NOT_FOUND or ERROR_PATH_NOT_FOUND) or unreadable
 * (anything else, and a value or a text longer than its buffer). The
 * changes answer 1 done, or already as asked, and 0 not; a file queued
 * for deletion at the next start answers LEFT_PENDING.
 *
 * The calls the installer's programs do not import from every system
 * they run on (MoveFileExA, QueryDosDeviceA, GetLongPathNameA,
 * GetFinalPathNameByHandleA, setupapi.dll's) are looked up at run time,
 * as the engine looks up its own. */

#include <windows.h>
#include <setupapi.h>
#include <stdio.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_x98.h"
#include "rdcu_inst_left.h"
#include "rdcu_inst_leftw.h"

#ifndef FILE_ATTRIBUTE_REPARSE_POINT
#define FILE_ATTRIBUTE_REPARSE_POINT 0x00000400
#endif
#ifndef MOVEFILE_DELAY_UNTIL_REBOOT
#define MOVEFILE_DELAY_UNTIL_REBOOT 0x00000004
#endif
#ifndef FILE_SHARE_DELETE
#define FILE_SHARE_DELETE 0x00000004
#endif

#define LW_PATH     600
#define LW_VALUE    65536
#define LW_CUR      "Software\\Microsoft\\Windows\\CurrentVersion"

typedef BOOL (WINAPI *LW_MOVEEX)(LPCSTR, LPCSTR, DWORD);
typedef DWORD (WINAPI *LW_DOSDEV)(LPCSTR, LPSTR, DWORD);
typedef DWORD (WINAPI *LW_LONGPATH)(LPCSTR, LPSTR, DWORD);
typedef DWORD (WINAPI *LW_FINALPATH)(HANDLE, LPSTR, DWORD, DWORD);
typedef BOOL (WINAPI *LW_UNINSTOEM)(PCSTR, DWORD, PVOID);
typedef HDEVINFO (WINAPI *LW_CLASSDEVS)(const GUID *, PCSTR, HWND, DWORD);
typedef BOOL (WINAPI *LW_ENUMINFO)(HDEVINFO, DWORD, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *LW_REGPROP)(HDEVINFO, PSP_DEVINFO_DATA, DWORD, PDWORD,
                                  PBYTE, DWORD, PDWORD);
typedef BOOL (WINAPI *LW_DESTROY)(HDEVINFO);

typedef struct LW {
    void (*Log)(const char *line);
    int Changed;                /* any change made, whole or in part      */
    int Nt;
    char Windir[MAX_PATH];
    char Drive[4];
} LW;

static LW lw;
static BYTE lwBytes[LW_VALUE + 2];

static int lw_eq(const char *a, const char *b)
{
    return inst_eq(a, b);
}

/* 1 when p begins with the folder dir and goes on below it. */
static int lw_below(const char *p, const char *dir)
{
    size_t n = strlen(dir);
    char head[LW_PATH];

    if (n == 0 || n >= sizeof(head) || strlen(p) <= n) {
        return 0;
    }
    memcpy(head, p, n);
    head[n] = '\0';
    return lw_eq(head, dir) && (p[n] == '\\' || dir[n - 1] == '\\');
}

static int lw_copy(char *dst, size_t cap, const char *a, const char *b)
{
    size_t na = strlen(a);
    size_t nb = b != NULL ? strlen(b) : 0;

    if (na + nb + 1 > cap) {
        return 0;
    }
    memcpy(dst, a, na);
    if (nb != 0) {
        memcpy(dst + na, b, nb);
    }
    dst[na + nb] = '\0';
    return 1;
}

/* s appended to dst. */
static int lw_cat(char *dst, size_t cap, const char *s)
{
    size_t n = strlen(dst);

    if (n + strlen(s) + 1 > cap) {
        return 0;
    }
    strcpy(dst + n, s);
    return 1;
}

static int lw_absent(LONG e)
{
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

static FARPROC lw_proc(const char *module, const char *name)
{
    HMODULE m = GetModuleHandleA(module);

    if (m == NULL) {
        m = LoadLibraryA(module);
    }
    return m != NULL ? GetProcAddress(m, name) : NULL;
}

/* ---- the registry, under HKEY_LOCAL_MACHINE ------------------------------ */

static int lw_key(void *ctx, const char *path)
{
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k);
    if (e == ERROR_SUCCESS) {
        RegCloseKey(k);
        return X98_PRESENT;
    }
    return lw_absent(e) ? X98_ABSENT : X98_UNREADABLE;
}

/* A value's bytes as rdcu_inst_left.h has them: a string as stored, a
 * list one entry to a line, each ended by '\n', a number in decimal. */
static int lw_text(DWORD type, const BYTE *b, DWORD n, char *buf, size_t cap)
{
    DWORD i;
    size_t o = 0;

    if (type == REG_DWORD) {
        if (n != 4 || cap < 12) {
            return X98_UNREADABLE;
        }
        sprintf(buf, "%lu", (unsigned long)*(const DWORD *)b);
        return X98_PRESENT;
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ && type != REG_MULTI_SZ &&
        type != REG_BINARY) {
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
        if (o + 2 >= cap) {
            return X98_UNREADABLE;
        }
        buf[o++] = c;
    }
    /* A list's last entry ended too, where its terminating NUL was cut. */
    if ((type == REG_MULTI_SZ || type == REG_BINARY) && o > 0 &&
        buf[o - 1] != '\n') {
        buf[o++] = '\n';
    }
    buf[o] = '\0';
    return X98_PRESENT;
}

/* The value's type and bytes: X98_PRESENT, X98_ABSENT (the key or the
 * value), X98_UNREADABLE. */
static int lw_raw(const char *path, const char *name, DWORD *type, DWORD *n)
{
    HKEY k;
    LONG e;

    *type = 0;
    *n = LW_VALUE;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        return lw_absent(e) ? X98_ABSENT : X98_UNREADABLE;
    }
    e = RegQueryValueExA(k, name, NULL, type, lwBytes, n);
    RegCloseKey(k);
    if (lw_absent(e)) {
        return X98_ABSENT;
    }
    if (e != ERROR_SUCCESS || *n > LW_VALUE) {
        return X98_UNREADABLE;
    }
    lwBytes[*n] = 0;
    lwBytes[*n + 1] = 0;
    return X98_PRESENT;
}

static int lw_value(void *ctx, const char *path, const char *name,
                    char *buf, size_t cap)
{
    DWORD type;
    DWORD n;
    int r;

    (void)ctx;
    if (cap == 0) {
        return X98_UNREADABLE;
    }
    buf[0] = '\0';
    r = lw_raw(path, name, &type, &n);
    if (r != X98_PRESENT) {
        return r;
    }
    return lw_text(type, lwBytes, n, buf, cap);
}

static int lw_value_name(void *ctx, const char *path, unsigned long index,
                         char *name, size_t cap)
{
    DWORD n = (DWORD)cap;
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        return lw_absent(e) ? X98_ABSENT : X98_UNREADABLE;
    }
    e = RegEnumValueA(k, (DWORD)index, name, &n, NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    if (e == ERROR_SUCCESS) {
        return X98_PRESENT;
    }
    return e == ERROR_NO_MORE_ITEMS ? X98_ABSENT : X98_UNREADABLE;
}

/* Pass the caller's full name capacity to RegEnumKeyExA, including space
 * for its terminator. A failed read cannot establish ownership. */
static int lw_subkey(void *ctx, const char *path, unsigned long index,
                     char *name, size_t cap)
{
    DWORD n = (DWORD)cap;
    FILETIME ft;
    HKEY k;
    LONG e;
    const char *op = "open key for enumeration";

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_ENUMERATE_SUB_KEYS,
                      &k);
    if (lw_absent(e)) {
        return X98_ABSENT;
    }
    if (e == ERROR_SUCCESS) {
        op = "enumerate subkey";
        e = RegEnumKeyExA(k, (DWORD)index, name, &n, NULL, NULL, NULL, &ft);
        RegCloseKey(k);
        if (e == ERROR_SUCCESS) {
            return X98_PRESENT;
        }
        if (e == ERROR_NO_MORE_ITEMS) {
            return X98_ABSENT;
        }
    }
    if (lw.Log != NULL) {
        char line[LW_PATH + 96];

        sprintf(line, "xhci98: %s index %lu failed (error %ld): %.*s",
                op, index, e, LW_PATH - 1, path);
        lw.Log(line);
    }
    return X98_UNREADABLE;
}

static int lw_del_value(void *ctx, const char *path, const char *name)
{
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_SET_VALUE, &k);
    if (lw_absent(e)) {
        return 1;
    }
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    e = RegDeleteValueA(k, name);
    RegCloseKey(k);
    if (e == ERROR_SUCCESS) {
        lw.Changed = 1;
    }
    return e == ERROR_SUCCESS || lw_absent(e);
}

/* A string value written in its own type (DevicePath is REG_EXPAND_SZ on
 * 98 SE): a value of any other type is not rewritten. */
static int lw_set_value(void *ctx, const char *path, const char *name,
                        const char *text)
{
    DWORD type;
    DWORD n;
    HKEY k;
    LONG e;
    int r;

    (void)ctx;
    r = lw_raw(path, name, &type, &n);
    if (r == X98_UNREADABLE ||
        (r == X98_PRESENT && type != REG_SZ && type != REG_EXPAND_SZ)) {
        return 0;
    }
    if (r == X98_ABSENT) {
        type = REG_SZ;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_SET_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    e = RegSetValueExA(k, name, 0, type, (const BYTE *)text,
                       (DWORD)strlen(text) + 1);
    RegCloseKey(k);
    if (e == ERROR_SUCCESS) {
        lw.Changed = 1;
    }
    return e == ERROR_SUCCESS;
}

/* A list written back as the type it was read as: each line an entry,
 * each entry NUL-ended, a NUL after the last; an empty list deletes the
 * value. */
static int lw_set_list(void *ctx, const char *path, const char *name,
                       const char *text)
{
    static BYTE out[LW_VALUE];
    const char *s = text;
    DWORD type;
    DWORD n;
    size_t o = 0;
    HKEY k;
    LONG e;
    int r;

    r = lw_raw(path, name, &type, &n);
    if (r == X98_UNREADABLE ||
        (r == X98_PRESENT && type != REG_MULTI_SZ && type != REG_BINARY)) {
        return 0;
    }
    if (r == X98_ABSENT) {
        type = REG_MULTI_SZ;
    }
    while (*s != '\0') {
        const char *end = strchr(s, '\n');
        size_t len = end != NULL ? (size_t)(end - s) : strlen(s);

        if (len > 0 && s[len - 1] == '\r') {
            len--;
        }
        if (len > 0) {
            if (o + len + 2 > sizeof(out)) {
                return 0;
            }
            memcpy(out + o, s, len);
            o += len;
            out[o++] = 0;
        }
        if (end == NULL) {
            break;
        }
        s = end + 1;
    }
    if (o == 0) {
        return lw_del_value(ctx, path, name);
    }
    out[o++] = 0;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_SET_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    e = RegSetValueExA(k, name, 0, type, out, (DWORD)o);
    RegCloseKey(k);
    if (e == ERROR_SUCCESS) {
        lw.Changed = 1;
    }
    return e == ERROR_SUCCESS;
}

/* A key with no subkey deleted: one that still has a subkey is refused,
 * since 98 SE's RegDeleteKeyA would take them with it. */
static int lw_del_key(void *ctx, const char *path)
{
    char parent[LW_PATH];
    const char *leaf;
    DWORD subs = 0;
    HKEY k;
    LONG e;

    (void)ctx;
    leaf = strrchr(path, '\\');
    if (leaf == NULL || leaf == path ||
        !lw_copy(parent, sizeof(parent), path, NULL)) {
        return 0;
    }
    parent[leaf - path] = '\0';
    leaf++;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k);
    if (lw_absent(e)) {
        return 1;
    }
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    e = RegQueryInfoKeyA(k, NULL, NULL, NULL, &subs, NULL, NULL, NULL, NULL,
                         NULL, NULL, NULL);
    RegCloseKey(k);
    if (e != ERROR_SUCCESS || subs != 0) {
        return 0;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, parent, 0, KEY_WRITE, &k);
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    e = RegDeleteKeyA(k, leaf);
    RegCloseKey(k);
    if (e == ERROR_SUCCESS) {
        lw.Changed = 1;
    }
    return e == ERROR_SUCCESS || lw_absent(e);
}

/* ---- files and folders ----------------------------------------------------- */

static int lw_file(void *ctx, const char *path)
{
    DWORD e;

    (void)ctx;
    if (GetFileAttributesA(path) != 0xFFFFFFFFUL) {
        return X98_PRESENT;
    }
    e = GetLastError();
    return lw_absent((LONG)e) ? X98_ABSENT : X98_UNREADABLE;
}

/* Each entry of dir matching pattern, files (dirs 0) or folders (dirs 1),
 * "." and ".." left out. */
static int lw_find(const char *dir, const char *pattern, int dirs,
                   void (*fn)(void *arg, const char *name), void *arg)
{
    char p[LW_PATH];
    WIN32_FIND_DATAA d;
    HANDLE h;
    DWORD e;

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
        int isDir = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

        if (isDir != dirs) {
            continue;
        }
        if (isDir && (strcmp(d.cFileName, ".") == 0 ||
                      strcmp(d.cFileName, "..") == 0)) {
            continue;
        }
        fn(arg, d.cFileName);
    } while (FindNextFileA(h, &d));
    e = GetLastError();
    FindClose(h);
    return e == ERROR_NO_MORE_FILES ? X98_PRESENT : X98_UNREADABLE;
}

static int lw_each(void *ctx, const char *dir, const char *pattern,
                   void (*fn)(void *arg, const char *name), void *arg)
{
    (void)ctx;
    return lw_find(dir, pattern, 0, fn, arg);
}

static int lw_dirs(void *ctx, const char *dir,
                   void (*fn)(void *arg, const char *name), void *arg)
{
    (void)ctx;
    return lw_find(dir, "*", 1, fn, arg);
}

/* A file's text, whole: one larger than cap, or holding a NUL byte, is
 * not read whole (rdcu_inst_left.h). A Unicode INF keeps its ASCII bytes,
 * as the guard reads it. */
static int lw_read(void *ctx, const char *path, char *buf, size_t cap)
{
    HANDLE h;
    DWORD size;
    DWORD got = 0;
    DWORD e;
    DWORD i;

    (void)ctx;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        e = GetLastError();
        return lw_absent((LONG)e) ? X98_ABSENT : X98_UNREADABLE;
    }
    size = GetFileSize(h, NULL);
    if (size == 0xFFFFFFFFUL || (size_t)size + 1 > cap ||
        !ReadFile(h, buf, size, &got, NULL) || got != size) {
        CloseHandle(h);
        return X98_UNREADABLE;
    }
    CloseHandle(h);
    buf[got] = '\0';
    if (got >= 2 && (unsigned char)buf[0] == 0xFF &&
        (unsigned char)buf[1] == 0xFE) {
        DWORD o = 0;

        for (i = 2; i + 1 < got; i += 2) {
            if (buf[i] == '\0' && buf[i + 1] == '\0') {
                return X98_UNREADABLE;
            }
            buf[o++] = buf[i + 1] == 0 ? buf[i] : '?';
        }
        buf[o] = '\0';
        return X98_PRESENT;
    }
    for (i = 0; i < got; i++) {
        if (buf[i] == '\0') {
            return X98_UNREADABLE;
        }
    }
    return X98_PRESENT;
}

/* A file deleted now, a read-only one too: LEFT_GONE (or already gone),
 * else LEFT_NOT, nothing queued. */
static int lw_del_now(const char *path)
{
    DWORD a = GetFileAttributesA(path);

    if (a == 0xFFFFFFFFUL) {
        return lw_absent((LONG)GetLastError()) ? LEFT_GONE : LEFT_NOT;
    }
    if (a & FILE_ATTRIBUTE_DIRECTORY) {
        return LEFT_NOT;
    }
    if ((a & FILE_ATTRIBUTE_READONLY) &&
        SetFileAttributesA(path, a & ~(DWORD)FILE_ATTRIBUTE_READONLY)) {
        lw.Changed = 1;
    }
    if (DeleteFileA(path)) {
        lw.Changed = 1;
        return LEFT_GONE;
    }
    return lw_absent((LONG)GetLastError()) ? LEFT_GONE : LEFT_NOT;
}

/* A file deleted; on NT one that cannot be deleted now queued for the
 * next start (LEFT_PENDING); on 98 SE and ME it is left (design record
 * 0051, Q3). */
static int lw_del_file(void *ctx, const char *path)
{
    LW_MOVEEX moveEx;
    DWORD a;

    (void)ctx;
    if (lw_del_now(path) == LEFT_GONE) {
        return LEFT_GONE;
    }
    a = GetFileAttributesA(path);
    if (!lw.Nt || a == 0xFFFFFFFFUL || (a & FILE_ATTRIBUTE_DIRECTORY)) {
        return LEFT_NOT;
    }
    moveEx = (LW_MOVEEX)lw_proc("kernel32.dll", "MoveFileExA");
    if (moveEx != NULL && moveEx(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) {
        lw.Changed = 1;
        return LEFT_PENDING;
    }
    return LEFT_NOT;
}

static int lw_del_dir(void *ctx, const char *path)
{
    (void)ctx;
    if (GetFileAttributesA(path) == 0xFFFFFFFFUL) {
        return lw_absent((LONG)GetLastError()) ? 1 : 0;
    }
    if (!RemoveDirectoryA(path)) {
        return 0;
    }
    lw.Changed = 1;
    return 1;
}

/* An INF removed: an oem*.inf of the INF folder by SetupUninstallOEMInfA
 * where setupapi.dll has it (XP and later; Vista and later take the
 * driver store's package with it); otherwise its .PNF, then the .INF,
 * each deleted now or not at all (nothing queued for the restart, which
 * DelInf has no answer for). */
static int lw_del_inf(void *ctx, const char *dir, const char *name)
{
    char inf[LW_PATH];
    char pnf[LW_PATH];
    char infDir[LW_PATH];
    LW_UNINSTOEM uninst;
    size_t n = strlen(name);
    int r;

    (void)ctx;
    if (n < 5 || !lw_eq(name + n - 4, ".inf") ||
        !lw_copy(inf, sizeof(inf), dir, "\\") ||
        !lw_cat(inf, sizeof(inf), name) ||
        !lw_copy(pnf, sizeof(pnf), inf, NULL) ||
        !lw_copy(infDir, sizeof(infDir), lw.Windir, "\\INF")) {
        return 0;
    }
    strcpy(pnf + strlen(pnf) - 4, ".PNF");
    if (n > 3 && inst_eqn(name, "oem", 3) && lw_eq(dir, infDir)) {
        uninst = (LW_UNINSTOEM)lw_proc("setupapi.dll",
                                       "SetupUninstallOEMInfA");
        if (uninst != NULL) {
            if (!uninst(name, 0, NULL)) {
                return 0;
            }
            lw.Changed = 1;
            return lw_file(ctx, inf) == X98_ABSENT;
        }
    }
    r = lw_del_now(pnf);
    if (r != LEFT_GONE) {
        return 0;
    }
    return lw_del_now(inf) == LEFT_GONE;
}

/* ---- what the plan asks of the system beside the files -------------------- */

/* 1 when an InfPath of a device's driver key names the INF, 0 when none
 * does. Only the driver keys are read (four-digit names); another subkey
 * of a class, as NT's Properties, is not a driver key. */
static int lw_inf_in_use(void *ctx, const char *name)
{
    char root[LW_PATH];
    char cls[LEFT_SUBKEY_CHARS];
    char inst[LEFT_SUBKEY_CHARS];
    char key[LW_PATH];
    char val[LW_PATH];
    unsigned long c;
    unsigned long i;
    int r;

    lw_copy(root, sizeof(root), lw.Nt ?
            "SYSTEM\\CurrentControlSet\\Control\\Class" :
            "System\\CurrentControlSet\\Services\\Class", NULL);
    for (c = 0;; c++) {
        r = lw_subkey(ctx, root, c, cls, sizeof(cls));
        if (r == X98_ABSENT) {
            return 0;
        }
        if (r != X98_PRESENT) {
            return X98_UNREADABLE;
        }
        for (i = 0;; i++) {
            if (!lw_copy(key, sizeof(key), root, "\\") ||
                !lw_cat(key, sizeof(key), cls)) {
                return X98_UNREADABLE;
            }
            r = lw_subkey(ctx, key, i, inst, sizeof(inst));
            if (r == X98_ABSENT) {
                break;
            }
            if (r != X98_PRESENT) {
                return X98_UNREADABLE;
            }
            if (strlen(inst) != 4 || strspn(inst, "0123456789") != 4) {
                continue;
            }
            if (!lw_cat(key, sizeof(key), "\\") ||
                !lw_cat(key, sizeof(key), inst)) {
                return X98_UNREADABLE;
            }
            r = lw_value(ctx, key, "InfPath", val, sizeof(val));
            if (r == X98_UNREADABLE) {
                return X98_UNREADABLE;
            }
            if (r == X98_PRESENT && lw_eq(val, name)) {
                return 1;
            }
        }
    }
}

/* NT: 1 when a PCI root bus devnode (*PNP0A03, *PNP0A08), present or not,
 * names svc in its UpperFilters, 0 when none does, X98_UNREADABLE where
 * the device list, an id list or a filter list could not be read (other
 * than absent), as xHCI98's pfw_rootbus_filters reads them. */
static int lw_rootbus_names(void *ctx, const char *svc)
{
    static char hw[2048];
    static char cp[2048];
    static char up[2048];
    LW_CLASSDEVS classDevs;
    LW_ENUMINFO enumInfo;
    LW_REGPROP regProp;
    LW_DESTROY destroy;
    SP_DEVINFO_DATA data;
    HDEVINFO set;
    DWORD type;
    DWORD hwN;
    DWORD cpN;
    DWORD upN;
    DWORD i;
    int found = 0;
    int bad = 0;

    (void)ctx;
    classDevs = (LW_CLASSDEVS)lw_proc("setupapi.dll",
                                      "SetupDiGetClassDevsA");
    enumInfo = (LW_ENUMINFO)lw_proc("setupapi.dll", "SetupDiEnumDeviceInfo");
    regProp = (LW_REGPROP)lw_proc("setupapi.dll",
                                  "SetupDiGetDeviceRegistryPropertyA");
    destroy = (LW_DESTROY)lw_proc("setupapi.dll",
                                  "SetupDiDestroyDeviceInfoList");
    if (classDevs == NULL || enumInfo == NULL || regProp == NULL ||
        destroy == NULL) {
        return X98_UNREADABLE;
    }
    set = classDevs(NULL, NULL, NULL, DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) {
        return X98_UNREADABLE;
    }
    for (i = 0; !found && !bad; i++) {
        data.cbSize = sizeof(data);
        if (!enumInfo(set, i, &data)) {
            bad = GetLastError() != ERROR_NO_MORE_ITEMS;
            break;
        }
        memset(hw, 0, sizeof(hw));
        memset(cp, 0, sizeof(cp));
        memset(up, 0, sizeof(up));
        hwN = 0;
        cpN = 0;
        upN = 0;
        if (!regProp(set, &data, SPDRP_HARDWAREID, &type, (PBYTE)hw,
                     sizeof(hw) - 2, &hwN)) {
            if (GetLastError() != ERROR_INVALID_DATA) {
                bad = 1;
                break;
            }
            hwN = 0;
        }
        if (!regProp(set, &data, SPDRP_COMPATIBLEIDS, &type, (PBYTE)cp,
                     sizeof(cp) - 2, &cpN)) {
            if (GetLastError() != ERROR_INVALID_DATA) {
                bad = 1;
                break;
            }
            cpN = 0;
        }
        if (!inst_pfw_rootbus(hw, hwN, cp, cpN)) {
            continue;
        }
        if (!regProp(set, &data, SPDRP_UPPERFILTERS, &type, (PBYTE)up,
                     sizeof(up) - 2, &upN)) {
            if (GetLastError() != ERROR_INVALID_DATA) {
                bad = 1;
                break;
            }
            upN = 0;
        }
        found = inst_msz_has(up, upN, svc);
    }
    destroy(set);
    if (found) {
        return 1;
    }
    return bad ? X98_UNREADABLE : 0;
}

/* A full path with no trailing backslash (a drive's root keeps its own). */
static int lw_full(const char *in, char *out, size_t cap)
{
    char *part;
    DWORD n = GetFullPathNameA(in, (DWORD)cap, out, &part);

    if (n == 0 || n >= cap) {
        return 0;
    }
    while (strlen(out) > 3 && out[strlen(out) - 1] == '\\') {
        out[strlen(out) - 1] = '\0';
    }
    return 1;
}

/* A path as the system resolves it, into out: on Vista and later its
 * final path (junctions and substituted drives followed); on 2000 and XP
 * every substituted drive replaced by its target (a bounded chain), then
 * the whole made full again and given its long name, and a part that is
 * a reparse point not resolved (X98_UNREADABLE); on 98 SE and ME its long
 * name. */
static int lw_resolve(const char *in, char *out, size_t cap)
{
    char full[LW_PATH];
    char tmp[LW_PATH];
    char dev[LW_PATH];
    LW_FINALPATH finalPath;
    LW_LONGPATH longPath;
    LW_DOSDEV dosDev;
    DWORD n;
    HANDLE h;
    size_t i;
    int k;

    if (!lw_full(in, full, sizeof(full))) {
        return X98_UNREADABLE;
    }
    finalPath = lw.Nt ? (LW_FINALPATH)lw_proc("kernel32.dll",
                                             "GetFinalPathNameByHandleA")
                      : NULL;
    if (finalPath != NULL) {
        h = CreateFileA(full, 0, FILE_SHARE_READ | FILE_SHARE_WRITE |
                        FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                        FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            return lw_absent((LONG)GetLastError()) ? X98_ABSENT
                                                    : X98_UNREADABLE;
        }
        n = finalPath(h, tmp, sizeof(tmp), 0);
        CloseHandle(h);
        if (n == 0 || n >= sizeof(tmp)) {
            return X98_UNREADABLE;
        }
        if (strncmp(tmp, "\\\\?\\", 4) == 0 &&
            strncmp(tmp, "\\\\?\\UNC\\", 8) != 0) {
            return lw_full(tmp + 4, out, cap) ? X98_PRESENT : X98_UNREADABLE;
        }
        return lw_copy(out, cap, tmp, NULL) ? X98_PRESENT : X98_UNREADABLE;
    }
    /* Substituted drives first, so that the long name and the reparse
     * points are read on the real path: QueryDosDevice names a
     * substitution's target "\??\C:\..."; a chain is followed at most
     * eight deep. */
    dosDev = lw.Nt ? (LW_DOSDEV)lw_proc("kernel32.dll", "QueryDosDeviceA")
                   : NULL;
    for (k = 0; dosDev != NULL; k++) {
        char drive[3];

        if (k == 8 || full[1] != ':') {
            return X98_UNREADABLE;
        }
        drive[0] = full[0];
        drive[1] = ':';
        drive[2] = '\0';
        n = dosDev(drive, dev, sizeof(dev));
        if (n == 0 || n >= sizeof(dev)) {
            return X98_UNREADABLE;
        }
        if (strncmp(dev, "\\??\\", 4) != 0) {
            break;      /* a volume of its own */
        }
        if (dev[5] != ':' || !lw_copy(tmp, sizeof(tmp), dev + 4, NULL)) {
            return X98_UNREADABLE;
        }
        while (strlen(tmp) > 2 && tmp[strlen(tmp) - 1] == '\\') {
            tmp[strlen(tmp) - 1] = '\0';
        }
        if (!lw_cat(tmp, sizeof(tmp), full[2] == '\\' ? full + 2 : "\\") ||
            !lw_full(tmp, full, sizeof(full))) {
            return X98_UNREADABLE;
        }
    }
    longPath = (LW_LONGPATH)lw_proc("kernel32.dll", "GetLongPathNameA");
    if (longPath != NULL) {
        n = longPath(full, tmp, sizeof(tmp));
        if (n == 0) {
            return lw_absent((LONG)GetLastError()) ? X98_ABSENT
                                                    : X98_UNREADABLE;
        }
        if (n >= sizeof(tmp) || !lw_full(tmp, full, sizeof(full))) {
            return X98_UNREADABLE;
        }
    }
    /* A junction on 2000 and XP: not followed here, so not judged. */
    for (i = 3; full[i - 1] != '\0'; i++) {
        if (full[i] == '\\' || full[i] == '\0') {
            DWORD a;

            memcpy(tmp, full, i);
            tmp[i] = '\0';
            a = GetFileAttributesA(tmp);
            if (a == 0xFFFFFFFFUL) {
                return lw_absent((LONG)GetLastError()) ? X98_ABSENT
                                                        : X98_UNREADABLE;
            }
            if (a & FILE_ATTRIBUTE_REPARSE_POINT) {
                return X98_UNREADABLE;
            }
            if (full[i] == '\0') {
                break;
            }
        }
    }
    return lw_copy(out, cap, full, NULL) ? X98_PRESENT : X98_UNREADABLE;
}

/* 1 when dir is a place of xHCI98's own as the system resolves it: not a
 * drive's root, the Windows folder, a folder inside it other than its own
 * XHCI98 folder (and the copies in it), or a program folder the system
 * records; 0 when it is one of those; X98_UNREADABLE. */
static int lw_dir_safe(void *ctx, const char *dir)
{
    static const char *const progs[] = {
        "ProgramFilesDir", "ProgramFilesDir (x86)", "CommonFilesDir"
    };
    char d[LW_PATH];
    char w[LW_PATH];
    char own[LW_PATH];
    char v[LW_PATH];
    char p[LW_PATH];
    size_t i;
    int r;

    r = lw_resolve(dir, d, sizeof(d));
    if (r != X98_PRESENT) {
        return X98_UNREADABLE;
    }
    if (lw_resolve(lw.Windir, w, sizeof(w)) != X98_PRESENT ||
        !lw_copy(own, sizeof(own), w, "\\XHCI98")) {
        return X98_UNREADABLE;
    }
    if (strlen(d) <= 3 || d[strlen(d) - 1] == ':') {
        return 0;
    }
    if (lw_eq(d, w)) {
        return 0;
    }
    if (lw_below(d, w) && !lw_eq(d, own) && !lw_below(d, own)) {
        return 0;
    }
    for (i = 0; i < sizeof(progs) / sizeof(progs[0]); i++) {
        r = lw_value(ctx, LW_CUR, progs[i], v, sizeof(v));
        if (r == X98_UNREADABLE) {
            return X98_UNREADABLE;
        }
        if (r != X98_PRESENT || v[0] == '\0') {
            continue;
        }
        r = lw_resolve(v, p, sizeof(p));
        if (r == X98_UNREADABLE) {
            return X98_UNREADABLE;
        }
        if (r == X98_PRESENT && lw_eq(d, p)) {
            return 0;
        }
    }
    return 1;
}

static void lw_log(void *ctx, const char *line)
{
    (void)ctx;
    if (lw.Log != NULL) {
        lw.Log(line);
    }
}

int inst_leftw_changed(void)
{
    return lw.Changed;
}

int inst_leftw_io(LEFT_IO *io, void (*log)(const char *line))
{
    UINT n;

    memset(io, 0, sizeof(*io));
    lw.Log = log;
    lw.Changed = 0;
    n = GetWindowsDirectoryA(lw.Windir, sizeof(lw.Windir));
    if (n == 0 || n >= sizeof(lw.Windir) || lw.Windir[1] != ':') {
        return 0;
    }
    while (n > 3 && lw.Windir[n - 1] == '\\') {
        lw.Windir[--n] = '\0';
    }
    lw.Drive[0] = lw.Windir[0];
    lw.Drive[1] = ':';
    lw.Drive[2] = '\0';
    lw.Nt = (GetVersion() & 0x80000000UL) == 0;
    io->Ctx = &lw;
    io->Nt = lw.Nt;
    io->Windir = lw.Windir;
    io->SysDrive = lw.Drive;
    io->Key = lw_key;
    io->Value = lw_value;
    io->ValueName = lw_value_name;
    io->Subkey = lw_subkey;
    io->File = lw_file;
    io->Each = lw_each;
    io->Dirs = lw_dirs;
    io->Text = lw_read;
    io->InfInUse = lw_inf_in_use;
    io->RootBusNames = lw.Nt ? lw_rootbus_names : NULL;
    io->DelValue = lw_del_value;
    io->SetValue = lw_set_value;
    io->SetList = lw_set_list;
    io->DelKey = lw_del_key;
    io->DelInf = lw_del_inf;
    io->DelFile = lw_del_file;
    io->DelDir = lw_del_dir;
    io->DirSafe = lw_dir_safe;
    io->Log = lw_log;
    return 1;
}
