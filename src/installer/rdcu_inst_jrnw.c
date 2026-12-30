/* rdcu_inst_jrnw.c - the upgrade's journal on the system: JRN_IO for
 * rdcu_inst_jrn.c (design record 0002, sections 6.6 and 6.7). Its names
 * are rdcu_inst_jrnw.h's.
 *
 * Every read answers present, absent (ERROR_FILE_NOT_FOUND, or for a file
 * ERROR_PATH_NOT_FOUND too) or unreadable (anything else). "Durable" is
 * RegFlushKey: on NT on each key a change touched, which writes that key's
 * hive (flushing the store's key writes SOFTWARE alone, not SYSTEM); on 98
 * SE and ME on HKEY_LOCAL_MACHINE, which writes the registry's files
 * (section 6.6, "Durable, not only visible"). A registry value target is
 * "<key under HKLM>|<value name>", its data "-" for no such value, else
 * "<type in hex>:<the bytes in hex>", read whole up to JRNW_VALUE_MAX
 * bytes, never cut. */

#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "rdcu_inst_jrnw.h"
#include "rdcu_inst_safew.h"
#include "rdcu_inst_unjw.h"
#include "rdcu_inst_core.h"

#define JRNW_VALUE_MAX  ((JRN_DATA_CHARS - 16) / 2)
#define JRNW_INI_MAX    65536UL

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

/* The NT-only calls looked up at run time, as the engine looks them up
 * (rdcu_inst_eng.c, move_ex and adv_proc): a static import would load on
 * 98 SE and ME only because their system libraries export failing stubs. */
typedef BOOL (WINAPI *JRNW_MOVEEX)(LPCSTR, LPCSTR, DWORD);
typedef SC_HANDLE (WINAPI *JRNW_CREATESVC)(SC_HANDLE, LPCSTR, LPCSTR, DWORD,
                                           DWORD, DWORD, DWORD, LPCSTR,
                                           LPCSTR, LPDWORD, LPCSTR, LPCSTR,
                                           LPCSTR);
typedef BOOL (WINAPI *JRNW_DELETESVC)(SC_HANDLE);

static FARPROC nt_proc(const char *dll, const char *name)
{
    HMODULE m = GetModuleHandleA(dll);

    return m != NULL ? GetProcAddress(m, name) : NULL;
}

static void w_say(void (*log)(const char *), const char *a, const char *b)
{
    char line[600];

    if (log == NULL) {
        return;
    }
    if (strlen(a) + (b != NULL ? strlen(b) : 0) + 1 > sizeof(line)) {
        b = "(too long for the log)";
    }
    strcpy(line, a);
    if (b != NULL) {
        strcat(line, b);
    }
    log(line);
}

static int absent_error(LONG e)
{
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

/* RegFlushKey on k (NT) or on HKEY_LOCAL_MACHINE (98 SE and ME). */
static int flush_key(const JRNW *w, HKEY k)
{
    return RegFlushKey(w->Nt ? k : HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
}

static int flush_path(const JRNW *w, const char *path)
{
    HKEY k;
    int ok;

    if (!w->Nt) {
        return RegFlushKey(HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
    }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) !=
            ERROR_SUCCESS) {
        return 0;
    }
    ok = RegFlushKey(k) == ERROR_SUCCESS;
    RegCloseKey(k);
    return ok;
}

/* The bytes of in, from its start, written to out from its start: the same
 * file through one handle, or a copy. An empty file gets a byte that is
 * cut off again, so that something went through the handle there too. */
static int through(HANDLE in, HANDLE out)
{
    static BYTE b[32768];
    DWORD at = 0;
    DWORD n;
    DWORD put;

    for (;;) {
        if ((in == out && SetFilePointer(in, (LONG)at, NULL, FILE_BEGIN) != at) ||
            !ReadFile(in, b, sizeof(b), &n, NULL)) {
            return 0;
        }
        if (n == 0) {
            return at != 0 ||
                   (WriteFile(out, "", 1, &put, NULL) && put == 1 &&
                    SetFilePointer(out, 0, NULL, FILE_BEGIN) == 0 &&
                    SetEndOfFile(out));
        }
        if ((in == out && SetFilePointer(in, (LONG)at, NULL, FILE_BEGIN) != at) ||
            !WriteFile(out, b, n, &put, NULL)) {
            return 0;
        }
        if (put != n) {
            SetLastError(ERROR_DISK_FULL);
            return 0;
        }
        at += n;
    }
}

int inst_jrnw_copy(const char *from, const char *to, int failIfExists, int nt)
{
    FILETIME at;
    HANDLE in;
    HANDLE out;
    DWORD attrs;
    DWORD e;
    int ok;

    if (nt) {
        return CopyFileA(from, to, failIfExists != 0) != 0;
    }
    attrs = GetFileAttributesA(from);
    in = CreateFileA(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                     NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (in == INVALID_HANDLE_VALUE) {
        return 0;
    }
    out = CreateFileA(to, GENERIC_WRITE, 0, NULL,
                      failIfExists ? CREATE_NEW : CREATE_ALWAYS,
                      FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE) {
        e = GetLastError();
        CloseHandle(in);
        SetLastError(e);
        return 0;
    }
    ok = through(in, out) && GetFileTime(in, NULL, NULL, &at) &&
         SetFileTime(out, NULL, NULL, &at) && FlushFileBuffers(out);
    e = ok ? 0 : GetLastError();
    if (!CloseHandle(out) && ok) {
        e = GetLastError();
        ok = 0;
    }
    CloseHandle(in);
    if (ok && attrs != INVALID_FILE_ATTRIBUTES &&
        (attrs & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN |
                  FILE_ATTRIBUTE_SYSTEM)) != 0) {
        SetFileAttributesA(to, attrs);
    }
    if (!ok) {
        DeleteFileA(to);
        SetLastError(e != 0 ? e : ERROR_WRITE_FAULT);
    }
    return ok;
}

int inst_jrnw_flush_name(const char *path, int nt)
{
    FILETIME at;
    HANDLE h;
    DWORD attrs = nt ? INVALID_FILE_ATTRIBUTES : GetFileAttributesA(path);
    int only = attrs != INVALID_FILE_ATTRIBUTES &&
               (attrs & FILE_ATTRIBUTE_READONLY) != 0;
    int ok = 1;

    if (only) {
        SetFileAttributesA(path, attrs & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    }
    h = CreateFileA(path, nt ? GENERIC_WRITE : GENERIC_READ | GENERIC_WRITE,
                    FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        if (only) {
            SetFileAttributesA(path, attrs);
        }
        return 0;
    }
    if (!nt) {
        ok = GetFileTime(h, NULL, NULL, &at) && through(h, h) &&
             SetFileTime(h, NULL, NULL, &at);
    }
    ok = FlushFileBuffers(h) && ok;
    ok = CloseHandle(h) && ok;
    if (only) {
        SetFileAttributesA(path, attrs);
    }
    return ok;
}

/* ---- the store ------------------------------------------------------------ */

static int w_exists(void *ctx)
{
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, JRNW_STORE_KEY, 0, KEY_READ, &k);
    if (e == ERROR_SUCCESS) {
        RegCloseKey(k);
        return JRN_PRESENT;
    }
    return e == ERROR_FILE_NOT_FOUND ? JRN_ABSENT : JRN_UNREADABLE;
}

/* A REG_SZ value of key, read whole. */
static int sz_get(const char *key, const char *name, char *buf, size_t cap)
{
    DWORD type = 0;
    DWORD n = (DWORD)cap;
    HKEY k;
    LONG e;

    if (cap < 2) {
        return JRN_UNREADABLE;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        return e == ERROR_FILE_NOT_FOUND ? JRN_ABSENT : JRN_UNREADABLE;
    }
    e = RegQueryValueExA(k, name, NULL, &type, (BYTE *)buf, &n);
    RegCloseKey(k);
    if (e == ERROR_FILE_NOT_FOUND) {
        return JRN_ABSENT;
    }
    if (e != ERROR_SUCCESS || type != REG_SZ || n == 0 || n > cap ||
        buf[n - 1] != '\0') {
        return JRN_UNREADABLE;
    }
    return JRN_PRESENT;
}

static int sz_put(const JRNW *w, const char *key, const char *name,
                  const char *text, int flush)
{
    DWORD how;
    HKEY k;
    int ok;

    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, key, 0, NULL, 0,
                        KEY_READ | KEY_WRITE, NULL, &k, &how) !=
            ERROR_SUCCESS) {
        return 0;
    }
    ok = RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)text,
                        (DWORD)strlen(text) + 1) == ERROR_SUCCESS;
    if (ok && flush) {
        ok = flush_key(w, k);
    }
    RegCloseKey(k);
    return ok;
}

