/* Run the probe against local files and an in-memory registry fixture. */
#include <windows.h>

static const char FixtureKey[] = "SYSTEM\\CurrentControlSet\\Services\\RdcUsb";
static const char FixtureValue[] = "RdcUsbQemuInject";
static BOOL has_key, has_value;
static DWORD stored_type, stored_value, slept;
static unsigned reads, sleeps;
#define FIXTURE_HANDLE ((HKEY)1)

static LONG fixture_open_key(HKEY root, LPCSTR path, REGSAM access, PHKEY key)
{
    if (root != HKEY_LOCAL_MACHINE || lstrcmpA(path, FixtureKey) ||
        access != (KEY_QUERY_VALUE | KEY_SET_VALUE))
        return ERROR_ACCESS_DENIED;
    if (!has_key)
        return ERROR_FILE_NOT_FOUND;
    *key = FIXTURE_HANDLE;
    return ERROR_SUCCESS;
}

static LONG fixture_create_key(HKEY root, LPCSTR path, REGSAM access, PHKEY key)
{
    has_key = TRUE;
    return fixture_open_key(root, path, access, key);
}

static LONG fixture_set_value(HKEY key, LPCSTR name, DWORD type, const BYTE *data, DWORD size)
{
    if (key != FIXTURE_HANDLE || lstrcmpA(name, FixtureValue) || size != sizeof(stored_value))
        return ERROR_INVALID_PARAMETER;
    stored_type = type;
    stored_value = *(const DWORD *)data;
    has_value = TRUE;
    return ERROR_SUCCESS;
}

static LONG fixture_query_value(HKEY key, LPCSTR name, LPDWORD type, LPBYTE data, LPDWORD size)
{
    if (key != FIXTURE_HANDLE || lstrcmpA(name, FixtureValue) || *size != sizeof(stored_value))
        return ERROR_INVALID_PARAMETER;
    ++reads;
    if (!has_value)
        return ERROR_FILE_NOT_FOUND;
    *type = stored_type;
    *(DWORD *)data = stored_value;
    return ERROR_SUCCESS;
}

static LONG fixture_delete_value(HKEY key, LPCSTR name)
{
    if (key != FIXTURE_HANDLE || lstrcmpA(name, FixtureValue))
        return ERROR_INVALID_PARAMETER;
    if (!has_value)
        return ERROR_FILE_NOT_FOUND;
    has_value = FALSE;
    return ERROR_SUCCESS;
}

static HANDLE WINAPI fixture_open(LPCSTR path, DWORD access, DWORD share,
                                  LPSECURITY_ATTRIBUTES sec, DWORD create,
                                  DWORD flags, HANDLE template)
{
    if (path[1] == ':') {
        switch (path[0]) {
        case 'C':
            if (path[6] == 'T')
                path = "TESTDATA.BIN";
            else
                path = path[6] == 'V' ? "VOL.BAT" : "STEP.OK";
            break;
        case 'D': path = "D.BIN"; break;
        case 'Q': path = "Q.BIN"; break;
        }
    }
    return CreateFileA(path, access, share, sec, create, flags, template);
}

static DWORD WINAPI fixture_drives(void)
{
    return (1UL << ('D' - 'A')) | (1UL << ('Q' - 'A'));
}

static UINT WINAPI fixture_type(LPCSTR root)
{
    return root[0] == 'Q' ? DRIVE_REMOVABLE : DRIVE_FIXED;
}

static void WINAPI fixture_sleep(DWORD delay)
{
    slept += delay;
    ++sleeps;
}

#define RegCreateKeyExA(root, path, reserved, cls, opts, access, sec, key, disp) \
    fixture_create_key(root, path, access, key)
#define RegOpenKeyExA(root, path, opts, access, key) fixture_open_key(root, path, access, key)
#define RegSetValueExA(key, name, reserved, type, data, size) fixture_set_value(key, name, type, data, size)
#define RegQueryValueExA(key, name, reserved, type, data, size) fixture_query_value(key, name, type, data, size)
#define RegDeleteValueA fixture_delete_value
#define RegCloseKey(key) ((void)(key))
#define CreateFileA fixture_open
#define GetLogicalDrives fixture_drives
#define GetDriveTypeA fixture_type
#define Sleep fixture_sleep
#define start probe_start
#include "w95_fault.c"
#undef start

void WINAPI start(void)
{
    if (run_probe("\"TEST DIR\\TEST95F.EXE\"\tclear") || has_key ||
        run_probe("TEST95F.EXE arm") || !has_value || reads != 1 ||
        stored_type != REG_DWORD || stored_value != FAULT_VALUE ||
        run_probe("TEST95F.EXE clear") || has_value || reads != 2 ||
        run_probe("TEST95F.EXE clear") || has_value || reads != 3 ||
        run_probe("TEST95F.EXE delay") || slept != 60000 ||
        run_probe("TEST95F.EXE armed") != 2 || has_value ||
        !DeleteFileA("STEP.OK"))
        ExitProcess(3);
    slept = 0;
    sleeps = 0;
    if (run_probe("TEST95F.EXE settle") || slept != 30000 || sleeps != 1 ||
        !DeleteFileA("STEP.OK"))
        ExitProcess(3);
    ExitProcess(run_probe(GetCommandLineA()));
}
