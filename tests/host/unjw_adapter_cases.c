/* Exercise the Win32 adapter without using the host's journal or service. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#pragma comment(lib, "advapi32.lib")

static LONG WINAPI no_open_key(HKEY key, LPCSTR path, DWORD options,
                               REGSAM access, PHKEY out);
static LONG WINAPI no_query(HKEY key, LPCSTR name, LPDWORD reserved,
                            LPDWORD type, LPBYTE data, LPDWORD size);
static LONG WINAPI no_create_key(HKEY key, LPCSTR path, DWORD reserved,
                                 LPSTR cls, DWORD options, REGSAM access,
                                 LPSECURITY_ATTRIBUTES sa, PHKEY out,
                                 LPDWORD how);
static LONG WINAPI no_key(HKEY key, LPCSTR path);
static LONG WINAPI no_close_key(HKEY key);
static LONG WINAPI no_key_info(HKEY key, LPSTR cls, LPDWORD clsLen,
                               LPDWORD reserved, LPDWORD subkeys,
                               LPDWORD maxSubkey, LPDWORD maxClass,
                               LPDWORD values, LPDWORD maxName,
                               LPDWORD maxValue, LPDWORD secLen, PFILETIME time);
static SC_HANDLE WINAPI no_scm(LPCSTR host, LPCSTR database, DWORD access);
static DWORD WINAPI no_attributes(LPCSTR path);
static BOOL WINAPI no_delete(LPCSTR path);
static HANDLE WINAPI no_file(LPCSTR path, DWORD access, DWORD share,
                             LPSECURITY_ATTRIBUTES sa, DWORD disposition,
                             DWORD attrs, HANDLE templateFile);

static int serviceSession;

static UINT WINAPI shared_windows_dir(LPSTR path, UINT cap)
{
    const char dir[] = "C:\\WINDOWS";

    if (cap >= sizeof(dir)) {
        strcpy(path, dir);
        return sizeof(dir) - 1;
    }
    return sizeof(dir);
}

static UINT WINAPI session_windows_dir(LPSTR path, UINT cap)
{
    const char dir[] = "C:\\USER\\WINDOWS";

    if (serviceSession) {
        return shared_windows_dir(path, cap);
    }
    if (cap >= sizeof(dir)) {
        strcpy(path, dir);
        return sizeof(dir) - 1;
    }
    return sizeof(dir);
}

static FARPROC WINAPI adapter_proc(HMODULE module, LPCSTR name)
{
    if (strcmp(name, "GetSystemWindowsDirectoryA") == 0) {
        return (FARPROC)shared_windows_dir;
    }
    return GetProcAddress(module, name);
}

static HANDLE (WINAPI *realFile)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES,
                                 DWORD, DWORD, HANDLE) = CreateFileA;
static DWORD (WINAPI *realAttributes)(LPCSTR) = GetFileAttributesA;
static int useRealFile, flushWrites, flushAt;

/* The writes through a handle, and how many there were when it was flushed. */
static BOOL WINAPI counted_write(HANDLE h, LPCVOID data, DWORD n, LPDWORD put,
                                 LPOVERLAPPED o)
{
    flushWrites++;
    return WriteFile(h, data, n, put, o);
}

static BOOL WINAPI counted_flush(HANDLE h)
{
    flushAt = flushWrites;
    return FlushFileBuffers(h);
}

#define WriteFile counted_write
#define FlushFileBuffers counted_flush
#define GetProcAddress adapter_proc
#define GetWindowsDirectoryA session_windows_dir
#define RegOpenKeyExA no_open_key
#define RegQueryValueExA no_query
#define RegCreateKeyExA no_create_key
#define RegDeleteKeyA no_key
#define RegCloseKey no_close_key
#define RegQueryInfoKeyA no_key_info
#define OpenSCManagerA no_scm
#define GetFileAttributesA no_attributes
#define DeleteFileA no_delete
#define CreateFileA no_file
#include "../installer/rdcu_inst_jrnw.c"