static int w_get(void *ctx, const char *name, char *buf, size_t cap)
{
    (void)ctx;
    return sz_get(JRNW_STORE_KEY, name, buf, cap);
}

static int w_put(void *ctx, const char *name, const char *text)
{
    const JRNW *w = (const JRNW *)ctx;

    return sz_put(w, JRNW_STORE_KEY, name, text, 0);
}

static int w_flush(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;

    return flush_path(w, JRNW_STORE_KEY);
}

static int w_drop(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;
    LONG e;

    e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, JRNW_STORE_KEY);
    if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) {
        return 0;
    }
    return flush_path(w, "Software\\RdcUsb") || flush_path(w, "Software");
}

/* ---- the registry values a change of stage 1 makes ------------------------- */

static int split(const char *target, char *key, size_t cap, const char **name)
{
    const char *bar = strchr(target, '|');
    size_t n;

    if (bar == NULL || strchr(bar + 1, '|') != NULL ||
        (n = (size_t)(bar - target)) + 1 > cap) {
        return 0;
    }
    memcpy(key, target, n);
    key[n] = '\0';
    *name = bar + 1;
    return 1;
}

static int hexval(int c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

static int value_read(const char *target, char *buf, size_t cap)
{
    static BYTE b[JRNW_VALUE_MAX];
    char key[JRN_TARGET_CHARS];
    const char *name;
    DWORD type = 0;
    DWORD n = sizeof(b);
    DWORD i;
    HKEY k;
    LONG e;

    if (!split(target, key, sizeof(key), &name)) {
        return JRN_UNREADABLE;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
    if (e == ERROR_FILE_NOT_FOUND) {
        return cap >= 2 ? (strcpy(buf, "-"), JRN_PRESENT) : JRN_UNREADABLE;
    }
    if (e != ERROR_SUCCESS) {
        return JRN_UNREADABLE;
    }
    e = RegQueryValueExA(k, name, NULL, &type, b, &n);
    RegCloseKey(k);
    if (e == ERROR_FILE_NOT_FOUND) {
        return cap >= 2 ? (strcpy(buf, "-"), JRN_PRESENT) : JRN_UNREADABLE;
    }
    if (e != ERROR_SUCCESS || 20 + 2 * (size_t)n > cap) {
        return JRN_UNREADABLE;
    }
    sprintf(buf, "%lx:", (unsigned long)type);
    for (i = 0; i < n; i++) {
        sprintf(buf + strlen(buf), "%02x", (unsigned)b[i]);
    }
    return JRN_PRESENT;
}

static int value_apply(const char *target, const char *data)
{
    static BYTE b[JRNW_VALUE_MAX];
    char key[JRN_TARGET_CHARS];
    const char *name;
    const char *p;
    unsigned long type = 0;
    DWORD n = 0;
    DWORD how;
    HKEY k;
    LONG e;

    if (!split(target, key, sizeof(key), &name)) {
        return 0;
    }
    if (strcmp(data, "-") == 0) {
        e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_SET_VALUE, &k);
        if (e == ERROR_FILE_NOT_FOUND) {
            return 1;
        }
        if (e != ERROR_SUCCESS) {
            return 0;
        }
        e = RegDeleteValueA(k, name);
        RegCloseKey(k);
        return e == ERROR_SUCCESS || e == ERROR_FILE_NOT_FOUND;
    }
    for (p = data; hexval((unsigned char)*p) >= 0; p++) {
        type = type * 16 + (unsigned long)hexval((unsigned char)*p);
    }
    if (p == data || *p != ':') {
        return 0;
    }
    for (p++; p[0] != '\0'; p += 2) {
        int hi = hexval((unsigned char)p[0]);
        int lo = hexval((unsigned char)p[1]);

        if (hi < 0 || lo < 0 || n >= sizeof(b)) {
            return 0;
        }
        b[n++] = (BYTE)(hi * 16 + lo);
    }
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, key, 0, NULL, 0, KEY_SET_VALUE,
                        NULL, &k, &how) != ERROR_SUCCESS) {
        return 0;
    }
    e = RegSetValueExA(k, name, 0, (DWORD)type, b, n);
    RegCloseKey(k);
    return e == ERROR_SUCCESS;
}

