/* XP BOT diagnostics for UASLOAD. The original I/O result owns the verdict. */
#include <wincrypt.h>

/* Watcom's default target hides these XP SP3 provider constants. */
#ifndef CALG_SHA_256
#define CALG_SHA_256 (ALG_CLASS_HASH | ALG_TYPE_ANY | 12)
#endif
#ifndef PROV_RSA_AES
#define PROV_RSA_AES 24
#endif

#define XP_DIR "C:\\E0\\"
#define XP_SETUP_TAIL 32768
#define XP_DONE XP_DIR "XPCAP.OK"
#define XP_ERROR XP_DIR "XPCAP.ERR"
#define XP_LOAD_DONE XP_DIR "XPLOAD.OK"
#define XP_RECEIPTS XP_DIR "XPRCPT.TXT"

typedef BOOL (WINAPI *XP_VOLUME_NAME)(LPCSTR, LPSTR, DWORD);

static const char *xp_media;
static XP_VOLUME_NAME xp_volume_name;
static char xp_marker_volume[MAX_PATH];
static HANDLE xp_child;
static struct xp_overlap {
    volatile LONG retry_active[2];
    volatile LONG tree_pid, tools_pid;
} *xp_overlap;
static int xp_detached;
static DWORD xp_failed_at, xp_flags;
static char xp_drive;
static char xp_setup_tail[XP_SETUP_TAIL];
static DWORD xp_setup_size, xp_setup_read, xp_setup_error;
static const char *const xp_failed[] = {XP_DIR "XPBUF.ERR", XP_DIR "XPNB.ERR"};
static const char *const xp_phases[] = {"failed-buf", "failed-nb"};
static struct xp_retry {
    DWORD due, at, error, cleanup, finished;
} xp_retries[] = {{2000, 0, 0, 0, 0}, {10000, 0, 0, 0, 0}};
struct xp_mapping {
    char volume[MAX_PATH], dos[MAX_PATH * 4];
    DWORD tick, dos_error, guid_error;
};
static struct xp_mapping xp_failure_mapping[2];
static BOOL xp_mapped[2];

static void xp_note(const char *line)
{
    record(line, !xp_detached);
}