static int withIdentity, journalValues = -1;

static LONG WINAPI no_open_key(HKEY key, LPCSTR path, DWORD options,
                               REGSAM access, PHKEY out)
{
    (void)key;
    (void)options;
    (void)access;
    if (strcmp(path, JRNW_SESSION) == 0 ||
        (journalValues >= 0 && strcmp(path, UNJW_STORE_KEY) == 0) ||
        (withIdentity && strcmp(path, UNJW_SERVICE_KEY) == 0)) {
        *out = HKEY_LOCAL_MACHINE;
        return ERROR_SUCCESS;
    }
    return ERROR_FILE_NOT_FOUND;
}

static LONG WINAPI no_query(HKEY key, LPCSTR name, LPDWORD reserved,
                            LPDWORD type, LPBYTE data, LPDWORD size)
{
    (void)key;
    (void)reserved;
    if (strcmp(name, "UninstallId") == 0 && *size >= 3) {
        memcpy(data, "id", 3);
        *type = REG_SZ;
        *size = 3;
        return ERROR_SUCCESS;
    }
    return ERROR_FILE_NOT_FOUND;
}

static LONG WINAPI no_create_key(HKEY key, LPCSTR path, DWORD reserved,
                                 LPSTR cls, DWORD options, REGSAM access,
                                 LPSECURITY_ATTRIBUTES sa, PHKEY out,
                                 LPDWORD how)
{
    (void)key; (void)path; (void)reserved; (void)cls; (void)options;
    (void)access; (void)sa; (void)out; (void)how;
    return ERROR_ACCESS_DENIED;
}

static LONG WINAPI no_key(HKEY key, LPCSTR path)
{
    (void)key;
    (void)path;
    return ERROR_ACCESS_DENIED;
}

static LONG WINAPI no_close_key(HKEY key)
{
    (void)key;
    return ERROR_SUCCESS;
}

static LONG WINAPI no_key_info(HKEY key, LPSTR cls, LPDWORD clsLen,
                               LPDWORD reserved, LPDWORD subkeys,
                               LPDWORD maxSubkey, LPDWORD maxClass,
                               LPDWORD values, LPDWORD maxName,
                               LPDWORD maxValue, LPDWORD secLen, PFILETIME time)
{
    (void)key; (void)cls; (void)clsLen; (void)reserved; (void)maxSubkey;
    (void)maxClass; (void)maxName; (void)maxValue; (void)secLen; (void)time;
    *subkeys = 0;
    *values = (DWORD)journalValues;
    return ERROR_SUCCESS;
}

static SC_HANDLE WINAPI no_scm(LPCSTR host, LPCSTR database, DWORD access)
{
    (void)host;
    (void)database;
    (void)access;
    SetLastError(ERROR_ACCESS_DENIED);
    return NULL;
}