static int value_durable(const JRNW *w, const char *target)
{
    char key[JRN_TARGET_CHARS];
    const char *name;
    HKEY k;
    LONG e;
    int ok;

    if (!split(target, key, sizeof(key), &name)) {
        return 0;
    }
    if (!w->Nt) {
        return RegFlushKey(HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
    if (e == ERROR_FILE_NOT_FOUND) {
        /* No key: a value deleted with no key left; its parent's hive is
         * the one written. */
        return RegFlushKey(HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
    }
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    ok = RegFlushKey(k) == ERROR_SUCCESS;
    RegCloseKey(k);
    return ok;
}

static int w_read(void *ctx, int kind, const char *target, char *buf,
                  size_t cap)
{
    const JRNW *w = (const JRNW *)ctx;

    if (kind == JRN_K_VALUE) {
        return value_read(target, buf, cap);
    }
    if (w->Dev.Read == NULL) {
        return JRN_UNREADABLE;
    }
    return w->Dev.Read(w->Dev.Ctx, kind, target, buf, cap);
}

static int w_apply(void *ctx, int kind, const char *target, const char *data)
{
    const JRNW *w = (const JRNW *)ctx;

    if (kind == JRN_K_VALUE) {
        return value_apply(target, data);
    }
    if (w->Dev.Apply == NULL) {
        return 0;
    }
    return w->Dev.Apply(w->Dev.Ctx, kind, target, data);
}

static int w_durable(void *ctx, int kind, const char *target)
{
    const JRNW *w = (const JRNW *)ctx;

    if (kind == JRN_K_VALUE) {
        return value_durable(w, target);
    }
    if (w->Dev.Durable == NULL) {
        return 0;
    }
    return w->Dev.Durable(w->Dev.Ctx, kind, target);
}

/* ---- WININIT.INI on 98 SE and ME ------------------------------------------- */

/* WININIT.INI is never truncated in place: the new text is written whole
 * as WININIT.RDT and flushed, then renamed WININIT.RDN (so an RDN is always
 * whole), the old file deleted, the RDN renamed into its place. An
 * interruption leaves an RDT that may be partial (deleted at the next
 * edit), the old file whole beside a whole RDN (the RDN deleted), or no
 * WININIT.INI and a whole RDN (renamed into place at the next edit or the
 * next look at the marker; until then the start between does not see its
 * lines, which are kept, not lost). 98 SE's and ME's MoveFile does not
 * replace a file, hence the deletion first. */
static int ini_paths(char *ini, char *rdn, char *rdt)
{
    return inst_win_path(ini, JRNW_PATH, "WININIT.INI") &&
           inst_win_path(rdn, JRNW_PATH, "WININIT.RDN") &&
           inst_win_path(rdt, JRNW_PATH, "WININIT.RDT");
}

static int ini_recover(void (*log)(const char *))
{
    char ini[JRNW_PATH];
    char rdn[JRNW_PATH];
    char rdt[JRNW_PATH];

    if (!ini_paths(ini, rdn, rdt)) {
        return 0;
    }
    if (GetFileAttributesA(rdt) != INVALID_FILE_ATTRIBUTES &&
        !DeleteFileA(rdt)) {
        return 0;
    }
    if (GetFileAttributesA(rdn) == INVALID_FILE_ATTRIBUTES) {
        return absent_error((LONG)GetLastError());
    }
    if (GetFileAttributesA(ini) != INVALID_FILE_ATTRIBUTES) {
        return DeleteFileA(rdn) != 0;
    }
    if (!absent_error((LONG)GetLastError())) {
        return 0;
    }
    w_say(log, "upgrade journal: WININIT.INI put back from WININIT.RDN", NULL);
    return MoveFileA(rdn, ini) != 0 && inst_jrnw_flush_name(ini, 0);
}

/* add 1: the NUL= line for path added; 0: taken out. */
static int ini_edit(const char *path, int add, int uas,
                    void (*log)(const char *))
{
    static char text[JRNW_INI_MAX];
    static char out[JRNW_INI_MAX];
    char ini[JRNW_PATH];
    char rdn[JRNW_PATH];
    char rdt[JRNW_PATH];
    char shortPath[JRNW_PATH];
    HANDLE h;
    DWORD n = 0;
    DWORD put = 0;
    int have = 0;
    DWORD shortLen;

    if (!ini_paths(ini, rdn, rdt) || !ini_recover(log)) {
        return 0;
    }
    shortLen = GetShortPathNameA(path, shortPath, sizeof(shortPath));
    if (shortLen == 0 || shortLen >= sizeof(shortPath)) {
        /* A file not there has no short form; the system folder's
         * paths on 98 SE and ME are 8.3 already. */
        if (strlen(path) + 1 > sizeof(shortPath)) {
            return 0;
        }
        strcpy(shortPath, path);
    }
    h = CreateFileA(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        if (!ReadFile(h, text, sizeof(text) - 1, &n, NULL) ||
            n >= sizeof(text) - 1) {
            CloseHandle(h);
            return 0;
        }
        CloseHandle(h);
        text[n] = '\0';
        have = 1;
    } else if (!absent_error((LONG)GetLastError())) {
        return 0;
    }
    if (!have && !add) {
        return 1;
    }
    if (uas ? !inst_jrn_wininit_add_uas(have ? text : NULL, shortPath, out,
                                        sizeof(out))
            : add ? !inst_jrn_wininit_add(have ? text : NULL, shortPath, out,
                                          sizeof(out))
                  : !inst_jrn_wininit_drop(text, shortPath, out, sizeof(out))) {
        return 0;
    }
    if (have && strcmp(out, text) == 0) {
        return 1;
    }
    h = CreateFileA(rdt, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    n = (DWORD)strlen(out);
    if (!WriteFile(h, out, n, &put, NULL) || put != n ||
        !FlushFileBuffers(h)) {
        CloseHandle(h);
        DeleteFileA(rdt);
        return 0;
    }
    CloseHandle(h);
    if (!MoveFileA(rdt, rdn)) {
        DeleteFileA(rdt);
        return 0;
    }
    if (!inst_jrnw_flush_name(rdn, 0)) {
        DeleteFileA(rdn);
        return 0;
    }
    if (have && !DeleteFileA(ini)) {
        DeleteFileA(rdn);
        return 0;
    }
    return MoveFileA(rdn, ini) != 0 && inst_jrnw_flush_name(ini, 0);
}

int inst_jrnw_delete_9x(const char *path, void (*log)(const char *))
{
    return ini_edit(path, 1, 0, log);
}

int inst_jrnw_delete_uas_9x(const char *path, void (*log)(const char *))
{
    return ini_edit(path, 1, 1, log);
}

/* ---- a file deleted at the next start, and that cancelled ------------------- */

#define JRNW_SESSION "SYSTEM\\CurrentControlSet\\Control\\Session Manager"

static int delete_at_start(const JRNW *w, const char *path)
{
    if (w->Nt) {
        JRNW_MOVEEX moveEx = (JRNW_MOVEEX)nt_proc("kernel32.dll",
                                                  "MoveFileExA");

        /* PendingFileRenameOperations, in SYSTEM: flushed with it. */
        return moveEx != NULL &&
               moveEx(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT) &&
               flush_path(w, JRNW_SESSION);
    }
    return ini_edit(path, 1, 0, w->Log);
}

/* A deletion of path queued by an earlier run taken out, every other
 * queued operation kept, so that a program registered again at that path
 * is not deleted at the next start. */
static int cancel_delete(const JRNW *w, const char *path)
{
    static char in[JRNW_INI_MAX];
    static char out[JRNW_INI_MAX];
    DWORD type = 0;
    DWORD n = sizeof(in) - 2;
    size_t m = 0;
    HKEY k;
    LONG e;
    int ok;

    if (!w->Nt) {
        return ini_edit(path, 0, 0, w->Log);
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, JRNW_SESSION, 0,
                      KEY_READ | KEY_SET_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    memset(in, 0, sizeof(in));
    e = RegQueryValueExA(k, "PendingFileRenameOperations", NULL, &type,
                         (BYTE *)in, &n);
    if (e == ERROR_FILE_NOT_FOUND) {
        RegCloseKey(k);
        return 1;
    }
    if (e != ERROR_SUCCESS || type != REG_MULTI_SZ ||
        !inst_jrn_pending_drop(in, (size_t)n, path, out, sizeof(out), &m)) {
        RegCloseKey(k);
        return 0;
    }
    if (m + 1 >= (size_t)n) {
        RegCloseKey(k);
        return 1;       /* nothing of ours was there */
    }
    if (m == 0) {
        ok = RegDeleteValueA(k, "PendingFileRenameOperations") ==
             ERROR_SUCCESS;
    } else {
        ok = RegSetValueExA(k, "PendingFileRenameOperations", 0, REG_MULTI_SZ,
                            (const BYTE *)out, (DWORD)m) == ERROR_SUCCESS;
    }
    ok = ok && RegFlushKey(k) == ERROR_SUCCESS;
    RegCloseKey(k);
    if (ok) {
        w_say(w->Log, "upgrade journal: a queued deletion cancelled: ", path);
    }
    return ok;
}

/* ---- the boot marker ---------------------------------------------------------- */

static const char jrnwMarkerLine[] =
    "RDC USB upgrade: deleted at the next start; queued first\r\n";
/* The line an earlier build wrote before it queued the deletion. */
static const char jrnwMarkerOld[] =
    "RDC USB upgrade: deleted at the next start\r\n";

static int w_marker(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;
    char got[sizeof(jrnwMarkerLine)];
    DWORD n = 0;
    DWORD a;
    HANDLE h;
    int whole;

    if (!w->Nt && !ini_recover(w->Log)) {
        return JRN_UNREADABLE;
    }
    a = GetFileAttributesA(w->Marker);
    if (a == INVALID_FILE_ATTRIBUTES) {
        return absent_error((LONG)GetLastError()) ? JRN_ABSENT :
                                                    JRN_UNREADABLE;
    }
    /* Its line is written only after its deletion at the start is queued:
     * a marker without it was cut before that (nothing it guards was done
     * yet) and is taken back, so that it cannot hold the journal for
     * good. */
    h = CreateFileA(w->Marker, GENERIC_READ, FILE_SHARE_READ, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return JRN_UNREADABLE;
    }
    if (!ReadFile(h, got, sizeof(got) - 1, &n, NULL)) {
        CloseHandle(h);
        return JRN_UNREADABLE;
    }
    whole = n == sizeof(jrnwMarkerLine) - 1 &&
            memcmp(got, jrnwMarkerLine, n) == 0;
    CloseHandle(h);
    if (whole) {
        return JRN_PRESENT;
    }
    if (n == sizeof(jrnwMarkerOld) - 1 &&
        memcmp(got, jrnwMarkerOld, n) == 0) {
        /* An earlier build's marker, whose deletion may never have been
         * queued: its deletion queued (again) at every reading, the file
         * left whole as it is, so that the next restart takes it away
         * whatever happened before. */
        return delete_at_start(w, w->Marker) ? JRN_PRESENT : JRN_UNREADABLE;
    }
    w_say(w->Log, "upgrade journal: a boot marker made in part taken back: ",
          w->Marker);
    return DeleteFileA(w->Marker) ? JRN_ABSENT : JRN_UNREADABLE;
}

static int w_marker_drop(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;

    return DeleteFileA(w->Marker) ||
           absent_error((LONG)GetLastError());
}

static int w_marker_make(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;
    DWORD put = 0;
    HANDLE h;
    int ok;

    /* A whole marker there already is kept as it is: made again, it would
     * be empty for a moment, and a cut then would take it back. */
    switch (w_marker(ctx)) {
    case JRN_PRESENT:
        return 1;
    case JRN_ABSENT:
        break;
    default:
        /* There and not read: never made again over it (it may guard a
         * restart still owed); the caller waits. */
        return 0;
    }
    /* Made empty, its deletion at the start queued, then its line written
     * and flushed: a marker without its line is one made in part
     * (w_marker). */
    h = CreateFileA(w->Marker, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!FlushFileBuffers(h) || !delete_at_start(w, w->Marker)) {
        CloseHandle(h);
        w_say(w->Log,
              "upgrade journal: the boot marker's deletion not queued: ",
              w->Marker);
        return 0;
    }
    ok = WriteFile(h, jrnwMarkerLine, sizeof(jrnwMarkerLine) - 1, &put,
                   NULL) &&
         put == sizeof(jrnwMarkerLine) - 1 && FlushFileBuffers(h);
    CloseHandle(h);
    return ok;
}

/* ---- the trigger --------------------------------------------------------------- */

static int w_trigger(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;
    char buf[JRNW_PATH + 32];
    SC_HANDLE scm;
    SC_HANDLE svc;
    DWORD e;

    if (!w->Nt) {
        return sz_get(JRNW_RUNSERVICES, JRNW_RUNSERVICES_VALUE, buf,
                      sizeof(buf));
    }
    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return JRN_UNREADABLE;
    }
    svc = OpenServiceA(scm, JRNW_SERVICE, SERVICE_QUERY_STATUS);
    e = GetLastError();
    if (svc != NULL) {
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    if (svc != NULL) {
        return JRN_PRESENT;
    }
    return e == ERROR_SERVICE_DOES_NOT_EXIST ? JRN_ABSENT : JRN_UNREADABLE;
}

static int same_path(const char *a, const char *b)
{
    return lstrcmpiA(a, b) == 0;
}

static int unj_queued_delete(const char *path);

static int trigger_set(const JRNW *w, int compare)
{
    char cmd[JRNW_PATH + 32];
    JRNW_CREATESVC createSvc;
    SC_HANDLE scm;
    SC_HANDLE svc;
    int ok;

    /* The program first, in the system folder, then what starts it; a
     * deletion of that path an earlier closing queued is cancelled first,
     * or the next start would delete the program its trigger names. */
    if (!cancel_delete(w, w->Seen) ||
        (!same_path(w->Start, w->Seen) && !cancel_delete(w, w->Start))) {
        w_say(w->Log, "upgrade journal: a queued deletion not cancelled: ",
              w->Start);
        return 0;
    }
    if (!same_path(w->Source, w->Start) &&
        !inst_jrnw_copy(w->Source, w->Start, 0, w->Nt)) {
        w_say(w->Log, "upgrade journal: the finishing program not copied: ",
              w->Start);
        return 0;
    }
    if (compare &&
        (unj_queued_delete(w->Seen) != UNJ_ABSENT ||
         (!same_path(w->Source, w->Start) && !inst_jrnw_flush_name(w->Start, w->Nt)) ||
         !inst_unjw_same_file(w->Source, w->Start))) {
        return 0;
    }
    if (strlen(w->Seen) + strlen(JRNW_SWITCH) + 4 > sizeof(cmd)) {
        return 0;
    }
    sprintf(cmd, "\"%s\" %s", w->Seen, JRNW_SWITCH);
    if (!w->Nt) {
        return sz_put(w, JRNW_RUNSERVICES, JRNW_RUNSERVICES_VALUE, cmd, 1);
    }
    createSvc = (JRNW_CREATESVC)nt_proc("advapi32.dll", "CreateServiceA");
    scm = createSvc != NULL
              ? OpenSCManagerA(NULL, NULL, SC_MANAGER_CREATE_SERVICE)
              : NULL;
    if (scm == NULL) {
        return 0;
    }
    svc = OpenServiceA(scm, JRNW_SERVICE, SERVICE_QUERY_STATUS);
    if (svc == NULL) {
        svc = createSvc(scm, JRNW_SERVICE, JRNW_SERVICE_SHOWN,
                             SERVICE_QUERY_STATUS, SERVICE_WIN32_OWN_PROCESS,
                             SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, cmd,
                             NULL, NULL, NULL, NULL, NULL);
    }
    ok = svc != NULL;
    if (svc != NULL) {
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return ok && flush_path(w, "SYSTEM\\CurrentControlSet\\Services\\"
                            JRNW_SERVICE);
}

static int w_trigger_set(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;

    return trigger_set(w, 0);
}

static int trigger_del(const JRNW *w, void (*removeFinNode)(void))
{
    JRNW_DELETESVC deleteSvc;
    SC_HANDLE scm;
    SC_HANDLE svc;
    HKEY k;
    LONG e;
    int ok = 1;

    if (!w->Nt) {
        e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, JRNW_RUNSERVICES, 0,
                          KEY_SET_VALUE, &k);
        if (e == ERROR_SUCCESS) {
            e = RegDeleteValueA(k, JRNW_RUNSERVICES_VALUE);
            RegCloseKey(k);
        }
        if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) {
            return 0;
        }
        ok = RegFlushKey(HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
    } else {
        deleteSvc = (JRNW_DELETESVC)nt_proc("advapi32.dll", "DeleteService");
        scm = deleteSvc != NULL
                  ? OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT)
                  : NULL;
        if (scm == NULL) {
            return 0;
        }
        svc = OpenServiceA(scm, JRNW_SERVICE, DELETE);
        if (svc != NULL) {
            /* The running finishing step's own service: deleted when it
             * stops. */
            ok = deleteSvc(svc) ||
                 GetLastError() == ERROR_SERVICE_MARKED_FOR_DELETE;
            CloseServiceHandle(svc);
        } else if (GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST &&
                   !(removeFinNode != NULL &&
                     GetLastError() == ERROR_SERVICE_MARKED_FOR_DELETE)) {
            ok = 0;
        }
        CloseServiceHandle(scm);
        ok = ok && flush_path(w, "SYSTEM\\CurrentControlSet\\Services");
    }
    /* An orphan service must still have its image until SCM retires it. */
    if (removeFinNode != NULL) {
        DWORD attrs;

        if (!ok) {
            return 0;
        }
        removeFinNode();
        attrs = GetFileAttributesA(w->Seen);
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            if (!absent_error((LONG)GetLastError())) {
                return 0;
            }
        } else if (unj_queued_delete(w->Seen) != UNJ_PRESENT &&
                   (!delete_at_start(w, w->Seen) ||
                    unj_queued_delete(w->Seen) != UNJ_PRESENT)) {
            return 0;
        }
        return 1;
    }
    /* A deletion is queued only under the path the system itself names
     * (Seen): under WOW64 this program reaches the file by an alias
     * (Sysnative) that the next start would not find; there the file is
     * deleted now or left. */
    if (ok && GetFileAttributesA(w->Start) != INVALID_FILE_ATTRIBUTES &&
        !DeleteFileA(w->Start) &&
        !(same_path(w->Start, w->Seen) && delete_at_start(w, w->Seen))) {
        /* A program left in the system folder starts nothing: said, not a
         * failure of the trigger's removal. */
        w_say(w->Log, "upgrade journal: the finishing program left: ", w->Start);
    }
    return ok;
}

static int w_trigger_del(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;

    return trigger_del(w, NULL);
}

/* ---- the result ------------------------------------------------------------------ */

static int w_result_get(void *ctx, char *buf, size_t cap)
{
    (void)ctx;
    return sz_get(JRNW_RESULT_KEY, JRNW_RESULT_VALUE, buf, cap);
}

static int w_result_put(void *ctx, const char *text)
{
    const JRNW *w = (const JRNW *)ctx;

    return sz_put(w, JRNW_RESULT_KEY, JRNW_RESULT_VALUE, text, 1);
}

static int w_result_del(void *ctx)
{
    const JRNW *w = (const JRNW *)ctx;
    LONG e;

    e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, JRNW_RESULT_KEY);
    if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) {
        return 0;
    }
    return flush_path(w, "Software\\RdcUsb") || flush_path(w, "Software");
}

static void w_log(void *ctx, const char *line)
{
    const JRNW *w = (const JRNW *)ctx;

    w_say(w->Log, line, NULL);
}

/* The marker is shared by Setup and the service on Terminal Services. */
int inst_jrnw_windows_dir(char *out, size_t cap)
{
    typedef UINT (WINAPI *GET_WINDOWS_DIR)(LPSTR, UINT);
    GET_WINDOWS_DIR shared = (GET_WINDOWS_DIR)
        nt_proc("kernel32.dll", "GetSystemWindowsDirectoryA");
    UINT n;

    if (shared == NULL) {
        DWORD version = GetVersion();

        if ((version & 0x80000000UL) == 0 && LOBYTE(LOWORD(version)) >= 5) {
            return 0;
        }
        shared = GetWindowsDirectoryA;
    }
    n = shared(out, (UINT)cap);
    if (n == 0 || n >= cap) {
        return 0;
    }
    while (n > 3 && out[n - 1] == '\\') {
        out[--n] = '\0';
    }
    return 1;
}

int inst_jrnw_init(JRNW *w, const char *installDir, const char *source,
                   void (*log)(const char *line))
{
    const char *name;
    char start[JRNW_PATH];
    char seen[JRNW_PATH];

    memset(w, 0, sizeof(*w));
    w->Nt = (GetVersion() & 0x80000000UL) == 0;
    w->Log = log;
    name = strrchr(source, '\\');
    name = name != NULL ? name + 1 : source;
    if (strlen(installDir) + strlen(JRNW_MARKER) + 2 > sizeof(w->Marker) ||
        strlen(source) + 1 > sizeof(w->Source) ||
        !inst_native_sys_dirs(start, sizeof(start), seen, sizeof(seen)) ||
        strlen(start) + strlen(name) + 2 > sizeof(w->Start) ||
        strlen(seen) + strlen(name) + 2 > sizeof(w->Seen)) {
        return 0;
    }
    sprintf(w->Marker, "%s\\%s", installDir, JRNW_MARKER);
    strcpy(w->Source, source);
    sprintf(w->Start, "%s\\%s", start, name);
    sprintf(w->Seen, "%s\\%s", seen, name);
    w->Io.Ctx = w;
    w->Io.Exists = w_exists;
    w->Io.Get = w_get;
    w->Io.Put = w_put;
    w->Io.Flush = w_flush;
    w->Io.Drop = w_drop;
    w->Io.Read = w_read;
    w->Io.Apply = w_apply;
    w->Io.Durable = w_durable;
    w->Io.Marker = w_marker;
    w->Io.MarkerMake = w_marker_make;
    w->Io.MarkerDrop = w_marker_drop;
    w->Io.Trigger = w_trigger;
    w->Io.TriggerSet = w_trigger_set;
    w->Io.TriggerDel = w_trigger_del;
    w->Io.ResultGet = w_result_get;
    w->Io.ResultPut = w_result_put;
    w->Io.ResultDel = w_result_del;
    w->Io.Log = w_log;
    return 1;
}

/* ---- single-run uninstall (section 9.13) ---------------------------------- */

#define UNJW_SERVICE_KEY "SYSTEM\\CurrentControlSet\\Services\\" JRNW_SERVICE

typedef BOOL (WINAPI *UNJW_CONFIG)(SC_HANDLE, LPQUERY_SERVICE_CONFIGA,
                                    DWORD, LPDWORD);

static int key_exists(const char *path)
{
    HKEY key;
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key);

    if (e == ERROR_SUCCESS) {
        RegCloseKey(key);
        return UNJ_PRESENT;
    }
    return absent_error(e) ? UNJ_ABSENT : UNJ_UNREADABLE;
}

