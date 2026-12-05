/* rdcu_inst_upgw.c - the upgrade from xHCI98, its first stage: the system
 * reads and writes that need nothing of the engine (design record 0056;
 * rdcu_inst_upgw.h). Every read answers present, absent
 * (ERROR_FILE_NOT_FOUND, or for a file ERROR_PATH_NOT_FOUND too) or
 * unreadable. The routines Windows NT alone has, and those of version.dll
 * and srclient.dll, are looked up at run time, as the engine looks up its
 * own. */

#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "rdcu_inst_regstr.h"

#include "rdcu_inst_upgw.h"
#include "rdcu_inst_core.h"
#include "rdcu_inst_safew.h"
#include "rdcu_inst_stk.h"

#define UPGW_PATH       MAX_PATH
#define UPGW_VALUE_MAX  4096
#define UPGW_NAME_MAX   256
#define UPGW_INF_MAX    262144UL

/* A name the key reader takes fits the changed-settings list's entry
 * (rdcu_inst_upg.h, UPG_SET_NAME): the build fails if one outgrows it. */
typedef char upgw_name_fits_set[(UPG_SET_NAME >= UPGW_NAME_MAX) ? 1 : -1];
#define UPGW_TEXT_MAX   65536UL

#define UPGW_SVC_ROOT   "SYSTEM\\CurrentControlSet\\Services\\"
#define UPGW_ARP_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\xhci98"
#define UPGW_DIR_KEY    "Software\\xhci98"
#define UPGW_PENDING_KEY \
    "SYSTEM\\CurrentControlSet\\Control\\Session Manager"

static void say(void (*log)(const char *line), const char *a, const char *b)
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

static int absent(LONG e)
{
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

/* A text value read whole: 1 present, 0 absent, -1 unreadable. */
static int sz_value(const char *key, const char *name, char *buf,
                    DWORD cap)
{
    DWORD type = 0;
    DWORD n = cap;
    HKEY k;
    LONG e;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        return absent(e) ? 0 : -1;
    }
    e = RegQueryValueExA(k, name, NULL, &type, (BYTE *)buf, &n);
    RegCloseKey(k);
    if (absent(e)) {
        return 0;
    }
    if (e != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) ||
        !inst_reg_terminate(buf, n, cap)) {
        return -1;
    }
    return 1;
}

/* ---- the release ------------------------------------------------------------------ */

typedef DWORD (WINAPI *UPGW_VERSIZE)(LPCSTR, LPDWORD);
typedef BOOL (WINAPI *UPGW_VERINFO)(LPCSTR, DWORD, DWORD, LPVOID);
typedef BOOL (WINAPI *UPGW_VERQUERY)(LPCVOID, LPCSTR, LPVOID *, PUINT);

/* A file's version (its version resource's fixed part): X98_PRESENT with
 * v, X98_ABSENT (no file), X98_UNREADABLE (a file whose version does not
 * read). */
static int file_version(const char *path, unsigned long v[4])
{
    static HMODULE ver;
    static UPGW_VERSIZE size;
    static UPGW_VERINFO info;
    static UPGW_VERQUERY query;
    VS_FIXEDFILEINFO *fi = NULL;
    UINT n = 0;
    DWORD h = 0;
    DWORD bytes;
    BYTE *b;
    int r = X98_UNREADABLE;

    if (GetFileAttributesA(path) == 0xFFFFFFFFUL) {
        return absent((LONG)GetLastError()) ? X98_ABSENT : X98_UNREADABLE;
    }
    if (ver == NULL) {
        ver = inst_sys_load("version.dll");
        if (ver != NULL) {
            size = (UPGW_VERSIZE)GetProcAddress(ver,
                                                "GetFileVersionInfoSizeA");
            info = (UPGW_VERINFO)GetProcAddress(ver, "GetFileVersionInfoA");
            query = (UPGW_VERQUERY)GetProcAddress(ver, "VerQueryValueA");
        }
    }
    if (size == NULL || info == NULL || query == NULL) {
        return X98_UNREADABLE;
    }
    bytes = size(path, &h);
    if (bytes == 0 || bytes > 1048576UL) {
        return X98_UNREADABLE;
    }
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, bytes);
    if (b == NULL) {
        return X98_UNREADABLE;
    }
    if (info(path, 0, bytes, b) && query(b, "\\", (LPVOID *)&fi, &n) &&
        fi != NULL && n >= sizeof(VS_FIXEDFILEINFO) &&
        fi->dwSignature == 0xFEEF04BDUL) {
        v[0] = HIWORD(fi->dwFileVersionMS);
        v[1] = LOWORD(fi->dwFileVersionMS);
        v[2] = HIWORD(fi->dwFileVersionLS);
        v[3] = LOWORD(fi->dwFileVersionLS);
        r = X98_PRESENT;
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}