static void xp_signal(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

static void xp_read_mapping(char drive, struct xp_mapping *mapping)
{
    char root[] = "X:\\";

    root[0] = drive;
    mapping->tick = GetTickCount();
    mapping->volume[0] = '\0';
    mapping->guid_error = xp_volume_name == NULL ? ERROR_PROC_NOT_FOUND :
        (xp_volume_name(root, mapping->volume, MAX_PATH) ? 0 : GetLastError());
    root[2] = '\0';
    mapping->dos_error = QueryDosDeviceA(root, mapping->dos, sizeof(mapping->dos)) ? 0 : GetLastError();
}

static void xp_log_mapping(char drive, const char *phase, const struct xp_mapping *mapping)
{
    char line[MAX_PATH * 5 + 160];

    sprintf(line, "XPLOAD mapping %s tick=%lu drive=%c: guid=%s guid_error=%lu target=%s target_error=%lu same_marker=%s\n",
            phase, mapping->tick, drive, mapping->guid_error ? "-" : mapping->volume, mapping->guid_error,
            mapping->dos_error ? "-" : mapping->dos, mapping->dos_error,
            !xp_marker_volume[0] || mapping->guid_error ? "unknown" :
            (lstrcmpiA(xp_marker_volume, mapping->volume) == 0 ? "yes" : "no"));
    xp_note(line);
}

static HANDLE xp_launch(char *command, const char *name, BOOL detached, volatile LONG *pid)
{
    STARTUPINFOA start;
    PROCESS_INFORMATION process;
    SECURITY_ATTRIBUTES inherit;
    HANDLE null_file;
    BOOL launched;
    DWORD error;
    char line[128];

    ZeroMemory(&start, sizeof(start));
    start.cb = sizeof(start);
    if (detached) {
        launched = CreateProcessA(NULL, command, NULL, NULL, FALSE, DETACHED_PROCESS,
                                  NULL, NULL, &start, &process);
        error = launched ? 0 : GetLastError();
    } else {
        inherit.nLength = sizeof(inherit);
        inherit.lpSecurityDescriptor = NULL;
        inherit.bInheritHandle = TRUE;
        null_file = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                &inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (null_file == INVALID_HANDLE_VALUE) {
            sprintf(line, "XPLOAD %s redirect_error=%lu\n", name, GetLastError());
            xp_note(line);
            return NULL;
        }
        /* Tree writes command errors to stdout when it has a redirected handle. */
        start.dwFlags = STARTF_USESTDHANDLES;
        start.hStdInput = start.hStdOutput = start.hStdError = null_file;
        launched = CreateProcessA(NULL, command, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                                  NULL, NULL, &start, &process);
        error = launched ? 0 : GetLastError();
        CloseHandle(null_file);
    }
    if (!launched) {
        sprintf(line, "XPLOAD %s launch_error=%lu\n", name, error);
        xp_note(line);
        return NULL;
    }
    if (pid != NULL) {
        InterlockedExchange(pid, (LONG)process.dwProcessId);
    }
    CloseHandle(process.hThread);
    sprintf(line, "XPLOAD %s started tick=%lu\n", name, GetTickCount());
    xp_note(line);
    return process.hProcess;
}

static void xp_wait(HANDLE child, const char *name, DWORD timeout)
{
    DWORD wait, code = 0;
    char line[128];

    if (child == NULL) {
        return;
    }
    wait = WaitForSingleObject(child, timeout);
    if (wait == WAIT_OBJECT_0) {
        GetExitCodeProcess(child, &code);
    } else if (TerminateProcess(child, 1)) {
        WaitForSingleObject(child, 2000);
    }
    CloseHandle(child);
    sprintf(line, "XPLOAD %s wait=%lu exit=%lu tick=%lu\n", name, wait, code, GetTickCount());
    xp_note(line);
}

static void xp_start(char drive)
{
    char marker[] = "X:\\SDB.ID";
    char body[16], command[128], line[128];
    struct xp_mapping mapping;
    DWORD got = 0, error;
    HANDLE file;

    DeleteFileA(XP_DONE);
    DeleteFileA(XP_ERROR);
    DeleteFileA(XP_LOAD_DONE);
    DeleteFileA(xp_failed[0]);
    DeleteFileA(xp_failed[1]);
    xp_volume_name = (XP_VOLUME_NAME)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                                    "GetVolumeNameForVolumeMountPointA");
    marker[0] = drive;
    file = CreateFileA(marker, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = file == INVALID_HANDLE_VALUE ? GetLastError() :
            (ReadFile(file, body, sizeof(body), &got, NULL) ? 0 : GetLastError());
    xp_read_mapping(drive, &mapping);
    xp_log_mapping(drive, "marker", &mapping);
    if (!mapping.guid_error && !error && got == 9 && memcmp(body, "LOADBOT\r\n", 9) == 0) {
        lstrcpyA(xp_marker_volume, mapping.volume);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    sprintf(line, "XPLOAD marker bytes=%lu error=%lu matched=%s\n", got, error,
            !error && got == 9 && memcmp(body, "LOADBOT\r\n", 9) == 0 ? "yes" : "no");
    record(line, 1);
    sprintf(command, "cmd.exe /d /c %s\\XPCAPT.CMD before", xp_media);
    xp_wait(xp_launch(command, "before-tools", FALSE, NULL), "before-tools", 10000);
    xp_read_mapping(drive, &mapping);
    xp_log_mapping(drive, "before-create", &mapping);
}

static DWORD WINAPI xp_retry_worker(LPVOID context)
{
    struct xp_retry *retry = context;
    char path[] = "X:\\XPTRY000.TMP";
    DWORD elapsed = GetTickCount() - xp_failed_at;
    HANDLE file;

    path[0] = xp_drive;
    path[10] = retry->due == 2000 ? '1' : '2';
    if (elapsed < retry->due) {
        Sleep(retry->due - elapsed);
    }
    retry->at = GetTickCount() - xp_failed_at;
    file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW, xp_flags, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        retry->error = GetLastError();
    } else {
        CloseHandle(file);
        if (!DeleteFileA(path)) {
            retry->cleanup = GetLastError();
        }
    }
    retry->finished = GetTickCount();
    if (xp_overlap != NULL) {
        InterlockedExchange(&xp_overlap->retry_active[retry - xp_retries], 0);
    }
    return 0;
}

static DWORD WINAPI xp_mapping_worker(LPVOID context)
{
    unsigned int index = *(const unsigned int *)context;

    /* The second create can fail while this process is starting. */
    do {
        BOOL done = GetFileAttributesA(XP_LOAD_DONE) != INVALID_FILE_ATTRIBUTES;
        if (GetFileAttributesA(xp_failed[index]) != INVALID_FILE_ATTRIBUTES) {
            xp_read_mapping(xp_drive, &xp_failure_mapping[index]);
            xp_mapped[index] = TRUE;
            break;
        }
        if (done) {
            break;
        }
        Sleep(25);
    } while (GetTickCount() - xp_failed_at < 16000);
    return 0;
}

static void xp_setupapi(void)
{
    char path[MAX_PATH];
    DWORD count = GetWindowsDirectoryA(path, sizeof(path));
    HANDLE file;

    if (!count || count + sizeof("\\setupapi.log") > sizeof(path)) {
        xp_setup_error = ERROR_BAD_PATHNAME;
        return;
    }
    lstrcatA(path, "\\setupapi.log");
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        xp_setup_error = GetLastError();
        return;
    }
    xp_setup_size = GetFileSize(file, NULL);
    if (xp_setup_size == INVALID_FILE_SIZE ||
        (xp_setup_size > XP_SETUP_TAIL &&
         SetFilePointer(file, (LONG)(xp_setup_size - XP_SETUP_TAIL), NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) ||
        !ReadFile(file, xp_setup_tail, sizeof(xp_setup_tail), &xp_setup_read, NULL)) {
        xp_setup_error = GetLastError();
    }
    CloseHandle(file);
}

static void xp_map_overlap(DWORD parent, BOOL create)
{
    char name[48];
    HANDLE mapping;

    sprintf(name, "RdcUsbXpCapture-%lu", parent);
    /* Only the original process reads overlap, before it releases its view. */
    mapping = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
                                         sizeof(*xp_overlap), name) :
                       OpenFileMappingA(FILE_MAP_WRITE, FALSE, name);
    if (mapping != NULL) {
        xp_overlap = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(*xp_overlap));
        CloseHandle(mapping);
    }
}