int inst_unjw_upgrade(void)
{
    return key_exists(JRNW_STORE_KEY);
}

static int unj_exists(void *ctx)
{
    HKEY key;
    DWORD subkeys, values;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, UNJW_STORE_KEY, 0, KEY_READ, &key);
    if (e != ERROR_SUCCESS) {
        return absent_error(e) ? UNJ_ABSENT : UNJ_UNREADABLE;
    }
    e = RegQueryInfoKeyA(key, NULL, NULL, NULL, &subkeys, NULL, NULL,
                         &values, NULL, NULL, NULL, NULL);
    RegCloseKey(key);
    if (e != ERROR_SUCCESS) {
        return UNJ_UNREADABLE;
    }
    return subkeys == 0 && values == 0 ? UNJ_EMPTY : UNJ_PRESENT;
}

static int unj_get(void *ctx, const char *name, char *buf, size_t cap)
{
    (void)ctx;
    return sz_get(UNJW_STORE_KEY, name, buf, cap);
}

static int unj_put(void *ctx, const char *name, const char *text)
{
    const UNJW *w = (const UNJW *)ctx;

    return sz_put(&w->Fin, UNJW_STORE_KEY, name, text, 0);
}

static int unj_flush(void *ctx)
{
    const UNJW *w = (const UNJW *)ctx;

    return flush_path(&w->Fin, UNJW_STORE_KEY) && flush_path(&w->Fin, "Software");
}