/* An ImagePath made a full path: \SystemRoot\ and a path relative to the
 * Windows folder (System32\...) under it; \??\ taken off. */
static int image_path(const char *image, char *out, size_t cap)
{
    char win[UPGW_PATH];
    const char *p = image;

    if (!inst_win_path(win, sizeof(win), "")) {
        return 0;
    }
    /* inst_win_path gives "<windir>\"; keep the folder alone. */
    if (strlen(win) > 0 && win[strlen(win) - 1] == '\\') {
        win[strlen(win) - 1] = '\0';
    }
    if (_strnicmp(p, "\\??\\", 4) == 0) {
        p += 4;
    }
    if (_strnicmp(p, "\\SystemRoot\\", 12) == 0) {
        p += 12;
    } else if (p[0] != '\0' && p[1] == ':') {
        if (strlen(p) + 1 > cap) {
            return 0;
        }
        strcpy(out, p);
        return 1;
    } else if (p[0] == '\\') {
        return 0;
    }
    if (strlen(win) + strlen(p) + 2 > cap) {
        return 0;
    }
    sprintf(out, "%s\\%s", win, p);
    return 1;
}

static int add_file(X98_REL *rel, const char *path,
                    void (*log)(const char *line))
{
    unsigned long v[4];
    char line[UPGW_PATH + 64];
    int r = file_version(path, v);

    if (r == X98_PRESENT) {
        sprintf(line, "upgrade: %s is %lu.%lu.%lu.%lu", path, v[0], v[1],
                v[2], v[3]);
        say(log, line, NULL);
        inst_x98_release_add(rel, X98_PRESENT, v);
    } else if (r == X98_UNREADABLE) {
        say(log, "upgrade: the version of this file was not read: ", path);
        inst_x98_release_add(rel, X98_UNREADABLE, v);
    }
    return r;
}

void inst_upgw_release(X98_REL *rel, int nt, const char *const *images9x,
                       unsigned n9x, void (*log)(const char *line))
{
    char img[UPGW_PATH];
    char path[UPGW_PATH];
    char dir[UPGW_PATH];
    char text[64];
    char text2[UPGW_PATH];
    unsigned long v[4];
    DWORD n;
    int found = 0;
    unsigned i;
    int r;

    memset(v, 0, sizeof(v));
    memset(rel, 0, sizeof(*rel));
    if (nt) {
        /* The image as bound: an ImagePath that does not read, or does not
         * make a path, is a release not read, never a default's. */
        r = sz_value(UPGW_SVC_ROOT "xhci98", "ImagePath", text2, sizeof(text2));
        if (r == 0) {
            strcpy(text2, "System32\\Drivers\\xhci98.sys");
        }
        if (r >= 0) {
            n = ExpandEnvironmentStringsA(text2, img, sizeof(img));
            /* A variable Windows does not know is left as it was: a path
             * still holding a '%' was not expanded whole. */
            if (n == 0 || n > sizeof(img) || strchr(img, '%') != NULL) {
                r = -1;
            }
        }
        if (r < 0 || !image_path(img, path, sizeof(path))) {
            say(log, "upgrade: the USB driver's image path was not read",
                NULL);
            inst_x98_release_add(rel, X98_UNREADABLE, v);
            found = 1;
        } else if (add_file(rel, path, log) != X98_ABSENT) {
            found = 1;
        }
    } else {
        for (i = 0; i < n9x; i++) {
            if (images9x[i][0] == '\0' || strchr(images9x[i], '\\') != NULL ||
                strlen(images9x[i]) + 20 >= sizeof(img)) {
                say(log, "upgrade: a controller's NTMPDriver was not read",
                    NULL);
                inst_x98_release_add(rel, X98_UNREADABLE, v);
                found = 1;
                continue;
            }
            sprintf(img, "System32\\Drivers\\%s", images9x[i]);
            if (!image_path(img, path, sizeof(path))) {
                inst_x98_release_add(rel, X98_UNREADABLE, v);
                found = 1;
            } else if (add_file(rel, path, log) != X98_ABSENT) {
                found = 1;
            }
        }
    }
    if (!found && image_path("System32\\Drivers\\xhcicm.sys", path,
                             sizeof(path)) &&
        add_file(rel, path, log) != X98_ABSENT) {
        found = 1;
    }
    if (!found && sz_value(UPGW_DIR_KEY, "InstallDir", dir, sizeof(dir)) > 0 &&
        strlen(dir) + 16 < sizeof(path)) {
        sprintf(path, "%s\\XHCITR.EXE", dir);
        if (add_file(rel, path, log) == X98_ABSENT) {
            sprintf(path, "%s\\XHCITR64.EXE", dir);
            add_file(rel, path, log);
        }
    }
    if (sz_value(UPGW_ARP_KEY, "DisplayVersion", text, sizeof(text)) > 0 &&
        inst_x98_version_text(text, v)) {
        say(log, "upgrade: the uninstall entry's version is ", text);
        inst_x98_release_add(rel, X98_PRESENT, v);
    }
    if (rel->Mixed) {
        say(log, "upgrade: the versions read differ (mixed)", NULL);
    }
}

