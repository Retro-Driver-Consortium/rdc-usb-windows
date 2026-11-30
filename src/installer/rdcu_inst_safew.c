/* rdcu_inst_safew.c - the system's libraries and programs by their full
 * paths, and the uninstall's private folder and copy. See
 * rdcu_inst_safew.h and rdcu_inst_safe.h. */

#include <windows.h>
#include <string.h>

#include "rdcu_inst_safe.h"
#include "rdcu_inst_safew.h"

#ifndef LOAD_WITH_ALTERED_SEARCH_PATH
#define LOAD_WITH_ALTERED_SEARCH_PATH 0x00000008UL
#endif
#ifndef FILE_FLAG_OPEN_REPARSE_POINT
#define FILE_FLAG_OPEN_REPARSE_POINT 0x00200000UL
#endif
#ifndef FILE_ATTRIBUTE_REPARSE_POINT
#define FILE_ATTRIBUTE_REPARSE_POINT 0x00000400UL
#endif
#ifndef SE_DACL_PROTECTED
#define SE_DACL_PROTECTED 0x1000
#endif

static int path_join(char *out, size_t cap, const char *dir, const char *name)
{
    size_t n = strlen(dir);
    int slash = n > 0 && dir[n - 1] != '\\';

    if (n + (slash ? 1 : 0) + strlen(name) + 1 > cap) {
        if (cap > 0) {
            out[0] = '\0';
        }
        return 0;
    }
    if (out != dir) {
        strcpy(out, dir);
    }
    if (slash) {
        strcat(out, "\\");
    }
    strcat(out, name);
    return 1;
}

int inst_sys_path(char *out, size_t cap, const char *name)
{
    char dir[MAX_PATH];
    UINT n = GetSystemDirectoryA(dir, sizeof(dir));

    if (n == 0 || n >= sizeof(dir)) {
        if (cap > 0) {
            out[0] = '\0';
        }
        return 0;
    }
    return path_join(out, cap, dir, name);
}

int inst_win_path(char *out, size_t cap, const char *name)
{
    char dir[MAX_PATH];
    UINT n = GetWindowsDirectoryA(dir, sizeof(dir));

    if (n == 0 || n >= sizeof(dir)) {
        if (cap > 0) {
            out[0] = '\0';
        }
        return 0;
    }
    return path_join(out, cap, dir, name);
}

typedef HMODULE (WINAPI *PFN_SAFE_LOADEX)(LPCSTR, HANDLE, DWORD);

HMODULE inst_sys_load(const char *name)
{
    PFN_SAFE_LOADEX loadEx;
    char path[MAX_PATH];

    if (!inst_sys_path(path, sizeof(path), name)) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return NULL;
    }
    /* Looked up, so that the programs' import lists stay as they are; a
     * system without it loads the full path as it is. */
    loadEx = (PFN_SAFE_LOADEX)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                             "LoadLibraryExA");
    if (loadEx == NULL) {
        return LoadLibraryA(path);
    }
    return loadEx(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
}

int inst_sys_start(const char *exe, const char *args,
                   PROCESS_INFORMATION *pi)
{
    char path[MAX_PATH];
    char cmd[MAX_PATH * 2];
    STARTUPINFOA si;

    if ((!inst_sys_path(path, sizeof(path), exe) ||
         GetFileAttributesA(path) == 0xFFFFFFFFUL) &&
        (!inst_win_path(path, sizeof(path), exe) ||
         GetFileAttributesA(path) == 0xFFFFFFFFUL)) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return 0;
    }
    if (strlen(path) + (args != NULL ? strlen(args) : 0) + 4 > sizeof(cmd)) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    strcpy(cmd, "\"");
    strcat(cmd, path);
    strcat(cmd, "\"");
    if (args != NULL && args[0] != '\0') {
        strcat(cmd, " ");
        strcat(cmd, args);
    }
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(pi, 0, sizeof(*pi));
    return CreateProcessA(path, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si,
                          pi) ? 1 : 0;
}