static int unj_drop_key(const UNJW *w, const char *key)
{
    LONG e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, key);

    return (e == ERROR_SUCCESS || absent_error(e)) &&
           flush_path(&w->Fin, "Software") && key_exists(key) == UNJ_ABSENT;
}

static int unj_drop(void *ctx)
{
    return unj_drop_key((const UNJW *)ctx, UNJW_STORE_KEY);
}

static int unj_result_get(void *ctx, char *buf, size_t cap)
{
    (void)ctx;
    return sz_get(UNJW_RESULT_KEY, "Result", buf, cap);
}

static int unj_result_put(void *ctx, const char *text)
{
    const UNJW *w = (const UNJW *)ctx;
    char dir[UNJ_PATH];
    char echo[UNJ_PATH];

    return sz_get(UNJW_STORE_KEY, "Dir", dir, sizeof(dir)) == UNJ_PRESENT &&
           sz_put(&w->Fin, UNJW_RESULT_KEY, "Dir", dir, 0) &&
           sz_get(UNJW_RESULT_KEY, "Dir", echo, sizeof(echo)) == UNJ_PRESENT &&
           strcmp(dir, echo) == 0 &&
           sz_put(&w->Fin, UNJW_RESULT_KEY, "Result", text, 0);
}

static int unj_result_del(void *ctx)
{
    return unj_drop_key((const UNJW *)ctx, UNJW_RESULT_KEY);
}