static void xp_launch_capture(char drive, const char *name, DWORD tick)
{
    char exe[MAX_PATH], command[MAX_PATH * 2 + 96];
    DWORD length = GetModuleFileNameA(NULL, exe, sizeof(exe));

    if (!length || length >= sizeof(exe)) {
        xp_note("XPLOAD capture executable path unavailable\n");
    } else {
        DWORD parent = GetCurrentProcessId();
        if (xp_drive) {
            xp_map_overlap(parent, TRUE);
        }
        sprintf(command, "\"%s\" --xp-retry %c %s %s %lu %s %lu", exe, drive, xp_media,
                name, tick, xp_marker_volume[0] ? xp_marker_volume : "-", parent);
        xp_child = xp_launch(command, "capture", TRUE, NULL);
    }
    if (xp_child == NULL) {
        xp_signal(XP_ERROR);
    }
}

static void xp_create_failed(char drive, const char *name, DWORD tick)
{
    char line[128];

    xp_signal(xp_failed[strcmp(name, "nb") == 0]);
    if (!xp_drive) {
        xp_drive = drive;
        sprintf(line, "XPLOAD first_failure mode=%s tick=%lu\n", name, tick);
        xp_note(line);
        xp_launch_capture(drive, name, tick);
    }
}

static int xp_process_active(DWORD pid)
{
    HANDLE process;
    int active;

    if (!pid) {
        return 0;
    }
    process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (process == NULL) {
        return 0;
    }
    active = WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
    CloseHandle(process);
    return active;
}

