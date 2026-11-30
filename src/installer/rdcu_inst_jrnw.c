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

static JRNW *jrnw;

static void w_say(const char *a, const char *b)
{
    char line[600];

    if (jrnw == NULL || jrnw->Log == NULL) {
        return;
    }
    if (strlen(a) + (b != NULL ? strlen(b) : 0) + 1 > sizeof(line)) {
        b = "(too long for the log)";
    }
    strcpy(line, a);
    if (b != NULL) {
        strcat(line, b);
    }
    jrnw->Log(line);
}

static int absent_error(LONG e)
{
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

/* RegFlushKey on k (NT) or on HKEY_LOCAL_MACHINE (98 SE and ME). */
static int flush_key(HKEY k)
{
    return RegFlushKey(jrnw->Nt ? k : HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
}

static int flush_path(const char *path)
{
    HKEY k;
    int ok;

    if (!jrnw->Nt) {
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

static int sz_put(const char *key, const char *name, const char *text,
                  int flush)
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
        ok = flush_key(k);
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
    (void)ctx;
    return sz_put(JRNW_STORE_KEY, name, text, 0);
}

static int w_flush(void *ctx)
{
    (void)ctx;
    return flush_path(JRNW_STORE_KEY);
}

static int w_drop(void *ctx)
{
    LONG e;

    (void)ctx;
    e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, JRNW_STORE_KEY);
    if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) {
        return 0;
    }
    return flush_path("Software\\RdcUsb") || flush_path("Software");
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

static int value_durable(const char *target)
{
    char key[JRN_TARGET_CHARS];
    const char *name;
    HKEY k;
    LONG e;
    int ok;

    if (!split(target, key, sizeof(key), &name)) {
        return 0;
    }
    if (!jrnw->Nt) {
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
    (void)ctx;
    if (kind == JRN_K_VALUE) {
        return value_read(target, buf, cap);
    }
    if (jrnw->Dev.Read == NULL) {
        return JRN_UNREADABLE;
    }
    return jrnw->Dev.Read(jrnw->Dev.Ctx, kind, target, buf, cap);
}

static int w_apply(void *ctx, int kind, const char *target, const char *data)
{
    (void)ctx;
    if (kind == JRN_K_VALUE) {
        return value_apply(target, data);
    }
    if (jrnw->Dev.Apply == NULL) {
        return 0;
    }
    return jrnw->Dev.Apply(jrnw->Dev.Ctx, kind, target, data);
}

static int w_durable(void *ctx, int kind, const char *target)
{
    (void)ctx;
    if (kind == JRN_K_VALUE) {
        return value_durable(target);
    }
    if (jrnw->Dev.Durable == NULL) {
        return 0;
    }
    return jrnw->Dev.Durable(jrnw->Dev.Ctx, kind, target);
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

static int ini_recover(void)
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
    w_say("upgrade journal: WININIT.INI put back from WININIT.RDN", NULL);
    return MoveFileA(rdn, ini) != 0;
}

/* add 1: the NUL= line for path added; 0: taken out. */
static int ini_edit(const char *path, int add, int uas)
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

    if (!ini_paths(ini, rdn, rdt) || !ini_recover()) {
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
    if (have && !DeleteFileA(ini)) {
        DeleteFileA(rdn);
        return 0;
    }
    return MoveFileA(rdn, ini) != 0;
}

int inst_jrnw_delete_9x(const char *path)
{
    return ini_edit(path, 1, 0);
}

int inst_jrnw_delete_uas_9x(const char *path)
{
    return ini_edit(path, 1, 1);
}

/* ---- a file deleted at the next start, and that cancelled ------------------- */

#define JRNW_SESSION "SYSTEM\\CurrentControlSet\\Control\\Session Manager"

static int delete_at_start(const char *path)
{
    if (jrnw->Nt) {
        JRNW_MOVEEX moveEx = (JRNW_MOVEEX)nt_proc("kernel32.dll",
                                                  "MoveFileExA");

        /* PendingFileRenameOperations, in SYSTEM: flushed with it. */
        return moveEx != NULL &&
               moveEx(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT) &&
               flush_path(JRNW_SESSION);
    }
    return ini_edit(path, 1, 0);
}

/* A deletion of path queued by an earlier run taken out, every other
 * queued operation kept, so that a program registered again at that path
 * is not deleted at the next start. */
static int cancel_delete(const char *path)
{
    static char in[JRNW_INI_MAX];
    static char out[JRNW_INI_MAX];
    DWORD type = 0;
    DWORD n = sizeof(in) - 2;
    size_t m = 0;
    HKEY k;
    LONG e;
    int ok;

    if (!jrnw->Nt) {
        return ini_edit(path, 0, 0);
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
        w_say("upgrade journal: a queued deletion cancelled: ", path);
    }
    return ok;
}

/* ---- the boot marker ---------------------------------------------------------- */

static int w_marker(void *ctx)
{
    DWORD a;

    (void)ctx;
    if (!jrnw->Nt && !ini_recover()) {
        return JRN_UNREADABLE;
    }
    a = GetFileAttributesA(jrnw->Marker);
    if (a != INVALID_FILE_ATTRIBUTES) {
        return JRN_PRESENT;
    }
    return absent_error((LONG)GetLastError()) ? JRN_ABSENT : JRN_UNREADABLE;
}

static int w_marker_drop(void *ctx)
{
    (void)ctx;
    return DeleteFileA(jrnw->Marker) ||
           absent_error((LONG)GetLastError());
}

static int w_marker_make(void *ctx)
{
    static const char line[] = "RDC USB upgrade: deleted at the next start\r\n";
    DWORD put = 0;
    HANDLE h;
    int ok;

    (void)ctx;
    h = CreateFileA(jrnw->Marker, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = WriteFile(h, line, sizeof(line) - 1, &put, NULL) &&
         put == sizeof(line) - 1 && FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || !delete_at_start(jrnw->Marker)) {
        w_say("upgrade journal: the boot marker's deletion not queued: ",
              jrnw->Marker);
        return 0;
    }
    return 1;
}

/* ---- the trigger --------------------------------------------------------------- */

static int w_trigger(void *ctx)
{
    char buf[JRNW_PATH + 32];
    SC_HANDLE scm;
    SC_HANDLE svc;
    DWORD e;

    (void)ctx;
    if (!jrnw->Nt) {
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

static int w_trigger_set(void *ctx)
{
    char cmd[JRNW_PATH + 32];
    JRNW_CREATESVC createSvc;
    SC_HANDLE scm;
    SC_HANDLE svc;
    int ok;

    (void)ctx;
    /* The program first, in the system folder, then what starts it; a
     * deletion of that path an earlier closing queued is cancelled first,
     * or the next start would delete the program its trigger names. */
    if (!cancel_delete(jrnw->Seen) ||
        (!same_path(jrnw->Start, jrnw->Seen) && !cancel_delete(jrnw->Start))) {
        w_say("upgrade journal: a queued deletion not cancelled: ",
              jrnw->Start);
        return 0;
    }
    if (!same_path(jrnw->Source, jrnw->Start) &&
        !CopyFileA(jrnw->Source, jrnw->Start, FALSE)) {
        w_say("upgrade journal: the finishing program not copied: ",
              jrnw->Start);
        return 0;
    }
    if (strlen(jrnw->Seen) + strlen(JRNW_SWITCH) + 4 > sizeof(cmd)) {
        return 0;
    }
    sprintf(cmd, "\"%s\" %s", jrnw->Seen, JRNW_SWITCH);
    if (!jrnw->Nt) {
        return sz_put(JRNW_RUNSERVICES, JRNW_RUNSERVICES_VALUE, cmd, 1);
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
    return ok && flush_path("SYSTEM\\CurrentControlSet\\Services\\"
                            JRNW_SERVICE);
}

static int w_trigger_del(void *ctx)
{
    JRNW_DELETESVC deleteSvc;
    SC_HANDLE scm;
    SC_HANDLE svc;
    HKEY k;
    LONG e;
    int ok = 1;

    (void)ctx;
    if (!jrnw->Nt) {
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
        } else if (GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST) {
            ok = 0;
        }
        CloseServiceHandle(scm);
        ok = ok && flush_path("SYSTEM\\CurrentControlSet\\Services");
    }
    /* A deletion is queued only under the path the system itself names
     * (Seen): under WOW64 this program reaches the file by an alias
     * (Sysnative) that the next start would not find; there the file is
     * deleted now or left. */
    if (ok && GetFileAttributesA(jrnw->Start) != INVALID_FILE_ATTRIBUTES &&
        !DeleteFileA(jrnw->Start) &&
        !(same_path(jrnw->Start, jrnw->Seen) && delete_at_start(jrnw->Seen))) {
        /* A program left in the system folder starts nothing: said, not a
         * failure of the trigger's removal. */
        w_say("upgrade journal: the finishing program left: ", jrnw->Start);
    }
    return ok;
}

/* ---- the result ------------------------------------------------------------------ */

static int w_result_get(void *ctx, char *buf, size_t cap)
{
    (void)ctx;
    return sz_get(JRNW_RESULT_KEY, JRNW_RESULT_VALUE, buf, cap);
}

static int w_result_put(void *ctx, const char *text)
{
    (void)ctx;
    return sz_put(JRNW_RESULT_KEY, JRNW_RESULT_VALUE, text, 1);
}

static int w_result_del(void *ctx)
{
    LONG e;

    (void)ctx;
    e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, JRNW_RESULT_KEY);
    if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) {
        return 0;
    }
    return flush_path("Software\\RdcUsb") || flush_path("Software");
}

static void w_log(void *ctx, const char *line)
{
    (void)ctx;
    w_say(line, NULL);
}

int inst_jrnw_init(JRNW *w, const char *installDir, const char *source,
                   void (*log)(const char *line))
{
    const char *name;
    char start[JRNW_PATH];
    char seen[JRNW_PATH];

    memset(w, 0, sizeof(*w));
    jrnw = w;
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
