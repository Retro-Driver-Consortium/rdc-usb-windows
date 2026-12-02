
/* Read the live controller and compare its bound driver against the medium. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define DRIVER "rdcuxhci.sys"
#define PREFIX "PCI\\VEN_1B36&DEV_000D"
#define XP_PREFIX "PCI\\VEN_8086&DEV_02ED"
#define STARTED_AND_LOADED 0x0a

typedef DWORD (WINAPI *Locate)(DWORD *, char *, ULONG);
typedef DWORD (WINAPI *Relative)(DWORD *, DWORD, ULONG);
typedef DWORD (WINAPI *DeviceId)(DWORD, char *, ULONG, ULONG);
typedef DWORD (WINAPI *Status)(ULONG *, ULONG *, DWORD, ULONG);

static Relative child, sibling;
static DeviceId device_id;
static Status device_status;
static int nt, matches, bound;

static int read_value(const char *path, const char *name, char *value, DWORD length)
{
    HKEY key;
    DWORD type, size = length;
    LONG rc;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return 0;
    rc = RegQueryValueExA(key, name, NULL, &type, (BYTE *)value, &size);
    RegCloseKey(key);
    return rc == ERROR_SUCCESS && type == REG_SZ && size > 1 &&
           size <= length && value[size - 1] == 0;
}

static void inspect(DWORD node)
{
    DWORD next;
    ULONG flags, problem;
    char id[512], path[600], value[80];
    const char *prefix = nt ? XP_PREFIX : PREFIX;
    int ok;

    if (!device_id(node, id, sizeof(id), 0) && !_strnicmp(id, prefix, strlen(prefix))) {
        ++matches;
        ok = 0;
        flags = problem = 0;
        if (!device_status(&flags, &problem, node, 0) && !problem &&
            (flags & STARTED_AND_LOADED) == STARTED_AND_LOADED) {
            if (nt) {
                sprintf(path, "SYSTEM\\CurrentControlSet\\Enum\\%s", id);
                ok = read_value(path, "Service", value, sizeof(value)) &&
                     !_stricmp(value, "rdcuxhci");
            } else {
                sprintf(path, "Enum\\%s", id);
                if (read_value(path, "Driver", value, sizeof(value))) {
                    sprintf(path, "System\\CurrentControlSet\\Services\\Class\\%s", value);
                    ok = read_value(path, "NTMPDriver", value, sizeof(value)) &&
                         !_stricmp(value, DRIVER);
                }
            }
        }
        bound += ok;
        printf("SHAKE NODE %s %lu %lu %d\n", id, flags, problem, ok);
    }
    if (!child(&next, node, 0)) {
        do {
            inspect(next);
        } while (!sibling(&next, next, 0));
    }
}

static int same_file(const char *left, const char *right)
{
    FILE *a, *b;
    unsigned char x[4096], y[4096];
    size_t count;
    int ok = 0;

    a = fopen(left, "rb");
    b = fopen(right, "rb");
    if (a && b) {
        do {
            count = fread(x, 1, sizeof(x), a);
            if (count != fread(y, 1, sizeof(y), b) || memcmp(x, y, count))
                break;
            if (count < sizeof(x)) {
                ok = feof(a) && feof(b) && !ferror(a) && !ferror(b);
                break;
            }
        } while (1);
    }
    if (a)
        fclose(a);
    if (b)
        fclose(b);
    return ok;
}

static void volumes(void)
{
    DWORD mask = GetLogicalDrives(), sectors, bytes, free_clusters, total;
    char root[] = "C:\\";
    unsigned int index, kind;
    int ready;

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    printf("SHAKE VOLUMES %lu\n", mask);
    for (index = 2; index < 26; ++index) {
        if (!(mask & (1UL << index)))
            continue;
        root[0] = (char)('A' + index);
        kind = GetDriveTypeA(root);
        ready = (kind == DRIVE_FIXED || kind == DRIVE_RAMDISK) &&
                GetDiskFreeSpaceA(root, &sectors, &bytes, &free_clusters, &total) && total != 0;
        printf("SHAKE VOL %c %u %d\n", root[0], kind, ready);
    }
}

int main(int argc, char **argv)
{
    HMODULE cfg;
    Locate locate;
    DWORD root, error;
    char installed[MAX_PATH];
    UINT length;
    static const char suffix[] = "\\SYSTEM32\\DRIVERS\\" DRIVER;

    if (argc < 2)
        return 2;
    length = GetWindowsDirectoryA(installed, sizeof(installed));
    if (!length || length >= sizeof(installed) - sizeof(suffix))
        return 2;
    strcat(installed, suffix);
    if (!strcmp(argv[1], "before") && argc == 2) {
        error = GetFileAttributesA(installed) == (DWORD)-1 ? GetLastError() : 0;
        printf("SHAKE BEFORE %d\n", error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND);
        return 0;
    }
    if (strcmp(argv[1], "probe") || argc != 3)
        return 2;
    nt = !(GetVersion() & 0x80000000UL);
    cfg = LoadLibraryA("CFGMGR32.DLL");
    if (!cfg)
        return 2;
    locate = (Locate)GetProcAddress(cfg, "CM_Locate_DevNodeA");
    child = (Relative)GetProcAddress(cfg, "CM_Get_Child");
    sibling = (Relative)GetProcAddress(cfg, "CM_Get_Sibling");
    device_id = (DeviceId)GetProcAddress(cfg, "CM_Get_Device_IDA");
    device_status = (Status)GetProcAddress(cfg, "CM_Get_DevNode_Status");
    if (!locate || !child || !sibling || !device_id || !device_status || locate(&root, NULL, 0)) {
        FreeLibrary(cfg);
        return 2;
    }
    inspect(root);
    FreeLibrary(cfg);
    printf("SHAKE BIND %d %d %d\n", matches, bound, same_file(installed, argv[2]));
    volumes();
    puts("SHAKE PROBE END");
    return 0;
}
