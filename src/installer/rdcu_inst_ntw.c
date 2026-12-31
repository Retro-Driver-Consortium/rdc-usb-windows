/* rdcu_inst_ntw.c - the install on Windows NT 3.1 to 4.0 under rdc-winwdm,
 * its reads and writes (design record 0057, section 6 and step 4; roadmap
 * tasks 19.2 and 25.7; questions 1193 and 1318 to 1322).
 *
 * Reached from the engine where design record 0054's check found
 * rdc-winwdm's WDMHOST.SYS on NT 3.1 to 4.0. Before any change: the run's
 * guard, the package folder nt3-4\ and its INFs, the boxes
 * (design record 0002, section 8.8), Services\<NAME> of each driver
 * (question 1321) and usbd.sys (design record 0024, sections 8 and 9). The
 * plan is said; /list stops there, the window says the console installs
 * here (question 1320). Then the images to System32\drivers (to a
 * temporary name, then renamed), usbd.sys where the system has none, each
 * hosted driver's key Services\WDMHOST\Drivers\<NAME> in the form HOSTCTL
 * install /inf writes it (question 1318), read back, the INFs and the
 * install's record in the install folder (question 1322), and the restart
 * where the host runs or starts with the system. The uninstall takes away
 * what the record names. The rules are rdcu_inst_nt.c's.
 *
 * This file is this project's own, outside the arrival plan. Imports only
 * what RDCUINST.EXE, RDCUWIZ.EXE and RDCUSCR.EXE already import
 * (scripts\imports); VERSION.DLL is loaded at run time, as the engine
 * loads it. */

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_regstr.h"

#include "rdcu_inst_eng.h"
#include "rdcu_inst_stk.h"
#include "rdcu_inst_una.h"
#include "rdcu_inst_wwdm.h"
#include "rdcu_inst_nt.h"
#include "rdcu_inst_ntw.h"

static const NTW_FRONT *fr;
static HANDLE ntwGuard;

/* The record in memory, forward: the run carries the earlier install's
 * record forward and saves it before the drivers' keys are rebuilt, so a
 * stop midway is taken up by the next run. */
#define NTW_REC_CAP 16384
static char recText[NTW_REC_CAP];
static char recPath[MAX_PATH + 1];
static int rec_save(void);
static int set_delete_one(const char *name);

static void say(const char *fmt, ...)
{
    char buf[4096];
    va_list ap;

    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    fr->Out(buf);
}

static void reject(const char *fmt, ...)
{
    char buf[4096];
    va_list ap;

    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    (fr->Refuse != NULL ? fr->Refuse : fr->Out)(buf);
}

static void logl(const char *fmt, ...)
{
    char buf[2048];
    va_list ap;

    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    fr->Log(buf);
}

static int absent_err(LONG e)
{
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

static int join(char *out, size_t cap, const char *a, const char *b)
{
    size_t n = strlen(a);
    int slash = n > 0 && a[n - 1] != '\\';

    if (n + (slash ? 1 : 0) + strlen(b) >= cap) {
        out[0] = '\0';
        return 0;
    }
    if (out != a) {
        strcpy(out, a);
    }
    if (slash) {
        strcat(out, "\\");
    }
    strcat(out, b);
    return 1;
}

/* ======================================================================== */
/* Reads                                                                     */
/* ======================================================================== */

static int scm_state(const char *name)
{
    SC_HANDLE m;
    SC_HANDLE s;
    SERVICE_STATUS st;
    DWORD e;
    int r;

    m = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
    if (m == NULL) {
        logl("ntinst: OpenSCManager failed, error %lu\n",
             (unsigned long)GetLastError());
        return NTI_SCM_UNREAD;
    }
    s = OpenServiceA(m, name, SERVICE_QUERY_STATUS);
    if (s == NULL) {
        e = GetLastError();
        CloseServiceHandle(m);
        logl("ntinst: OpenService %s: error %lu\n", name, (unsigned long)e);
        return e == ERROR_SERVICE_DOES_NOT_EXIST ? NTI_SCM_ABSENT
                                                 : NTI_SCM_UNREAD;
    }
    memset(&st, 0, sizeof(st));
    if (!QueryServiceStatus(s, &st)) {
        r = NTI_SCM_UNREAD;
    } else {
        if (st.dwCurrentState == SERVICE_RUNNING) {
            r = NTI_SCM_RUNNING;
        } else {
            r = st.dwCurrentState == SERVICE_STOPPED ? NTI_SCM_STOPPED
                                                     : NTI_SCM_ACTIVE;
        }
    }
    logl("ntinst: service %s: state %lu (%d)\n", name,
         (unsigned long)st.dwCurrentState, r);
    CloseServiceHandle(s);
    CloseServiceHandle(m);
    return r;
}

/* A key's presence and its Start value. */
static void key_start(const char *path, int *key, int *start,
                      unsigned long *type, unsigned long *value)
{
    HKEY k;
    LONG e;
    DWORD t = 0;
    DWORD v = 0;
    DWORD n = sizeof(v);

    *start = NTI_ABSENT;
    *type = 0;
    *value = 0;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        *key = absent_err(e) ? NTI_ABSENT : NTI_UNREAD;
        return;
    }
    *key = NTI_PRESENT;
    e = RegQueryValueExA(k, "Start", NULL, &t, (LPBYTE)&v, &n);
    if (absent_err(e)) {
        *start = NTI_ABSENT;
    } else if (e != ERROR_SUCCESS) {
        *start = NTI_UNREAD;
    } else {
        *start = NTI_PRESENT;
        *type = (unsigned long)t;
        *value = (t == REG_DWORD && n == 4) ? (unsigned long)v : 0UL;
        if (t == REG_DWORD && n != 4) {
            *start = NTI_UNREAD;
        }
    }
    RegCloseKey(k);
}

static int key_there(const char *path)
{
    HKEY k;
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k);

    if (e == ERROR_SUCCESS) {
        RegCloseKey(k);
        return NTI_PRESENT;
    }
    return absent_err(e) ? NTI_ABSENT : NTI_UNREAD;
}

static int file_state(const char *path)
{
    DWORD a = GetFileAttributesA(path);

    if (a != 0xFFFFFFFFUL) {
        return (a & FILE_ATTRIBUTE_DIRECTORY) ? NTI_UNREAD : NTI_PRESENT;
    }
    return absent_err((LONG)GetLastError()) ? NTI_ABSENT : NTI_UNREAD;
}

/* A whole file into a buffer of its own (free it); NULL not read. */
static unsigned char *file_read(const char *path, unsigned long *size)
{
    HANDLE h;
    DWORD n;
    DWORD got = 0;
    unsigned char *b;

    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return NULL;
    }
    n = GetFileSize(h, NULL);
    if (n == 0xFFFFFFFFUL || n > 64UL * 1024UL * 1024UL) {
        CloseHandle(h);
        return NULL;
    }
    b = (unsigned char *)malloc(n + 1);
    if (b == NULL) {
        CloseHandle(h);
        return NULL;
    }
    if (n > 0 && (!ReadFile(h, b, n, &got, NULL) || got != n)) {
        free(b);
        CloseHandle(h);
        return NULL;
    }
    CloseHandle(h);
    b[n] = 0;
    *size = (unsigned long)n;
    return b;
}

/* A file's size and SHA-256: 1 read. */
static int file_hash(const char *path, unsigned long *size, char *sha65)
{
    unsigned char *b = file_read(path, size);

    if (b == NULL) {
        return 0;
    }
    inst_sha256(b, (size_t)*size, sha65);
    free(b);
    return 1;
}

/* ---- the version resource (VERSION.DLL at run time) ---------------------- */

typedef DWORD (WINAPI *PFN_GFVIS)(LPSTR, LPDWORD);
typedef BOOL (WINAPI *PFN_GFVI)(LPSTR, DWORD, DWORD, LPVOID);
typedef BOOL (WINAPI *PFN_VQV)(const LPVOID, LPSTR, LPVOID *, PUINT);

typedef struct _NTW_VER {
    int Read;
    unsigned long V[4];
    char Company[96];
    char Internal[64];
    char Original[64];
    int HaveStrings;
} NTW_VER;

static void ver_read(const char *path, NTW_VER *out)
{
    HMODULE m = LoadLibraryA("version.dll");
    PFN_GFVIS gs;
    PFN_GFVI gi;
    PFN_VQV vq;
    DWORD h = 0;
    DWORD n;
    void *b;
    VS_FIXEDFILEINFO *ff = NULL;
    UINT len = 0;
    WORD *tr = NULL;
    char q[80];
    static const char *const names[3] = {
        "CompanyName", "InternalName", "OriginalFilename"
    };
    char *dst[3];
    size_t cap[3];
    int i;
    int got = 0;

    memset(out, 0, sizeof(*out));
    dst[0] = out->Company;
    cap[0] = sizeof(out->Company);
    dst[1] = out->Internal;
    cap[1] = sizeof(out->Internal);
    dst[2] = out->Original;
    cap[2] = sizeof(out->Original);
    if (m == NULL) {
        return;
    }
    gs = (PFN_GFVIS)GetProcAddress(m, "GetFileVersionInfoSizeA");
    gi = (PFN_GFVI)GetProcAddress(m, "GetFileVersionInfoA");
    vq = (PFN_VQV)GetProcAddress(m, "VerQueryValueA");
    if (gs == NULL || gi == NULL || vq == NULL) {
        FreeLibrary(m);
        return;
    }
    n = gs((LPSTR)path, &h);
    if (n == 0 || n > 65536UL) {
        FreeLibrary(m);
        return;
    }
    b = malloc(n);
    if (b == NULL || !gi((LPSTR)path, 0, n, b)) {
        free(b);
        FreeLibrary(m);
        return;
    }
    if (vq(b, "\\", (LPVOID *)&ff, &len) && ff != NULL &&
        len >= sizeof(VS_FIXEDFILEINFO)) {
        out->V[0] = (unsigned long)(ff->dwFileVersionMS >> 16);
        out->V[1] = (unsigned long)(ff->dwFileVersionMS & 0xFFFFUL);
        out->V[2] = (unsigned long)(ff->dwFileVersionLS >> 16);
        out->V[3] = (unsigned long)(ff->dwFileVersionLS & 0xFFFFUL);
        out->Read = 1;
    }
    len = 0;
    if (!vq(b, "\\VarFileInfo\\Translation", (LPVOID *)&tr, &len) ||
        tr == NULL || len < 4) {
        tr = NULL;
    }
    for (i = 0; i < 3; i++) {
        char *s = NULL;
        len = 0;
        _snprintf(q, sizeof(q) - 1, "\\StringFileInfo\\%04x%04x\\%s",
                  tr != NULL ? (unsigned)tr[0] : 0x0409U,
                  tr != NULL ? (unsigned)tr[1] : 0x04B0U, names[i]);
        q[sizeof(q) - 1] = '\0';
        if (vq(b, q, (LPVOID *)&s, &len) && s != NULL && len > 0 &&
            strlen(s) < cap[i]) {
            strcpy(dst[i], s);
            got++;
        }
    }
    out->HaveStrings = got == 3;
    free(b);
    FreeLibrary(m);
}

static int ver_ours(const NTW_VER *v, const char *internal,
                    const char *original)
{
    if (!v->HaveStrings) {
        return 0;
    }
    return inst_nt_is_ours(v->Company, v->Internal, v->Original, internal,
                           original);
}

/* ======================================================================== */
/* Writes                                                                    */
/* ======================================================================== */

/* A key and everything below it. 1 gone (or never there). */
static int key_delete_tree(HKEY parent, const char *sub)
{
    HKEY k;
    LONG e;
    char name[256];
    DWORD n;

    e = RegOpenKeyExA(parent, sub, 0, KEY_ALL_ACCESS, &k);
    if (absent_err(e)) {
        return 1;
    }
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    for (;;) {
        n = sizeof(name);
        e = RegEnumKeyExA(k, 0, name, &n, NULL, NULL, NULL, NULL);
        if (e == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (e != ERROR_SUCCESS || !key_delete_tree(k, name)) {
            RegCloseKey(k);
            return 0;
        }
    }
    RegCloseKey(k);
    e = RegDeleteKeyA(parent, sub);
    return e == ERROR_SUCCESS || absent_err(e);
}

static int key_make(HKEY parent, const char *sub, HKEY *out)
{
    DWORD how = 0;

    return RegCreateKeyExA(parent, sub, 0, NULL, REG_OPTION_NON_VOLATILE,
                           KEY_ALL_ACCESS, NULL, out, &how) == ERROR_SUCCESS;
}

/* One id's key, HOSTCTL's importId: the section's entries, Function, Class
 * and ClassGuid. */
static int write_id(const NTI_DRV *d, const NTI_HWID *id)
{
    char path[NTI_PATH];
    const NTI_SECT *s = &d->Sects[id->Sect];
    HKEY h;
    HKEY sub;
    int i;
    int ok = 1;

    if (!inst_nt_addreg_key(d->Name, id->Id, path, sizeof(path)) ||
        !key_make(HKEY_LOCAL_MACHINE, path, &h)) {
        return 0;
    }
    for (i = s->First; i < s->First + s->Count; i++) {
        const NTI_VAL *v = &d->Vals[i];
        if (!key_make(h, v->Key, &sub)) {
            ok = 0;
            continue;
        }
        if (v->KeyOnly) {
            /* the key alone */
        } else if (v->Delete) {
            (void)RegDeleteValueA(sub, v->Name);
        } else if (RegSetValueExA(sub, v->Name, 0, (DWORD)v->Type,
                                  (const BYTE *)v->Data,
                                  (DWORD)v->Size) != ERROR_SUCCESS) {
            ok = 0;
        }
        RegCloseKey(sub);
    }
    if (s->Function >= 0) {
        DWORD f = (DWORD)s->Function;
        if (RegSetValueExA(h, "Function", 0, REG_DWORD, (const BYTE *)&f,
                           4) != ERROR_SUCCESS) {
            ok = 0;
        }
    } else {
        (void)RegDeleteValueA(h, "Function");
    }
    if (d->Class[0] != '\0') {
        if (RegSetValueExA(h, "Class", 0, REG_SZ, (const BYTE *)d->Class,
                           (DWORD)strlen(d->Class) + 1) != ERROR_SUCCESS) {
            ok = 0;
        }
    } else {
        (void)RegDeleteValueA(h, "Class");
    }
    if (d->ClassGuid[0] != '\0') {
        if (RegSetValueExA(h, "ClassGuid", 0, REG_SZ,
                           (const BYTE *)d->ClassGuid,
                           (DWORD)strlen(d->ClassGuid) + 1) != ERROR_SUCCESS) {
            ok = 0;
        }
    } else {
        (void)RegDeleteValueA(h, "ClassGuid");
    }
    RegCloseKey(h);
    return ok;
}

/* A value read back equal to what was written. */
static int read_back(HKEY k, const char *name, DWORD type, const void *data,
                     DWORD size)
{
    unsigned char b[8192];
    DWORD t = 0;
    DWORD n = sizeof(b);

    if (size > sizeof(b) ||
        RegQueryValueExA(k, name, NULL, &t, b, &n) != ERROR_SUCCESS) {
        return 0;
    }
    return t == type && n == size && memcmp(b, data, size) == 0;
}

/* The driver's key: its AddReg tree made anew (an id no box keeps now has
 * no key left), ImagePath and HardwareIds, no Start; each id's key; the
 * two values read back. The machine-wide /set values live in Services\RdcUsb,
 * which this does not touch, so they survive an update; the run re-applies
 * the recorded ones after the keys (task 19.4). */
static int audio_def_name(const char *name)
{
    return inst_eq(name, "rdcuaud") || inst_eq(name, "rdcumidi");
}

static int write_driver(NTW_RUN *r, const NTI_DRV *d)
{
    char path[NTI_PATH];
    char image[NTI_PATH];
    char *ids;
    size_t idSize;
    HKEY k;
    int i;
    int ok = 1;

    ids = (char *)malloc(NTI_IDS * NTI_ID + 2);
    if (ids == NULL) {
        return 0;
    }
    idSize = inst_nt_hwids(d, ids, NTI_IDS * NTI_ID + 2);
    if (idSize == 0 || !inst_nt_drv_key(d->Name, path, sizeof(path)) ||
        !inst_nt_image_path(d->Image, image, sizeof(image)) ||
        !key_make(HKEY_LOCAL_MACHINE, path, &k)) {
        free(ids);
        return 0;
    }
    r->HostChanged = 1;
    if (!key_delete_tree(k, "AddReg")) {
        ok = 0;
    }
    /* No Start (design record 0057, section 6, item 3): an earlier one,
     * a 4 above all, would keep the host from loading the driver. */
    {
        LONG e = RegDeleteValueA(k, "Start");
        if (e != ERROR_SUCCESS && !absent_err(e)) {
            ok = 0;
        }
    }
    if (RegSetValueExA(k, "ImagePath", 0, REG_SZ, (const BYTE *)image,
                       (DWORD)strlen(image) + 1) != ERROR_SUCCESS ||
        RegSetValueExA(k, "HardwareIds", 0, REG_MULTI_SZ, (const BYTE *)ids,
                       (DWORD)idSize) != ERROR_SUCCESS) {
        ok = 0;
    }
    if (ok && d->HidPollMs != 0) {
        DWORD v = (DWORD)d->HidPollMs;
        DWORD size = 0;
        LONG e = RegQueryValueExA(k, "RdcUsbHidPollMs", NULL, NULL, NULL, &size);

        if (absent_err(e)) {
            ok = RegSetValueExA(k, "RdcUsbHidPollMs", 0, REG_DWORD, (const BYTE *)&v,
                                sizeof(v)) == ERROR_SUCCESS &&
                 read_back(k, "RdcUsbHidPollMs", REG_DWORD, &v, sizeof(v));
        } else if (e != ERROR_SUCCESS) {
            ok = 0;
        }
    }
    /* Record 0097: a hosted sound driver's mark, which HOSTCTL's winmm
     * commands read. */
    if (ok && audio_def_name(d->Name)) {
        DWORD one = 1;

        ok = RegSetValueExA(k, "WinMM", 0, REG_DWORD, (const BYTE *)&one,
                            sizeof(one)) == ERROR_SUCCESS &&
             read_back(k, "WinMM", REG_DWORD, &one, sizeof(one));
    }
    for (i = 0; ok && i < d->IdCount; i++) {
        if (d->Ids[i].Kept && d->Ids[i].Sect >= 0 &&
            !write_id(d, &d->Ids[i])) {
            ok = 0;
        }
    }
    if (ok && (!read_back(k, "ImagePath", REG_SZ, image,
                          (DWORD)strlen(image) + 1) ||
               !read_back(k, "HardwareIds", REG_MULTI_SZ, ids,
                          (DWORD)idSize))) {
        logl("ntinst: %s: ImagePath or HardwareIds read back differ\n",
             path);
        ok = 0;
    }
    if (ok) {
        DWORD t = 0;
        DWORD v = 0;
        DWORD n = sizeof(v);
        if (!absent_err(RegQueryValueExA(k, "Start", NULL, &t, (LPBYTE)&v,
                                         &n))) {
            logl("ntinst: %s: a Start value is still there\n", path);
            ok = 0;
        }
    }
    RegCloseKey(k);
    free(ids);
    return ok;
}

/* Bytes to a file: to a temporary name in the same folder, then renamed
 * over the file (design record 0024, section 9: a stop midway leaves none
 * or a whole one). */
static int put_file(const char *dir, const char *name, const char *tmpName,
                    const unsigned char *b, unsigned long size)
{
    char tmp[MAX_PATH + 1];
    char to[MAX_PATH + 1];
    HANDLE h;
    DWORD w = 0;
    int ok;

    if (!join(tmp, sizeof(tmp), dir, tmpName) ||
        !join(to, sizeof(to), dir, name)) {
        return 0;
    }
    h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        logl("ntinst: create %s: error %lu\n", tmp,
             (unsigned long)GetLastError());
        return 0;
    }
    ok = (size == 0 || (WriteFile(h, b, (DWORD)size, &w, NULL) &&
                        w == (DWORD)size)) &&
         FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) {
        (void)DeleteFileA(tmp);
        return 0;
    }
    /* Every NT has MoveFileExA (looked up at run time, as no program
     * imports it): the file replaced in one rename, the earlier one kept
     * where the rename fails. */
    {
        typedef BOOL (WINAPI *PFN_MFX)(LPCSTR, LPCSTR, DWORD);
        HMODULE k32 = GetModuleHandleA("kernel32.dll");
        PFN_MFX mfx = k32 != NULL ?
            (PFN_MFX)GetProcAddress(k32, "MoveFileExA") : NULL;
        if (mfx != NULL) {
            if (!mfx(tmp, to, MOVEFILE_REPLACE_EXISTING |
                              MOVEFILE_WRITE_THROUGH)) {
                logl("ntinst: rename %s: error %lu\n", tmp,
                     (unsigned long)GetLastError());
                (void)DeleteFileA(tmp);
                return 0;
            }
            return 1;
        }
    }
    if (file_state(to) == NTI_PRESENT && !DeleteFileA(to)) {
        logl("ntinst: delete %s: error %lu\n", to,
             (unsigned long)GetLastError());
        (void)DeleteFileA(tmp);
        return 0;
    }
    if (!MoveFileA(tmp, to)) {
        logl("ntinst: rename %s: error %lu\n", tmp,
             (unsigned long)GetLastError());
        (void)DeleteFileA(tmp);
        return 0;
    }
    return 1;
}