/* ---- a restart owed ---------------------------------------------------------------- */

static int restart_nt(const char *name, void (*log)(const char *line))
{
    static BYTE b[UPGW_TEXT_MAX];
    DWORD type = 0;
    DWORD n = sizeof(b) - 2;
    const char *p;
    HKEY k;
    LONG e;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, UPGW_PENDING_KEY, 0, KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        return absent(e) ? 0 : -1;
    }
    e = RegQueryValueExA(k, name, NULL, &type, b, &n);
    RegCloseKey(k);
    if (absent(e)) {
        return 0;
    }
    if (e != ERROR_SUCCESS || type != REG_MULTI_SZ) {
        return -1;
    }
    b[n] = '\0';
    b[n + 1] = '\0';
    /* Each source and each target, a string after each NUL: an empty
     * target is a deletion, a target beginning '!' a replacement. */
    for (p = (const char *)b; p < (const char *)b + n; p++) {
        if ((p == (const char *)b || p[-1] == '\0') && *p != '\0' &&
            inst_x98_is_file(p[0] == '!' ? p + 1 : p)) {
            say(log, "upgrade: a restart is owed for ", p);
            return 1;
        }
    }
    return 0;
}

static int restart_9x(void (*log)(const char *line))
{
    static char t[UPGW_TEXT_MAX];
    char path[UPGW_PATH];
    char line[1024];
    const char *p;
    HANDLE h;
    DWORD got = 0;
    int in = 0;

    if (!inst_win_path(path, sizeof(path), "WININIT.INI")) {
        return -1;
    }
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return absent((LONG)GetLastError()) ? 0 : -1;
    }
    if (!ReadFile(h, t, sizeof(t) - 1, &got, NULL) || got >= sizeof(t) - 1) {
        CloseHandle(h);
        return -1;
    }
    CloseHandle(h);
    t[got] = '\0';
    for (p = t; *p != '\0';) {
        const char *e = p;
        size_t n;
        char *eq;

        while (*e != '\0' && *e != '\r' && *e != '\n') {
            e++;
        }
        n = (size_t)(e - p);
        if (n >= sizeof(line)) {
            n = sizeof(line) - 1;
        }
        memcpy(line, p, n);
        line[n] = '\0';
        while (*e == '\r' || *e == '\n') {
            e++;
        }
        p = e;
        if (line[0] == '[') {
            in = _strnicmp(line, "[rename]", 8) == 0;
            continue;
        }
        if (!in) {
            continue;
        }
        eq = strchr(line, '=');
        if (eq == NULL) {
            continue;
        }
        *eq = '\0';
        if (inst_x98_is_file(line) || inst_x98_is_file(eq + 1)) {
            say(log, "upgrade: WININIT.INI owes a restart for ", eq + 1);
            return 1;
        }
    }
    return 0;
}

int inst_upgw_restart_owed(int nt, void (*log)(const char *line))
{
    char key[UPGW_PATH];
    unsigned i;
    int r;
    int any = 0;

    if (!nt) {
        return restart_9x(log);
    }
    r = restart_nt("PendingFileRenameOperations", log);
    if (r != 0) {
        return r;
    }
    r = restart_nt("PendingFileRenameOperations2", log);
    if (r != 0) {
        return r;
    }
    for (i = 0; inst_x98_service_at(i) != NULL; i++) {
        DWORD v = 0;
        DWORD n = sizeof(v);
        DWORD type = 0;
        HKEY k;
        LONG e;

        sprintf(key, "%s%s", UPGW_SVC_ROOT, inst_x98_service_at(i));
        e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
        if (absent(e)) {
            continue;
        }
        if (e != ERROR_SUCCESS) {
            return -1;
        }
        e = RegQueryValueExA(k, "DeleteFlag", NULL, &type, (BYTE *)&v, &n);
        RegCloseKey(k);
        if (absent(e)) {
            continue;
        }
        if (e != ERROR_SUCCESS || type != REG_DWORD) {
            return -1;
        }
        if (v != 0) {
            say(log, "upgrade: a service is marked for deletion: ",
                inst_x98_service_at(i));
            any = 1;
        }
    }
    return any;
}