int inst_unjw_last_dir(char *dir, size_t cap)
{
    return sz_get(UNJW_RESULT_KEY, "Dir", dir, cap);
}

int inst_unjw_command(char *command, size_t cap)
{
    return sz_get(INST_ARP_KEY, "UninstallString", command, cap);
}

static int unj_comment_put(void *ctx, const char *text)
{
    const UNJW *w = (const UNJW *)ctx;
    HKEY key;
    char echo[128];
    LONG e;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_ARP_KEY, 0, KEY_SET_VALUE, &key);
    if (e != ERROR_SUCCESS) {
        return absent_error(e);
    }
    e = RegSetValueExA(key, "Comments", 0, REG_SZ, (const BYTE *)text,
                       (DWORD)strlen(text) + 1);
    RegCloseKey(key);
    return e == ERROR_SUCCESS && flush_path(&w->Fin, INST_ARP_KEY) &&
           sz_get(INST_ARP_KEY, "Comments", echo, sizeof(echo)) == UNJ_PRESENT &&
           strcmp(echo, text) == 0;
}

static int unj_comment_clear(void *ctx)
{
    const UNJW *w = (const UNJW *)ctx;
    char echo[128];
    HKEY key;
    LONG e;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_ARP_KEY, 0, KEY_SET_VALUE, &key);
    if (e != ERROR_SUCCESS) {
        return absent_error(e);
    }
    e = RegDeleteValueA(key, "Comments");
    RegCloseKey(key);
    return (e == ERROR_SUCCESS || absent_error(e)) && flush_path(&w->Fin, INST_ARP_KEY) &&
           sz_get(INST_ARP_KEY, "Comments", echo, sizeof(echo)) == UNJ_ABSENT;
}