static void xp_unbuffered_start(void)
{
    char line[160];
    DWORD tick = GetTickCount();
    int active = xp_child != NULL && WaitForSingleObject(xp_child, 0) == WAIT_TIMEOUT;

    if (xp_overlap == NULL) {
        sprintf(line, "XPLOAD unbuffered tick=%lu capture_active=%d probe_status=unavailable\n", tick, active);
    } else {
        int retry = xp_overlap->retry_active[0] || xp_overlap->retry_active[1];
        int tree = xp_process_active((DWORD)xp_overlap->tree_pid);
        int tools = xp_process_active((DWORD)xp_overlap->tools_pid);
        sprintf(line, "XPLOAD unbuffered tick=%lu capture_active=%d retry_active=%d tree_active=%d tools_active=%d\n",
                tick, active, retry, tree, tools);
    }
    xp_note(line);
}

static BOOL xp_write(HANDLE port, const char *data, DWORD bytes)
{
    DWORD done, chunk;
    while (bytes != 0) {
        chunk = bytes > 4096 ? 4096 : bytes;
        if (!WriteFile(port, data, chunk, &done, NULL) || done != chunk) {
            return FALSE;
        }
        data += done;
        bytes -= done;
    }
    return TRUE;
}

static BOOL xp_send(HANDLE port, const char *name, const char *path)
{
    FILE *file = fopen(path, "rb");
    char data[4096], line[128];
    long size = -1;
    size_t got;
    BOOL ok;

    if (file != NULL && fseek(file, 0, SEEK_END) == 0) {
        size = ftell(file);
        if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
            size = -1;
        }
    }
    sprintf(line, "\r\n--- %s size=%ld ---\r\n", name, size);
    ok = xp_write(port, line, (DWORD)strlen(line));
    if (file != NULL) {
        if (size >= 0) {
            /* This artifact can still grow if the probe did not exit. */
            while (ok && size > 0) {
                size_t wanted = size > (long)sizeof(data) ? sizeof(data) : (size_t)size;
                got = fread(data, 1, wanted, file);
                ok = got == wanted && xp_write(port, data, (DWORD)got);
                size -= (long)got;
            }
        }
        fclose(file);
    }
    return ok;
}