/* ---- the restore point -------------------------------------------------------------- */

/* SRRestorePtAPI.h's structures, which that header packs to one byte
 * (#pragma pack(1)): RESTOREPOINTINFOA and STATEMGRSTATUS. */
#pragma pack(push, 1)
typedef struct UPGW_RPINFO {
    DWORD dwEventType;
    DWORD dwRestorePtType;
    __int64 llSequenceNumber;
    CHAR szDescription[64];
} UPGW_RPINFO;

typedef struct UPGW_SMSTATUS {
    DWORD nStatus;
    __int64 llSequenceNumber;
} UPGW_SMSTATUS;
#pragma pack(pop)

typedef BOOL (WINAPI *UPGW_SRSET)(UPGW_RPINFO *, UPGW_SMSTATUS *);

#define UPGW_BEGIN_SYSTEM_CHANGE    100
#define UPGW_END_SYSTEM_CHANGE      101
#define UPGW_DEVICE_DRIVER_INSTALL  10

void inst_upgw_restore_point(int nt, unsigned long major,
                             unsigned long minor, void (*log)(const char *line))
{
    UPGW_RPINFO rp;
    UPGW_SMSTATUS status;
    UPGW_SRSET set;
    HMODULE m;
    char line[96];

    /* ME (4.90) and XP (5.1) and later: 2000 and 98 SE have no System
     * Restore. */
    if ((!nt && !(major == 4 && minor == 90)) ||
        (nt && (major < 5 || (major == 5 && minor == 0)))) {
        return;
    }
    m = inst_sys_load("srclient.dll");
    set = m != NULL ? (UPGW_SRSET)GetProcAddress(m, "SRSetRestorePointA")
                    : NULL;
    if (set == NULL) {
        say(log, "upgrade: no restore point: System Restore's routine is "
                 "not there", NULL);
        if (m != NULL) {
            FreeLibrary(m);
        }
        return;
    }
    memset(&rp, 0, sizeof(rp));
    memset(&status, 0, sizeof(status));
    rp.dwEventType = UPGW_BEGIN_SYSTEM_CHANGE;
    rp.dwRestorePtType = UPGW_DEVICE_DRIVER_INSTALL;
    strcpy(rp.szDescription, "RDC USB upgrade from xHCI98");
    if (!set(&rp, &status)) {
        sprintf(line, "upgrade: no restore point (status %lu)",
                (unsigned long)status.nStatus);
        say(log, line, NULL);
        FreeLibrary(m);
        return;
    }
    /* Ended at once, with the sequence number the begin gave. */
    rp.dwEventType = UPGW_END_SYSTEM_CHANGE;
    rp.llSequenceNumber = status.llSequenceNumber;
    rp.szDescription[0] = '\0';
    memset(&status, 0, sizeof(status));
    say(log, set(&rp, &status) ? "upgrade: a restore point made"
                              : "upgrade: a restore point begun, not ended",
        NULL);
    FreeLibrary(m);
}

/* ---- xHCI98's Tree ---------------------------------------------------------------------- */

typedef HWND (WINAPI *UPGW_FINDWINDOW)(LPCSTR, LPCSTR);
typedef BOOL (WINAPI *UPGW_POSTMESSAGE)(HWND, UINT, WPARAM, LPARAM);

void inst_upgw_tree_close(int nt, unsigned long major,
                          void (*log)(const char *line))
{
    UPGW_FINDWINDOW findWindow = NULL;
    UPGW_POSTMESSAGE postMessage = NULL;
    HMODULE user32;
    HANDLE ev;
    HWND w;
    int asked = 0;

    /* xHCI98's names (its inst_core.h, INST_TRAY_QUIT_NT, _9X and
     * INST_TRAY_CLASS). */
    ev = OpenEventA(EVENT_MODIFY_STATE, FALSE,
                    inst_obj_name("Global\\Xhci98TrQuit", nt, major));
    if (ev != NULL) {
        SetEvent(ev);
        CloseHandle(ev);
        asked = 1;
    }
    user32 = inst_sys_load("user32.dll");
    if (user32 != NULL) {
        findWindow = (UPGW_FINDWINDOW)GetProcAddress(user32, "FindWindowA");
        postMessage = (UPGW_POSTMESSAGE)GetProcAddress(user32,
                                                       "PostMessageA");
        if (findWindow != NULL && postMessage != NULL) {
            w = findWindow("Xhci98TrTray", NULL);
            if (w != NULL) {
                postMessage(w, WM_CLOSE, 0, 0);
                asked = 1;
            }
        }
        FreeLibrary(user32);
    }
    say(log, asked ? "upgrade: xHCI98's Tree asked to quit"
                   : "upgrade: xHCI98's Tree is not running", NULL);
}