static int unj_marker(void *ctx, const char *id)
{
    const UNJW *w = (const UNJW *)ctx;
    char text[UNJ_ID];
    DWORD got;
    HANDLE h = CreateFileA(w->Fin.Marker, GENERIC_READ, FILE_SHARE_READ,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    int ok;

    if (h == INVALID_HANDLE_VALUE) {
        return absent_error((LONG)GetLastError()) ? UNJ_ABSENT : UNJ_UNREADABLE;
    }
    ok = ReadFile(h, text, sizeof(text), &got, NULL);
    CloseHandle(h);
    if (!ok) {
        return UNJ_UNREADABLE;
    }
    return got == strlen(id) && memcmp(text, id, got) == 0
               ? UNJ_PRESENT : UNJ_FOREIGN;
}

static int unj_marker_drop(void *ctx)
{
    UNJW *w = (UNJW *)ctx;

    return cancel_delete(&w->Fin, w->Fin.Marker) &&
           unj_queued_delete(w->Fin.Marker) == UNJ_ABSENT &&
           w_marker_drop(&w->Fin) &&
           unj_marker(ctx, "") == UNJ_ABSENT;
}

static int unj_queued_delete(const char *path)
{
    static char in[JRNW_INI_MAX];
    static char out[JRNW_INI_MAX];
    DWORD n = sizeof(in) - 2;
    DWORD type;
    HKEY key;
    size_t used;
    LONG e;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, JRNW_SESSION, 0, KEY_QUERY_VALUE,
                      &key) != ERROR_SUCCESS) {
        return UNJ_UNREADABLE;
    }
    memset(in, 0, sizeof(in));
    e = RegQueryValueExA(key, "PendingFileRenameOperations", NULL, &type,
                         (BYTE *)in, &n);
    RegCloseKey(key);
    if (absent_error(e)) {
        return UNJ_ABSENT;
    }
    if (e != ERROR_SUCCESS || type != REG_MULTI_SZ ||
        !inst_jrn_pending_drop(in, n, path, out, sizeof(out), &used)) {
        return UNJ_UNREADABLE;
    }
    return used + 1 < n ? UNJ_PRESENT : UNJ_ABSENT;
}

static int unj_marker_make(void *ctx, const char *id)
{
    UNJW *w = (UNJW *)ctx;
    HANDLE h;
    DWORD put;
    DWORD len = (DWORD)strlen(id);
    int ok;

    if (!unj_marker_drop(ctx)) {
        return 0;
    }
    h = CreateFileA(w->Fin.Marker, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = WriteFile(h, id, len, &put, NULL) && put == len && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok && delete_at_start(&w->Fin, w->Fin.Marker) &&
        unj_queued_delete(w->Fin.Marker) == UNJ_PRESENT) {
        return 1;
    }
    /* This attempt created the file. Remove it even if the queue is unreadable. */
    w_marker_drop(&w->Fin);
    return 0;
}