/* ======================================================================== */
/* The record                                                                */
/* ======================================================================== */

/* The record in memory, by rdcu_inst_nt.c's rules: an entry of a path
 * written again replaces the earlier one. */
static void rec_drop(const char *path)
{
    inst_nt_rec_text_drop(recText, path);
}

static int rec_find(const char *path, int *kind, unsigned long *size,
                    char *sha65)
{
    return inst_nt_rec_text_find(recText, path, kind, size, sha65);
}

static int rec_add(int kind, const char *path, unsigned long size,
                   const char *sha)
{
    if (!inst_nt_rec_text_add(recText, sizeof(recText), kind, path, size,
                              sha)) {
        logl("ntinst: %s: no room in the record, or a path it cannot "
             "hold\n", path);
        return 0;
    }
    return 1;
}

/* The record through put_file: a temporary name, flushed, then renamed
 * over the earlier record, so that a stop midway leaves the earlier record
 * or the new one whole. */
static int put_file(const char *dir, const char *name, const char *tmpName,
                    const unsigned char *b, unsigned long size);
static char recDir[MAX_PATH + 1];

static int rec_save(void)
{
    static char whole[NTW_REC_CAP + 32];
    char foot[32];
    const char *s;
    int entries = -1;   /* the head's line is not an entry */

    for (s = recText; (s = strstr(s, "\r\n")) != NULL; s += 2) {
        entries++;
    }
    if (!inst_nt_rec_footer(foot, sizeof(foot), entries) ||
        strlen(recText) + strlen(foot) >= sizeof(whole)) {
        return 0;
    }
    strcpy(whole, recText);
    strcat(whole, foot);
    return put_file(recDir, NTI_REC_NAME, "rdcuwwnt.tmp",
                    (const unsigned char *)whole,
                    (unsigned long)strlen(whole));
}

/* rec_save through inst_nt_rec_set_put's save callback (task 19.4). */
static int rec_save_cb(void *ctx)
{
    (void)ctx;
    return rec_save();
}

/* ======================================================================== */
/* The run                                                                   */
/* ======================================================================== */

/* The hosted drivers of the package folder (design record 0057, section
 * 10, step 3): service, image, INF, the type of its PCI ids that name no
 * class code. The first NTW_CTLS are the controllers; after them the class
 * drivers of design record 0071, whose ids are the devices' own and no box
 * filters (inst_nt_drv_in), installed when the package carries them as the
 * controllers are. Extra: an image copied with the driver, no key, no INF
 * (the HID minidriver's class stand-in, hidclass.sys); NULL none. */
typedef struct _NTW_DEF {
    const char *Name;
    const char *Image;
    const char *Inf;
    const char *Inf2;
    int PciType;
    const char *Extra;
} NTW_DEF;

static const NTW_DEF ntwDefs[] = {
    { "rdcuxhci", "rdcuxhci.sys", "rdcuxhcw.inf", NULL, NTI_T_XHCI, NULL },
    { "rdcuehci", "rdcuehci.sys", "rdcuehcw.inf", NULL, NTI_T_EHCI, NULL },
    { "rdcucm",   "rdcucm.sys",   "rdcucmw.inf", "rdcucmf.inx", NTI_T_HOST, NULL },
    { "rdcuhdu",  "rdcuhdu.sys",  "rdcuhdu.inf",  NULL, NTI_T_CHILD, "hidclass.sys" },
    { "rdcumsc",  "rdcumsc.sys",  "rdcumscw.inf", NULL, NTI_T_CHILD, NULL },
    { "rdcuser",  "rdcuser.sys",  "rdcuserw.inf", NULL, NTI_T_CHILD, NULL },
    { "rdcuprn", "rdcuprn.sys", "rdcuprnw.inf", NULL, NTI_T_CHILD, NULL },
    { "rdcuaud", "rdcuaud.sys", "rdcuauwn.inf", NULL, NTI_T_CHILD, NULL },
    { "rdcumidi", "rdcumidi.sys", "rdcumdwn.inf", NULL, NTI_T_CHILD, NULL }
};
/* Only used to remove the hosted miniport installed by earlier Setup. */
static const NTW_DEF retiredNet =
    { "rdcunet", "rdcunet.sys", "rdcunetw.inf", NULL, NTI_T_CHILD, NULL };

#define NTW_DEFS ((int)(sizeof(ntwDefs) / sizeof(ntwDefs[0])))
#define NTW_CTLS 3
#define NTW_SETS 4       /* rdcumsc, rdcuser, rdcuprn: INST_SET_* */
#define NTW_AUDIO_FIRST (NTW_DEFS - NTI_AUDIO_FILES / 2)

static int reading(void)
{
    return fr->Reading == NULL || fr->Reading();
}

typedef struct _NTW_PLAN {
    char Root[MAX_PATH + 1];
    char Ww[MAX_PATH + 1];
    char Sys[MAX_PATH + 1];         /* System32                           */
    char Drv[MAX_PATH + 1];         /* System32\drivers                   */
    char Dir[MAX_PATH + 1];         /* the install folder                 */
    char Prev[MAX_PATH + 1];        /* the folder registered before, or "" */
    NTI_DRV *D[NTW_DEFS];           /* the drivers carried                */
    const char *NetImage;
    const char *NetInf;
    INST_TBNET Net;
    int AudioSet;
    int Audio;
    int In[NTW_DEFS];               /* in this run                        */
    int Set[INST_SETS];             /* the class driver sets' boxes (design
                                       record 0057, section 19)           */
    int SetOut[INST_SETS];          /* left out and still recorded         */
    int KeyGone[INST_SETS];         /* not in the registered folder's record */
    int StorHeld;                   /* storage always goes in: Windows may
                                       start through it                   */
    int Gb[NTW_DEFS];               /* NTI_GB_*: the give-back (design
                                       record 0061, section 6.1)          */
    int Boxes[NTI_TYPES];
    int Carried[NTI_TYPES];
    int Usbd;                       /* NTI_USBD_*, -1 not carried         */
    NTW_VER UsbdHave;
    NTW_VER UsbdPkg;
    int Hid;                        /* hidclass.sys, the HID minidriver's
                                       class stand-in: 1 carried and the
                                       minidriver installed               */
    int BootReplace;
    int Boot;                       /* Services\rdcuboot there: installed
                                       from the NT driver disk (question
                                       1696)                              */
    char BootPath[MAX_PATH + 1];    /* the installed piece's file, "" where
                                       its ImagePath is of no known form  */
    char BootSource[MAX_PATH + 1];  /* replacement in BOOT for this NT      */
} NTW_PLAN;

#if !defined(RDCU_NOBOOT) && !defined(RDCU_SCOPE_98UP)
/* A system installed from the NT driver disk (question 1696): whether the
 * boot piece's service is there, and where its file is. 1 there, 0 not,
 * -1 not read. */
static int boot_read(char *path, size_t cap)
{
    HKEY k;
    char image[MAX_PATH + 1];
    char win[MAX_PATH + 1];
    DWORD type = 0;
    DWORD n = sizeof(image);
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTI_BOOT_KEY, 0,
                           KEY_QUERY_VALUE, &k);

    path[0] = '\0';
    if (e != ERROR_SUCCESS) {
        return absent_err(e) ? 0 : -1;
    }
    image[0] = '\0';
    e = RegQueryValueExA(k, "ImagePath", NULL, &type, (LPBYTE)image, &n);
    RegCloseKey(k);
    if (e != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) ||
        !inst_reg_terminate(image, n, sizeof(image))) {
        image[0] = '\0';
    }
    if (GetWindowsDirectoryA(win, sizeof(win)) == 0 ||
        !inst_nt_boot_path(image, win, path, cap)) {
        path[0] = '\0';
        logl("ntinst: %s: ImagePath %s is of no known form\n", NTI_BOOT_KEY,
             image);
    }
    return 1;
}
#endif

static void plan_free(NTW_PLAN *p)
{
    int i;

    for (i = 0; i < NTW_DEFS; i++) {
        free(p->D[i]);
        p->D[i] = NULL;
    }
}

/* The package file local's path in nt3-4\ or, for a class file, in
 * USBDRV\<class>\nt3-4\, by instPkgFiles (question 1263): 0
 * where the table names none. */
static int pkg_path(const NTW_PLAN *p, const char *local, char *out,
                    size_t cap)
{
    const char *rel = inst_pkg_rel(INST_FAM_NT34, local);

    if (rel == NULL) {
        return 0;
    }
    if (inst_starts(rel, "USBDRV\\")) {
        return join(out, cap, p->Root, rel);
    }
    return join(out, cap, p->Root, inst_family_dir(INST_FAM_NT34)) &&
           join(out, cap, out, rel);
}

/* A saved machine-wide value takes precedence over the hosted CM's
 * Parameters. The native NT mode uses the same DWORD as the old adapter. */
static int net_current(const char *path)
{
    HKEY k;
    DWORD type = 0;
    DWORD value = 0;
    DWORD n = sizeof(value);
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k);

    if (e != ERROR_SUCCESS) {
        return absent_err(e) ? -1 : 0;
    }
    e = RegQueryValueExA(k, "RdcUsbCmNet", NULL, &type, (BYTE *)&value, &n);
    RegCloseKey(k);
    if (absent_err(e)) {
        return -1;
    }
    return e == ERROR_SUCCESS && type == REG_DWORD && n == sizeof(value) &&
           value == 1;
}

static void host_start_reject(void)
{
    reject("/tbnet requires an enabled rdc-winwdm host with a readable Start value.\n");
}

static int host_start_action(unsigned long prior, int enable,
                             unsigned long *value)
{
    int key;
    int start;
    unsigned long type;

    key_start(NTI_HOST_KEY, &key, &start, &type, value);
    return inst_nt_host_start(key == NTI_UNREAD ? NTI_UNREAD : start,
                              type, *value, prior, enable);
}

static int net_plan(const NTW_RUN *r, NTW_PLAN *p)
{
    char src[MAX_PATH + 1];
    int image;
    int inf;
    int carried;
    int cm;
    int cmInstalled;
    int sw = r->TbNet ? 1 : r->NoTbNet ? 0 : -1;
    int inForce;
    int mw;
    int answer = -1;
    int legacy = key_there(NTI_HOST_KEY "\\Drivers\\rdcunet") == NTI_PRESENT;

    p->NetImage = r->Major == 3 && r->Minor == 10 ? "rdcun31.sys" : "rdcunet.sys";
    p->NetInf = r->Major == 3 && r->Minor == 10 ? "nt31\\oemsetup.inf" : "oemsetup.inf";
    image = pkg_path(p, p->NetImage, src, sizeof(src)) ? file_state(src) : NTI_ABSENT;
    inf = pkg_path(p, p->NetInf, src, sizeof(src)) ? file_state(src) : NTI_ABSENT;
    cmInstalled = key_there(NTI_HOST_KEY "\\Drivers\\rdcucm") == NTI_PRESENT;
    cm = p->In[2] || cmInstalled;
    carried = image == NTI_PRESENT && inf == NTI_PRESENT;
    if (image != inf || image == NTI_UNREAD || inf == NTI_UNREAD) {
        reject("The Thunderbolt network package is incomplete or unreadable. Nothing has been changed.\n");
        return 0;
    }
    if (r->TbNet && !carried) {
        reject("/tbnet: this package has no Thunderbolt networking driver for this system.\n");
        return 0;
    }
    if (r->TbNet) {
        if (r->NoThunderbolt && !cmInstalled) {
            reject("/tbnet requires /thunderbolt or an installed connection manager.\n");
            return 0;
        }
        if (!p->In[2]) {
            reject("/tbnet requires the connection manager from this package.\n");
            return 0;
        }
    }
    carried = cm && (carried || r->NoTbNet);
    mw = net_current(INST_MW_KEY);
    inForce = mw;
    if (inForce < 0) {
        inForce = net_current(NTI_HOST_KEY "\\Drivers\\rdcucm\\Parameters");
    }
    inst_tbnet_decide(INST_TBNET_WIRED, carried, sw, inForce, answer, 0, 1, &p->Net);
    if (p->Net.Enabled && sw < 0 && !r->Yes && !r->List && !r->Window) {
        char question[256];
        char line[16];

        inst_yesno_question(question, sizeof(question), "Install Thunderbolt networking?",
                            "turn it on", "leave it off", p->Net.First);
        do {
            if (!fr->Ask(INST_Q_TBNET, question, 0, p->Net.First, line, sizeof(line))) {
                return 0;
            }
            answer = inst_tb_answer(line, p->Net.First);
        } while (answer < 0);
        inst_tbnet_decide(INST_TBNET_WIRED, carried, sw, inForce, answer, 0, 1, &p->Net);
    }
    if (p->Net.Value == 1) {
        unsigned long value;

        if (host_start_action(0, 1, &value) == NTI_HOST_REFUSE) {
            host_start_reject();
            return 0;
        }
    }
    if (p->Net.Value && (legacy || mw < 0)) {
        p->Net.Write = 1;  /* Rebuilding the CM key can replace its Parameters. */
    }
    return 1;
}

static int guard_take(void)
{
    DWORD e;

    if (ntwGuard != NULL) {
        return 1;
    }
    /* No Global name space before Terminal Server: the 98 SE and ME
     * guard's name. */
    SetLastError(0);
    ntwGuard = CreateEventA(NULL, TRUE, FALSE, INST_RUN_GUARD_9X);
    e = GetLastError();
    logl("run guard: NT 3.1 to 4.0, error %lu\n", (unsigned long)e);
    if (ntwGuard == NULL) {
        say("Setup could not take its run guard (error %lu). Nothing has been "
            "changed.\n", (unsigned long)e);
        return 0;
    }
    if (e == ERROR_ALREADY_EXISTS) {
        CloseHandle(ntwGuard);
        ntwGuard = NULL;
        say("Another Setup is running. Let it finish, then run this one "
            "again. Nothing has been changed.\n");
        return 0;
    }
    return 1;
}

/* The install folder: /to, else the one recorded, else the default. */
/* The folder an earlier install registered (InstallDir), or "". */
static void reg_dir(char *out, size_t cap)
{
    HKEY k;
    DWORD t = 0;
    DWORD n = (DWORD)cap;

    out[0] = '\0';
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_DIR_KEY, 0, KEY_QUERY_VALUE,
                      &k) == ERROR_SUCCESS) {
        if (!(RegQueryValueExA(k, INST_DIR_VALUE, NULL, &t, (LPBYTE)out,
                               &n) == ERROR_SUCCESS && t == REG_SZ && n > 1 &&
              n <= cap && out[n - 1] == '\0')) {
            out[0] = '\0';
        }
        RegCloseKey(k);
    }
}

/* The run's folders by inst_nt_folders (question 1322): out the install
 * folder, prev the registered one, *carryDir whether out's own record is
 * carried after prev's. */
static void install_dir(const NTW_RUN *r, char *out, size_t cap, char *prev,
                        size_t pcap, int *carryDir)
{
    char win[MAX_PATH + 1];
    char drive[16];
    char def[MAX_PATH + 1];
    char reg[MAX_PATH + 1];
    DWORD m;

    reg_dir(reg, sizeof(reg));
    if (GetWindowsDirectoryA(win, sizeof(win)) == 0) {
        win[0] = '\0';
    }
    m = GetEnvironmentVariableA("SystemDrive", drive, sizeof(drive));
    if (m == 0 || m >= sizeof(drive)) {
        drive[0] = '\0';
    }
    inst_dir_default(drive, win, def, sizeof(def));
    if (!inst_nt_folders(r->To, reg, def, out, cap, prev, pcap, carryDir)) {
        out[0] = '\0';
        prev[0] = '\0';
        *carryDir = 0;
    }
}

/* The value gate's env for NT 3.1 to 4.0 (task 19.4). */
static void nt_env(const NTW_RUN *r, INST_ENV *e)
{
    memset(e, 0, sizeof(*e));
    e->Nt = 1;
    e->Major = r->Major >= 3 && r->Major <= 4 ? (INST_U32)r->Major : 4UL;
    e->Minor = (INST_U32)r->Minor;
    e->Arch = INST_ARCH_X86;
}

/* The /set values, validated before any change (task 19.4): each a row the
 * parser named, and a value the drivers read on NT 3.1 to 4.0
 * (inst_value_allowed with the older-systems gate). 1 all good, 0 said. */
static int set_check(const NTW_RUN *r)
{
    INST_ENV env;
    int k;

    nt_env(r, &env);
    for (k = 0; k < r->SetCount; k++) {
        const INST_VALUE *v = &instValues[r->SetIndex[k]];
        if (!inst_value_allowed(r->SetIndex[k], &env, r->SetValue[k])) {
            reject("Cannot continue: /set %s=%lu does not apply on Windows NT "
                "3.1 to 4.0.\nNothing has been changed.\n", v->Name,
                (unsigned long)r->SetValue[k]);
            return 0;
        }
    }
    return 1;
}

/* The reads before any change, and the plan. 1 go on; 0 stopped (said). */
#define NTW_KIT_ARP "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\WdmKit"
#define NTW_HOSTCTL_MAX (4UL * 1024UL * 1024UL)

static int hostctl_can(const char *path)
{
    HANDLE f;
    DWORD size, got = 0;
    unsigned char *image;
    int can = 0;

    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return 0;
    }
    size = GetFileSize(f, NULL);
    if (size != 0 && size != 0xffffffffUL && size <= NTW_HOSTCTL_MAX &&
        (image = (unsigned char *)malloc(size)) != NULL) {
        can = ReadFile(f, image, size, &got, NULL) && got == size &&
              inst_nt_winmm_image(image, size);
        free(image);
    }
    CloseHandle(f);
    return can;
}