/* ---- the rollback material -------------------------------------------------------------- */

typedef struct UPGW_MAT {
    int (*File)(void *ctx, const char *path);
    void *Ctx;
    int Nt;
    int State;          /* 1 so far complete, 0 a file missing, -1 unread */
    void (*Log)(const char *line);
} UPGW_MAT;

static int dir_of(int nt, int dirid, char *out, size_t cap)
{
    switch (dirid) {
    case UPG_DIRID_WINDIR:
        return inst_win_path(out, cap, "");
    case UPG_DIRID_SYSTEM:
        return inst_sys_path(out, cap, "");
    case UPG_DIRID_DRIVERS:
        return nt ? inst_sys_path(out, cap, "drivers\\")
                  : inst_win_path(out, cap, "SYSTEM\\IOSUBSYS\\");
    case UPG_DIRID_INF:
        return inst_win_path(out, cap, "INF\\");
    default:
        return 0;
    }
}

static void mat_file(void *arg, int dirid, const char *rel)
{
    UPGW_MAT *m = (UPGW_MAT *)arg;
    char dir[UPGW_PATH];
    char path[UPGW_PATH];
    HANDLE h;

    if (m->State < 0) {
        return;
    }
    if (!dir_of(m->Nt, dirid, dir, sizeof(dir)) ||
        strlen(dir) + strlen(rel) + 2 > sizeof(path)) {
        m->State = -1;
        return;
    }
    strcpy(path, dir);
    if (path[0] != '\0' && path[strlen(path) - 1] != '\\') {
        strcat(path, "\\");
    }
    strcat(path, rel);
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        if (absent((LONG)GetLastError())) {
            say(m->Log, "upgrade: rollback material missing: ", path);
            if (m->State > 0) {
                m->State = 0;
            }
        } else {
            say(m->Log, "upgrade: rollback material not read: ", path);
            m->State = -1;
        }
        return;
    }
    CloseHandle(h);
    if (m->File != NULL && !m->File(m->Ctx, path)) {
        m->State = 0;
    }
}

/* The INF read whole and narrowed: 1 read, 0 absent, -1 not read. */
static int read_inf(const char *path, char **text)
{
    HANDLE h;
    DWORD size;
    DWORD got = 0;
    char *b;

    *text = NULL;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return absent((LONG)GetLastError()) ? 0 : -1;
    }
    size = GetFileSize(h, NULL);
    if (size == 0xFFFFFFFFUL || size > UPGW_INF_MAX) {
        CloseHandle(h);
        return -1;
    }
    b = (char *)HeapAlloc(GetProcessHeap(), 0, size + 2);
    if (b == NULL) {
        CloseHandle(h);
        return -1;
    }
    if (!ReadFile(h, b, size, &got, NULL) || got != size) {
        CloseHandle(h);
        HeapFree(GetProcessHeap(), 0, b);
        return -1;
    }
    CloseHandle(h);
    inst_stk_inf_narrow(b, got, (size_t)size + 2);
    *text = b;
    return 1;
}

int inst_upgw_inf_text(const char *infName, int nt, char **text)
{
    char path[UPGW_PATH];
    char sec[UPGW_PATH];
    int r;

    if (text == NULL) {
        return -1;
    }
    *text = NULL;
    if (infName == NULL || infName[0] == '\0' ||
        strchr(infName, '\\') != NULL || strlen(infName) + 12 > sizeof(path)) {
        return 0;
    }
    sprintf(sec, "INF\\%s", infName);
    if (!inst_win_path(path, sizeof(path), sec)) {
        return -1;
    }
    r = read_inf(path, text);
    if (r == 0 && !nt) {
        sprintf(sec, "INF\\OTHER\\%s", infName);
        if (!inst_win_path(path, sizeof(path), sec)) {
            return -1;
        }
        r = read_inf(path, text);
    }
    return r;
}

void inst_upgw_inf_free(char *text)
{
    if (text != NULL) {
        HeapFree(GetProcessHeap(), 0, text);
    }
}

