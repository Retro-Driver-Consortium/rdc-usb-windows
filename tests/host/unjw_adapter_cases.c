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
    (void)path;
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
    (void)access; (void)share; (void)sa; (void)disposition;
    (void)attrs; (void)templateFile;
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
}