/* Record 0097: the installed kit's HOSTCTL.EXE that has the winmm
 * commands, with WDMWAVE.DLL beside it where needDll (connecting takes its
 * copy from there; removing does not). */
static int hostctl_find(int needDll, char *out, size_t cap)
{
    char arp[MAX_PATH + 1];
    char win[MAX_PATH + 1];
    char dll[NTI_PATH];
    DWORD type = 0;
    DWORD size = sizeof(arp) - 1;
    HKEY k;
    int i;

    arp[0] = '\0';
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTW_KIT_ARP, 0, KEY_QUERY_VALUE,
                      &k) == ERROR_SUCCESS) {
        memset(arp, 0, sizeof(arp));
        if (RegQueryValueExA(k, "InstallLocation", NULL, &type, (BYTE *)arp,
                             &size) != ERROR_SUCCESS || type != REG_SZ) {
            arp[0] = '\0';
        }
        RegCloseKey(k);
    }
    if (GetWindowsDirectoryA(win, sizeof(win)) == 0) {
        return 0;
    }
    for (i = 0; i < NTI_WINMM_PLACES; i++) {
        if (inst_nt_winmm_place(i, arp, win, out, cap) &&
            file_state(out) == NTI_PRESENT && hostctl_can(out) &&
            (!needDll || (inst_nt_winmm_dll(out, dll, sizeof(dll)) &&
                          file_state(dll) == NTI_PRESENT))) {
            return 1;
        }
    }
    return 0;
}

/* HOSTCTL's exit code, or -1 where it did not run to its end. */
static int hostctl_run(const char *path, const char *arguments)
{
    char command[NTI_PATH + 32];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = 0;
    int result = -1;

    if (strlen(path) + strlen(arguments) + 4 > sizeof(command)) {
        return -1;
    }
    sprintf(command, "\"%s\" %s", path, arguments);
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    if (!CreateProcessA(path, command, NULL, NULL, FALSE, 0, NULL, NULL, &si,
                        &pi)) {
        return -1;
    }
    if (WaitForSingleObject(pi.hProcess, 120000) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(pi.hProcess, &code)) {
        result = (int)code;
    } else {
        /* Ended, so that it cannot make entries after this run. */
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 10000);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return result;
}

#define NTW_SOUND_MANUAL \
    "run HOSTCTL wave install and HOSTCTL midi install from the " \
    "rdc-winwdm kit's nt3-4\\host\\ folder"

/* Whether a [Drivers32] wave, midi or mixer entry, numbered or not, names
 * WDMWAVE.DLL. Read from the registry key that NT 3.1 to 4.0 map that
 * section of SYSTEM.INI to, which needs no import beyond those in use. An
 * entry typed into SYSTEM.INI alone is not seen (design record 0097). */
static int sound_entry(const char *kind)
{
    static const char *const names[] = {
        "wave", "wave1", "wave2", "wave3", "wave4",
        "wave5", "wave6", "wave7", "wave8", "wave9",
        "midi", "midi1", "midi2", "midi3", "midi4",
        "midi5", "midi6", "midi7", "midi8", "midi9",
        "mixer", "mixer1", "mixer2", "mixer3", "mixer4",
        "mixer5", "mixer6", "mixer7", "mixer8", "mixer9",
        NULL
    };
    char value[MAX_PATH + 1];
    HKEY k;
    DWORD type, size;
    size_t len = strlen(kind);
    int i, found = 0;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
            "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Drivers32",
            0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) {
        return 0;
    }
    for (i = 0; names[i] != NULL && !found; i++) {
        if (strncmp(names[i], kind, len) != 0) {
            continue;
        }
        size = sizeof(value) - 1;
        if (RegQueryValueExA(k, names[i], NULL, &type, (BYTE *)value,
                             &size) == ERROR_SUCCESS && type == REG_SZ) {
            value[size] = '\0';
            found = inst_eq(value, "wdmwave.dll");
        }
    }
    RegCloseKey(k);
    return found;
}

/* After an install with the audio row: the result is told and changes no
 * exit code. */
static void audio_connect(void)
{
    char hostctl[NTI_PATH];
    int code;

    if (!hostctl_find(1, hostctl, sizeof(hostctl))) {
        say("Sound is not connected to Windows programs: the installed "
            "rdc-winwdm cannot do it from Setup. " "To connect it, "
            NTW_SOUND_MANUAL ".\n");
        return;
    }
    code = hostctl_run(hostctl, "winmm auto");
    if (!sound_entry("wave")) {
        say("The drivers are installed, but sound is not connected to "
            "Windows programs. Another sound driver may be set up. To "
            "connect it, " NTW_SOUND_MANUAL ". HOSTCTL wave remove puts "
            "the other driver back.\n");
    } else if (code != 0) {
        /* An entry alone does not tell: MIDI may have failed, or an update
         * finds the old entries where WDMWAVE.DLL could not be put back. */
        say("HOSTCTL reported an error while connecting sound to Windows "
            "programs. If sound or MIDI is missing after Windows restarts, "
            NTW_SOUND_MANUAL ".\n");
    } else if (!sound_entry("midi")) {
        say("Sound is connected to Windows programs; it works after Windows "
            "restarts. MIDI is not connected: another MIDI driver may be "
            "set up.\n");
    } else {
        say("Sound and MIDI are connected to Windows programs. They work "
            "after Windows restarts.\n");
    }
}

/* Whether a hosted driver other than this package's audio and MIDI has the
 * mark: 1 one has, 0 none has, 2 that cannot be told. */
static int audio_other_marked(void)
{
    HKEY list, k;
    char name[256];
    DWORD i = 0, n, type, size, value;
    LONG e;
    int marked = 0;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTI_HOST_KEY "\\Drivers", 0,
                      KEY_READ, &list) != ERROR_SUCCESS) {
        return 2;
    }
    for (;;) {
        n = sizeof(name);
        e = RegEnumKeyExA(list, i++, name, &n, NULL, NULL, NULL, NULL);
        if (e != ERROR_SUCCESS) {
            if (e != ERROR_NO_MORE_ITEMS) {
                marked = 2;
            }
            break;
        }
        if (audio_def_name(name)) {
            continue;
        }
        if (RegOpenKeyExA(list, name, 0, KEY_QUERY_VALUE, &k) !=
            ERROR_SUCCESS) {
            marked = 2;
            continue;
        }
        size = sizeof(value);
        e = RegQueryValueExA(k, "WinMM", NULL, &type, (BYTE *)&value, &size);
        RegCloseKey(k);
        if (e == ERROR_SUCCESS && type == REG_DWORD && value != 0) {
            marked = 1;
            break;
        }
        if (e != ERROR_SUCCESS && !absent_err(e)) {
            marked = 2;
        }
    }
    RegCloseKey(list);
    return marked;
}

/* Whether the host's key records entries that HOSTCTL made by itself, or
 * may where it cannot be read. */
static int audio_entries_made(void)
{
    HKEY k;
    DWORD type, parts = 0, size = sizeof(parts);
    LONG e;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTI_HOST_KEY, 0, KEY_QUERY_VALUE,
                      &k);
    if (e != ERROR_SUCCESS) {
        return !absent_err(e);
    }
    e = RegQueryValueExA(k, "WinMMAuto", NULL, &type, (BYTE *)&parts, &size);
    RegCloseKey(k);
    return e == ERROR_SUCCESS ? parts != 0 : !absent_err(e);
}

/* Before the audio keys are deleted. 0 where the entries stay ours and
 * could not be taken back: the caller then keeps the keys. */
static int audio_disconnect(void)
{
    char hostctl[NTI_PATH];
    int other = audio_other_marked();

    if (other == 1) {
        return 1;
    }
    if (other == 2) {
        /* Said whether an entry is read or not. */
        say("Setup could not tell whether another hosted sound driver uses "
            "the sound entries of Windows programs, so they are left. If "
            "none does, run HOSTCTL midi remove and HOSTCTL wave remove "
            "from the rdc-winwdm kit.\n");
        return 1;
    }
    if (audio_entries_made()) {
        if (!hostctl_find(0, hostctl, sizeof(hostctl))) {
            say("rdc-winwdm's HOSTCTL.EXE was not found, so Setup cannot "
                "take back the sound entries it made.\n");
        } else if (hostctl_run(hostctl, "winmm remove") != 0) {
            say("The sound connection to Windows programs could not be "
                "removed. The USB audio and MIDI keys and files are left "
                "in place; run the uninstall again to retry.\n");
            return 0;
        }
    }
    if (sound_entry("wave") || sound_entry("midi") || sound_entry("mixer")) {
        say("Windows programs are still set up for rdc-winwdm's sound "
            "driver. To remove that, run HOSTCTL midi remove and HOSTCTL "
            "wave remove from the rdc-winwdm kit.\n");
    }
    return 1;
}

static int audio_key_path(const char *path)
{
    char key[NTI_PATH];
    int i;

    for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
        if (inst_nt_drv_key(ntwDefs[i].Name, key, sizeof(key)) &&
            inst_eq(path, key)) {
            return 1;
        }
    }
    return 0;
}

static int audio_source_state(const char *path)
{
    HANDLE f;
    int state = file_state(path);
    if (state != NTI_PRESENT) {
        return state;
    }
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return NTI_UNREAD;
    }
    CloseHandle(f);
    return NTI_PRESENT;
}

static int audio_plan(const NTW_RUN *r, NTW_PLAN *p)
{
    int states[NTI_AUDIO_FILES];
    char path[NTI_PATH];
    int i;

    for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
        int j = (i - NTW_AUDIO_FIRST) * 2;
        states[j] = pkg_path(p, ntwDefs[i].Inf, path, sizeof(path)) ?
                    audio_source_state(path) : NTI_UNREAD;
        states[j + 1] = pkg_path(p, ntwDefs[i].Image, path, sizeof(path)) ?
                        audio_source_state(path) : NTI_UNREAD;
    }
    p->AudioSet = inst_nt_audio_set(states);
    p->Audio = inst_nt_audio_choice(p->AudioSet, r->Audio);
    if (p->Audio == NTI_UNREAD) {
        reject(p->AudioSet == NTI_UNREAD ?
            "The USB audio and MIDI set is incomplete or unreadable.\n" :
            "/audio: this package has no hosted USB audio and MIDI set.\n");
        return 0;
    }
    return 1;
}

static int audio_file_ok(const char *dir, const char *name, int expectedKind)
{
    char path[NTI_PATH];
    char expected[65], actual[65];
    unsigned long oldSize, size;
    int state, kind, recorded, matches = 0;

    if (!join(path, sizeof(path), dir, name)) {
        return 0;
    }
    state = file_state(path);
    recorded = rec_find(path, &kind, &oldSize, expected) &&
               kind == expectedKind;
    if (state == NTI_PRESENT && recorded &&
        file_hash(path, &size, actual)) {
        matches = size == oldSize && inst_eq(actual, expected);
    }
    return inst_nt_audio_owned(state, recorded, matches);
}

static int audio_owned(const NTW_PLAN *p)
{
    int i;
    for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
        char key[NTI_PATH];
        char sha[65];
        unsigned long size;
        int kind, recorded;
        const NTW_DEF *d = &ntwDefs[i];

        if (!p->In[i]) {
            continue;
        }
        if (!inst_nt_drv_key(d->Name, key, sizeof(key))) {
            return 0;
        }
        recorded = rec_find(key, &kind, &size, sha) && kind == NTI_REC_KEY;
        if (!inst_nt_audio_owned(key_there(key), recorded, 1) ||
            !audio_file_ok(p->Drv, d->Image, NTI_REC_FILE) ||
            !audio_file_ok(p->Dir, d->Inf, NTI_REC_INF)) {
            reject("%s: existing hosted key, image or INF is unowned, changed "
                "or unreadable. Nothing has been changed.\n", d->Name);
            return 0;
        }
    }
    return 1;
}

enum { SET_ANY, SET_FILES, SET_IMAGE };

/* 1 the record text holds an entry of the driver: its key (SET_ANY alone),
 * its image, or its INF (not SET_IMAGE), the files in any folder. */
static int set_entry(const char *text, const NTW_DEF *d, char *path,
                     size_t cap, int what)
{
    const char *at = text;
    char key[NTI_PATH];

    if (!inst_nt_drv_key(d->Name, key, sizeof(key))) {
        return 0;
    }
    while (*at != '\0') {
        const char *end = strstr(at, "\r\n");
        char line[NTI_REC_LINE];
        unsigned long size;
        char sha[65];
        int kind;
        size_t n;

        if (end == NULL) {
            break;
        }
        n = (size_t)(end - at);
        if (n < sizeof(line)) {
            memcpy(line, at, n);
            line[n] = '\0';
            if (inst_nt_rec_parse(line, &kind, path, cap, &size, sha)) {
                const char *leaf = strrchr(path, '\\');

                leaf = leaf != NULL ? leaf + 1 : path;
                if (kind == NTI_REC_KEY ?
                    what == SET_ANY && inst_eq(path, key) :
                    (kind == NTI_REC_FILE && inst_eq(leaf, d->Image)) ||
                    (what != SET_IMAGE && kind == NTI_REC_INF &&
                     inst_eq(leaf, d->Inf))) {
                    return 1;
                }
            }
        }
        at = end + 2;
    }
    return 0;
}

/* A set's key: there or not, and what its ImagePath holds; "" where that is
 * absent or is no text. */
static int set_key_read(const char *key, char *have, size_t cap)
{
    int there = key_there(key);

    have[0] = '\0';
    if (there == NTI_PRESENT) {
        HKEY k;
        DWORD type = 0;
        DWORD n = (DWORD)cap;
        LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_QUERY_VALUE,
                               &k);

        if (e == ERROR_SUCCESS) {
            e = RegQueryValueExA(k, "ImagePath", NULL, &type, (LPBYTE)have,
                                 &n);
            RegCloseKey(k);
        }
        if (e != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) ||
            !inst_reg_terminate(have, n, (unsigned long)cap)) {
            have[0] = '\0';
        }
        if (e != ERROR_SUCCESS && !absent_err(e)) {
            there = NTI_UNREAD;
        }
    }
    return there;
}

/* A key that stays keeps its image, however it names the file: the image's
 * entries leave the record, so that no uninstall takes it away. have is its
 * ImagePath. */
static void set_image_keep(const NTW_DEF *d, const char *have)
{
    const char *leaf = strrchr(have, '\\');
    char path[NTI_PATH];

    if (have[0] != '\0' && !inst_eq(leaf != NULL ? leaf + 1 : have,
                                    d->Image)) {
        return;
    }
    while (set_entry(recText, d, path, sizeof(path), SET_IMAGE)) {
        inst_nt_rec_text_drop(recText, path);
    }
}

/* The sets' boxes: a switch or the page, else the row of the registered
 * folder's record (this run's folder where none is registered), else
 * ticked. 1, or 0 refused. */
static int sets_plan(const NTW_RUN *r, NTW_PLAN *p)
{
    char dir[MAX_PATH + 1];
    char prev[MAX_PATH + 1];
    char path[NTI_PATH];
    char *text = NULL;
    unsigned long n = 0;
    int carry;
    int boot = key_there(NTI_BOOT_KEY) != NTI_ABSENT;
    int s;

    install_dir(r, dir, sizeof(dir), prev, sizeof(prev), &carry);
    if (join(path, sizeof(path), prev[0] != '\0' ? prev : dir,
             NTI_REC_NAME) && file_state(path) == NTI_PRESENT) {
        text = (char *)file_read(path, &n);
    }
    if (text != NULL && inst_nt_rec_whole(text, (size_t)n) < 0) {
        free(text);             /* plan_make refuses it with its own words */
        text = NULL;
    }
    for (s = 0; s < INST_SETS; s++) {
        NTI_DRV *d = p->D[NTW_SETS + s];
        char key[NTI_PATH];
        int kind;
        unsigned long size;
        char sha[65];
        int off = 0;

        /* A key the registered folder's record does not name was taken away
         * since, or never ours, and no registered folder, or one without
         * its record, proves nothing: an older record of the folder this
         * run goes back to does not make the key ours again. An install
         * registers its folder before it writes a key. */
        p->KeyGone[s] = inst_nt_drv_key(ntwDefs[NTW_SETS + s].Name, key,
                                        sizeof(key)) &&
                        (prev[0] == '\0' || text == NULL ||
                         !inst_nt_rec_text_find(text, key, &kind, &size, sha));
        if (text != NULL &&
            inst_nt_set_key(inst_set_off_name(s), path, sizeof(path))) {
            off = inst_nt_rec_text_find(text, path, &kind, &size, sha) &&
                  kind == NTI_REC_SET;
        }
        p->Set[s] = r->Sets[s] != 0 ? r->Sets[s] == 2 : !off;
        if (s == INST_SET_STOR && boot && d != NULL) {
            p->StorHeld = 1;
            p->Set[s] = 1;
            if (r->Sets[s] == 1) {
                free(text);
                reject("The USB storage driver cannot be left out: this "
                    "Windows was installed from the RDC USB driver disk and "
                    "may start through it. Nothing has been changed.\n");
                return 0;
            }
        }
        p->In[NTW_SETS + s] = p->In[NTW_SETS + s] && p->Set[s];
    }
    free(text);
    return 1;
}

/* The choice in the record this run saves first, and what is to go. */
static int sets_record(NTW_PLAN *p)
{
    static const unsigned char one[4] = { 1, 0, 0, 0 };
    char path[NTI_PATH];
    char have[NTI_PATH];
    char want[NTI_PATH];
    int s;

    for (s = 0; s < INST_SETS; s++) {
        const NTW_DEF *def = &ntwDefs[NTW_SETS + s];
        int there = NTI_ABSENT;

        if (!inst_nt_drv_key(def->Name, path, sizeof(path)) ||
            !inst_nt_image_path(def->Image, want, sizeof(want))) {
            return 0;
        }
        if (!p->Set[s]) {
            there = set_key_read(path, have, sizeof(have));
        }
        /* A left-out set's key that stays (set_out) is in no record this
         * run saves, nor is its image, so that an uninstall after a stop
         * leaves another's driver whole as well. */
        if (p->KeyGone[s] ||
            (there == NTI_PRESENT && have[0] != '\0' &&
             !inst_eq(have, want))) {
            inst_nt_rec_text_drop(recText, path);
            if (there != NTI_ABSENT) {
                set_image_keep(def, have);
            }
        }
        if (p->D[NTW_SETS + s] == NULL) {
            continue;
        }
        if (!inst_nt_set_key(inst_set_off_name(s), path, sizeof(path))) {
            return 0;
        }
        inst_nt_rec_text_drop(recText, path);
        if (!p->Set[s] &&
            !inst_nt_rec_set_add(recText, sizeof(recText), path, REG_DWORD,
                                 sizeof(one), one)) {
            reject("The install's record cannot hold another entry. Nothing "
                "has been changed.\n");
            return 0;
        }
        p->SetOut[s] = !p->Set[s] &&
                       set_entry(recText, &ntwDefs[NTW_SETS + s], path,
                                 sizeof(path), SET_ANY);
    }
    return 1;
}