int inst_upgw_material_ex(const char *infName, const char *section,
                          const char *sectionExt, int nt,
                          void (*log)(const char *line),
                          int (*file)(void *ctx, const char *path), void *ctx)
{
    char path[UPGW_PATH];
    char sec[UPGW_PATH];
    char *text = NULL;
    UPGW_MAT m;
    int r;

    if (infName == NULL || infName[0] == '\0' || section == NULL ||
        section[0] == '\0' || strchr(infName, '\\') != NULL ||
        strlen(infName) + 12 > sizeof(path)) {
        say(log, "upgrade: rollback material: no INF or section recorded",
            NULL);
        return 0;
    }
    sprintf(sec, "INF\\%s", infName);
    if (!inst_win_path(path, sizeof(path), sec)) {
        return -1;
    }
    r = read_inf(path, &text);
    if (r == 0 && !nt) {
        sprintf(sec, "INF\\OTHER\\%s", infName);
        if (!inst_win_path(path, sizeof(path), sec)) {
            return -1;
        }
        r = read_inf(path, &text);
    }
    if (r <= 0) {
        say(log, r == 0 ? "upgrade: rollback material: the INF is missing: "
                        : "upgrade: rollback material: the INF not read: ",
            infName);
        return r;
    }
    m.File = file;
    m.Ctx = ctx;
    m.Nt = nt;
    m.State = 1;
    m.Log = log;
    r = 0;
    if (sectionExt != NULL && sectionExt[0] != '\0' &&
        strlen(section) + strlen(sectionExt) + 1 <= sizeof(sec)) {
        sprintf(sec, "%s%s", section, sectionExt);
        r = inst_upg_inf_files(text, sec, mat_file, &m);
    }
    if (r == 0) {
        r = inst_upg_inf_files(text, section, mat_file, &m);
    }
    HeapFree(GetProcessHeap(), 0, text);
    if (r == 0) {
        say(log, "upgrade: rollback material: the section is missing: ",
            section);
        return 0;
    }
    if (r < 0) {
        say(log, "upgrade: rollback material: the INF's files not read: ",
            infName);
        return -1;
    }
    return m.State;
}

int inst_upgw_material(const char *infName, const char *section,
                       const char *sectionExt, int nt,
                       void (*log)(const char *line))
{
    return inst_upgw_material_ex(infName, section, sectionExt, nt, log,
                                 NULL, NULL);
}

/* ---- a whole key -------------------------------------------------------------------------- */

int inst_upgw_key_read(const char *key, char *buf, size_t cap)
{
    static BYTE data[UPGW_VALUE_MAX];
    char name[UPGW_NAME_MAX];
    DWORD i;
    HKEY k;
    LONG e;

    if (cap < 2) {
        return JRN_UNREADABLE;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
    if (absent(e)) {
        strcpy(buf, "-");
        return JRN_PRESENT;
    }
    if (e != ERROR_SUCCESS) {
        return JRN_UNREADABLE;
    }
    buf[0] = '\0';
    for (i = 0;; i++) {
        DWORD nl = sizeof(name);
        DWORD dl = sizeof(data);
        DWORD type = 0;

        e = RegEnumValueA(k, i, name, &nl, NULL, &type, data, &dl);
        if (e == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (e != ERROR_SUCCESS || nl >= sizeof(name) ||
            !inst_upg_copy_add(buf, cap, name, (unsigned long)type, data,
                               (size_t)dl)) {
            RegCloseKey(k);
            return JRN_UNREADABLE;
        }
    }
    RegCloseKey(k);
    return inst_upg_copy_sort(buf) ? JRN_PRESENT : JRN_UNREADABLE;
}

static const char *kpKey;

static int kp_read(void *ctx, char *buf, size_t cap)
{
    (void)ctx;
    return inst_upgw_key_read(kpKey, buf, cap);
}

static int hexv(int c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

static int kp_set(void *ctx, const char *name, unsigned long type,
                  const char *hex)
{
    static BYTE data[UPGW_VALUE_MAX];
    DWORD n = 0;
    HKEY k;
    LONG e;

    (void)ctx;
    for (; hex[0] != '\0'; hex += 2) {
        int hi = hexv((unsigned char)hex[0]);
        int lo = hexv((unsigned char)hex[1]);

        if (hi < 0 || lo < 0 || n >= sizeof(data)) {
            return 0;
        }
        data[n++] = (BYTE)(hi * 16 + lo);
    }
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, kpKey, 0, NULL, 0, KEY_SET_VALUE,
                        NULL, &k, NULL) != ERROR_SUCCESS) {
        return 0;
    }
    e = RegSetValueExA(k, name, 0, (DWORD)type, data, n);
    RegCloseKey(k);
    return e == ERROR_SUCCESS;
}

static int kp_del(void *ctx, const char *name)
{
    HKEY k;
    LONG e;

    (void)ctx;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, kpKey, 0, KEY_SET_VALUE, &k);
    if (absent(e)) {
        return 1;
    }
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    e = RegDeleteValueA(k, name);
    RegCloseKey(k);
    return e == ERROR_SUCCESS || absent(e);
}