typedef BOOL (WINAPI *PFN_SAFE_ISWOW64)(HANDLE, PBOOL);

int inst_native_sys_dirs(char *start, size_t scap, char *seen, size_t vcap)
{
    PFN_SAFE_ISWOW64 isWow64;
    BOOL wow = FALSE;
    char win[MAX_PATH];
    char sys[MAX_PATH];
    UINT n;
    DWORD a;

    n = GetSystemDirectoryA(sys, sizeof(sys));
    if (n == 0 || n >= sizeof(sys) || strlen(sys) + 1 > scap ||
        strlen(sys) + 1 > vcap) {
        return 0;
    }
    strcpy(start, sys);
    strcpy(seen, sys);
    isWow64 = (PFN_SAFE_ISWOW64)GetProcAddress(
        GetModuleHandleA("kernel32.dll"), "IsWow64Process");
    if (isWow64 == NULL || !isWow64(GetCurrentProcess(), &wow) || !wow) {
        return 1;
    }
    /* A 32-bit program under WOW64 reaching the native system directory:
     * Sysnative, which only such a program sees (Vista and later; XP x64
     * without it starts the 32-bit copies, as before). */
    n = GetWindowsDirectoryA(win, sizeof(win));
    if (n == 0 || n >= sizeof(win) ||
        !path_join(sys, sizeof(sys), win, "Sysnative")) {
        return 1;
    }
    a = GetFileAttributesA(sys);
    if (a == 0xFFFFFFFFUL || (a & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return 1;
    }
    if (strlen(sys) + 1 > scap ||
        !path_join(win, sizeof(win), win, "System32") ||
        strlen(win) + 1 > vcap) {
        return 1;
    }
    strcpy(start, sys);
    strcpy(seen, win);
    return 1;
}

/* ---- the private folder ------------------------------------------------- */

typedef BOOL (WINAPI *PFN_SAFE_ALLOCSID)(PSID_IDENTIFIER_AUTHORITY, BYTE,
                                         DWORD, DWORD, DWORD, DWORD, DWORD,
                                         DWORD, DWORD, DWORD, PSID *);
typedef PVOID (WINAPI *PFN_SAFE_FREESID)(PSID);
typedef BOOL (WINAPI *PFN_SAFE_INITACL)(PACL, DWORD, DWORD);
typedef BOOL (WINAPI *PFN_SAFE_ADDACE)(PACL, DWORD, DWORD, PSID);
typedef BOOL (WINAPI *PFN_SAFE_INITSD)(PSECURITY_DESCRIPTOR, DWORD);
typedef BOOL (WINAPI *PFN_SAFE_SETDACL)(PSECURITY_DESCRIPTOR, BOOL, PACL,
                                        BOOL);
typedef BOOL (WINAPI *PFN_SAFE_SETOWNER)(PSECURITY_DESCRIPTOR, PSID, BOOL);
typedef BOOL (WINAPI *PFN_SAFE_SETCTRL)(PSECURITY_DESCRIPTOR, WORD, WORD);
typedef BOOL (WINAPI *PFN_SAFE_GETKOS)(HANDLE, SECURITY_INFORMATION,
                                       PSECURITY_DESCRIPTOR, DWORD, LPDWORD);
typedef BOOL (WINAPI *PFN_SAFE_GETOWNER)(PSECURITY_DESCRIPTOR, PSID *,
                                         LPBOOL);
typedef BOOL (WINAPI *PFN_SAFE_EQSID)(PSID, PSID);
typedef BOOL (WINAPI *PFN_SAFE_FILEINFO)(HANDLE, LPBY_HANDLE_FILE_INFORMATION);

typedef struct _PRIV_SD {
    SECURITY_DESCRIPTOR Sd;
    SECURITY_ATTRIBUTES Sa;
    DWORD Acl[64];
    PSID Admins;
    PSID System;
    PFN_SAFE_FREESID FreeSid;
} PRIV_SD;

static void priv_sd_free(PRIV_SD *s)
{
    if (s->FreeSid != NULL) {
        if (s->Admins != NULL) {
            s->FreeSid(s->Admins);
        }
        if (s->System != NULL) {
            s->FreeSid(s->System);
        }
    }
    s->Admins = NULL;
    s->System = NULL;
}

/* The folder's and the copy's security: Administrators and SYSTEM, full
 * access, nothing else and nothing inherited; the Administrators the
 * owner. The user's own name is left out on purpose: a program the user
 * runs without elevation carries it too, and would be let in. NULL where a
 * routine is missing (said by the caller as an error). */
static SECURITY_ATTRIBUTES *priv_sd(PRIV_SD *s)
{
    static SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    HMODULE adv = GetModuleHandleA("advapi32.dll");
    PFN_SAFE_ALLOCSID allocSid;
    PFN_SAFE_INITACL initAcl;
    PFN_SAFE_ADDACE addAce;
    PFN_SAFE_INITSD initSd;
    PFN_SAFE_SETDACL setDacl;
    PFN_SAFE_SETOWNER setOwner;
    PFN_SAFE_SETCTRL setCtrl;

    memset(s, 0, sizeof(*s));
    if (adv == NULL) {
        return NULL;
    }
    allocSid = (PFN_SAFE_ALLOCSID)GetProcAddress(adv, "AllocateAndInitializeSid");
    s->FreeSid = (PFN_SAFE_FREESID)GetProcAddress(adv, "FreeSid");
    initAcl = (PFN_SAFE_INITACL)GetProcAddress(adv, "InitializeAcl");
    addAce = (PFN_SAFE_ADDACE)GetProcAddress(adv, "AddAccessAllowedAce");
    initSd = (PFN_SAFE_INITSD)GetProcAddress(adv, "InitializeSecurityDescriptor");
    setDacl = (PFN_SAFE_SETDACL)GetProcAddress(adv, "SetSecurityDescriptorDacl");
    setOwner = (PFN_SAFE_SETOWNER)GetProcAddress(adv, "SetSecurityDescriptorOwner");
    setCtrl = (PFN_SAFE_SETCTRL)GetProcAddress(adv, "SetSecurityDescriptorControl");
    if (allocSid == NULL || s->FreeSid == NULL || initAcl == NULL ||
        addAce == NULL || initSd == NULL || setDacl == NULL ||
        setOwner == NULL || setCtrl == NULL) {
        return NULL;
    }
    if (!allocSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                  DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &s->Admins) ||
        !allocSid(&ntAuth, 1, SECURITY_LOCAL_SYSTEM_RID, 0, 0, 0, 0, 0, 0, 0,
                  &s->System) ||
        !initAcl((PACL)s->Acl, sizeof(s->Acl), ACL_REVISION) ||
        !addAce((PACL)s->Acl, ACL_REVISION, FILE_ALL_ACCESS, s->Admins) ||
        !addAce((PACL)s->Acl, ACL_REVISION, FILE_ALL_ACCESS, s->System) ||
        !initSd(&s->Sd, SECURITY_DESCRIPTOR_REVISION) ||
        !setDacl(&s->Sd, TRUE, (PACL)s->Acl, FALSE) ||
        !setOwner(&s->Sd, s->Admins, FALSE) ||
        !setCtrl(&s->Sd, SE_DACL_PROTECTED, SE_DACL_PROTECTED)) {
        priv_sd_free(s);
        return NULL;
    }
    s->Sa.nLength = sizeof(s->Sa);
    s->Sa.lpSecurityDescriptor = &s->Sd;
    s->Sa.bInheritHandle = FALSE;
    return &s->Sa;
}