static int plan_make(const NTW_RUN *r, NTW_PLAN *p)
{
    int carryDir = 0;
    char self[MAX_PATH + 1];
    char path[MAX_PATH + 1];
    char why[256];
    int rule[NTI_TYPES];
    int tick[NTI_TYPES];
    int untick[NTI_TYPES];
    int ours[NTI_TYPES];
    int i;
    int t;
    int any = 0;

    memset(p, 0, sizeof(*p));
    p->Usbd = -1;
    if (!set_check(r)) {
        return 0;
    }
    if (GetModuleFileNameA(NULL, self, sizeof(self)) == 0 ||
        !inst_nt_pkg_root(self, p->Root, sizeof(p->Root))) {
        reject("Setup must run from the package's tools\\rdcuinst\\ folder. "
            "Unzip the WHOLE package and run tools\\rdcuinst\\RDCUINST.EXE "
            "from it.\n");
        return 0;
    }
    /* winwdm, the folder the older systems' files were in before nt3-4,
     * is accepted for it so that a script that names it keeps working. */
    if (r->Dir != NULL && r->Dir[0] != '\0' &&
        !inst_eq(r->Dir, inst_family_dir(INST_FAM_NT34)) &&
        !inst_eq(r->Dir, inst_family_dir(INST_FAM_NT86)) &&
        !inst_eq(r->Dir, "winwdm")) {
        reject("/dir %s: on this Windows the package's folder is %s.\n", r->Dir,
            inst_family_dir(INST_FAM_NT34));
        return 0;
    }
    if (!join(p->Ww, sizeof(p->Ww), p->Root, inst_family_dir(INST_FAM_NT34)) ||
        GetSystemDirectoryA(p->Sys, sizeof(p->Sys)) == 0 ||
        !join(p->Drv, sizeof(p->Drv), p->Sys, "drivers")) {
        reject("Setup could not make its folders' names. Nothing has been "
            "changed.\n");
        return 0;
    }
    say("Package: %s\nFolder:  %s\n\n", p->Root, p->Ww);
    if (!audio_plan(r, p)) {
        return 0;
    }
    {
        static const char *const printer[] = {
            "rdcuprnw.inf", "rdcuprn.sys", "rdcuprmn.dll"
        };
        int count = 0;
        int bad = 0;
        int j;
        for (j = 0; j < 3; j++) {
            int state;
            if (!pkg_path(p, printer[j], path, sizeof(path))) { bad = 1; continue; }
            state = file_state(path);
            if (state == NTI_PRESENT) count++;
            else if (state != NTI_ABSENT) bad = 1;
        }
        if (bad || (count != 0 && count != 3)) {
            reject("The printer set is incomplete or unreadable. Nothing has been changed.\n");
            return 0;
        }
    }
    for (i = 0; i < NTW_DEFS; i++) {
        NTI_INF inf;
        unsigned char *b;
        unsigned long n = 0;
        int st;
        if (!reading()) {
            return 0;
        }
        if (!pkg_path(p, ntwDefs[i].Inf, path, sizeof(path))) {
            continue;
        }
        st = file_state(path);
        if (st == NTI_ABSENT) {
            logl("ntinst: %s: not in the package\n", path);
            continue;
        }
        b = st == NTI_PRESENT ? file_read(path, &n) : NULL;
        if (b == NULL) {
            reject("%s could not be read. Nothing has been changed.\n", path);
            return 0;
        }
        if (!pkg_path(p, ntwDefs[i].Image, path, sizeof(path)) ||
            file_state(path) != NTI_PRESENT) {
            free(b);
            reject("The package is incomplete: %s is missing. Unzip the whole "
                "package. Nothing has been changed.\n", path);
            return 0;
        }
        p->D[i] = (NTI_DRV *)malloc(sizeof(NTI_DRV));
        if (p->D[i] == NULL || !inst_nt_inf_load(&inf, (const char *)b, n)) {
            free(b);
            reject("Out of memory.\n");
            return 0;
        }
        free(b);
        if (!inst_nt_drv_read(&inf, ntwDefs[i].Name, ntwDefs[i].Image,
                              ntwDefs[i].PciType, p->D[i])) {
            reject("%s: this Setup cannot read it (error %d). Nothing has been "
                "changed.\n", ntwDefs[i].Inf, p->D[i]->Error);
            inst_nt_inf_free(&inf);
            return 0;
        }
        inst_nt_inf_free(&inf);
        if (ntwDefs[i].Inf2 != NULL) {
            if (!pkg_path(p, ntwDefs[i].Inf2, path, sizeof(path))) {
                reject("The package is incomplete: %s is not in its file table. "
                    "Nothing has been changed.\n", ntwDefs[i].Inf2);
                return 0;
            }
            st = file_state(path);
            if (st == NTI_ABSENT) {
                reject("The package is incomplete: %s is missing. Unzip the whole "
                    "package. Nothing has been changed.\n", path);
                return 0;
            }
            b = st == NTI_PRESENT ? file_read(path, &n) : NULL;
            if (b == NULL) {
                reject("%s could not be read. Nothing has been changed.\n", path);
                return 0;
            }
            if (!inst_nt_inf_load(&inf, (const char *)b, n)) {
                free(b);
                reject("Out of memory.\n");
                return 0;
            }
            free(b);
            st = inst_nt_drv_add(&inf, ntwDefs[i].PciType, p->D[i]);
            inst_nt_inf_free(&inf);
            if (!st) {
                reject("%s: this Setup cannot read it (error %d). Nothing has been "
                    "changed.\n", ntwDefs[i].Inf2, p->D[i]->Error);
                return 0;
            }
        }
        if (i < NTW_CTLS) {
            any = 1;
        }
    }
    if (!any) {
        reject("The package's %s folder holds none of this Windows' INFs "
            "(rdcuxhcw.inf, rdcuehcw.inf, rdcucmw.inf). Unzip the whole "
            "package. Nothing has been changed.\n",
            inst_family_dir(INST_FAM_NT34));
        return 0;
    }
    /* The boxes (design record 0002, section 8.8): no controller can be
     * listed here; a type's box starts ticked, ours where this
     * project's driver for it is installed. */
    for (t = 0; t < NTI_TYPES; t++) {
        STK_BOX b;
        p->Carried[t] = 0;
        ours[t] = 0;
        for (i = 0; i < NTW_DEFS; i++) {
            int has[NTI_TYPES];
            if (p->D[i] == NULL) {
                continue;
            }
            inst_nt_drv_types(p->D[i], has);
            if (has[t]) {
                p->Carried[t] = 1;
                if (inst_nt_drv_key(ntwDefs[i].Name, path, sizeof(path)) &&
                    key_there(path) == NTI_PRESENT) {
                    ours[t] = 1;
                }
            }
        }
        inst_stk_box_ntold(t, STK_NTO_NONE, NULL, 0, ours[t], &b);
        rule[t] = b.Ticked;
        tick[t] = r->Tick != NULL ? r->Tick[t] : 0;
        untick[t] = r->Untick != NULL ? r->Untick[t] : 0;
    }
    if (!inst_nt_boxes(rule, tick, untick, p->Carried, p->Boxes, why,
                       sizeof(why))) {
        reject("Cannot continue: %s Nothing has been changed.\n", why);
        return 0;
    }
    for (i = 0; i < NTW_DEFS; i++) {
        if (p->D[i] != NULL) {
            (void)inst_nt_drv_filter(p->D[i], p->Boxes);
            p->In[i] = inst_nt_drv_in(p->D[i]);
        }
    }
    if (!reading()) {
        return 0;
    }
    if (r->NoThunderbolt && !r->TbNet) {
        p->In[2] = 0;
    }
    if (!sets_plan(r, p) || !net_plan(r, p)) {
        return 0;
    }
    if (p->AudioSet == NTI_PRESENT) {
        if (!r->List && !r->Window && !r->Yes && !r->Audio && !r->NoAudio) {
            char text[1024];
            char answer[16];
            inst_yesno_question(text, sizeof(text), "Install USB audio and MIDI?",
                                "install both drivers", "leave them out", 0);
            do {
                if (!fr->Ask(INST_Q_NTAUDIO, text, 0, 0, answer, sizeof(answer))) {
                    return 0;
                }
                p->Audio = inst_tb_answer(answer, 0);
            } while (p->Audio < 0);
        }
        for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
            p->In[i] = p->In[i] && p->Audio;
        }
    }
    /* An Extra image of an installed driver (the HID minidriver's class
     * stand-in, hidclass.sys): the minidriver cannot load without it, so
     * where the INF is carried the stand-in must be too. */
    p->Hid = 0;
    for (i = 0; i < NTW_DEFS; i++) {
        if (p->D[i] == NULL || !p->In[i] || ntwDefs[i].Extra == NULL) {
            continue;
        }
        if (!pkg_path(p, ntwDefs[i].Extra, path, sizeof(path)) ||
            file_state(path) != NTI_PRESENT) {
            reject("The package is incomplete: %s is missing. Unzip the whole "
                "package. Nothing has been changed.\n", ntwDefs[i].Extra);
            return 0;
        }
        p->Hid = 1;
    }
    /* The give-back at an update (design record 0061, section 6.1;
     * questions 1467 and 1471): an installed driver every box type of which
     * the user unticked is taken out, as the uninstall takes it out; one
     * unticked by the rule alone is left. A run that would take out every
     * driver installed and install none is the uninstall (question 1477). */
    {
        int out = 0;
        int stays = 0;
        for (i = 0; i < NTW_DEFS; i++) {
            int there;
            p->Gb[i] = NTI_GB_NONE;
            if (!inst_nt_drv_key(ntwDefs[i].Name, path, sizeof(path))) {
                continue;
            }
            there = key_there(path);
            if (there == NTI_UNREAD) {
                reject("Setup could not read HKLM\\%s. Nothing has been "
                    "changed.\n", path);
                return 0;
            }
            if (p->D[i] != NULL) {
                p->Gb[i] = inst_nt_gb(p->D[i], there == NTI_PRESENT, p->Boxes,
                                      untick);
            }
            if (p->Gb[i] == NTI_GB_OUT) {
                out = 1;
            } else if ((p->D[i] != NULL && p->In[i]) || there == NTI_PRESENT) {
                stays = 1;
            }
            logl("ntinst: %s: installed %d, in the run %d, give-back %d\n",
                 ntwDefs[i].Name, there == NTI_PRESENT,
                 p->D[i] != NULL && p->In[i], p->Gb[i]);
        }
        if (out && !stays) {
            reject("With these boxes every driver of this package that is "
                "installed would be taken out and none installed: that is "
                "the uninstall. Run tools\\rdcuinst\\RDCUINST.EXE /uninstall "
                "instead. Nothing has been changed.\n");
            return 0;
        }
    }
    /* Services\<NAME> of each driver in the run (question 1321). */
    for (i = 0; i < NTW_DEFS; i++) {
        int key;
        int start;
        unsigned long type;
        unsigned long value;
        int c;
        if (!p->In[i] || !join(path, sizeof(path), NTI_SVC_ROOT,
                               ntwDefs[i].Name)) {
            continue;
        }
        key_start(path, &key, &start, &type, &value);
        c = inst_nt_svc_clash(key, start, type, value);
        logl("ntinst: %s: key %d, Start %d (type %lu, %lu): %d\n", path, key,
             start, type, value, c);
        if (c == 1) {
            reject("HKLM\\%s has a Start value other than 4, so Windows' own "
                "loader could start %s beside rdc-winwdm's host. Remove that "
                "service (or set its Start to 4) first. Nothing has been "
                "changed.\n", path, ntwDefs[i].Image);
            return 0;
        }
        if (c == 2) {
            reject("Setup could not read HKLM\\%s. Nothing has been changed.\n",
                path);
            return 0;
        }
    }
    /* usbd.sys (design record 0024, sections 8 and 9). */
    if (pkg_path(p, "rdcuusbd.sys", path, sizeof(path)) &&
        file_state(path) == NTI_PRESENT) {
        char have[MAX_PATH + 1];
        int st;
        ver_read(path, &p->UsbdPkg);
        if (!join(have, sizeof(have), p->Drv, "usbd.sys")) {
            return 0;
        }
        st = file_state(have);
        if (st == NTI_PRESENT) {
            ver_read(have, &p->UsbdHave);
        }
        p->Usbd = inst_nt_usbd(st, ver_ours(&p->UsbdHave, "rdcuusbd",
                                            "usbd.sys"),
                               p->UsbdHave.V, p->UsbdPkg.V);
        {
            /* Design record 0024, section 8: the decision logged with the
             * file's size and version, before any change. */
            char sha[65];
            unsigned long size = 0;
            int sized = st == NTI_PRESENT && file_hash(have, &size, sha);
            logl("usbd.sys: %s, %s %lu bytes, version %lu.%lu.%lu.%lu%s, "
                 "ours %d, decision %d\n", have,
                 st == NTI_ABSENT ? "absent" :
                 st == NTI_PRESENT ? "present" : "not read",
                 size, p->UsbdHave.V[0], p->UsbdHave.V[1], p->UsbdHave.V[2],
                 p->UsbdHave.V[3],
                 st == NTI_PRESENT && !sized ? " (its size not read)" : "",
                 ver_ours(&p->UsbdHave, "rdcuusbd", "usbd.sys"), p->Usbd);
        }
    }
    install_dir(r, p->Dir, sizeof(p->Dir), p->Prev, sizeof(p->Prev),
                &carryDir);
    if (p->Dir[0] == '\0') {
        reject("The install folder's name is too long. Nothing has been "
            "changed.\n");
        return 0;
    }
    /* The record this run starts from (question 1322): every entry of the
     * registered folder's record, then of one already in the folder this
     * run installs to, so that an update into another folder (/to) keeps
     * the earlier folder's files and a driver it leaves out in the
     * uninstall's inventory. A record there that is not whole stops the
     * run before any change. */
    {
        const char *dirs[2];
        unsigned char *rb[2];
        unsigned long rn[2];
        int d;
        int c;
        dirs[0] = p->Prev;
        dirs[1] = carryDir ? p->Dir : "";
        for (d = 0; d < 2; d++) {
            int st;
            rb[d] = NULL;
            rn[d] = 0;
            if (dirs[d][0] == '\0' ||
                !join(path, sizeof(path), dirs[d], NTI_REC_NAME)) {
                continue;
            }
            st = file_state(path);
            if (st == NTI_ABSENT) {
                continue;
            }
            rb[d] = st == NTI_PRESENT ? file_read(path, &rn[d]) : NULL;
            if (rb[d] == NULL) {
                say("%s could not be read. Nothing has been changed.\n", path);
                free(rb[0]);
                return 0;
            }
        }
        strcpy(recText, NTI_REC_HEAD "\r\n");
        c = inst_nt_rec_carry(recText, sizeof(recText),
                              (const char *)rb[0], (size_t)rn[0],
                              (const char *)rb[1], (size_t)rn[1]);
        free(rb[0]);
        free(rb[1]);
        if (c < 0) {
            reject("The record of an earlier install (%s in %s or %s) is not "
                "whole, or holds more than Setup can carry. Uninstall with "
                "it first, or remove it by hand. Nothing has been changed.\n",
                NTI_REC_NAME, p->Prev[0] != '\0' ? p->Prev : "-", p->Dir);
            return 0;
        }
        logl("ntinst: %d entries carried from the earlier record(s)\n", c);
        if (!sets_record(p)) {
            return 0;
        }
    }
    if (!audio_owned(p)) {
        return 0;
    }
    /* A file this run writes that Windows is to delete or rename at its
     * next start (an uninstall's delete left for the restart): the new
     * file would go with it, so the run stops before any change. */
    {
        HKEY k;
        DWORD t = 0;
        DWORD n = 0;
        char *m = NULL;
        LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                               "SYSTEM\\CurrentControlSet\\Control\\Session "
                               "Manager", 0, KEY_QUERY_VALUE, &k);
        if (e == ERROR_SUCCESS) {
            e = RegQueryValueExA(k, "PendingFileRenameOperations", NULL, &t,
                                 NULL, &n);
            if (e == ERROR_SUCCESS && n > 0) {
                m = (char *)malloc(n + 2);
                if (m == NULL || RegQueryValueExA(k,
                        "PendingFileRenameOperations", NULL, &t,
                        (LPBYTE)m, &n) != ERROR_SUCCESS) {
                    free(m);
                    m = NULL;
                    e = ERROR_INVALID_DATA;
                } else {
                    m[n] = '\0';
                    m[n + 1] = '\0';
                }
            }
            RegCloseKey(k);
        }
        if (e != ERROR_SUCCESS && !absent_err(e)) {
            reject("Setup could not read which files Windows changes at its next "
                "start (error %lu). Nothing has been changed.\n",
                (unsigned long)e);
            return 0;
        }
        if (m != NULL) {
            const char *dst[NTW_DEFS * 3 + 6];
            char netMedia[MAX_PATH + 1];
            int c = 0;
            for (i = 0; i < NTW_DEFS; i++) {
                if (p->In[i]) {
                    dst[c++] = ntwDefs[i].Image;
                }
            }
            if (p->Usbd == NTI_USBD_COPY || p->Usbd == NTI_USBD_REPLACE) {
                dst[c++] = "usbd.sys";
            }
            if (p->Hid) {
                dst[c++] = "hidclass.sys";
            }
            if (p->Net.Value) {
                dst[c++] = p->NetImage;
            }
            /* The images are in System32\drivers; both INFs and the
             * record are in the install folder. */
            {
                int images = c;
                for (i = 0; i < NTW_DEFS; i++) {
                    if (p->In[i]) {
                        dst[c++] = ntwDefs[i].Inf;
                        if (ntwDefs[i].Inf2 != NULL) {
                            dst[c++] = ntwDefs[i].Inf2;
                        }
                    }
                }
                if (p->Net.Value) {
                    if (!join(netMedia, sizeof(netMedia), "tbnet", p->NetImage)) {
                        free(m);
                        return 0;
                    }
                    dst[c++] = netMedia;
                    dst[c++] = "tbnet\\oemsetup.inf";
                }
                dst[c++] = NTI_REC_NAME;
                for (i = 0; i < c; i++) {
                    int made = join(path, sizeof(path),
                                    i < images ? p->Drv : p->Dir, dst[i]);
                    if (made && inst_nt_pending(m, (size_t)n, path)) {
                        say("%s is to be deleted or replaced when Windows next "
                            "starts. Restart Windows, then run this Setup again. "
                            "Nothing has been changed.\n", path);
                        free(m);
                        return 0;
                    }
                }
            }
            free(m);
        }
    }
#if defined(RDCU_NOBOOT) || defined(RDCU_SCOPE_98UP)
    /* This scope carries no boot piece: neither the driver disk's key nor a
     * BOOT tree takes part in an ordinary install. */
    p->Boot = 0;
    p->BootPath[0] = '\0';
    p->BootSource[0] = '\0';
#else
    /* A system installed from the NT driver disk (question 1696). */
    p->Boot = boot_read(p->BootPath, sizeof(p->BootPath));
    if (p->Boot < 0) {
        reject("Setup could not read HKLM\\%s. Nothing has been changed.\n",
            NTI_BOOT_KEY);
        return 0;
    }
    if (p->Boot && p->BootPath[0] != '\0') {
        (void)inst_nt_boot_source(p->Root, r->Major, r->Minor, p->BootSource,
                                 sizeof(p->BootSource));
    }
    logl("ntinst: %s: %d, the piece's file %s\n", NTI_BOOT_KEY, p->Boot,
         p->BootPath);
#endif
    return 1;
}

