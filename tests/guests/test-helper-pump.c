#include <windows.h>
#include <stdio.h>

static HANDLE WINAPI fixture_open(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static DWORD WINAPI fixture_attributes(LPCSTR);
static BOOL WINAPI fixture_delete(LPCSTR);
static BOOL WINAPI fixture_launch(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                                  BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
static BOOL WINAPI fixture_write(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
static BOOL WINAPI fixture_version(LPOSVERSIONINFOA);

#define CreateFileA fixture_open
#define GetFileAttributesA fixture_attributes
#define DeleteFileA fixture_delete
#define CreateProcessA fixture_launch
#define WriteFile fixture_write
#define GetVersionExA fixture_version
#define GetCommState(handle, dcb) TRUE
#define SetCommState(handle, dcb) TRUE
#define SetCommTimeouts(handle, timeout) TRUE
#define ExitWindowsEx(flags, reason) TRUE
#define Sleep(ms) Sleep((ms) >= 150000 ? 0 : (ms))
#include "guest/rig2/w32hb.c"
#undef Sleep
#undef GetVersionExA
#undef WriteFile
#undef CreateProcessA
#undef DeleteFileA
#undef GetFileAttributesA
#undef CreateFileA

static HANDLE tree_process;
static unsigned relay_row, in_flight_beats, relay_errors;
static const char *relay_lines[] = {
    "E0 BOOT nt\n", "E0 SD SETTLE\n", "E0 SD GO\n",
    "E0 SD STEP 4 BEGIN quick-save\n", "E0 SD TL quick\n",
    "E0 TREE ACTION Quick save hotkey handler\n", "E0 TREE END quick\n",
    "E0 SD HELPER TREELEG quick exit 7\n",
    "E0 SD STEP 4 END\n", "E0 SD VBSEND\n",
    "E0 SD WORKER OUT\n", "E0 POWEROFF\n", "E0 NOTE exitwindows ok\n"
};

static const char *fixture_path(const char *path)
{
    if (!strcmp(path, "COM1"))
        return "NUL";
    if (!strncmp(path, HOME, sizeof(HOME) - 1))
        return path + sizeof(HOME) - 1;
    return path;
}

static HANDLE WINAPI fixture_open(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                                  DWORD disposition, DWORD flags, HANDLE template_file)
{
    return CreateFileA(fixture_path(path), access, share, sa, disposition, flags, template_file);
}

static DWORD WINAPI fixture_attributes(LPCSTR path)
{
    if (!strcmp(path, "D:\\E0STRESS.FLG"))
        return FILE_ATTRIBUTE_NORMAL;
    return GetFileAttributesA(fixture_path(path));
}

static BOOL WINAPI fixture_delete(LPCSTR path)
{
    return DeleteFileA(fixture_path(path));
}

static BOOL WINAPI fixture_version(LPOSVERSIONINFOA version)
{
    version->dwMajorVersion = 5;
    return TRUE;
}

static BOOL write_fixture(const char *path, const char *line, const char *mode)
{
    FILE *file = fopen(path, mode);
    BOOL ok;
    if (!file)
        return FALSE;
    ok = fputs(line, file) != EOF;
    return fclose(file) == 0 && ok;
}

static BOOL WINAPI fixture_launch(LPCSTR app, LPSTR command, LPSECURITY_ATTRIBUTES process_sa,
                                  LPSECURITY_ATTRIBUTES thread_sa, BOOL inherit, DWORD flags,
                                  LPVOID env, LPCSTR cwd, LPSTARTUPINFOA startup,
                                  LPPROCESS_INFORMATION process)
{
    char self[MAX_PATH], args[MAX_PATH + 20];
    BOOL tree = !strcmp(command, "D:\\TREELEG.EXE quick D:\\PKG\\TOOLS\\RDCUTREE\\RDCUTR32.EXE");
    if (!tree && strcmp(command, "cscript.exe //nologo D:\\SDRUN.VBS D")) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }
    GetModuleFileNameA(NULL, self, sizeof(self));
    wsprintfA(args, "\"%s\" %s", self, tree ? "tree" : "worker");
    if (!CreateProcessA(app, args, process_sa, thread_sa, inherit, flags, env, cwd, startup, process))
        return FALSE;
    if (tree && !DuplicateHandle(GetCurrentProcess(), process->hProcess, GetCurrentProcess(),
                                 &tree_process, 0, FALSE, DUPLICATE_SAME_ACCESS))
        ++relay_errors;
    return TRUE;
}

static BOOL WINAPI fixture_write(HANDLE file, LPCVOID data, DWORD size, LPDWORD written,
                                 LPOVERLAPPED overlapped)
{
    const char *line = (const char *)data;
    if (size >= 6 && !memcmp(line, "E0 HB ", 6)) {
        if (relay_row == 6 && tree_process &&
            WaitForSingleObject(tree_process, 0) == WAIT_TIMEOUT) {
            if (++in_flight_beats == 2 && !write_fixture("TREE.GO", "", "wb"))
                ++relay_errors;
        }
    } else if (relay_row < sizeof(relay_lines) / sizeof(relay_lines[0]) &&
               size == strlen(relay_lines[relay_row]) && !memcmp(line, relay_lines[relay_row], size)) {
        if (relay_row == 5 && (!tree_process ||
            WaitForSingleObject(tree_process, 0) != WAIT_TIMEOUT))
            ++relay_errors;
        ++relay_row;
    } else {
        printf("Unexpected relay record at %u: %.*s", relay_row, (int)size, line);
        ++relay_errors;
    }
    return WriteFile(file, data, size, written, overlapped);
}

static BOOL wait_for_file(const char *path)
{
    DWORD start = GetTickCount();
    do {
        if (exists(path))
            return TRUE;
        Sleep(25);
    } while (GetTickCount() - start < 8000);
    return FALSE;
}

/* Design record 0153 requires the action and heartbeat before child exit. */
static int relay_fixture(void)
{
    int rc;
    DeleteFileA("TREE.GO");
    rc = WinMain(NULL, NULL, NULL, 0);
    if (tree_process)
        CloseHandle(tree_process);
    DeleteFileA("TREE.GO");
    printf("HELPER RELAY: %u ordered records, %u heartbeats while TREELEG waited, %u errors\n",
           relay_row, in_flight_beats, relay_errors);
    return rc || relay_row != sizeof(relay_lines) / sizeof(relay_lines[0]) ||
           in_flight_beats < 2 || relay_errors;
}


#define ROWS 10000
static DWORD last_tick, peak;
static unsigned rows, beats, failures;

static unsigned WINAPI produce(void *unused)
{
    Tail tail = {0, 0, 0, NULL};
    (void)unused;
    drain("e0help-pump-input.txt", &tail, TRUE);
    free(tail.line);
    enqueue("DONE", 4, TRUE);
    return 0;
}

static void consume(const char *line, DWORD length)
{
    DWORD tick;
    unsigned id;
    if (sscanf(line, "E0 HB %lu", &tick) == 1) {
        if (beats && tick - last_tick > peak)
            peak = tick - last_tick;
        last_tick = tick;
        ++beats;
    } else if (length == 5 && !memcmp(line, "DONE\n", 5)) {
        if (rows != ROWS)
            ++failures;
    } else {
        if (sscanf(line, "E0 SD MARK %u", &id) != 1 || id != rows)
            ++failures;
        ++rows;
        if (rows % 32 == 0)
            Sleep(10);
    }
}

int main(int argc, char **argv)
{
    FILE *file;
    unsigned i;
    if (argc == 2 && !strcmp(argv[1], "relay"))
        return relay_fixture();
    if (argc == 2 && !strcmp(argv[1], "tree")) {
        fputs("E0 TREE ACTION Quick save hotkey handler\n", stdout);
        fflush(stdout);
        if (!wait_for_file("TREE.GO"))
            return 8;
        puts("E0 TREE END quick");
        return 7;
    }
    if (argc == 2 && !strcmp(argv[1], "worker")) {
        if (!write_fixture("SDM.TXT", "E0 SD STEP 4 BEGIN quick-save\r\n", "wb") ||
            !write_fixture("RQ_QUICK", "", "wb") || !wait_for_file("DN_QUICK") ||
            exists("RQ_QUICK") ||
            !write_fixture("SDM.TXT", "E0 SD STEP 4 END\r\n", "ab"))
            return 1;
        puts("E0 SD WORKER OUT");
        return 0;
    }
    file = fopen("e0help-pump-input.txt", "wb");
    if (file == NULL)
        return 1;
    for (i = 0; i < ROWS; ++i)
        fprintf(file, "E0 SD MARK %u%s", i, i + 1 == ROWS ? "" : "\r\n");
    if (fclose(file) != 0 || !start_queue(produce))
        return 1;
    pump(consume);
    DeleteFileA("e0help-pump-input.txt");
    printf("HELPER PUMP: %u ordered lines, %u heartbeats, max gap %lu ms, %u errors\n",
           rows, beats, peak, failures);
    return rows == ROWS && beats >= 2 && peak <= 2000 && !failures ? 0 : 1;
}