/* 1 when the object behind h is owned by want, read through h. */
static int owner_is(HANDLE h, PSID want)
{
    HMODULE adv = GetModuleHandleA("advapi32.dll");
    PFN_SAFE_GETKOS getKos;
    PFN_SAFE_GETOWNER getOwner;
    PFN_SAFE_EQSID eqSid;
    DWORD buf[256];
    DWORD need = 0;
    PSID owner = NULL;
    BOOL dflt = FALSE;

    if (adv == NULL) {
        return 0;
    }
    getKos = (PFN_SAFE_GETKOS)GetProcAddress(adv, "GetKernelObjectSecurity");
    getOwner = (PFN_SAFE_GETOWNER)GetProcAddress(adv, "GetSecurityDescriptorOwner");
    eqSid = (PFN_SAFE_EQSID)GetProcAddress(adv, "EqualSid");
    if (getKos == NULL || getOwner == NULL || eqSid == NULL) {
        return 0;
    }
    if (!getKos(h, OWNER_SECURITY_INFORMATION, (PSECURITY_DESCRIPTOR)buf,
                sizeof(buf), &need) ||
        !getOwner((PSECURITY_DESCRIPTOR)buf, &owner, &dflt) ||
        owner == NULL) {
        return 0;
    }
    return eqSid(owner, want) ? 1 : 0;
}