static void plan_say(const NTW_PLAN *p, int held)
{
    int t;
    int i;

    say("The boxes (no controller can be listed on this Windows):\n");
    for (t = 0; t < NTI_TYPES; t++) {
        if (!p->Carried[t]) {
            continue;
        }
        say("  %s: %s\n", inst_nt_type_name(t),
            p->Boxes[t] ? "ticked: installed" : "unticked: left out");
    }
    if (p->Net.Enabled) {
        say("  [%c] Thunderbolt networking (/tbnet or /notbnet)\n",
            p->Net.Value ? 'x' : ' ');
    }
    if (p->AudioSet == NTI_PRESENT) {
        say("  [%c] Class: USB audio and MIDI (/audio or /noaudio)\n",
            p->Audio ? 'x' : ' ');
    }
    for (i = 0; i < INST_SETS; i++) {
        if (p->D[NTW_SETS + i] == NULL) {
            continue;
        }
        say("  [%c] %s (%s)\n", p->Set[i] ? 'x' : ' ', inst_set_label(i),
            inst_set_switches(i));
        if (i == INST_SET_STOR && p->StorHeld) {
            say("      Always installed here: this Windows was installed from "
                "the RDC USB driver disk and may start through it.\n");
        }
        if (p->SetOut[i]) {
            say("      %s\n", inst_set_away(i));
        }
    }
    say("\nThe plan:\n");
    for (i = 0; i < NTW_DEFS; i++) {
        const NTI_DRV *d = p->D[i];
        int kept = 0;
        int k;
        if (d == NULL) {
            continue;
        }
        if (!p->In[i] && p->Gb[i] == NTI_GB_OUT) {
            /* Design record 0061, section 6.1. */
            say("  %s: given back: its controllers are left with no driver; "
                "its key, its file and its INF are taken out\n", d->Image);
            continue;
        }
        if (!p->In[i] && p->Gb[i] == NTI_GB_LEFT) {
            say("  %s: installed; left as it is (its boxes are unticked; "
                "/no%s gives its controllers back)\n", d->Image,
                ntwDefs[i].PciType == NTI_T_XHCI ? "xhci" : "ehci");
            continue;
        }
        if (held && !p->In[i] && i == 2) {
            say("  %s: unticked: left out\n", d->Image);
            continue;
        }
        if (!p->In[i] && i >= NTW_AUDIO_FIRST) {
            continue;
        }
        if (!p->In[i] && i >= NTW_SETS && i < NTW_SETS + INST_SETS) {
            say("  %s: %s\n", d->Image, p->SetOut[i - NTW_SETS] ?
                "taken away: its key, its file and its INF" :
                "unticked: left out");
            continue;
        }
        if (!p->In[i]) {
            say("  %s: not installed (no box of its controller types is "
                "ticked)\n", d->Image);
            continue;
        }
        for (k = 0; k < d->IdCount; k++) {
            kept += d->Ids[k].Kept;
        }
        say("  %s: copied to %s; hosted by rdc-winwdm as %s, %d hardware "
            "id(s) (%s%s%s)\n", d->Image, p->Drv, d->Name, kept,
            ntwDefs[i].Inf, ntwDefs[i].Inf2 != NULL ? ", " : "",
            ntwDefs[i].Inf2 != NULL ? ntwDefs[i].Inf2 : "");
    }
    if (p->Audio) {
        char hostctl[NTI_PATH];

        if (hostctl_find(1, hostctl, sizeof(hostctl))) {
            say("  Sound for Windows programs: after the install, %s "
                "winmm auto is run to connect it\n", hostctl);
        } else {
            say("  Sound for Windows programs: not connected by this run. "
                "After it, " NTW_SOUND_MANUAL ".\n");
        }
    }
    if (p->Hid) {
        say("  hidclass.sys: copied to %s (the HID class stand-in)\n",
            p->Drv);
    }
    switch (p->Usbd) {
    case NTI_USBD_COPY:
        say("  usbd.sys: copied to %s (this Windows has none)\n", p->Drv);
        break;
    case NTI_USBD_REPLACE:
        say("  usbd.sys: this package's earlier copy replaced\n");
        break;
    case NTI_USBD_KEEP:
        say("  usbd.sys: this package's copy is in place; left as it is\n");
        break;
    case NTI_USBD_LEAVE:
        say("  usbd.sys: the system has one (%lu.%lu.%lu.%lu); left as it "
            "is\n", p->UsbdHave.V[0], p->UsbdHave.V[1], p->UsbdHave.V[2],
            p->UsbdHave.V[3]);
        break;
    default:
        break;
    }
    if (p->Boot) {
        /* Roadmap question 1696. */
        if (held ? p->BootReplace : p->BootSource[0] != '\0' &&
                                   file_state(p->BootSource) == NTI_PRESENT) {
            say("  rdcuboot.sys: this system was installed from the RDC USB "
                "driver disk; %s is replaced by this package's, so that the "
                "drivers it holds for the system's start match the files; "
                "it and rdc-winwdm's host stay started with the system\n",
                p->BootPath);
        } else {
            say("  rdcuboot.sys: this system was installed from the RDC USB "
                "driver disk; its file is left as it is (%s); it and "
                "rdc-winwdm's host stay started with the system\n",
                p->BootPath[0] != '\0' ? "this package has none"
                                       : "its ImagePath is of no known form");
        }
    }
    say("  the INFs and the install's record: %s\n\n", p->Dir);
}

/* The window does not install here (question 1320). */
static void window_note(int uninstall)
{
    say("On this Windows Setup %s from the command line: run "
        "tools\\rdcuinst\\RDCUINST.EXE%s from the package in a command "
        "prompt. Nothing has been changed.\n",
        uninstall ? "uninstalls" : "installs",
        uninstall ? " /uninstall" : "");
}

static int ask_yes(const char *what)
{
    char text[1024];
    char line[16];
    int k;
    int v = -1;

    _snprintf(text, sizeof(text) - 1, "%s?\n  Y      go on\n  N      cancel: "
              "nothing is changed\n  Enter for [Y]: ", what);
    text[sizeof(text) - 1] = '\0';
    for (k = 0; v < 0; k++) {
        if (!fr->Ask(INST_Q_CONFIRM, k == 0 ? text : "  Type Y or N, or Enter "
                     "for [Y]: ", k > 0, 1, line, sizeof(line))) {
            say("\nNo answer: cancelled, nothing was changed.\n");
            return 0;
        }
        v = inst_tb_answer(line, 1);
    }
    if (v != 1) {
        say("Cancelled: nothing was changed.\n");
        return 0;
    }
    return 1;
}

static int ask_remove(void)
{
    char line[32];

    if (!fr->Ask(INST_Q_REMOVE, "Remove the drivers?\n  REMOVE  continue "
                 "(type the word in capitals)\n  N       cancel: nothing is "
                 "changed (anything else also cancels)\n  Enter for [N]: ",
                 0, 0, line, sizeof(line))) {
        say("\nNo answer: cancelled. (Scripts can use /yes.)\n");
        return 0;
    }
    if (strcmp(line, "REMOVE") != 0) {
        say("Cancelled: nothing was changed.\n");
        return 0;
    }
    return 1;
}

/* The end: a restart where the host runs or starts with the system
 * (design record 0057, section 6, item 5). */
/* A file whose delete was refused, deleted at the next start (design
 * record 0024, section 9), through MoveFileExA looked up at run time (no
 * program imports it). 1 scheduled. */
typedef BOOL (WINAPI *PFN_MOVEFILEEX)(LPCSTR, LPCSTR, DWORD);
static int ntwDeferred;

static int delete_later(const char *path)
{
    HMODULE k = GetModuleHandleA("kernel32.dll");
    PFN_MOVEFILEEX mfe = k != NULL ?
        (PFN_MOVEFILEEX)GetProcAddress(k, "MoveFileExA") : NULL;

    if (mfe == NULL || !mfe(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) {
        return 0;
    }
    ntwDeferred = 1;
    return 1;
}

static int end_code(int failed, int tbNet, int hostChanged)
{
    int key;
    int start;
    unsigned long type;
    unsigned long value;
    int scm = scm_state("WDMHOST");

    if (failed) {
        return INST_EXIT_FAILED;
    }
    key_start(NTI_HOST_KEY, &key, &start, &type, &value);
    /* A running host has already read its registrations. Only a repeat
     * with no writes affecting the hosted install can skip the restart. */
    if (!ntwDeferred && tbNet && !hostChanged && scm == NTI_SCM_RUNNING &&
        start == NTI_PRESENT && type == REG_DWORD && value == 1UL) {
        return INST_EXIT_DONE;
    }
    if (ntwDeferred || inst_nt_restart(scm, start, type, value)) {
        return INST_EXIT_RESTART;
    }
    say("rdc-winwdm's host is stopped and starts on demand: it loads the "
        "drivers when it next starts (HOSTCTL start, or the first program "
        "that uses WDMWAVE.DLL).\n");
    return INST_EXIT_DONE;
}

/* The record's entries, for the uninstall: *out an array of them (free
 * it), as many as the record holds, with NTW_UN_SPARE more for the
 * fallback. -1 where there is no whole record (*out NULL). */
#define NTW_UN_SPARE 8
typedef struct _NTW_UN {
    int Kind;
    char Path[NTI_PATH];
    int Recorded;
    unsigned long Size;
    char Sha[65];
    int Action;         /* NTI_RM_*; for a key, 1 present */
} NTW_UN;

static int un_read(const char *dir, NTW_UN **out)
{
    char path[MAX_PATH + 1];
    unsigned char *b;
    unsigned long n = 0;
    char *line;
    char *next;
    int count = 0;
    int whole;
    NTW_UN *u;

    *out = NULL;
    if (!join(path, sizeof(path), dir, NTI_REC_NAME)) {
        recText[0] = '\0';
        return -1;
    }
    b = file_read(path, &n);
    recText[0] = '\0';
    if (b == NULL) {
        return -1;
    }
    /* Whole, or not used (inst_nt_rec_whole: its head, its footer's
     * count, no NUL, no line that is not an entry); the array as large as
     * the footer's count, whatever an install made it. */
    whole = inst_nt_rec_whole((const char *)b, (size_t)n);
    if (whole < 0) {
        free(b);
        return -1;
    }
    u = (NTW_UN *)calloc((size_t)whole + NTW_UN_SPARE, sizeof(NTW_UN));
    if (u == NULL) {
        free(b);
        return -1;
    }
    if (inst_nt_host_prior((const char *)b) != 0) {
        const char *footer = strstr((const char *)b, "\r\nend|");
        size_t len = (size_t)(footer + 2 - (const char *)b);

        if (len >= sizeof(recText)) {
            free(u);
            free(b);
            return -1;
        }
        memcpy(recText, b, len);
        recText[len] = '\0';
    }
    next = strchr((char *)b, '\n');
    for (line = next != NULL ? next + 1 : NULL; line != NULL; line = next) {
        next = strchr(line, '\n');
        if (next != NULL) {
            *next++ = '\0';
        }
        if (line[0] == '\0' || (line[0] == '\r' && line[1] == '\0') ||
            strncmp(line, "end|", 4) == 0) {
            continue;
        }
        if (count >= whole ||
            !inst_nt_rec_parse(line, &u[count].Kind, u[count].Path,
                               sizeof(u[count].Path), &u[count].Size,
                               u[count].Sha)) {
            free(u);
            free(b);
            return -1;
        }
        u[count].Recorded = 1;
        count++;
    }
    free(b);
    *out = u;
    return count;
}

#define NTW_SERIAL_PORTS NTI_HOST_KEY "\\RdcUsbSerialPorts"

/* The hosted serial driver keeps its COM numbers under the host's own key,
 * not under Drivers\rdcuser, so deleting that key leaves them
 * (rdc-usb-function-drivers' design record 0038, section 12). Where the
 * entries name the serial driver's key, the table is added as one more key
 * entry, so the boot rule and the messages treat it as they treat that
 * key; nothing else under the host's key is named. The entries are the
 * install record's: without one nothing shows that Setup installed the
 * serial driver, and the table stays. The caller's array has room for one
 * more entry (NTW_UN_SPARE). Returns the new count. */
static int un_serial_ports(NTW_UN *un, int count)
{
    static const char table[] = NTW_SERIAL_PORTS;
    char key[NTI_PATH];
    int named = 0;
    int i;

    if (!inst_nt_drv_key("rdcuser", key, sizeof(key))) {
        return count;
    }
    for (i = 0; i < count; i++) {
        if (un[i].Kind != NTI_REC_KEY) {
            continue;
        }
        if (inst_eq(un[i].Path, table)) {
            return count;
        }
        named |= inst_eq(un[i].Path, key);
    }
    if (named) {
        memset(&un[count], 0, sizeof(un[count]));
        un[count].Kind = NTI_REC_KEY;
        inst_copy(un[count].Path, table, sizeof(un[count].Path));
        count++;
    }
    return count;
}

/* One file of the package to dir\name: its entry recorded and the record
 * saved before the file is replaced, so that a stop midway leaves it in
 * the uninstall's inventory (where its bytes then differ, the uninstall
 * leaves it). 1 done. */
static int install_file(const char *src, const char *dir, const char *name,
                        const char *tmpName, int kind, unsigned long *size,
                        char *sha65)
{
    char to[MAX_PATH + 1];
    unsigned char *b;
    unsigned long n = 0;
    int ok;

    b = file_read(src, &n);
    if (b == NULL || !join(to, sizeof(to), dir, name)) {
        free(b);
        return 0;
    }
    inst_sha256(b, (size_t)n, sha65);
    {
        /* The entry the record held for this file, put back where the
         * replacement fails (the earlier file is still there then). */
        int oldKind = 0;
        unsigned long oldSize = 0;
        char oldSha[65];
        int had = rec_find(to, &oldKind, &oldSize, oldSha);
        int saved;
        ok = rec_add(kind, to, n, sha65);
        saved = ok && rec_save();
        if (!saved || !put_file(dir, name, tmpName, b, n)) {
            /* Not replaced: the record in memory as it was, and on disk
             * where the new entry reached it. */
            ok = 0;
            if (had) {
                if (!rec_add(oldKind, to, oldSize, oldSha)) {
                    logl("ntinst: %s: the earlier entry could not be put "
                         "back\n", to);
                }
            } else {
                rec_drop(to);
            }
            if (saved && !rec_save()) {
                logl("ntinst: %s: the record keeps the entry of a file not "
                     "replaced\n", to);
            }
        }
    }
    free(b);
    *size = n;
    return ok;
}

/* One file of a driver given back, as the uninstall takes a file away
 * (design record 0024, section 9): removed where it still holds the bytes
 * the record gives it, or, with no entry, where its version resource is
 * this project's; its entry then out of the record. 1 done or nothing to
 * do, 0 failed. */
static int gb_file(NTW_RUN *r, const char *path)
{
    char internal[NTI_SVC];
    int kind = 0;
    unsigned long recSize = 0;
    char recSha[65];
    unsigned long size = 0;
    char sha[65];
    int recorded = rec_find(path, &kind, &recSize, recSha);
    int st = file_state(path);
    int ours = 0;
    int act;

    sha[0] = '\0';
    if (st == NTI_PRESENT && !file_hash(path, &size, sha)) {
        st = NTI_UNREAD;
    }
    if (st == NTI_UNREAD) {
        say("%s: could not be read; left, and the give-back is not "
            "finished.\n", path);
        return 0;
    }
    if (st == NTI_PRESENT && !recorded) {
        NTW_VER v;
        const char *base = strrchr(path, '\\');
        base = base != NULL ? base + 1 : path;
        /* As the uninstall reads it. */
        inst_copy(internal, base, sizeof(internal));
        ver_read(path, &v);
        ours = ver_ours(&v, internal, base);
    }
    act = inst_nt_file_remove(st, recorded, recSize, recorded ? recSha : "",
                              size, sha, ours);
    logl("ntinst: give-back: %s: state %d, recorded %d, action %d\n", path,
         st, recorded, act);
    if (act == NTI_RM_LEAVE) {
        say("%s: not removed, it is not this project's or has changed since "
            "the install.\n", path);
    } else if (act == NTI_RM_REMOVE) {
        r->Changed = 1;
        r->HostChanged = 1;
        if (!DeleteFileA(path)) {
            DWORD err = GetLastError();
            if (!delete_later(path)) {
                say("%s: could not be removed (error %lu).\n", path,
                    (unsigned long)err);
                return 0;
            }
            say("%s: in use (error %lu): removed at the next start of "
                "Windows.\n", path, (unsigned long)err);
        } else {
            say("%s: removed.\n", path);
        }
    }
    if (recorded && act != NTI_RM_LEAVE) {
        rec_drop(path);
    }
    return 1;
}

/* A driver given back (design record 0061, section 6.1; question 1471):
 * its image and its INF in the install folder and in the folder registered
 * before, each deleted or left for the next start, then its key, which is
 * what makes the plan of a later run see the driver installed: so that a
 * run stopped before the key's deletion is taken up by the next Setup run;
 * the record saved. 1 done. */
static int gb_out(NTW_RUN *r, const NTW_PLAN *p, const NTW_DEF *def)
{
    char key[NTI_PATH];
    char path[MAX_PATH + 1];
    int there;

    if (!inst_nt_drv_key(def->Name, key, sizeof(key))) {
        return 0;
    }
    if ((def != &retiredNet || !p->Net.Value ||
         !inst_eq(p->NetImage, def->Image)) &&
        (!join(path, sizeof(path), p->Drv, def->Image) || !gb_file(r, path))) {
        return 0;
    }
    if (join(path, sizeof(path), p->Dir, def->Inf) && !gb_file(r, path)) {
        return 0;
    }
    if (p->Prev[0] != '\0' && !inst_eq(p->Prev, p->Dir) &&
        join(path, sizeof(path), p->Prev, def->Inf) &&
        !gb_file(r, path)) {
        return 0;
    }
    if (def->Inf2 != NULL) {
        if (join(path, sizeof(path), p->Dir, def->Inf2) &&
            !gb_file(r, path)) {
            return 0;
        }
        if (p->Prev[0] != '\0' && !inst_eq(p->Prev, p->Dir) &&
            join(path, sizeof(path), p->Prev, def->Inf2) &&
            !gb_file(r, path)) {
            return 0;
        }
    }
    there = key_there(key);
    if (there == NTI_UNREAD) {
        say("HKLM\\%s: could not be read.\n", key);
        return 0;
    }
    if (there == NTI_PRESENT) {
        r->Changed = 1;
        r->HostChanged = 1;
        if (!key_delete_tree(HKEY_LOCAL_MACHINE, key)) {
            say("HKLM\\%s: could not be removed.\n", key);
            return 0;
        }
        say(def == &retiredNet ? "HKLM\\%s: removed.\n" :
            "HKLM\\%s: removed (its controllers given back).\n", key);
    }
    rec_drop(key);
    return rec_save();
}

/* A set the user left out that an earlier run installed (design record 0057,
 * section 19): the key, for serial then the COM number table, so that the
 * host takes no driver whose file is going; then every file and INF of it
 * that the record names. A key that is not this project's any more stays,
 * and leaves the record; a recorded one without an image is an install that
 * stopped. Each entry goes from the record with its file, so
 * what is left is taken up by the next run. 1 done. */
static int set_out(NTW_RUN *r, const NTW_PLAN *p, int set)
{
    const NTW_DEF *def = &ntwDefs[NTW_SETS + set];
    char key[NTI_PATH];
    char want[NTI_PATH];
    char path[NTI_PATH];
    char have[NTI_PATH];
    int kind;
    unsigned long size;
    char sha[65];
    int there;
    int guard;

    if (!inst_nt_drv_key(def->Name, key, sizeof(key)) ||
        !inst_nt_image_path(def->Image, want, sizeof(want))) {
        return 0;
    }
    there = set_key_read(key, have, sizeof(have));
    if (there == NTI_UNREAD) {
        say("HKLM\\%s: could not be read.\n", key);
        return 0;
    }
    if (there == NTI_PRESENT &&
        (!rec_find(key, &kind, &size, sha) ||
         (have[0] != '\0' && !inst_eq(have, want)))) {
        say("HKLM\\%s: not removed, it is not this project's or has changed "
            "since the install.\n", key);
        set_image_keep(def, have);
    } else if (there == NTI_PRESENT || rec_find(key, &kind, &size, sha)) {
        if (there == NTI_PRESENT) {
            r->Changed = 1;
            r->HostChanged = 1;
            if (!key_delete_tree(HKEY_LOCAL_MACHINE, key)) {
                say("HKLM\\%s: could not be removed.\n", key);
                return 0;
            }
            say("HKLM\\%s: removed.\n", key);
        }
        /* After the key, so that a driver that stays keeps its numbers; by
         * the key's entry, so that a stopped run is finished. */
        if (set == INST_SET_SER && key_there(NTW_SERIAL_PORTS) != NTI_ABSENT) {
            r->Changed = 1;
            r->HostChanged = 1;
            if (!key_delete_tree(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS)) {
                say("HKLM\\%s: could not be removed.\n", NTW_SERIAL_PORTS);
                return 0;
            }
        }
    }
    rec_drop(key);
    if (!rec_save()) {
        return 0;
    }
    /* One entry goes with each turn; the record's size bounds them. */
    for (guard = 0; guard < NTW_REC_CAP &&
                    set_entry(recText, def, path, sizeof(path), SET_FILES);
         guard++) {
        if (!gb_file(r, path)) {
            return 0;
        }
        rec_drop(path);
        if (!rec_save()) {
            return 0;
        }
    }
    (void)p;
    return 1;
}

/* ConnectMultiplePorts set to 1 under one class driver's Parameters key
 * where it is not 1 (inst_nt_cmp_write), the value before said; the
 * uninstall leaves it (question 1759). */
static void cmp_set(const char *key, const char *name)
{
    HKEY k;
    DWORD type = 0;
    DWORD v = 0;
    DWORD n = sizeof(v);
    DWORD one = 1;
    LONG e;
    LONG q;
    int state;

    e = RegCreateKeyExA(HKEY_LOCAL_MACHINE, key, 0, NULL,
                        REG_OPTION_NON_VOLATILE,
                        KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &k, NULL);
    if (e != ERROR_SUCCESS) {
        say("%s's Parameters key could not be opened (error %ld):\n"
            "  a USB %s may not work until its %s is 1.\n", name, (long)e,
            name[0] == 'K' ? "keyboard" : "mouse", NTI_CMP_VALUE);
        return;
    }
    q = RegQueryValueExA(k, NTI_CMP_VALUE, NULL, &type, (BYTE *)&v, &n);
    state = q == ERROR_SUCCESS && n == sizeof(v) ? 1 :
            absent_err(q) ? 0 : -1;
    if (!inst_nt_cmp_write(state, (unsigned long)type, (unsigned long)v)) {
        logl("%s %s: 1 already\n", name, NTI_CMP_VALUE);
        RegCloseKey(k);
        return;
    }
    e = RegSetValueExA(k, NTI_CMP_VALUE, 0, REG_DWORD, (const BYTE *)&one,
                       sizeof(one));
    RegCloseKey(k);
    if (e != ERROR_SUCCESS) {
        say("%s's %s could not be written (error %ld).\n", name,
            NTI_CMP_VALUE, (long)e);
        return;
    }
    /* What was there before, as read. */
    if (state == 1 && type == REG_DWORD) {
        say("%s's %s set to 1 (was %lu).\n", name, NTI_CMP_VALUE,
            (unsigned long)v);
    } else if (state == 0) {
        say("%s's %s set to 1 (it was not there).\n", name, NTI_CMP_VALUE);
    } else if (state == 1 || q == ERROR_SUCCESS || q == ERROR_MORE_DATA) {
        say("%s's %s set to 1 (it was not a number).\n", name,
            NTI_CMP_VALUE);
    } else {
        say("%s's %s set to 1 (it could not be read).\n", name,
            NTI_CMP_VALUE);
    }
}

/* The installed boot piece replaced by the package's (question 1696), so
 * that the images it holds for the system's start are the files this
 * install copies. Not in the install's record: the piece and its service
 * are Setup's, and the uninstall leaves them. Its service's Start and
 * rdc-winwdm's host's are not touched. 1 done, 0 failed. */
static int boot_replace(NTW_RUN *r, const NTW_PLAN *p, const char *src)
{
    char dir[MAX_PATH + 1];
    char *slash;
    unsigned char *b;
    unsigned long n = 0;
    int ok;

    inst_copy(dir, p->BootPath, sizeof(dir));
    slash = strrchr(dir, '\\');
    if (slash == NULL) {
        return 0;
    }
    *slash = '\0';
    b = file_read(src, &n);
    if (b == NULL) {
        say("%s: could not be read.\n", src);
        return 0;
    }
    r->Changed = 1;
    r->HostChanged = 1;
    ok = put_file(dir, slash + 1, "rdcuboot.tmp", b, n);
    free(b);
    if (ok) {
        say("%s: replaced by this package's (%lu bytes).\n", p->BootPath, n);
    } else {
        say("%s: could not be replaced; the earlier one is still in place.\n",
            p->BootPath);
    }
    return ok;
}

/* The machine-wide setting values this run writes (task 19.4, design record
 * 0057, section 14): each /set value into Services\RdcUsb, read back, and
 * recorded as a set| entry so that the uninstall deletes it. 1 every one
 * written (or none asked), 0 said. */
static int set_write(NTW_RUN *r)
{
    INST_ENV env;
    int k;
    int ok = 1;

    if (r->SetCount == 0) {
        return 1;
    }
    nt_env(r, &env);
    for (k = 0; k < r->SetCount; k++) {
        const INST_VALUE *v = &instValues[r->SetIndex[k]];
        char path[NTI_PATH];
        HKEY key;
        LONG e;
        const char *t;
        DWORD val;
        DWORD type;
        DWORD size;
        const BYTE *data;

        if (!inst_value_allowed(r->SetIndex[k], &env, r->SetValue[k]) ||
            !inst_nt_set_key(v->Name, path, sizeof(path))) {
            say("%s: could not be written (its name is too long, or it does "
                "not apply here).\n", v->Name);
            ok = 0;
            continue;
        }
        if (v->Kind == INST_VK_TEXT) {
            t = r->SetText != NULL ? r->SetText + k * INST_TEXT_CHARS : "";
            if (t[0] == '\0') {
                t = "auto";
            }
            type = REG_SZ;
            size = (DWORD)strlen(t) + 1;
            data = (const BYTE *)t;
        } else {
            val = (DWORD)r->SetValue[k];
            type = REG_DWORD;
            size = sizeof(val);
            data = (const BYTE *)&val;
        }
        /* The record secured before the value is written, so that a value
         * the record cannot hold is refused instead of applied and left
         * behind; the value is in the entry, so an update re-applies it. A
         * save that fails keeps the earlier entry of the same value. */
        {
            int pr = inst_nt_rec_set_put(recText, sizeof(recText), path,
                                         (unsigned long)type,
                                         (unsigned long)size, data,
                                         rec_save_cb, NULL);
            if (pr == 0) {
                say("%s could not be written: the install's record cannot "
                    "hold it.\n", v->Name);
                ok = 0;
                continue;
            }
            if (pr < 0) {
                say("%s could not be written: the install's record could not "
                    "be saved.\n", v->Name);
                ok = 0;
                continue;
            }
        }
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, NULL,
                            REG_OPTION_NON_VOLATILE,
                            KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &key,
                            NULL) != ERROR_SUCCESS) {
            say("%s could not be written (the key HKLM\\%s did not open).\n",
                v->Name, INST_MW_KEY);
            ok = 0;
            continue;
        }
        e = RegSetValueExA(key, v->Name, 0, type, data, size);
        if (e == ERROR_SUCCESS && !read_back(key, v->Name, type, data, size)) {
            e = ERROR_INVALID_DATA;
        }
        RegCloseKey(key);
        if (e != ERROR_SUCCESS) {
            say("%s could not be written (error %ld).\n", v->Name, (long)e);
            ok = 0;
            continue;
        }
        r->Changed = 1;
        r->HostChanged = 1;
        say("%s set for all controllers (it takes effect when the drivers "
            "next start).\n", v->Name);
    }
    return ok;
}