int inst_upgw_key_apply(const char *key, const char *data)
{
    UPG_KEYIO io;
    DWORD subkeys = 0;
    HKEY k;
    LONG e;

    if (strcmp(data, "-") == 0) {
        e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
        if (absent(e)) {
            return 1;
        }
        if (e != ERROR_SUCCESS) {
            return 0;
        }
        e = RegQueryInfoKeyA(k, NULL, NULL, NULL, &subkeys, NULL, NULL, NULL,
                             NULL, NULL, NULL, NULL);
        RegCloseKey(k);
        /* 98 SE's RegDeleteKeyA would take the subkeys with it. */
        if (e != ERROR_SUCCESS || subkeys != 0) {
            return 0;
        }
        e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, key);
        return e == ERROR_SUCCESS || absent(e);
    }
    kpKey = key;
    io.Ctx = NULL;
    io.Read = kp_read;
    io.Set = kp_set;
    io.Del = kp_del;
    /* A key made where it is gone, so that its values can be read. */
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, key, 0, NULL, 0, KEY_READ, NULL,
                        &k, NULL) != ERROR_SUCCESS) {
        return 0;
    }
    RegCloseKey(k);
    return inst_upg_key_put(&io, data);
}

int inst_upgw_key_durable(const char *key, int nt)
{
    char parent[UPGW_PATH];
    char *slash;
    HKEY k;
    LONG e;
    int ok;

    if (!nt) {
        return RegFlushKey(HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k);
    if (absent(e) && strlen(key) < sizeof(parent)) {
        /* The key deleted: its parent's hive is the one written. */
        strcpy(parent, key);
        slash = strrchr(parent, '\\');
        if (slash == NULL) {
            return RegFlushKey(HKEY_LOCAL_MACHINE) == ERROR_SUCCESS;
        }
        *slash = '\0';
        e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, parent, 0, KEY_READ, &k);
    }
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    ok = RegFlushKey(k) == ERROR_SUCCESS;
    RegCloseKey(k);
    return ok;
}

int inst_upgw_key_copy(const char *prefix, const char *key, char *buf,
                       size_t cap)
{
    size_t n = strlen(prefix);

    if (n + 2 > cap) {
        return JRN_UNREADABLE;
    }
    strcpy(buf, prefix);
    if (inst_upgw_key_read(key, buf + n, cap - n) != JRN_PRESENT) {
        return JRN_UNREADABLE;
    }
    if (strcmp(buf + n, "-") == 0) {
        return JRN_ABSENT;
    }
    return JRN_PRESENT;
}

int inst_upgw_x98_dir(char *buf, size_t cap)
{
    return cap > 1 && sz_value(UPGW_DIR_KEY, "InstallDir", buf,
                               (DWORD)cap) > 0 && buf[0] != '\0';
}

/* ---- the table's services running ------------------------------------------------------ */

typedef SC_HANDLE (WINAPI *UPGW_OPENSCM)(LPCSTR, LPCSTR, DWORD);
typedef SC_HANDLE (WINAPI *UPGW_OPENSVC)(SC_HANDLE, LPCSTR, DWORD);
typedef BOOL (WINAPI *UPGW_QUERYSVC)(SC_HANDLE, LPSERVICE_STATUS);
typedef BOOL (WINAPI *UPGW_CLOSESVC)(SC_HANDLE);

