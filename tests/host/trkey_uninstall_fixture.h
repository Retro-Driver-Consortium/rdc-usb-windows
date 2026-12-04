/* Win32 fixtures for the staged Tree uninstall routes. */
#include <stdarg.h>

typedef unsigned long DWORD;
typedef long LONG;
typedef void *LPVOID;
typedef unsigned int UINT;
typedef int HKEY;
typedef int (*PFN_VQV)(const void *, const char *, LPVOID *, UINT *);

#define INST_PATH_CHARS 260
#define INST_MY_ARCH INST_ARCH_X86
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_ACCESS_DENIED 5
#define ERROR_SHARING_VIOLATION 32
#define ERROR_LOCK_VIOLATION 33
#define ERROR_MORE_DATA 234
#define ERROR_NO_MORE_ITEMS 259
#define HKEY_CURRENT_USER 1
#define KEY_READ 1

static INST_OPTS opts;
static struct { int Nt; } envNow;
static int flagChanged, flagRestart, flagSteps;
static int trayDeferred;
static int unjUnattended;
static char trayDeferredDir[INST_PATH_CHARS], ownDeferredDir[INST_PATH_CHARS];
static const char toolDir[] = "C:\\RDCUSB";
static const char oldToolDir[] = "C:\\RDCOLD";
static int trayLegacyDeferred;
static int filePresent, closeCalls, imageClosed, schedulesNt, schedules9x;
static int queueOk;
static DWORD deleteError;
static LONG enumResult;
static int keyDeletes;
static char output[1024], deletions[256];
static const char *identity[3];

static int query_version(const void *buf, const char *field, LPVOID *value,
                         UINT *len)
{
    int i;

    (void)buf;
    if (strstr(field, "\\040904B0\\") == NULL) {
        return 0;
    }
    i = strstr(field, "CompanyName") ? 0 :
        strstr(field, "FileDescription") ? 1 : 2;
    if (identity[i] == NULL) {
        return 0;
    }
    *value = (LPVOID)identity[i];
    *len = (UINT)strlen(identity[i]) + 1;
    return 1;
}

static int file_version(const char *path, INST_U32 *version);
static void inst_trkey_remove_user_fixture(int list, INST_TRKEY_GONE *gone);
#define inst_trkey_remove_user inst_trkey_remove_user_fixture
int inst_jrnw_delete_9x(const char *path, void (*log)(const char *));

static void upg_log(const char *line)
{
    (void)line;
}

static void join(char *path, size_t cap, const char *dir, const char *file)
{
    CHECK(strlen(dir) + strlen(file) + 2 <= cap, "fixture path fits");
    sprintf(path, "%s\\%s", dir, file);
}

static int tray_close(const char *path) { (void)path; closeCalls++; return imageClosed; }
static int file_exists(const char *path, DWORD *size) { (void)path; (void)size; return filePresent; }
static int delete_file(const char *path) { (void)path; return deleteError == 0; }
static DWORD GetLastError(void) { return deleteError; }
static int RemoveDirectoryA(const char *path) { (void)path; return 0; }
static DWORD GetFileAttributesA(const char *path) { (void)path; return 0; }

static int delete_at_restart(const char *path)
{
    schedulesNt++;
    if (queueOk) {
        strcat(deletions, path);
        strcat(deletions, "\n");
    }
    return queueOk;
}

static int ini_edit(const char *path, int add, int uas,
                    void (*log)(const char *))
{
    (void)uas;
    (void)log;
    schedules9x++;
    CHECK(add, "legacy removal adds a WININIT deletion");
    if (queueOk) {
        strcat(deletions, path);
    }
    return queueOk;
}

static void out(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsprintf(output + strlen(output), fmt, ap);
    va_end(ap);
}

#define logonly out

static LONG RegOpenKeyExA(HKEY root, const char *path, DWORD reserved,
                          DWORD access, HKEY *key)
{
    (void)reserved;
    (void)access;
    CHECK_EQ(root, HKEY_CURRENT_USER, "Tree opens the caller's HKCU");
    *key = root;
    return inst_eq(path, INST_TREE_KEY) ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}

static LONG RegEnumKeyExA(HKEY key, DWORD i, char *name, DWORD *n,
                          void *reserved, void *cls, void *clsLen, void *time)
{
    (void)key; (void)i; (void)name; (void)n;
    (void)reserved; (void)cls; (void)clsLen; (void)time;
    return enumResult;
}

static void RegCloseKey(HKEY key) { (void)key; }
static LONG RegDeleteKeyA(HKEY root, const char *path)
{
    (void)root;
    (void)path;
    keyDeletes++;
    return ERROR_SUCCESS;
}

#include "trkey_uninstall_body.h"

static int file_version(const char *path, INST_U32 *version)
{
    (void)path;
    (void)version;
    return filePresent && legacy_tree_version(NULL, query_version);
}

static void inst_trkey_remove_user_fixture(int list, INST_TRKEY_GONE *gone)
{
    INST_TRKEY_IO io;

    memset(&io, 0, sizeof(io));
    io.HaveKey = w_have_key;
    io.DeleteKey = w_delete_key;
    inst_trkey_remove(&io, list, gone);
}