/* The recorded /set values re-applied after the keys' rebuild (task 19.4):
 * each set| entry's value written to its machine-wide key, so an update
 * keeps what /set set, and a rerun takes up a stop midway. Every recorded
 * entry is walked. 1 all written (or none recorded), 0 said. */
static int set_reapply(NTW_RUN *r)
{
    NTI_VAL *vals;
    int n = inst_nt_rec_set_count(recText);
    int i;
    int ok = 1;

    if (n == 0) {
        return 1;
    }
    vals = (NTI_VAL *)calloc((size_t)n, sizeof(NTI_VAL));
    if (vals == NULL) {
        say("Out of memory.\n");
        return 0;
    }
    n = inst_nt_rec_set_collect(recText, vals, n);
    for (i = 0; i < n; i++) {
        int idx = inst_value_find(vals[i].Name);
        HKEY key;
        LONG e;

        if (idx < 0 || instValues[idx].Loc != INST_LOC_MW) {
            continue;   /* not one of the machine-wide settings' rows */
        }
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, NULL,
                            REG_OPTION_NON_VOLATILE,
                            KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &key,
                            NULL) != ERROR_SUCCESS) {
            say("%s could not be written (the key HKLM\\%s did not open).\n",
                instValues[idx].Name, INST_MW_KEY);
            ok = 0;
            continue;
        }
        e = RegSetValueExA(key, instValues[idx].Name, 0, (DWORD)vals[i].Type,
                           (const BYTE *)vals[i].Data, (DWORD)vals[i].Size);
        if (e == ERROR_SUCCESS &&
            !read_back(key, instValues[idx].Name, (DWORD)vals[i].Type,
                       vals[i].Data, (DWORD)vals[i].Size)) {
            e = ERROR_INVALID_DATA;
        }
        RegCloseKey(key);
        if (e != ERROR_SUCCESS) {
            say("%s could not be written (error %ld).\n", instValues[idx].Name,
                (long)e);
            ok = 0;
            continue;
        }
        r->Changed = 1;
        r->HostChanged = 1;
        say("%s set for all controllers (it takes effect when the drivers "
            "next start).\n", instValues[idx].Name);
    }
    free(vals);
    return ok;
}

/* One recorded value's /defaults deletion (task 19.4): 1 deleted, 0 the
 * deletion failed, -1 not a machine-wide setting (its entry stays either
 * way; the -1 does not count as a failure). */
static int mw_drop(void *ctx, const char *name)
{
    NTW_RUN *r = (NTW_RUN *)ctx;
    int idx = inst_value_find(name);

    if (idx < 0 || instValues[idx].Loc != INST_LOC_MW) {
        return -1;
    }
    if (!set_delete_one(instValues[idx].Name)) {
        return 0;
    }
    r->Changed = 1;
    r->HostChanged = 1;
    return 1;
}

/* /defaults after the keys' rebuild (task 19.4): each recorded /set value
 * deleted from its machine-wide key, and its set| entry cleared on success,
 * so a later update does not bring the value back; a value whose deletion
 * fails keeps its entry, and the run reports the failure. Every recorded
 * entry is walked. 1 all gone (or none recorded), 0 said. */
static int set_defaults_clear(NTW_RUN *r)
{
    return inst_nt_rec_set_defaults(recText, mw_drop, r);
}

static int delete_retired_net_value(NTW_RUN *r, HKEY parent, const char *path)
{
    HKEY k;
    LONG e = RegOpenKeyExA(parent, path, 0, KEY_SET_VALUE, &k);

    if (e == ERROR_SUCCESS) {
        e = RegDeleteValueA(k, "RdcUsbCmNet");
        RegCloseKey(k);
        if (e == ERROR_SUCCESS) {
            r->Changed = 1;
            r->HostChanged = 1;
        }
    }
    if (e != ERROR_SUCCESS && !absent_err(e)) {
        say("%s: the retired networking setting could not be deleted (error %ld).\n",
            path, (long)e);
        return 0;
    }
    return 1;
}

static int native_net_recorded(void)
{
    const char *line = recText;
    const char *end;
    static const char suffix[] = "\\tbnet\\oemsetup.inf";

    /* Setup carries forward absolute paths from previous install folders. */
    while ((end = strchr(line, '\n')) != NULL) {
        if (inst_starts(line, "inf|")) {
            const char *pathEnd = strchr(line + 4, '|');

            if (pathEnd != NULL && pathEnd < end &&
                (size_t)(pathEnd - (line + 4)) >= sizeof(suffix) - 1 &&
                inst_eqn(pathEnd - (sizeof(suffix) - 1), suffix, sizeof(suffix) - 1)) {
                return 1;
            }
        }
        line = end + 1;
    }
    return 0;
}

static int retire_net(NTW_RUN *r, const NTW_PLAN *p)
{
    char path[NTI_PATH];
    HKEY ids;
    LONG e;
    int kind;
    unsigned long size;
    char sha[65];

    /* Detach the old host before touching the shared image name. Never
     * restore this key from a failed or interrupted native install. */
    if (!inst_nt_drv_key(retiredNet.Name, path, sizeof(path))) {
        return 0;
    }
    kind = key_there(path);
    if (kind == NTI_UNREAD) {
        return 0;
    }
    if (kind == NTI_PRESENT) {
        if (!key_delete_tree(HKEY_LOCAL_MACHINE, path)) {
            return 0;
        }
        r->Changed = 1;
        r->HostChanged = 1;
        say("HKLM\\%s: removed.\n", path);
    }
    if (native_net_recorded()) {
        return 1;
    }
    if (kind != NTI_PRESENT && !rec_find(path, &kind, &size, sha)) {
        char valuePath[NTI_PATH];

        /* Early installers could record the setting without recording
         * a hosted binding. */
        if (!inst_nt_set_key("RdcUsbCmNet", valuePath, sizeof(valuePath)) ||
            !rec_find(valuePath, &kind, &size, sha) || kind != NTI_REC_SET) {
            return 1;
        }
    }
    if (p->Net.Value) {
        return gb_out(r, p, &retiredNet);
    }
    if (!delete_retired_net_value(r, HKEY_LOCAL_MACHINE,
            NTI_HOST_KEY "\\Drivers\\rdcucm\\Parameters")) {
        return 0;
    }
    /* Clear the saved values even when the CM binding is left in place. */
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE,
        NTI_HOST_KEY "\\Drivers\\rdcucm\\AddReg", 0, KEY_READ, &ids);
    if (e == ERROR_SUCCESS) {
        DWORD index = 0;
        for (;;) {
            char id[NTI_ID + 16];
            DWORD n = sizeof(id);

            e = RegEnumKeyExA(ids, index++, id, &n, NULL, NULL, NULL, NULL);
            if (e == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (e != ERROR_SUCCESS || !join(path, sizeof(path), id, "Driver") ||
                !delete_retired_net_value(r, ids, path)) {
                RegCloseKey(ids);
                return 0;
            }
        }
        RegCloseKey(ids);
    } else if (!absent_err(e)) {
        return 0;
    }
    if (inst_nt_set_key("RdcUsbCmNet", path, sizeof(path)) &&
        rec_find(path, &kind, &size, sha) && kind == NTI_REC_SET) {
        if (!set_delete_one("RdcUsbCmNet")) {
            return 0;
        }
        r->Changed = 1;
        r->HostChanged = 1;
        rec_drop(path);
    }
    return gb_out(r, p, &retiredNet);
}

/* Skip a replacement only when Setup already owns these exact bytes and
 * the destination still matches the package. */
static int net_stage_file(NTW_RUN *r, const char *src, const char *dir,
                          const char *name, const char *tmp, int kind)
{
    char path[MAX_PATH + 1];
    char sha[65];
    char actualSha[65];
    unsigned long size;
    unsigned long actualSize;
    int recordedKind;

    if (join(path, sizeof(path), dir, name) &&
        rec_find(path, &recordedKind, &size, sha) && recordedKind == kind &&
        file_hash(src, &actualSize, actualSha) &&
        size == actualSize && inst_eq(sha, actualSha) &&
        file_hash(path, &actualSize, actualSha) &&
        size == actualSize && inst_eq(sha, actualSha)) {
        return 1;
    }
    if (!install_file(src, dir, name, tmp, kind, &size, sha)) {
        return 0;
    }
    r->HostChanged = 1;
    return 1;
}

static int net_stage(NTW_RUN *r, const NTW_PLAN *p)
{
    char src[MAX_PATH + 1];
    char media[MAX_PATH + 1];

    if (key_there(NTI_HOST_KEY "\\Drivers\\rdcunet") != NTI_ABSENT) {
        say("The hosted Thunderbolt network driver key must be removed before staging.\n");
        return 0;
    }
    /* Record the staged OEMSETUP.INF before replacing the shared
     * system image, so a retry can distinguish the native install. */
    if (!join(media, sizeof(media), p->Dir, "tbnet") ||
        (!CreateDirectoryA(media, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) ||
        !pkg_path(p, p->NetInf, src, sizeof(src)) ||
        !net_stage_file(r, src, media, "oemsetup.inf", "rdcuinf.tmp", NTI_REC_INF) ||
        !pkg_path(p, p->NetImage, src, sizeof(src)) ||
        !net_stage_file(r, src, media, p->NetImage, "rdcunet.tmp", NTI_REC_FILE) ||
        !net_stage_file(r, src, p->Drv, p->NetImage, "rdcunet.tmp", NTI_REC_FILE)) {
        say("The Thunderbolt network adapter files could not be staged. Run Setup again.\n");
        return 0;
    }
    say("Add the Thunderbolt network adapter in Network, Adapters, Add, Have Disk.\n"
        "Use %s.\n", media);
    return 1;
}

typedef struct _NTW_NET_UNDO {
    HKEY Key;
    DWORD Type;
    DWORD Size;
    BYTE Data[NTI_VALUE];
    int Present;
    int Written;
} NTW_NET_UNDO;

static int net_commit(NTW_RUN *r, const NTW_PLAN *p, NTW_NET_UNDO *undo)
{
    char path[NTI_PATH];
    DWORD value = (DWORD)p->Net.Value;
    HKEY k;
    LONG e;

    if (!p->Net.Write) {
        return 1;
    }
    e = RegCreateKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, NULL, 0,
                        KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &k, NULL);
    if (e == ERROR_SUCCESS) {
        undo->Key = k;
        undo->Size = sizeof(undo->Data);
        e = RegQueryValueExA(undo->Key, "RdcUsbCmNet", NULL, &undo->Type,
                            undo->Data, &undo->Size);
        undo->Present = e == ERROR_SUCCESS;
    }
    if (e != ERROR_SUCCESS && !(undo->Key != NULL && absent_err(e))) {
        say("RdcUsbCmNet could not be saved (error %ld).\n", (long)e);
        return 0;
    }
    if (!inst_nt_set_key("RdcUsbCmNet", path, sizeof(path)) ||
        inst_nt_rec_set_put(recText, sizeof(recText), path, REG_DWORD,
                            sizeof(value), (const BYTE *)&value,
                            rec_save_cb, NULL) != 1) {
        return 0;
    }
    if (value == 1 && undo->Present && undo->Type == REG_DWORD &&
        undo->Size == sizeof(value) && memcmp(undo->Data, &value, sizeof(value)) == 0) {
        return 1;
    }
    e = RegSetValueExA(undo->Key, "RdcUsbCmNet", 0, REG_DWORD,
                       (const BYTE *)&value, sizeof(value));
    if (e != ERROR_SUCCESS) {
        say("RdcUsbCmNet could not be saved (error %ld).\n", (long)e);
        return 0;
    }
    undo->Written = 1;
    r->Changed = 1;
    r->HostChanged = 1;
    return 1;
}