static const char *xp_export(void)
{
    HANDLE port;
    DCB dcb;
    COMMTIMEOUTS timeout;
    char line[160];
    BOOL ok = FALSE;

    port = CreateFileA("\\\\.\\COM2", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (port == INVALID_HANDLE_VALUE) {
        return "XPLOAD export unavailable (COM2 open failed)\n";
    }
    ZeroMemory(&dcb, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    ZeroMemory(&timeout, sizeof(timeout));
    timeout.WriteTotalTimeoutConstant = 2000;
    if (GetCommState(port, &dcb)) {
        dcb.BaudRate = CBR_115200;
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;
        dcb.fParity = dcb.fOutxCtsFlow = dcb.fOutxDsrFlow = dcb.fOutX = dcb.fInX = FALSE;
        if (SetCommState(port, &dcb) && SetCommTimeouts(port, &timeout)) {
            ok = xp_send(port, "capture receipts", XP_RECEIPTS) &&
                 xp_send(port, "before", XP_DIR "XPDBEFO.TXT");
            if (ok && xp_drive) {
                sprintf(line, "\r\n--- setupapi.log tail: size=%lu bytes_read=%lu error=%lu ---\r\n",
                        xp_setup_size, xp_setup_read, xp_setup_error);
                ok = xp_write(port, line, (DWORD)strlen(line)) &&
                     (!xp_setup_read || xp_write(port, xp_setup_tail, xp_setup_read)) &&
                     xp_send(port, "failure tools", XP_DIR "XPDFAIL.TXT") &&
                     xp_send(port, "Tree report", XP_DIR "XPTREE.TXT");
            }
            if (ok) {
                static const char end[] = "\r\n--- XPLOAD EXPORT END ---\r\n";
                ok = xp_write(port, end, sizeof(end) - 1) && FlushFileBuffers(port);
            }
        }
    }
    CloseHandle(port);
    return ok ? NULL : "XPLOAD export incomplete\n";
}

static DWORD xp_hash(HCRYPTPROV provider, const char *path, BYTE *digest, DWORD size)
{
    HCRYPTHASH hash;
    HANDLE file;
    BYTE bytes[4096];
    DWORD got, error = 0;

    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return GetLastError();
    }
    if (!CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        error = GetLastError();
    } else {
        for (;;) {
            if (!ReadFile(file, bytes, sizeof(bytes), &got, NULL)) {
                error = GetLastError();
                break;
            }
            if (got == 0) {
                if (!CryptGetHashParam(hash, HP_HASHVAL, digest, &size, 0)) {
                    error = GetLastError();
                }
                break;
            }
            if (!CryptHashData(hash, bytes, got, 0)) {
                error = GetLastError();
                break;
            }
        }
        CryptDestroyHash(hash);
    }
    CloseHandle(file);
    return error;
}

static void xp_driver_hashes(void)
{
    static const char *const drivers[] = {
        "rdcuxhci.sys", "rdcuas.sys", "rdcuhlpr.sys", "rdcumsc.sys",
        "usbstor.sys", "usbhub.sys", "disk.sys", "partmgr.sys", "volsnap.sys"
    };
    HCRYPTPROV provider;
    char system[MAX_PATH], path[MAX_PATH + 40], line[128];
    BYTE digest[32];
    unsigned int i, j;
    DWORD count, error;
    char *out;

    count = GetSystemDirectoryA(system, sizeof(system));
    if (!count || count >= sizeof(system)) {
        xp_note("XPLOAD driver_hash system directory unavailable\n");
        return;
    }
    if (!CryptAcquireContextA(&provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        sprintf(line, "XPLOAD driver_hash provider_error=%lu\n", GetLastError());
        xp_note(line);
        return;
    }
    for (i = 0; i < sizeof(drivers) / sizeof(drivers[0]); ++i) {
        sprintf(path, "%s\\drivers\\%s", system, drivers[i]);
        error = xp_hash(provider, path, digest, sizeof(digest));
        if (error) {
            sprintf(line, "XPLOAD driver_hash %s error=%lu\n", drivers[i], error);
        } else {
            out = line + sprintf(line, "XPLOAD driver_hash %s sha256=", drivers[i]);
            for (j = 0; j < sizeof(digest); ++j) {
                out += sprintf(out, "%02x", (unsigned int)digest[j]);
            }
            lstrcpyA(out, "\n");
        }
        xp_note(line);
    }
    CryptReleaseContext(provider, 0);
}

static DWORD xp_budget(DWORD timeout)
{
    DWORD elapsed = GetTickCount() - xp_failed_at;
    return elapsed < timeout ? timeout - elapsed : 0;
}

static void xp_collect_failure(void)
{
    static const unsigned int indices[] = {0, 1};
    HANDLE retries[2], mappings[2], tree, devices;
    char command[192], line[160];
    unsigned int i;
    DWORD wait;

    for (i = 0; i < 2; ++i) {
        if (xp_overlap != NULL) {
            InterlockedExchange(&xp_overlap->retry_active[i], 1);
        }
        retries[i] = CreateThread(NULL, 0, xp_retry_worker, &xp_retries[i], 0, NULL);
        if (retries[i] == NULL) {
            sprintf(line, "XPLOAD retry due_ms=%lu launch_error=%lu\n", xp_retries[i].due, GetLastError());
            xp_note(line);
            if (xp_overlap != NULL) {
                InterlockedExchange(&xp_overlap->retry_active[i], 0);
            }
        }
        mappings[i] = CreateThread(NULL, 0, xp_mapping_worker, (LPVOID)&indices[i], 0, NULL);
        if (mappings[i] == NULL) {
            sprintf(line, "XPLOAD mapping %s launch_error=%lu\n", xp_phases[i], GetLastError());
            xp_note(line);
        }
    }
    sprintf(command, "%s\\PKG\\TOOLS\\RDCUTREE\\RDCUTR32.EXE /report " XP_DIR "XPTREE.TXT", xp_media);
    tree = xp_launch(command, "tree", FALSE, xp_overlap ? &xp_overlap->tree_pid : NULL);
    sprintf(command, "cmd.exe /d /c %s\\XPCAPT.CMD failure", xp_media);
    devices = xp_launch(command, "failure-tools", FALSE, xp_overlap ? &xp_overlap->tools_pid : NULL);
    xp_setupapi();

    for (i = 0; i < 2; ++i) {
        if (retries[i] != NULL) {
            wait = WaitForSingleObject(retries[i], xp_budget(16000));
            if (wait == WAIT_OBJECT_0) {
                sprintf(line, "XPLOAD retry due_ms=%lu elapsed_ms=%lu error=%lu cleanup_error=%lu finished_tick=%lu\n",
                        xp_retries[i].due, xp_retries[i].at, xp_retries[i].error,
                        xp_retries[i].cleanup, xp_retries[i].finished);
            } else {
                sprintf(line, "XPLOAD retry due_ms=%lu incomplete wait=%lu\n", xp_retries[i].due, wait);
            }
            CloseHandle(retries[i]);
            xp_note(line);
        }
        if (mappings[i] != NULL) {
            wait = WaitForSingleObject(mappings[i], xp_budget(16000));
            if (wait == WAIT_OBJECT_0) {
                if (xp_mapped[i]) {
                    xp_log_mapping(xp_drive, xp_phases[i], &xp_failure_mapping[i]);
                }
            } else {
                sprintf(line, "XPLOAD mapping %s incomplete wait=%lu\n", xp_phases[i], wait);
                xp_note(line);
            }
            CloseHandle(mappings[i]);
        }
    }
    xp_wait(devices, "failure-tools", xp_budget(22000));
    xp_wait(tree, "tree", xp_budget(22000));
}

static int xp_capture_main(char **argv)
{
    const char *export_error;

    xp_detached = 1;
    logfile = fopen(XP_RECEIPTS, "w");
    if (logfile == NULL) {
        xp_signal(XP_ERROR);
        return 2;
    }
    if (strcmp(argv[4], "none") != 0) {
        xp_drive = argv[2][0];
        xp_media = argv[3];
        xp_failed_at = strtoul(argv[5], NULL, 10);
        xp_flags = FILE_ATTRIBUTE_NORMAL;
        if (strcmp(argv[4], "nb") == 0) {
            xp_flags |= FILE_FLAG_NO_BUFFERING;
        }
        if (strcmp(argv[6], "-") != 0) {
            lstrcpynA(xp_marker_volume, argv[6], sizeof(xp_marker_volume));
        }
        xp_volume_name = (XP_VOLUME_NAME)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                                        "GetVolumeNameForVolumeMountPointA");
        xp_map_overlap(strtoul(argv[7], NULL, 10), FALSE);
        xp_collect_failure();
    }
    xp_driver_hashes();
    fclose(logfile);
    export_error = xp_export();
    if (export_error != NULL) {
        logfile = fopen(XP_RECEIPTS, "a");
        if (logfile != NULL) {
            xp_note(export_error);
            fclose(logfile);
        }
    }
    xp_signal(export_error ? XP_ERROR : XP_DONE);
    return 0;
}

static void xp_finish(char drive)
{
    xp_signal(XP_LOAD_DONE);
    if (!xp_drive) {
        xp_launch_capture(drive, "none", 0);
    }
    if (xp_child != NULL) {
        CloseHandle(xp_child);
    }
    if (xp_overlap != NULL) {
        UnmapViewOfFile(xp_overlap);
    }
}