int inst_upgw_service_running(int nt, int uasOnly)
{
    UPGW_OPENSCM openScm;
    UPGW_OPENSVC openSvc;
    UPGW_QUERYSVC query;
    UPGW_CLOSESVC closeSvc;
    SERVICE_STATUS st;
    SC_HANDLE scm;
    SC_HANDLE s;
    HMODULE adv;
    unsigned i;
    int r = 0;

    if (!nt) {
        return 0;
    }
    adv = inst_sys_load("advapi32.dll");
    if (adv == NULL) {
        return -1;
    }
    openScm = (UPGW_OPENSCM)GetProcAddress(adv, "OpenSCManagerA");
    openSvc = (UPGW_OPENSVC)GetProcAddress(adv, "OpenServiceA");
    query = (UPGW_QUERYSVC)GetProcAddress(adv, "QueryServiceStatus");
    closeSvc = (UPGW_CLOSESVC)GetProcAddress(adv, "CloseServiceHandle");
    if (openScm == NULL || openSvc == NULL || query == NULL ||
        closeSvc == NULL) {
        FreeLibrary(adv);
        return -1;
    }
    scm = openScm(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        FreeLibrary(adv);
        return -1;
    }
    for (i = 0; inst_x98_service_at(i) != NULL && r == 0; i++) {
        const char *name = inst_x98_service_at(i);

        if ((strcmp(name, UPG_UAS_THEIRS) == 0) != uasOnly) {
            continue;
        }
        s = openSvc(scm, name, SERVICE_QUERY_STATUS);
        if (s == NULL) {
            if (GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST) {
                r = -1;
            }
            continue;
        }
        if (!query(s, &st)) {
            r = -1;
        } else if (st.dwCurrentState != SERVICE_STOPPED) {
            r = 1;
        }
        closeSvc(s);
    }
    closeSvc(scm);
    FreeLibrary(adv);
    return r;
}

/* ---- the mark service stopped (record 0056, section 8, step 4) ----------------------- */

typedef BOOL (WINAPI *UPGW_CTLSVC)(SC_HANDLE, DWORD, LPSERVICE_STATUS);

int inst_upgw_service_stop(const char *name, void (*log)(const char *line))
{
    UPGW_OPENSCM openScm;
    UPGW_OPENSVC openSvc;
    UPGW_QUERYSVC query;
    UPGW_CTLSVC control;
    UPGW_CLOSESVC closeSvc;
    SERVICE_STATUS st;
    SC_HANDLE scm;
    SC_HANDLE s;
    HMODULE adv;
    int t;
    int r = 0;

    adv = inst_sys_load("advapi32.dll");
    if (adv == NULL) {
        return 0;
    }
    openScm = (UPGW_OPENSCM)GetProcAddress(adv, "OpenSCManagerA");
    openSvc = (UPGW_OPENSVC)GetProcAddress(adv, "OpenServiceA");
    query = (UPGW_QUERYSVC)GetProcAddress(adv, "QueryServiceStatus");
    control = (UPGW_CTLSVC)GetProcAddress(adv, "ControlService");
    closeSvc = (UPGW_CLOSESVC)GetProcAddress(adv, "CloseServiceHandle");
    if (openScm == NULL || openSvc == NULL || query == NULL ||
        control == NULL || closeSvc == NULL) {
        FreeLibrary(adv);
        return 0;
    }
    scm = openScm(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        FreeLibrary(adv);
        return 0;
    }
    s = openSvc(scm, name, SERVICE_QUERY_STATUS | SERVICE_STOP);
    if (s == NULL) {
        r = GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST;
    } else {
        /* Asked to stop, then read every half second for 30 s; a service
         * already stopped answers the control with an error and reads
         * stopped. */
        if (query(s, &st) && st.dwCurrentState != SERVICE_STOPPED) {
            (void)control(s, SERVICE_CONTROL_STOP, &st);
        }
        for (t = 0; t < 60; t++) {
            if (!query(s, &st)) {
                break;
            }
            if (st.dwCurrentState == SERVICE_STOPPED) {
                r = 1;
                break;
            }
            Sleep(500);
        }
        closeSvc(s);
    }
    closeSvc(scm);
    FreeLibrary(adv);
    if (log != NULL) {
        log(r ? "upgrade: the mark service stopped, or not there"
              : "upgrade: the mark service did not stop, or was not read");
    }
    return r;
}

/* ---- the rollback's read-back at the recorded version (record 0056,
 * section 7.2) ---------------------------------------------------------------- */

int inst_upgw_inf_version(const char *infName, int nt, char *out, size_t cap)
{
    char path[UPGW_PATH];
    char sec[UPGW_PATH];
    char *text = NULL;
    int r;

    if (infName == NULL || infName[0] == '\0' ||
        strchr(infName, '\\') != NULL ||
        strlen(infName) + 12 > sizeof(path)) {
        return -1;
    }
    sprintf(sec, "INF\\%s", infName);
    if (!inst_win_path(path, sizeof(path), sec)) {
        return -1;
    }
    r = read_inf(path, &text);
    if (r == 0 && !nt) {
        sprintf(sec, "INF\\OTHER\\%s", infName);
        if (!inst_win_path(path, sizeof(path), sec)) {
            return -1;
        }
        r = read_inf(path, &text);
    }
    if (r <= 0) {
        return -1;
    }
    r = inst_upg_inf_version(text, out, cap);
    HeapFree(GetProcessHeap(), 0, text);
    return r;
}