static int net_restore(const NTW_NET_UNDO *undo)
{
    LONG e;

    if (!undo->Written) {
        return 1;
    }
    if (undo->Present) {
        e = RegSetValueExA(undo->Key, "RdcUsbCmNet", 0, undo->Type, undo->Data, undo->Size);
    } else {
        e = RegDeleteValueA(undo->Key, "RdcUsbCmNet");
        if (absent_err(e)) {
            return 1;
        }
    }
    if (e != ERROR_SUCCESS) {
        say("RdcUsbCmNet could not be saved (error %ld).\n", (long)e);
        return 0;
    }
    return 1;
}

/* Check again on the open key so a change made while saving the record
 * is kept. Rollback after a successful write also covers failed readback. */
static int host_start_write(DWORD value, DWORD expected, int *written)
{
    HKEY k;
    int ok;

    *written = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTI_HOST_KEY, 0,
                      KEY_QUERY_VALUE | KEY_SET_VALUE, &k) != ERROR_SUCCESS) {
        return 0;
    }
    if (read_back(k, "Start", REG_DWORD, (const BYTE *)&expected, sizeof(expected)) &&
        RegSetValueExA(k, "Start", 0, REG_DWORD, (const BYTE *)&value,
                       sizeof(value)) == ERROR_SUCCESS) {
        *written = 1;
    }
    ok = *written &&
         read_back(k, "Start", REG_DWORD, (const BYTE *)&value, sizeof(value));
    RegCloseKey(k);
    return ok;
}

static int host_start_release(NTW_RUN *r, int *written)
{
    unsigned long prior = inst_nt_host_prior(recText);
    unsigned long value;
    int action;
    DWORD system = 1;

    *written = 0;
    if (prior == 0) {
        return 1;
    }
    action = host_start_action(prior, 0, &value);
    if (action == NTI_HOST_REFUSE ||
        (action == NTI_HOST_RESTORE &&
         !host_start_write((DWORD)prior, system, written) &&
         host_start_action(prior, 0, &value) != NTI_HOST_NONE)) {
        say("Setup could not restore the rdc-winwdm host's Start value. Run Setup again.\n");
        return 0;
    }
    if (*written) {
        /* Draft wording for the maintainers (record 0267). */
        say(prior == 3 ?
            "Setup set the rdc-winwdm host back to demand start.\n" :
            "Setup set the rdc-winwdm host back to automatic start.\n");
        r->HostChanged = 1;
    }
    rec_drop(NTI_HOST_START_PATH);
    r->Changed = 1;
    return 1;
}

static int net_finish(NTW_RUN *r, const NTW_PLAN *p, int failed)
{
    int enable = p->Net.Value == 1;
    int release = r->NoTbNet || (p->Net.Write && p->Net.Value == 0);
    int promoted = 0;
    int released = 0;
    int added = 0;
    int action = NTI_HOST_NONE;
    unsigned long prior = inst_nt_host_prior(recText);
    DWORD before = 0;
    char *record = NULL;
    NTW_NET_UNDO undo;

    memset(&undo, 0, sizeof(undo));
    if (!failed && enable && !net_stage(r, p)) {
        failed = 1;
    }
    if (!failed && enable) {
        unsigned long value;

        action = host_start_action(prior, 1, &value);
        if (action == NTI_HOST_REFUSE) {
            host_start_reject();
            failed = 1;
        }
        before = (DWORD)value;
    }
    if (!failed && action == NTI_HOST_PROMOTE) {
        if (prior == 0) {
            added = inst_nt_rec_set_put(recText, sizeof(recText),
                        NTI_HOST_START_PATH, REG_DWORD, sizeof(before),
                        (const BYTE *)&before, rec_save_cb, NULL) == 1;
        }
        if ((!added && prior == 0) ||
            !host_start_write(1, before, &promoted)) {
            say("Setup could not set the rdc-winwdm host to start with Windows. Run Setup again.\n");
            failed = 1;
        }
    }
    if (!failed && (p->Net.Write || release)) {
        /* Keep the earlier setting row without losing the staged file rows
         * or the saved Start that a failed rollback may still need. */
        record = (char *)malloc(strlen(recText) + 1);
        if (record == NULL) {
            say("Out of memory.\n");
            failed = 1;
        } else {
            strcpy(record, recText);
        }
    }
    if (!failed && (!net_commit(r, p, &undo) ||
                    (release && !host_start_release(r, &released)))) {
        failed = 1;
    }
    if (!failed && !rec_save()) {
        say("%s: the install's record could not be written.\n", recPath);
        failed = 1;
    }
    if (failed) {
        int restored;

        /* Put Start back before re-enabling, and put networking back
         * before undoing a promotion. */
        if (released && !host_start_write(1, (DWORD)prior, &restored)) {
            say("Setup could not set the rdc-winwdm host to start with Windows. Run Setup again.\n");
        } else if (net_restore(&undo)) {
            if (record != NULL) {
                strcpy(recText, record);
            }
            if (promoted && !host_start_write(before, 1, &restored)) {
                say("Setup could not restore the rdc-winwdm host's Start value. Run Setup again.\n");
            } else if (added) {
                rec_drop(NTI_HOST_START_PATH);
            }
        }
        if (!rec_save()) {
            say("%s: the install's record could not be written.\n", recPath);
        }
    }
    if (undo.Key != NULL) {
        RegCloseKey(undo.Key);
    }
    free(record);
    r->HostChanged |= promoted | released;
    return end_code(failed, enable, r->HostChanged);
}

static int run_install(NTW_RUN *r, NTW_PLAN *p, int held)
{
    char path[MAX_PATH + 1];
    char key[NTI_PATH];
    char sha[65];
    unsigned long n = 0;
    int i;
    int s;
    int steps[16];
    int count = inst_nt_install_steps(steps, 16);
    int failed = 0;
    HKEY k;
    LONG e;

    if (p->Net.Value == 1) {
        unsigned long value;

        if (host_start_action(0, 1, &value) == NTI_HOST_REFUSE) {
            host_start_reject();
            return INST_EXIT_REFUSED;
        }
    }
    /* In inst_nt_install_steps' order (question 1322): the record saved in
     * the new folder before InstallDir names it, and the earlier folder's
     * record kept, so that no stop leaves InstallDir naming a folder whose
     * record is gone. */
    for (s = 0; s < count && !failed; s++) {
        switch (steps[s]) {
        case NTI_ST_FOLDER:
            if (!CreateDirectoryA(p->Dir, NULL) &&
                GetLastError() != ERROR_ALREADY_EXISTS) {
                say("The install folder %s could not be made (error %lu). "
                    "Nothing has been changed.\n", p->Dir,
                    (unsigned long)GetLastError());
                return INST_EXIT_FAILED;
            }
            r->Changed = 1;
            if (!join(recPath, sizeof(recPath), p->Dir, NTI_REC_NAME)) {
                return INST_EXIT_FAILED;
            }
            inst_copy(recDir, p->Dir, sizeof(recDir));
            break;
        case NTI_ST_RECORD:
            /* recText holds what plan_make carried forward. */
            if (!rec_save()) {
                say("%s: the install's record could not be written. Nothing "
                    "else has been changed.\n", recPath);
                return INST_EXIT_FAILED;
            }
            break;
        case NTI_ST_INSTALLDIR:
            /* Keep the previous folder discoverable if retirement fails. */
            if (!retire_net(r, p)) {
                say("The retired Thunderbolt networking driver could not be removed whole; run Setup again.\n");
                return INST_EXIT_FAILED;
            }
            if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, INST_DIR_KEY, 0, NULL,
                                REG_OPTION_NON_VOLATILE,
                                KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &k,
                                NULL) != ERROR_SUCCESS) {
                say("HKLM\\%s could not be written.\n", INST_DIR_KEY);
                return INST_EXIT_FAILED;
            }
            e = RegSetValueExA(k, INST_DIR_VALUE, 0, REG_SZ,
                               (const BYTE *)p->Dir,
                               (DWORD)strlen(p->Dir) + 1);
            if (e == ERROR_SUCCESS) {
                e = RegFlushKey(k);
            }
            RegCloseKey(k);
            if (e != ERROR_SUCCESS) {
                say("HKLM\\%s could not be written.\n", INST_DIR_KEY);
                return INST_EXIT_FAILED;
            }
            break;
        case NTI_ST_IMAGES:
            for (i = 0; i < NTW_DEFS && !failed; i++) {
                char tmp[16];
                if (!p->In[i] ||
                    !pkg_path(p, ntwDefs[i].Image, path, sizeof(path))) {
                    continue;
                }
                strcpy(tmp, ntwDefs[i].Name);
                strcat(tmp, ".tmp");
                if (!install_file(path, p->Drv, ntwDefs[i].Image, tmp,
                                  NTI_REC_FILE, &n, sha)) {
                    say("%s: could not be copied to %s.\n", ntwDefs[i].Image,
                        p->Drv);
                    failed = 1;
                } else {
                    r->HostChanged = 1;
                    say("%s\\%s: copied (%lu bytes).\n", p->Drv,
                        ntwDefs[i].Image, n);
                }
            }
            if (!failed && p->Hid &&
                pkg_path(p, "hidclass.sys", path, sizeof(path))) {
                if (!install_file(path, p->Drv, "hidclass.sys", "hidclas.tmp",
                                  NTI_REC_FILE, &n, sha)) {
                    say("hidclass.sys: could not be copied to %s.\n", p->Drv);
                    failed = 1;
                } else {
                    r->HostChanged = 1;
                    say("hidclass.sys: copied (%lu bytes).\n", n);
                }
            }
            if (!failed && (held ? p->BootReplace :
                            p->BootSource[0] != '\0' &&
                            file_state(p->BootSource) == NTI_PRESENT) &&
                !boot_replace(r, p, p->BootSource)) {
                failed = 1;
            }
            break;
        case NTI_ST_USBD:
            if ((p->Usbd == NTI_USBD_COPY || p->Usbd == NTI_USBD_REPLACE) &&
                pkg_path(p, "rdcuusbd.sys", path, sizeof(path))) {
                if (!install_file(path, p->Drv, "usbd.sys", "usbd.tmp",
                                  NTI_REC_USBD, &n, sha)) {
                    say("usbd.sys: could not be copied to %s.\n", p->Drv);
                    failed = 1;
                } else {
                    r->HostChanged = 1;
                    say("usbd.sys: installed (%lu bytes, SHA-256 %s).\n", n,
                        sha);
                }
            }
            break;
        case NTI_ST_KEYS:
            /* Question 1318. */
            for (i = 0; i < NTW_DEFS && !failed; i++) {
                if (!p->In[i] ||
                    !inst_nt_drv_key(ntwDefs[i].Name, key, sizeof(key))) {
                    continue;
                }
                if (!rec_add(NTI_REC_KEY, key, 0UL, NULL) || !rec_save()) {
                    failed = 1;
                    break;
                }
                if (!write_driver(r, p->D[i])) {
                    say("HKLM\\%s: could not be written whole.\n", key);
                    failed = 1;
                } else {
                    say("HKLM\\%s: written and read back.\n", key);
                }
            }
            /* Question 1761: the keys are the installer's now, so the
             * piece's mark of an unfinished list goes. */
            if (!failed && p->Boot) {
                e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTI_BOOT_PARAMS, 0,
                                  KEY_SET_VALUE, &k);
                if (e == ERROR_SUCCESS) {
                    e = RegDeleteValueA(k, NTI_BOOT_PENDING);
                    RegCloseKey(k);
                }
                if (e != ERROR_SUCCESS && !absent_err(e)) {
                    say("HKLM\\%s: %s could not be removed (error %ld).\n",
                        NTI_BOOT_PARAMS, NTI_BOOT_PENDING, (long)e);
                    failed = 1;
                }
            }
            break;
        case NTI_ST_INFS:
            for (i = 0; i < NTW_DEFS && !failed; i++) {
                const char *infs[2];
                int j;
                if (!p->In[i]) {
                    continue;
                }
                infs[0] = ntwDefs[i].Inf;
                infs[1] = ntwDefs[i].Inf2;
                for (j = 0; j < 2 && !failed; j++) {
                    if (infs[j] == NULL ||
                        !pkg_path(p, infs[j], path, sizeof(path))) {
                        continue;
                    }
                    if (!install_file(path, p->Dir, infs[j], "rdcuinf.tmp",
                                      NTI_REC_INF, &n, sha)) {
                        say("%s: could not be copied to %s.\n", infs[j], p->Dir);
                        failed = 1;
                    }
                }
            }
            break;
        default:
            break;
        }
    }
    /* Design record 0002, section 8.14 (question 1758): the keyboard and
     * mouse class drivers join a USB keyboard and mouse to the ports
     * already there. Said where it fails; the run goes on. */
    for (i = 0; i < 2 && !failed; i++) {
        cmp_set(i ? NTI_CMP_MOU : NTI_CMP_KBD, i ? "Mouclass" : "Kbdclass");
    }
    /* The give-back (design record 0061, section 6.1): after the drivers
     * that stay are written, so that a stop leaves the controllers those
     * serve as they were. */
    for (i = 0; i < NTW_DEFS && !failed; i++) {
        if (p->Gb[i] == NTI_GB_OUT && !gb_out(r, p, &ntwDefs[i])) {
            say("%s: could not be taken out whole; run Setup again, or "
                "/uninstall.\n", ntwDefs[i].Image);
            failed = 1;
        }
    }
    for (i = 0; i < INST_SETS && !failed; i++) {
        if (p->SetOut[i] && !set_out(r, p, i)) {
            say("%s: could not be taken away whole; run Setup again.\n",
                ntwDefs[NTW_SETS + i].Image);
            failed = 1;
        }
    }
    /* Task 19.4: the machine-wide /set values, after the drivers' keys and
     * before the record's last save. An ordinary update re-applies the
     * recorded ones; /defaults clears them instead, so a later update does
     * not bring them back. */
    if (!failed && r->Defaults) {
        if (!set_defaults_clear(r)) {
            failed = 1;
        }
    } else if (!failed && !set_reapply(r)) {
        failed = 1;
    }
    if (!failed && !set_write(r)) {
        failed = 1;
    }
    {
        int code = net_finish(r, p, failed || count == 0);

        if (p->Audio && code != INST_EXIT_FAILED &&
            code != INST_EXIT_REFUSED) {
            audio_connect();
        }
        return code;
    }
}

/* Whether the record the uninstall read holds a set| entry for the
 * machine-wide setting value named (task 19.4): the entry's path is the
 * value's full path, built here by inst_nt_set_key. */
static int set_recorded(const NTW_UN *un, int count, const char *name)
{
    char path[NTI_PATH];
    int i;

    if (!inst_nt_set_key(name, path, sizeof(path))) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (un[i].Kind == NTI_REC_SET && strcmp(un[i].Path, path) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Deletes one machine-wide setting value, named as the settings table
 * spells it, never the key whole; the key, this project's own, is removed
 * where the delete leaves it empty. 1 done (or nothing there), 0 failed. */
static int set_delete_one(const char *name)
{
    HKEY k;
    LONG e;
    int ok = 1;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0,
                      KEY_SET_VALUE | KEY_QUERY_VALUE, &k);
    if (absent_err(e)) {
        return 1;
    }
    if (e != ERROR_SUCCESS) {
        say("HKLM\\%s: the saved value could not be deleted (error %ld).\n",
            INST_MW_KEY, (long)e);
        return 0;
    }
    e = RegDeleteValueA(k, name);
    if (e == ERROR_SUCCESS) {
        say("HKLM\\%s\\%s: the saved value was deleted.\n", INST_MW_KEY, name);
    } else if (!absent_err(e)) {
        say("HKLM\\%s\\%s: the saved value could not be deleted (error "
            "%ld).\n", INST_MW_KEY, name, (long)e);
        ok = 0;
    }
    if (ok) {
        DWORD subkeys = 0;
        DWORD values = 0;
        if (RegQueryInfoKeyA(k, NULL, NULL, NULL, &subkeys, NULL, NULL,
                             &values, NULL, NULL, NULL, NULL) ==
                ERROR_SUCCESS &&
            subkeys == 0UL && values == 0UL) {
            RegCloseKey(k);
            (void)RegDeleteKeyA(HKEY_LOCAL_MACHINE, INST_MW_KEY);
            return ok;
        }
    }
    RegCloseKey(k);
    return ok;
}

typedef struct _NTW_REMOVE {
    NTW_UN *Entries;
    char Dir[MAX_PATH + 1];
    int Count;
    int Any;
    int Boot;
    int AudioHeld;
    int RowsOnly;           /* nothing but the rows of drivers left out */
} NTW_REMOVE;

struct _NTW_PREPARED {
    NTW_PLAN *Install;
    NTW_REMOVE Remove;
};

/* Both AV keys must be gone before removing their recorded files. */
static int audio_keys_absent(void)
{
    int states[NTI_AUDIO_FILES / 2];
    int i;
    for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
        char key[NTI_PATH];
        states[i - NTW_AUDIO_FIRST] =
            inst_nt_drv_key(ntwDefs[i].Name, key, sizeof(key)) ?
            key_there(key) : NTI_UNREAD;
    }
    return inst_nt_audio_keys_gone(states[0], states[1]);
}

static int audio_file_name(const char *path)
{
    const char *base = strrchr(path, '\\');
    int i;
    base = base != NULL ? base + 1 : path;
    for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
        if (inst_eq(base, ntwDefs[i].Image) || inst_eq(base, ntwDefs[i].Inf)) {
            return 1;
        }
    }
    return 0;
}

static int network_adapter_configured(void)
{
    HKEY cards;
    DWORD i;
    int state = NTI_ABSENT;
    LONG e;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE,
            "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards",
            0, KEY_READ, &cards);
    if (e != ERROR_SUCCESS) {
        return absent_err(e) ? NTI_ABSENT : NTI_UNREAD;
    }
    for (i = 0;; i++) {
        char name[256];
        char service[257];
        DWORD n = sizeof(name);
        DWORD size = sizeof(service);
        DWORD type = 0;
        HKEY card;

        e = RegEnumKeyExA(cards, i, name, &n, NULL, NULL, NULL, NULL);
        if (e == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (e != ERROR_SUCCESS) {
            state = NTI_UNREAD;
            break;
        }
        e = RegOpenKeyExA(cards, name, 0, KEY_QUERY_VALUE, &card);
        if (e != ERROR_SUCCESS) {
            if (!absent_err(e)) {
                state = NTI_UNREAD;
            }
            continue;
        }
        e = RegQueryValueExA(card, "ServiceName", NULL, &type, (BYTE *)service, &size);
        RegCloseKey(card);
        if (e == ERROR_SUCCESS && type == REG_SZ) {
            if (!inst_reg_terminate(service, size, sizeof(service))) {
                state = NTI_UNREAD;
            } else if (inst_starts(service, "rdcunet")) {
                state = NTI_PRESENT;
                break;
            }
        } else if (e != ERROR_SUCCESS && !absent_err(e)) {
            state = NTI_UNREAD;
        }
    }
    RegCloseKey(cards);
    return state;
}

/* The applet can change its cards while Setup waits for confirmation. */
static int network_uninstall_allowed(const NTW_RUN *r, int preview)
{
    static const char configured[] =
        "The Thunderbolt network adapter is still configured. Remove it in "
        "the Network applet's Adapters list.\n";
    int state;

    if (r->Force && !preview) {
        return 1;
    }
    state = network_adapter_configured();
    if (state == NTI_PRESENT) {
        if (r->Force) {
            say("%s", configured);
        } else {
            reject("%s", configured);
        }
    } else if (state == NTI_UNREAD && !r->Force) {
        reject("Setup could not check the Network applet's adapter list.\n");
    }
    return r->Force || state == NTI_ABSENT;
}