static DWORD WINAPI no_attributes(LPCSTR path)
{
    if (useRealFile) {
        return realAttributes(path);
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_FILE_ATTRIBUTES;
}

static BOOL WINAPI no_delete(LPCSTR path)
{
    no_attributes(path);
    return FALSE;
}

static HANDLE WINAPI no_file(LPCSTR path, DWORD access, DWORD share,
                             LPSECURITY_ATTRIBUTES sa, DWORD disposition,
                             DWORD attrs, HANDLE templateFile)
{
    if (useRealFile) {
        return realFile(path, access, share, sa, disposition, attrs,
                        templateFile);
    }
    no_attributes(path);
    return INVALID_HANDLE_VALUE;
}

int inst_win_path(char *out, size_t cap, const char *name)
{
    (void)out;
    (void)cap;
    (void)name;
    return 0;
}

int inst_native_sys_dirs(char *start, size_t scap, char *seen, size_t vcap)
{
    const char dir[] = "C:\\WINDOWS\\SYSTEM32";

    if (scap < sizeof(dir) || vcap < sizeof(dir)) {
        return 0;
    }
    strcpy(start, dir);
    strcpy(seen, dir);
    return 1;
}

int inst_unjw_same_file(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

static int nodeRemoved, nodeWaited;

void inst_unj_remove_fin_node(void)
{
    nodeRemoved++;
}

static void wait_remove_fin_node(void)
{
    nodeWaited++;
}

static const char target[] = "USB\\VID_46F4&PID_0003\\X98UAS01|oem1.inf";
static int upgradeLogs;
static int uninstallLogs;
static int deviceCalls;

static void upgrade_log(const char *line)
{
    if (strcmp(line, "upgrade") == 0) {
        upgradeLogs++;
    }
}

static void uninstall_log(const char *line)
{
    if (strcmp(line, "uninstall") == 0) {
        uninstallLogs++;
    }
}

static int read_device(void *ctx, int kind, const char *name, char *buf,
                       size_t cap)
{
    if (kind != JRN_K_DEVICE || strcmp(name, target) || cap < 4) {
        return JRN_UNREADABLE;
    }
    ++*(int *)ctx;
    strcpy(buf, "old");
    return JRN_PRESENT;
}

static int durable_device(void *ctx, int kind, const char *name)
{
    if (kind != JRN_K_DEVICE || strcmp(name, target)) {
        return 0;
    }
    ++*(int *)ctx;
    return 1;
}

static int apply_device(void *ctx, int kind, const char *name, const char *data)
{
    return strcmp(data, "new") == 0 && durable_device(ctx, kind, name);
}

static int open_upgrade(JRNW *upg)
{
    if (!inst_jrnw_init(upg, "C:\\WINDOWS", JRNW_PROGRAM, upgrade_log)) {
        return 0;
    }
    upg->Dev.Ctx = &deviceCalls;
    upg->Dev.Read = read_device;
    upg->Dev.Apply = apply_device;
    upg->Dev.Durable = durable_device;
    return 1;
}

static int upgrade_io(JRNW *upg)
{
    JRN_IO *io = &upg->Io;
    char buf[16];
    int ok;

    deviceCalls = 0;
    upgradeLogs = 0;
    ok = io->Read(io->Ctx, JRN_K_DEVICE, target, buf, sizeof(buf)) ==
             JRN_PRESENT && strcmp(buf, "old") == 0 &&
         io->Apply(io->Ctx, JRN_K_DEVICE, target, "new") &&
         io->Durable(io->Ctx, JRN_K_DEVICE, target);
    io->Log(io->Ctx, "upgrade");
    return ok && deviceCalls == 3 && upgradeLogs == 1;
}

#define VERIFY(expr, name) do { \
    ++*checks; \
    if (!(expr)) { \
        ++*failures; \
        printf("test_unj: journal adapter: %s\n", name); \
    } \
} while (0)

#define AFTER(call) do { \
    if (!open_upgrade(&upg)) { \
        VERIFY(0, "reopen upgrade adapter"); \
        return; \
    } \
    (void)(call); \
    VERIFY(upgrade_io(&upg), #call); \
} while (0)

/* inst_jrnw_flush_name on real files: on 98 and ME something is written
 * through the handle before its flush, on NT nothing, and the bytes and the
 * last write time stay either way. */
static void flush_name_cases(int *checks, int *failures)
{
    static BYTE want[40000], got[sizeof(want) + 1];
    static const DWORD sizes[] = { 0, 1, 512, sizeof(want) };
    char dir[MAX_PATH], path[MAX_PATH], copy[MAX_PATH + 4];
    FILETIME old, now;
    HANDLE h;
    DWORD n;
    int i, nt, made, same;

    for (i = 0; i < (int)sizeof(want); i++) {
        want[i] = (BYTE)(i * 7 + 1);
    }
    GetTempPathA(sizeof(dir), dir);
    VERIFY(GetTempFileNameA(dir, "fln", 0, path) != 0, "flush: test file");
    old.dwLowDateTime = 0;
    old.dwHighDateTime = 0x01C00000UL;
    for (i = 0; i < 4; i++) {
        for (nt = 0; nt < 2; nt++) {
            h = realFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, NULL);
            made = h != INVALID_HANDLE_VALUE &&
                   WriteFile(h, want, sizes[i], &n, NULL) &&
                   SetFileTime(h, NULL, NULL, &old);
            CloseHandle(h);
            flushWrites = 0;
            flushAt = -1;
            useRealFile = 1;
            made = made && inst_jrnw_flush_name(path, nt);
            useRealFile = 0;
            VERIFY(made && flushAt == (nt ? 0 : 1 +
                                       (int)(sizes[i] / 32768)),
                   "flush: 9x writes through the handle first, NT does not");
            h = realFile(path, GENERIC_READ, 0, NULL, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
            same = h != INVALID_HANDLE_VALUE &&
                   ReadFile(h, got, sizeof(got), &n, NULL) &&
                   n == sizes[i] && memcmp(got, want, n) == 0 &&
                   GetFileTime(h, NULL, NULL, &now) &&
                   CompareFileTime(&old, &now) == 0;
            CloseHandle(h);
            VERIFY(same, "flush: the file's bytes and time stay");

            strcpy(copy, path);
            strcat(copy, ".new");
            SetFileAttributesA(copy, FILE_ATTRIBUTE_NORMAL);
            remove(copy);
            SetFileAttributesA(path, i == 1 ? FILE_ATTRIBUTE_READONLY :
                                              FILE_ATTRIBUTE_NORMAL);
            if (i == 1) {
                useRealFile = 1;
                VERIFY(inst_jrnw_flush_name(path, 0) &&
                       (realAttributes(path) & FILE_ATTRIBUTE_READONLY) != 0,
                       "flush: a read-only file is flushed and stays so");
                useRealFile = 0;
            }
            flushWrites = 0;
            flushAt = -1;
            useRealFile = 1;
            made = inst_jrnw_copy(path, copy, 1, nt);
            same = !inst_jrnw_copy(path, copy, 1, nt) &&
                   GetLastError() == ERROR_FILE_EXISTS;
            useRealFile = 0;
            VERIFY(made && flushAt == (nt ? -1 : 1 +
                                       (int)(sizes[i] / 32768)),
                   "copy: 9x flushes the handle that wrote it");
            VERIFY(same, "copy: a file that is there stays");
            h = realFile(copy, GENERIC_READ, 0, NULL, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
            same = h != INVALID_HANDLE_VALUE &&
                   ReadFile(h, got, sizeof(got), &n, NULL) &&
                   n == sizes[i] && memcmp(got, want, n) == 0 &&
                   GetFileTime(h, NULL, NULL, &now) &&
                   CompareFileTime(&old, &now) == 0;
            CloseHandle(h);
            VERIFY(same && (realAttributes(copy) &
                            FILE_ATTRIBUTE_READONLY) ==
                               (i == 1 ? FILE_ATTRIBUTE_READONLY : 0U),
                   "copy: the bytes, the time and read-only are the source's");
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        }
    }
    SetFileAttributesA(copy, FILE_ATTRIBUTE_NORMAL);
    remove(copy);
    remove(path);
    useRealFile = 1;
    VERIFY(!inst_jrnw_flush_name(path, 0) && !inst_jrnw_flush_name(path, 1),
           "flush: a file that is not there fails");
    useRealFile = 0;
}

void test_unjw_adapter(int *checks, int *failures)
{
    JRNW upg;
    JRNW fin;
    UNJW un;
    UNJW service;
    UNJ_IO *io = &un.Io;
    void *ctx = &un;
    char buf[UNJ_COMMAND];
    char longSource[JRNW_PATH + 1];

    if (!open_upgrade(&upg) || !inst_unjw_init(&un, JRNW_PROGRAM, uninstall_log)) {
        VERIFY(0, "initialize both adapters");
        return;
    }
    serviceSession = 1;
    VERIFY(inst_unjw_init(&service, JRNW_PROGRAM, uninstall_log) &&
           strcmp(un.Fin.Marker, service.Fin.Marker) == 0 &&
           strcmp(un.Fin.Marker, "C:\\WINDOWS\\" UNJW_MARKER) == 0,
           "owner and finisher use the shared Windows directory");
    VERIFY(un.RemoveFinNode == inst_unj_remove_fin_node,
           "Setup's journal adapter defaults to immediate node cleanup");
    inst_unjw_fin_node_mode(&service, 1, wait_remove_fin_node);
    service.RemoveFinNode();
    VERIFY(nodeWaited == 1 && nodeRemoved == 0,
           "service retirement waits for the node");
    inst_unjw_fin_node_mode(&service, 0, wait_remove_fin_node);
    service.RemoveFinNode();
    VERIFY(nodeWaited == 1 && nodeRemoved == 1,
           "hand-started finisher removes the node immediately");

    inst_unjw_fin_dispatch_done(0, 0);
    VERIFY(nodeRemoved == 1, "successful dispatch without a wait needs no extra pass");
    inst_unjw_fin_dispatch_done(1, 0);
    VERIFY(nodeRemoved == 2, "successful waited dispatch repeats the removal immediately");
    inst_unjw_fin_dispatch_done(0, INST_EXIT_STEPS);
    VERIFY(nodeRemoved == 3, "failed dispatch repeats the removal even without a wait");
    inst_unjw_fin_dispatch_done(1, INST_EXIT_STEPS);
    VERIFY(nodeRemoved == 4, "waited failure still runs just one extra removal pass");

    serviceSession = 0;
    VERIFY(upgrade_io(&upg), "upgrade I/O after uninstall initialization");
    memset(longSource, 'x', sizeof(longSource) - 1);
    longSource[sizeof(longSource) - 1] = '\0';
    AFTER(inst_unjw_init(&un, longSource, uninstall_log));
    if (!inst_unjw_init(&un, JRNW_PROGRAM, uninstall_log)) {
        VERIFY(0, "reinitialize uninstall adapter");
        return;
    }
    AFTER(io->Log(ctx, "uninstall"));
    VERIFY(uninstallLogs == 1, "uninstall log reaches its own sink");
    AFTER(io->Marker(ctx, "id"));
    AFTER(io->MarkerDrop(ctx));
    AFTER(io->MarkerMake(ctx, "id"));
    AFTER(io->Trigger(ctx, "id"));
    AFTER(io->TriggerSet(ctx, "id"));
    AFTER(io->TriggerDel(ctx));
    AFTER(inst_unjw_retire(&un));
    withIdentity = 1;
    AFTER(inst_unjw_retire(&un));
    withIdentity = 0;
    AFTER(inst_unjw_upgrade());
    AFTER(inst_unjw_service_running());
    AFTER(inst_unjw_last_dir(buf, sizeof(buf)));
    AFTER(inst_unjw_command(buf, sizeof(buf)));
    AFTER(io->Exists(ctx));
    journalValues = 0;
    VERIFY(io->Exists(ctx) == UNJ_EMPTY, "empty uninstall key before first value");
    journalValues = 1;
    VERIFY(io->Exists(ctx) == UNJ_PRESENT, "nonempty uninstall key");
    journalValues = -1;
    AFTER(io->Get(ctx, "Dir", buf, sizeof(buf)));
    AFTER(io->Put(ctx, "Dir", "C:\\RDCUSB"));
    AFTER(io->Flush(ctx));
    AFTER(io->Drop(ctx));
    AFTER(io->ResultGet(ctx, buf, sizeof(buf)));
    AFTER(io->ResultPut(ctx, "done"));
    AFTER(io->ResultDel(ctx));
    AFTER(io->CommentPut(ctx, "pending"));
    AFTER(io->CommentClear(ctx));

    VERIFY(inst_jrnw_init(&fin, "C:\\WINDOWS", JRNW_PROGRAM, NULL),
           "initialize a second upgrade adapter");
    VERIFY(upgrade_io(&upg), "second upgrade adapter leaves the original bound");
    flush_name_cases(checks, failures);
}