/* A value of the moment for the folder's name beside the tick count and
 * the process id: a stack address and a count of the calls. */
static unsigned long priv_counter(void)
{
    static unsigned long calls;
    unsigned long here = 0;

    calls++;
    return (unsigned long)(size_t)&here ^ (calls * 2654435761UL);
}

DWORD inst_priv_dir(const char *parent, int nt, char *out, size_t cap,
                    HANDLE *held)
{
    PRIV_SD s;
    SECURITY_ATTRIBUTES *sa = NULL;
    BY_HANDLE_FILE_INFORMATION fi;
    char leaf[INST_UNDIR_LEAF_CHARS];
    DWORD e = ERROR_ALREADY_EXISTS;
    HANDLE h;
    PFN_SAFE_FILEINFO fileInfo;
    unsigned long n;

    *held = INVALID_HANDLE_VALUE;
    if (cap > 0) {
        out[0] = '\0';
    }
    memset(&s, 0, sizeof(s));
    if (nt) {
        sa = priv_sd(&s);
        if (sa == NULL) {
            return ERROR_INVALID_SECURITY_DESCR;
        }
    }
    for (n = 0; n < INST_UNDIR_TRIES; n++) {
        inst_undir_leaf(leaf, sizeof(leaf),
                        inst_undir_seed(GetTickCount(), GetCurrentProcessId(),
                                        priv_counter(), n));
        if (!path_join(out, cap, parent, leaf)) {
            e = ERROR_FILENAME_EXCED_RANGE;
            break;
        }
        /* CreateDirectory never takes a folder or a file already there:
         * a name someone else made first is passed over. */
        if (CreateDirectoryA(out, sa)) {
            e = 0;
            break;
        }
        e = GetLastError();
        if (e != ERROR_ALREADY_EXISTS && e != ERROR_FILE_EXISTS &&
            e != ERROR_ACCESS_DENIED) {
            break;
        }
    }
    if (e != 0) {
        priv_sd_free(&s);
        if (cap > 0) {
            out[0] = '\0';
        }
        return e;
    }
    if (!nt) {
        return 0;
    }
    /* Held from here on, without delete sharing: it cannot be renamed,
     * moved or deleted, so the path stays this folder. Opened as itself
     * (a junction put in its place is not followed) and checked to be the
     * folder made: no reparse point, owned by the Administrators. */
    h = CreateFileA(out, READ_CONTROL | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                    NULL);
    fileInfo = (PFN_SAFE_FILEINFO)GetProcAddress(
        GetModuleHandleA("kernel32.dll"), "GetFileInformationByHandle");
    if (h == INVALID_HANDLE_VALUE) {
        e = GetLastError();
    } else if (fileInfo == NULL) {
        e = ERROR_CALL_NOT_IMPLEMENTED;
    } else if (!fileInfo(h, &fi)) {
        e = GetLastError();
    } else if ((fi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 ||
               (fi.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
               !owner_is(h, s.Admins)) {
        e = ERROR_INVALID_OWNER;
    }
    priv_sd_free(&s);
    if (e != 0) {
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            /* Removed only when it is the folder made; one that is not
             * is someone else's and is left. */
            if (e != ERROR_INVALID_OWNER) {
                RemoveDirectoryA(out);
            }
        }
        out[0] = '\0';
        return e;
    }
    *held = h;
    return 0;
}

static DWORD read_all(HANDLE h, char *buf, DWORD want, DWORD *got)
{
    *got = 0;
    while (*got < want) {
        DWORD n = 0;
        if (!ReadFile(h, buf + *got, want - *got, &n, NULL)) {
            return GetLastError();
        }
        if (n == 0) {
            break;
        }
        *got += n;
    }
    return 0;
}

DWORD inst_priv_copy(const char *from, const char *to, int nt, int hold,
                     HANDLE *held)
{
    static char a[32768];
    static char b[32768];
    PRIV_SD s;
    SECURITY_ATTRIBUTES *sa = NULL;
    HANDLE src;
    HANDLE dst;
    HANDLE chk = INVALID_HANDLE_VALUE;
    DWORD e = 0;
    DWORD n;
    DWORD m;
    DWORD w;

    *held = INVALID_HANDLE_VALUE;
    memset(&s, 0, sizeof(s));
    if (nt) {
        sa = priv_sd(&s);
        if (sa == NULL) {
            return ERROR_INVALID_SECURITY_DESCR;
        }
    }
    src = CreateFileA(from, GENERIC_READ, FILE_SHARE_READ, NULL,
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (src == INVALID_HANDLE_VALUE) {
        e = GetLastError();
        priv_sd_free(&s);
        return e;
    }
    /* CREATE_NEW: a file already there is never written through. */
    dst = CreateFileA(to, GENERIC_WRITE, 0, sa, CREATE_NEW,
                      FILE_ATTRIBUTE_NORMAL, NULL);
    priv_sd_free(&s);
    if (dst == INVALID_HANDLE_VALUE) {
        e = GetLastError();
        CloseHandle(src);
        return e;
    }
    for (;;) {
        e = read_all(src, a, sizeof(a), &n);
        if (e != 0 || n == 0) {
            break;
        }
        if (!WriteFile(dst, a, n, &w, NULL) || w != n) {
            e = GetLastError();
            if (e == 0) {
                e = ERROR_WRITE_FAULT;
            }
            break;
        }
    }
    if (e == 0 && !FlushFileBuffers(dst)) {
        e = GetLastError();
    }
    CloseHandle(dst);
    if (e == 0 && nt && hold) {
        /* Opened again with others allowed only to read: nothing can
         * change it until it is closed. What it holds is compared with
         * the source through that handle, so a file put in its place
         * between the two opens is found. */
        chk = CreateFileA(to, GENERIC_READ, FILE_SHARE_READ, NULL,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (chk == INVALID_HANDLE_VALUE) {
            e = GetLastError();
        } else if (SetFilePointer(src, 0, NULL, FILE_BEGIN) ==
                   0xFFFFFFFFUL) {
            e = GetLastError();
        } else {
            for (;;) {
                e = read_all(src, a, sizeof(a), &n);
                if (e == 0) {
                    e = read_all(chk, b, sizeof(b), &m);
                }
                if (e != 0) {
                    break;
                }
                if (n != m || memcmp(a, b, n) != 0) {
                    e = ERROR_INVALID_DATA;
                    break;
                }
                if (n == 0) {
                    break;
                }
            }
        }
    }
    CloseHandle(src);
    if (e != 0) {
        if (chk != INVALID_HANDLE_VALUE) {
            CloseHandle(chk);
        }
        /* Deleted, a copy that differs from what was written as well:
         * the folder is the caller's own, made for this run with
         * Administrators and SYSTEM alone allowed in it (inst_priv_dir),
         * and a file left there would keep it, and the folder, where only
         * they can reach (design record 0002, section 9.2). */
        DeleteFileA(to);
        return e;
    }
    *held = chk;
    return 0;
}