static int uninstall_read(const NTW_RUN *r, NTW_REMOVE *p)
{
    NTW_UN *un = NULL;
    char *dir = p->Dir;
    char drv[MAX_PATH + 1];
    char sys[MAX_PATH + 1];
    int count;
    int i;
    int any = 0;
    int boot;
    int audioHeld = 0;
    int fallback;

    {
        char prev[MAX_PATH + 1];
        int carryDir;
        install_dir(r, dir, sizeof(p->Dir), prev, sizeof(prev), &carryDir);
    }
    if (GetSystemDirectoryA(sys, sizeof(sys)) == 0 ||
        !join(drv, sizeof(drv), sys, "drivers")) {
        return INST_EXIT_FAILED;
    }
    if (!network_uninstall_allowed(r, 1)) {
        return INST_EXIT_REFUSED;
    }
    count = un_read(dir, &un);
    p->Entries = un;
    fallback = count < 0;
    if (fallback) {
        un = (NTW_UN *)calloc(NTW_DEFS * 2 + 2, sizeof(NTW_UN));
        if (un == NULL) {
            reject("Out of memory.\n");
            return INST_EXIT_REFUSED;
        }
        p->Entries = un;
        /* Only the other hosted drivers are eligible for the fallback
         * inventory (design records 0024 section 9 and 0097). */
        say("No readable install record in %s. Setup looks for other "
            "hosted drivers' keys by name and checks their files. "
            "Hosted USB audio and MIDI keys and files are left in place.\n",
            dir);
        count = 0;
        for (i = 0; i < NTW_AUDIO_FIRST && count + 2 <= NTW_DEFS * 2; i++) {
            memset(&un[count], 0, sizeof(un[count]));
            un[count].Kind = NTI_REC_KEY;
            inst_nt_drv_key(ntwDefs[i].Name, un[count].Path,
                            sizeof(un[count].Path));
            count++;
            memset(&un[count], 0, sizeof(un[count]));
            un[count].Kind = NTI_REC_FILE;
            join(un[count].Path, sizeof(un[count].Path), drv,
                 ntwDefs[i].Image);
            count++;
        }
        memset(&un[count], 0, sizeof(un[count]));
        un[count].Kind = NTI_REC_USBD;
        join(un[count].Path, sizeof(un[count].Path), drv, "usbd.sys");
        count++;
        /* The HID class stand-in, copied beside the minidriver (design
         * record 0071), found by its name and version resource. */
        memset(&un[count], 0, sizeof(un[count]));
        un[count].Kind = NTI_REC_FILE;
        join(un[count].Path, sizeof(un[count].Path), drv, "hidclass.sys");
        count++;
    }
    if (!fallback) {
        count = un_serial_ports(un, count);
    }
    /* A system installed from the NT driver disk (question 1696): it may
     * start through the hosted drivers, so their keys stay. */
    boot = key_there(NTI_BOOT_KEY);
    if (boot == NTI_UNREAD) {
        /* Not known whether the system starts through the hosted
         * drivers: nothing is taken away (question 1696). */
        reject("Setup could not read HKLM\\%s, so it cannot tell whether this "
            "system starts through rdc-winwdm's host. Nothing has been "
            "changed.\n", NTI_BOOT_KEY);
        return INST_EXIT_REFUSED;
    }
    boot = boot == NTI_PRESENT;
    say("The uninstall:\n");
    if (fallback && key_there(NTW_SERIAL_PORTS) != NTI_ABSENT) {
        say("  HKLM\\%s: kept (no install record)\n", NTW_SERIAL_PORTS);
    }
    for (i = 0; i < count; i++) {
        NTW_UN *e = &un[i];
        if (!reading()) {
            return INST_EXIT_REFUSED;
        }
        if (e->Kind == NTI_REC_SET) {
            continue;   /* the machine-wide values, by the table below */
        }
        if (e->Kind == NTI_REC_KEY && inst_nt_boot_keeps(boot, e->Kind)) {
            e->Action = 0;
            if (key_there(e->Path) != NTI_ABSENT) {
                say("  HKLM\\%s: kept (this system was installed from the "
                    "RDC USB driver disk and may start through it)\n",
                    e->Path);
            }
        } else if (e->Kind == NTI_REC_KEY) {
            e->Action = key_there(e->Path) != NTI_ABSENT;
            if (e->Action) {
                say("  HKLM\\%s: removed\n", e->Path);
                any = 1;
            }
        } else {
            unsigned long size = 0;
            char sha[65];
            int st = file_state(e->Path);
            int ours = 0;
            sha[0] = '\0';
            if (st == NTI_PRESENT && !file_hash(e->Path, &size, sha)) {
                st = NTI_UNREAD;
            }
            if (st == NTI_PRESENT && !e->Recorded) {
                NTW_VER v;
                const char *base = strrchr(e->Path, '\\');
                char internal[NTI_SVC];
                base = base != NULL ? base + 1 : e->Path;
                ver_read(e->Path, &v);
                if (e->Kind == NTI_REC_USBD) {
                    ours = ver_ours(&v, "rdcuusbd", "usbd.sys");
                } else if (inst_nt_own_name(base)) {
                    /* The class binaries carry no version resource to read
                     * as this project's: taken by name (design record 0071,
                     * section 8). */
                    ours = 1;
                } else {
                    inst_copy(internal, base, sizeof(internal));
                    ours = ver_ours(&v, internal, base);
                }
            }
            if (boot && audio_file_name(e->Path) && !audio_keys_absent()) {
                audioHeld = 1;
                say("  %s: kept with the hosted audio and MIDI keys\n",
                    e->Path);
                continue;
            }
            e->Action = inst_nt_file_remove(st, e->Recorded, e->Size, e->Sha,
                                            size, sha, ours);
            if (e->Action == NTI_RM_REMOVE) {
                if (fr->Reading != NULL) {
                    e->Size = size;
                    inst_copy(e->Sha, sha, sizeof(e->Sha));
                }
                say("  %s: removed\n", e->Path);
                any = 1;
            } else if (e->Action == NTI_RM_LEAVE) {
                say("  %s: not removed, it is not this project's or has "
                    "changed since the install\n", e->Path);
            }
        }
    }
    /* The machine-wide setting values (task 19.4): each the record names,
     * by the settings table's literal names, deleted or kept as the keys. */
    for (i = 0; i < instValueCount; i++) {
        if (instValues[i].Loc != INST_LOC_MW ||
            !set_recorded(un, count, instValues[i].Name)) {
            continue;
        }
        if (inst_nt_boot_keeps(boot, NTI_REC_SET)) {
            say("  HKLM\\%s\\%s: the saved value is kept (this system was "
                "installed from the RDC USB driver disk and may start "
                "through it)\n", INST_MW_KEY, instValues[i].Name);
        } else {
            say("  HKLM\\%s\\%s: the saved value is deleted\n", INST_MW_KEY,
                instValues[i].Name);
            any = 1;
        }
    }
    if (set_recorded(un, count, "RdcUsbCmNet")) {
        say("  HKLM\\%s\\RdcUsbCmNet: %s\n", INST_MW_KEY,
            inst_nt_boot_keeps(boot, NTI_REC_SET) ?
            "the saved value is kept" : "the saved value is deleted");
        any |= !inst_nt_boot_keeps(boot, NTI_REC_SET);
    }
    /* A reserved set row can be the only remaining uninstall work. */
    any |= inst_nt_host_prior(recText) != 0;
    /* So can the row of a driver left out, after an install stopped early. */
    for (i = 0; !any && i < INST_SETS; i++) {
        if (set_recorded(un, count, inst_set_off_name(i))) {
            say("  the record of an install that did not finish: removed\n");
            p->RowsOnly = 1;
            any = 1;
        }
    }
    if (!any) {
        say(fallback ? "  no entries found for removal\n" :
                       "  nothing of this package is installed\n");
    }
    if (boot) {
        /* Roadmap question 1696. */
        say("  rdcuboot.sys, its service, rdc-winwdm's host started with the "
            "system and the hosted drivers' keys (with the host's wait "
            "values and the drivers' settings) are left in place: this "
            "system was installed from the RDC USB driver disk and may start "
            "from a USB disk through them. The user guide, \"Installing on "
            "Windows NT 3.1 to 4.0 under rdc-winwdm\", says how to remove "
            "them by hand on a system that does not.\n");
    }
    say("\n");
    p->Count = count;
    p->Any = any;
    p->Boot = boot;
    p->AudioHeld = audioHeld;
    return -1;
}

static int uninstall_apply(NTW_RUN *r, const NTW_REMOVE *p)
{
    NTW_UN *un = p->Entries;
    int count = p->Count;
    int boot = p->Boot;
    const char *dir = p->Dir;
    char path[NTI_PATH];
    int failed = 0;
    int audioGone;
    int i;
    HKEY k;

    if (fr->Reading != NULL) {
        /* A separate program may have replaced a file while Summary was
         * open. Refuse before removing the hosted keys in that case. */
        for (i = 0; i < count; i++) {
            unsigned long size;
            char sha[65];

            if (un[i].Kind != NTI_REC_KEY && un[i].Kind != NTI_REC_SET &&
                un[i].Action == NTI_RM_REMOVE &&
                (!file_hash(un[i].Path, &size, sha) || size != un[i].Size ||
                 !inst_eq(sha, un[i].Sha))) {
                say("Setup could not verify %s again. Nothing has been changed.\n",
                    un[i].Path);
                return INST_EXIT_REFUSED;
            }
        }
    }
    if (!network_uninstall_allowed(r, 0)) {
        return INST_EXIT_REFUSED;
    }
    r->Changed |= p->RowsOnly;
    /* The keys first, so that the host takes nothing more at its next
     * start; then the setting values; then the files. */
    /* Record 0097: the sound entries HOSTCTL made are taken back while the
     * kit's program can still be asked. */
    for (i = 0; i < count; i++) {
        if (un[i].Kind == NTI_REC_KEY && un[i].Action &&
            audio_key_path(un[i].Path)) {
            if (!audio_disconnect()) {
                failed = 1;
                for (i = 0; i < count; i++) {
                    if (un[i].Kind == NTI_REC_KEY &&
                        audio_key_path(un[i].Path)) {
                        un[i].Action = 0;
                    }
                }
            }
            break;
        }
    }
    for (i = 0; i < count; i++) {
        if (un[i].Kind == NTI_REC_KEY && un[i].Action) {
            r->Changed = 1;
            if (!key_delete_tree(HKEY_LOCAL_MACHINE, un[i].Path)) {
                say("HKLM\\%s: could not be removed.\n", un[i].Path);
                failed = 1;
            }
        }
    }
    for (i = 0; i < instValueCount; i++) {
        if (instValues[i].Loc != INST_LOC_MW ||
            !set_recorded(un, count, instValues[i].Name) ||
            inst_nt_boot_keeps(boot, NTI_REC_SET)) {
            continue;
        }
        r->Changed = 1;
        if (!set_delete_one(instValues[i].Name)) {
            failed = 1;
        }
    }
    if (set_recorded(un, count, "RdcUsbCmNet") &&
        !inst_nt_boot_keeps(boot, NTI_REC_SET)) {
        r->Changed = 1;
        if (!set_delete_one("RdcUsbCmNet")) failed = 1;
    }
    audioGone = audio_keys_absent();
    for (i = 0; i < count; i++) {
        if (un[i].Kind != NTI_REC_KEY && un[i].Kind != NTI_REC_SET &&
            un[i].Action == NTI_RM_REMOVE) {
            if (!audioGone && audio_file_name(un[i].Path)) {
                say("%s: kept with the hosted audio and MIDI keys\n",
                    un[i].Path);
                failed = 1;
                continue;
            }
            r->Changed = 1;
            if (!DeleteFileA(un[i].Path)) {
                DWORD err = GetLastError();
                if (delete_later(un[i].Path)) {
                    say("%s: in use (error %lu): removed at the next start "
                        "of Windows.\n", un[i].Path, (unsigned long)err);
                } else {
                    say("%s: could not be removed (error %lu).\n", un[i].Path,
                        (unsigned long)err);
                    failed = 1;
                }
            }
        }
    }
    if (!failed && inst_nt_host_prior(recText) != 0) {
        int written;

        inst_copy(recDir, dir, sizeof(recDir));
        if (!host_start_release(r, &written)) {
            failed = 1;
        } else if (!rec_save()) {
            say("%s: the install's record could not be written.\n", NTI_REC_NAME);
            failed = 1;
        }
    }
    if (!failed && !p->AudioHeld && r->Changed) {
        if (join(path, sizeof(path), dir, NTI_REC_NAME)) {
            (void)DeleteFileA(path);
        }
        (void)RemoveDirectoryA(dir);
        /* An INF's folder other than this one (an update into another
         * folder left the earlier one), where it is now empty. */
        for (i = 0; i < count; i++) {
            char *slash;
            if (un[i].Kind != NTI_REC_INF || un[i].Action != NTI_RM_REMOVE) {
                continue;
            }
            inst_copy(path, un[i].Path, sizeof(path));
            slash = strrchr(path, '\\');
            if (slash != NULL) {
                *slash = '\0';
                (void)RemoveDirectoryA(path);
            }
        }
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_DIR_KEY, 0, KEY_SET_VALUE,
                          &k) == ERROR_SUCCESS) {
            (void)RegDeleteValueA(k, INST_DIR_VALUE);
            RegCloseKey(k);
        }
    }
    return end_code(failed, 0, r->HostChanged);
}

static int run_uninstall(NTW_RUN *r)
{
    NTW_REMOVE p;
    int code;

    memset(&p, 0, sizeof(p));
    code = uninstall_read(r, &p);
    if (code >= 0) {
        free(p.Entries);
        return code;
    }
    if (r->List) {
        say("/list: nothing was changed.\n");
        code = INST_EXIT_DONE;
    } else if (r->Window) {
        window_note(1);
        code = INST_EXIT_REFUSED;
    } else if (!p.Any) {
        code = INST_EXIT_DONE;
    } else if (!r->Yes && !ask_remove()) {
        code = INST_EXIT_REFUSED;
    } else {
        if (r->Yes) {
            say("/yes given: continuing without typing REMOVE.\n\n");
        }
        code = uninstall_apply(r, &p);
    }
    free(p.Entries);
    return code;
}

/* The run, its guard given back on every way out. */
static int ntw_run_body(NTW_RUN *r)
{
    NTW_PLAN *p;
    int code;

    if (r->Uninstall) {
        return run_uninstall(r);
    }
    p = (NTW_PLAN *)calloc(1, sizeof(NTW_PLAN));
    if (p == NULL) {
        say("Out of memory.\n");
        return INST_EXIT_REFUSED;
    }
    if (!plan_make(r, p)) {
        plan_free(p);
        free(p);
        return INST_EXIT_REFUSED;
    }
    plan_say(p, 0);
    if (r->List) {
        say("/list: nothing was changed.\n");
        code = INST_EXIT_DONE;
    } else if (r->Window) {
        window_note(0);
        code = INST_EXIT_REFUSED;
    } else if (!r->Yes && !ask_yes("Install the drivers")) {
        code = INST_EXIT_REFUSED;
    } else {
        if (r->Yes) {
            say("Install the drivers - continuing (/yes).\n\n");
        }
        code = run_install(r, p, 0);
    }
    plan_free(p);
    free(p);
    return code;
}

static int ntw_start(NTW_RUN *r, const NTW_FRONT *f)
{
    fr = f;
    r->Changed = 0;
    r->HostChanged = 0;
    say("Windows NT %s with rdc-winwdm (%s).\n\n",
        r->Kind == WWDM_SYS_NT4 ? "4.0" : "3.x",
        r->Found != NULL ? r->Found : "found");
    if (r->Refused) {
        reject("Cannot continue: %s is not taken on this Windows. Nothing has "
            "been changed.\n", r->RefusedWhy != NULL ? r->RefusedWhy
                                                     : "a switch");
        return INST_EXIT_REFUSED;
    }
    return -1;
}

int inst_ntw_run(NTW_RUN *r, const NTW_FRONT *f)
{
    int code = ntw_start(r, f);

    if (code >= 0) {
        return code;
    }
    /* The engine already holds this same event except on /list. */
    if (!r->List) {
        return ntw_run_body(r);
    }
    if (!guard_take()) {
        return INST_EXIT_REFUSED;
    }
    code = ntw_run_body(r);
    CloseHandle(ntwGuard);
    ntwGuard = NULL;
    return code;
}

void inst_ntw_discard(NTW_PREPARED *held)
{
    if (held != NULL) {
        if (held->Install != NULL) {
            plan_free(held->Install);
            free(held->Install);
        }
        free(held->Remove.Entries);
        free(held);
    }
}

int inst_ntw_prepare(NTW_RUN *r, const NTW_FRONT *f, NTW_PREPARED **held,
                     NTW_CHOICES_STATE *choices)
{
    NTW_PREPARED *p;
    int code = ntw_start(r, f);
    int i;

    if (code >= 0 || !reading()) {
        return INST_EXIT_REFUSED;
    }
    p = (NTW_PREPARED *)calloc(1, sizeof(*p));
    if (p == NULL) {
        reject("Out of memory.\n");
        return INST_EXIT_REFUSED;
    }
    *held = p;
    if (r->Uninstall) {
        return uninstall_read(r, &p->Remove);
    }
    p->Install = (NTW_PLAN *)calloc(1, sizeof(*p->Install));
    if (p->Install == NULL) {
        reject("Out of memory.\n");
        return INST_EXIT_REFUSED;
    }
    if (!plan_make(r, p->Install) || !reading()) {
        return INST_EXIT_REFUSED;
    }
    p->Install->BootReplace = p->Install->BootSource[0] != '\0' &&
                              file_state(p->Install->BootSource) == NTI_PRESENT;
    plan_say(p->Install, 1);
    for (i = 0; i < NTI_TYPES; i++) {
        choices->Offered[i] = p->Install->Carried[i];
        choices->On[i] = p->Install->Boxes[i];
    }
    choices->Offered[NTW_C_TB] = p->Install->D[2] != NULL;
    choices->On[NTW_C_TB] = p->Install->In[2];
    choices->Offered[NTW_C_AUDIO] = p->Install->AudioSet == NTI_PRESENT;
    choices->On[NTW_C_AUDIO] = p->Install->Audio;
    choices->Offered[NTW_C_NET] = p->Install->Net.Enabled;
    choices->On[NTW_C_NET] = p->Install->Net.Value != 0;
    for (i = 0; i < INST_SETS; i++) {
        choices->Offered[NTW_C_SETS + i] =
            p->Install->D[NTW_SETS + i] != NULL &&
            !(i == INST_SET_STOR && p->Install->StorHeld);
        choices->On[NTW_C_SETS + i] = p->Install->Set[i];
    }
    return -1;
}

int inst_ntw_confirm(const NTW_RUN *r, const NTW_FRONT *f,
                     const NTW_PREPARED *held)
{
    fr = f;
    if (r->Uninstall && !held->Remove.Any) {
        return INST_EXIT_DONE;
    }
    if (r->Uninstall ? ask_remove() : ask_yes("Install the drivers")) {
        return -1;
    }
    return INST_EXIT_REFUSED;
}

int inst_ntw_apply(NTW_RUN *r, const NTW_FRONT *f, NTW_PREPARED *held)
{
    fr = f;
    return r->Uninstall ? uninstall_apply(r, &held->Remove) :
                          run_install(r, held->Install, 1);
}