static void route_reset(int nt)
{
    envNow.Nt = nt;
    opts.List = 0;
    flagChanged = flagRestart = flagSteps = 0;
    trayLegacyDeferred = 0;
    schedulesNt = schedules9x = closeCalls = keyDeletes = 0;
    output[0] = deletions[0] = '\0';
    filePresent = imageClosed = queueOk = 1;
    deleteError = ERROR_SHARING_VIOLATION;
    enumResult = ERROR_MORE_DATA;
    identity[0] = "Retro Driver Consortium";
    identity[1] = "RDC USB Tree";
    identity[2] = "RDCUTREE.EXE";
}

static void test_uninstall_routes(void)
{
    int nt;
    char text[1024];

    route_reset(1);
    CHECK(legacy_tree_version(NULL, query_version), "the original RDC Tree qualifies");
    identity[2] = "RDCUTR32.EXE";
    CHECK(legacy_tree_version(NULL, query_version), "the renamed RDC Tree qualifies");
    identity[1] = "xHCI98 USB Tree";
    CHECK(!legacy_tree_version(NULL, query_version), "the historical description needs the legacy filename");
    identity[2] = "RDCUTREE.EXE";
    CHECK(legacy_tree_version(NULL, query_version), "the early RDC Tree qualifies");
    identity[0] = "xHCI98";
    CHECK(!legacy_tree_version(NULL, query_version), "a foreign Tree does not qualify");
    identity[0] = NULL;
    opts.List = 1;
    tray_old_exe_remove(toolDir);
    CHECK(strstr(output, "would be closed and deleted") == NULL,
          "preview does not promise to remove the foreign helper");
    opts.List = 0;
    tray_old_exe_remove(toolDir);
    CHECK(closeCalls == 0 && !flagChanged && !schedulesNt,
          "the resource-less guest helper is left alone");

    for (nt = 0; nt <= 1; nt++) {
        route_reset(nt);
        tray_old_exe_remove(toolDir);
        CHECK_EQ(inst_exit_code(0, 0, flagRestart, flagSteps), INST_EXIT_RESTART,
                 "successfully deferred Tree deletion asks for restart");
        CHECK(schedulesNt == nt && schedules9x == !nt,
              "NT uses its delete queue and 9x uses WININIT");
        CHECK(strstr(deletions, "\\RDCUTREE.EXE") != NULL, "queues the identified executable");
        dir_remove(toolDir);
        CHECK(strstr(output, "files Setup did not put there") == NULL,
              "a deferred Tree is not reported as a foreign file");
        CHECK(nt ? schedulesNt == 2 && strstr(deletions, ".EXE\nC:\\RDCUSB\n") != NULL :
                   schedulesNt == 0 && schedules9x == 1,
              "NT queues the directory after the file and 9x queues only the file");
    }

    route_reset(1);
    tray_old_exe_remove(toolDir);
    tray_old_exe_remove(oldToolDir);
    dir_remove(toolDir);
    dir_remove(oldToolDir);
    CHECK(schedulesNt == 4, "both NT directories are queued when both Trees are deferred");

    route_reset(0);
    deleteError = ERROR_ACCESS_DENIED;
    CHECK(tray_old_exe_remove(toolDir), "the old Tree window has closed");
    CHECK(schedules9x == 1 && flagRestart && !flagSteps,
          "9x can defer a running image after its window closes");

    route_reset(1);
    deleteError = ERROR_ACCESS_DENIED;
    tray_old_exe_remove(toolDir);
    CHECK(!schedulesNt && !flagRestart && flagSteps, "NT access denied still leaves steps");

    route_reset(0);
    queueOk = 0;
    tray_old_exe_remove(toolDir);
    CHECK(schedules9x == 1 && !flagRestart && flagSteps, "failed WININIT edit leaves steps");

    route_reset(0);
    opts.List = 1;
    tray_keys_remove();
    inst_wrap_text(output, text, sizeof(text));
    CHECK(strstr(text, "(HKCU\\" INST_TREE_KEY ") would be kept.") != NULL,
          "preview names the blocked key and its disposition");
    CHECK(strstr(text, "RDC USB Tree") != NULL && !flagSteps && !keyDeletes,
          "preview identifies the Tree without setting steps or changing the key");
    opts.List = 0;
    tray_keys_remove();
    CHECK(!keyDeletes && inst_exit_code(0, 0, flagRestart, flagSteps) == INST_EXIT_STEPS,
          "9x leaves a key with subkeys and reports steps");

    route_reset(0);
    opts.List = 1;
    enumResult = ERROR_NO_MORE_ITEMS;
    tray_keys_remove();
    inst_wrap_text(output, text, sizeof(text));
    CHECK(strstr(text, "RDC USB Tree") != NULL &&
          strstr(text, "(HKCU\\" INST_TREE_KEY ") would be removed.") != NULL,
          "preview identifies the settings and keeps the disposition together");
}
