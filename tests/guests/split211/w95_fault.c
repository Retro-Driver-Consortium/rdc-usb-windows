/* The OSR2 hosted fault batch calls this probe one step at a time so
 * COM1 shows which Windows operation the guest reached. */
#include <windows.h>

#ifndef FAULT_VALUE
#error FAULT_VALUE must come from the split211 fault fixture.
#endif

static const char Key[] = "SYSTEM\\CurrentControlSet\\Services\\RdcUsb";
static const char Value[] = "RdcUsbQemuInject";
static const char Seed[] = "C:\\ST\\TESTDATA.BIN";
static const char Batch[] = "C:\\ST\\VOL.BAT";
static const char Done[] = "C:\\ST\\STEP.OK";

static BOOL set_trigger(BOOL arm)
{
    HKEY key;
    DWORD value = FAULT_VALUE, type, size = sizeof(value);
    LONG status;
    BOOL ok = FALSE;

    status = arm ? RegCreateKeyExA(HKEY_LOCAL_MACHINE, Key, 0, NULL, REG_OPTION_NON_VOLATILE,
                                  KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &key, NULL)
                 : RegOpenKeyExA(HKEY_LOCAL_MACHINE, Key, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key);
    if (!arm && status == ERROR_FILE_NOT_FOUND)
        return TRUE;
    if (status != ERROR_SUCCESS)
        return FALSE;
    status = arm ? RegSetValueExA(key, Value, 0, REG_DWORD, (const BYTE *)&value, sizeof(value))
                 : RegDeleteValueA(key, Value);
    if (status == ERROR_SUCCESS || (!arm && status == ERROR_FILE_NOT_FOUND)) {
        status = RegQueryValueExA(key, Value, NULL, &type, (BYTE *)&value, &size);
        ok = arm ? status == ERROR_SUCCESS && type == REG_DWORD &&
                   size == sizeof(value) && value == FAULT_VALUE
                 : status == ERROR_FILE_NOT_FOUND;
    }
    RegCloseKey(key);
    return ok;
}

static BOOL save(const char *path, const char *data, DWORD size)
{
    DWORD got;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    BOOL ok;

    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    ok = WriteFile(file, data, size, &got, NULL) && got == size;
    return CloseHandle(file) && ok;
}

static BOOL matches(const char *path)
{
    static BYTE reference[1024], actual[1024];
    HANDLE seed, file;
    DWORD got, want, i;
    BOOL equal = FALSE;

    seed = CreateFileA(Seed, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (seed == INVALID_HANDLE_VALUE)
        return FALSE;
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        while (ReadFile(seed, reference, sizeof(reference), &want, NULL) &&
               ReadFile(file, actual, sizeof(actual), &got, NULL) && got == want) {
            if (!want) {
                equal = TRUE;
                break;
            }
            for (i = 0; i < want && reference[i] == actual[i]; ++i)
                ;
            if (i < want)
                break;
        }
        CloseHandle(file);
    }
    CloseHandle(seed);
    return equal;
}

static char seeded_drive(void)
{
    DWORD drives = GetLogicalDrives();
    char root[] = "D:\\", path[] = "D:\\TESTDATA.BIN";
    char letter;
    UINT type;

    for (letter = 'D'; letter <= 'Z'; ++letter) {
        if (!(drives & (1UL << (letter - 'A'))))
            continue;
        root[0] = path[0] = letter;
        type = GetDriveTypeA(root);
        if ((type == DRIVE_FIXED || type == DRIVE_REMOVABLE) && matches(path))
            return letter;
    }
    return 0;
}

static BOOL find_volume(void)
{
    char batch[] = "@set S=X\r\n";
    int attempt;

    for (attempt = 0; attempt < 19; ++attempt) {
        batch[7] = seeded_drive();
        if (batch[7])
            return save(Batch, batch, sizeof(batch) - 1);
        if (attempt < 18)
            Sleep(10000);
    }
    return FALSE;
}

static BOOL is_command(const char *command, const char *expected)
{
    while (*expected && *command == *expected) {
        ++command;
        ++expected;
    }
    return !*expected && (!*command || *command == ' ' || *command == '\t');
}

static int run_probe(const char *command)
{
    BOOL ok = FALSE;

    if (*command == '"') {
        ++command;
        while (*command && *command != '"')
            ++command;
        if (*command)
            ++command;
    } else {
        while (*command && *command != ' ' && *command != '\t')
            ++command;
    }
    while (*command == ' ' || *command == '\t')
        ++command;

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (is_command(command, "arm"))
        ok = set_trigger(TRUE);
    else if (is_command(command, "clear"))
        ok = set_trigger(FALSE);
    else if (is_command(command, "delay")) {
        Sleep(60000);
        ok = TRUE;
    } else if (is_command(command, "settle")) {
        Sleep(30000);
        ok = TRUE;
    } else if (is_command(command, "base") || is_command(command, "post"))
        ok = find_volume();
    else
        return 2;
    return ok && save(Done, "OK\r\n", 4) ? 0 : 1;
}

void WINAPI start(void)
{
    ExitProcess(run_probe(GetCommandLineA()));
}