static int unj_config(const UNJW *w)
{
    union {
        QUERY_SERVICE_CONFIGA Align;
        char Bytes[1024];
    } config;
    char command[JRNW_PATH + 32];
    UNJW_CONFIG query = (UNJW_CONFIG)nt_proc("advapi32.dll", "QueryServiceConfigA");
    SC_HANDLE scm;
    SC_HANDLE svc;
    DWORD n;
    DWORD e;
    int ok;

    if (query == NULL) {
        return UNJ_UNREADABLE;
    }
    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return UNJ_UNREADABLE;
    }
    svc = OpenServiceA(scm, JRNW_SERVICE, SERVICE_QUERY_CONFIG);
    e = GetLastError();
    if (svc == NULL) {
        CloseServiceHandle(scm);
        return e == ERROR_SERVICE_DOES_NOT_EXIST ||
               e == ERROR_SERVICE_MARKED_FOR_DELETE ? UNJ_ABSENT : UNJ_UNREADABLE;
    }
    sprintf(command, "\"%s\" %s", w->Fin.Seen, JRNW_SWITCH);
    ok = query(svc, &config.Align, sizeof(config), &n) &&
         config.Align.dwServiceType == SERVICE_WIN32_OWN_PROCESS &&
         config.Align.dwStartType == SERVICE_AUTO_START &&
         same_path(config.Align.lpServiceStartName, "LocalSystem") &&
         same_path(config.Align.lpBinaryPathName, command);
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return ok ? UNJ_PRESENT : UNJ_FOREIGN;
}

static int unj_trigger(void *ctx, const char *id)
{
    const UNJW *w = (const UNJW *)ctx;
    char stored[UNJ_ID];
    int config = unj_config(w);
    int r;

    if (config != UNJ_PRESENT) {
        return config;
    }
    r = sz_get(UNJW_SERVICE_KEY, "UninstallId", stored, sizeof(stored));
    if (r == UNJ_ABSENT) {
        return UNJ_NO_ID;
    }
    if (r != UNJ_PRESENT || !inst_unjw_same_file(w->Fin.Source, w->Fin.Start)) {
        return UNJ_UNREADABLE;
    }
    return strcmp(stored, id) == 0 ? UNJ_PRESENT : UNJ_FOREIGN;
}

static int unj_trigger_set(void *ctx, const char *id)
{
    const UNJW *w = (const UNJW *)ctx;
    int config = unj_config(w);

    return config >= UNJ_ABSENT && trigger_set(&w->Fin, 1) &&
           sz_put(&w->Fin, UNJW_SERVICE_KEY, "UninstallId", id, 1);
}

static int unj_trigger_del(void *ctx)
{
    const UNJW *w = (const UNJW *)ctx;

    return unj_config(w) >= UNJ_ABSENT && trigger_del(&w->Fin, w->RemoveFinNode);
}

/* With both journals absent, only retire a service with uninstall identity.
 * Setup can also retire an older orphan whose image has already gone. */
int inst_unjw_retire(UNJW *w)
{
    char id[UNJ_ID];
    int r = sz_get(UNJW_SERVICE_KEY, "UninstallId", id, sizeof(id));

    if (r == UNJ_ABSENT) {
        if (unj_config(w) == UNJ_ABSENT) {
            inst_unj_remove_fin_node();
        }
        return UNJ_ABSENT;
    }
    return r == UNJ_PRESENT && id[0] && unj_trigger_del(w) ?
           UNJ_PRESENT : UNJ_UNREADABLE;
}

static void unj_log_line(void *ctx, const char *line)
{
    const UNJW *w = (const UNJW *)ctx;

    w_say(w->Fin.Log, line, NULL);
}

int inst_unjw_service_running(void)
{
    SC_HANDLE scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    SC_HANDLE svc;
    SERVICE_STATUS status;
    int running = 0;

    if (scm != NULL) {
        svc = OpenServiceA(scm, JRNW_SERVICE, SERVICE_QUERY_STATUS);
        if (svc != NULL) {
            running = QueryServiceStatus(svc, &status) &&
                      (status.dwCurrentState == SERVICE_RUNNING ||
                       status.dwCurrentState == SERVICE_START_PENDING);
            CloseServiceHandle(svc);
        }
        CloseServiceHandle(scm);
    }
    return running;
}

void inst_unjw_fin_node_mode(UNJW *w, int service, void (*wait_remove)(void))
{
    w->RemoveFinNode = service ? wait_remove : inst_unj_remove_fin_node;
}

void inst_unjw_fin_dispatch_done(int waited, int code)
{
    /* SCM can create the node as the service stops. If the run gave up,
     * the next start will create it again for the retry. */
    if (waited || code != 0) {
        inst_unj_remove_fin_node();
    }
}

int inst_unjw_init(UNJW *w, const char *source, void (*log)(const char *))
{
    char win[JRNW_PATH];
    size_t n;

    if (!inst_jrnw_windows_dir(win, sizeof(win)) ||
        !inst_jrnw_init(&w->Fin, win, source, log)) {
        return 0;
    }
    n = strlen(win);
    if (n + sizeof(UNJW_MARKER) + 1 > sizeof(w->Fin.Marker)) {
        return 0;
    }
    sprintf(w->Fin.Marker, "%s%s%s", win, win[n - 1] == '\\' ? "" : "\\",
            UNJW_MARKER);
    memset(&w->Io, 0, sizeof(w->Io));
    w->Io.Ctx = w;
    w->RemoveFinNode = inst_unj_remove_fin_node;
    w->Io.Exists = unj_exists;
    w->Io.Get = unj_get;
    w->Io.Put = unj_put;
    w->Io.Flush = unj_flush;
    w->Io.Drop = unj_drop;
    w->Io.MarkerMake = unj_marker_make;
    w->Io.MarkerDrop = unj_marker_drop;
    w->Io.Marker = unj_marker;
    w->Io.TriggerSet = unj_trigger_set;
    w->Io.TriggerDel = unj_trigger_del;
    w->Io.Trigger = unj_trigger;
    w->Io.ResultGet = unj_result_get;
    w->Io.ResultPut = unj_result_put;
    w->Io.ResultDel = unj_result_del;
    w->Io.CommentPut = unj_comment_put;
    w->Io.CommentClear = unj_comment_clear;
    w->Io.Log = unj_log_line;
    return 1;
}
