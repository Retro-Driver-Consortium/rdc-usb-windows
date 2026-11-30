/*
 * ntsvc.exe: the console program of the first NT image's guest reading
 * (test code only; docs/testing/rdcu-nt-first-image.md). It installs a
 * kernel driver as a service through the service controller and writes the
 * DWORD values the driver reads, as an installer would: NT 3.1 to 4.0 have
 * no INF for a driver of this kind, no sc and, as installed, no regini. It
 * runs on Windows NT 3.1 to 4.0, with no C run time library: its imports
 * are kernel32.dll and advapi32.dll calls that NT 3.1 has. Written after
 * tests/guests/nt/loadtest/ldtestu.c, whose service steps it repeats.
 *
 *   ntsvc install NAME IMAGEPATH    create the service (kernel driver,
 *                                   demand start, error control normal)
 *   ntsvc dword NAME VALUE NUMBER   write VALUE, a REG_DWORD of NUMBER
 *                                   (decimal), under the service's key,
 *                                   HKLM\SYSTEM\CurrentControlSet\Services\NAME,
 *                                   in its Parameters subkey, made if absent
 *   ntsvc start NAME / stop NAME    start or stop it through the service
 *                                   controller
 *   ntsvc query NAME                print the service's state and exit code
 *   ntsvc remove NAME               delete the service
 *   ntsvc config NAME START GROUP IMAGEPATH
 *                                   set the service's start type, load
 *                                   order group ("-" none, "?" for each
 *                                   space) and image path
 *   ntsvc pool                      print the system's nonpaged pool in use,
 *                                   the Memory object's "Pool Nonpaged
 *                                   Bytes" performance counter
 *
 * Every step prints one line, "NTSVC <step> <result> <hex>", to the console
 * and appends it to the file named by the environment variable NTSVC_LOG
 * when that is set (a file on the floppy, read back on the host).
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <windows.h>
#include <winperf.h>

static char LogName[260];

static int Len(const char *s)
{
    int n = 0;
    while (s[n] != 0) {
        n++;
    }
    return n;
}

static int Same(const char *a, const char *b)
{
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void Out(const char *s)
{
    DWORD done;
    HANDLE log;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, Len(s), &done, NULL);
    if (LogName[0] != 0) {
        log = CreateFileA(LogName, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                          FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, NULL);
        if (log != INVALID_HANDLE_VALUE) {
            SetFilePointer(log, 0, NULL, FILE_END);
            WriteFile(log, s, Len(s), &done, NULL);
            FlushFileBuffers(log);
            CloseHandle(log);
        }
    }
}

static char *Hex(char *p, DWORD v)
{
    int i;
    for (i = 7; i >= 0; i--) {
        *p++ = "0123456789ABCDEF"[(v >> (i * 4)) & 15];
    }
    return p;
}

/* One line: "NTSVC <step> <text> <hex>" and CR LF. */
static void Report(const char *step, const char *text, DWORD value)
{
    char line[200];
    char *p = line;
    const char *s;

    for (s = "NTSVC "; *s; s++) *p++ = *s;
    for (s = step; *s && p < line + 60; s++) *p++ = *s;
    *p++ = ' ';
    for (s = text; *s && p < line + 160; s++) *p++ = *s;
    *p++ = ' ';
    p = Hex(p, value);
    *p++ = '\r';
    *p++ = '\n';
    *p = 0;
    Out(line);
}

/* Splits the command line in place; quotes are not handled (none needed). */
static int Args(char *cmd, char **argv, int max)
{
    int argc = 0;
    while (*cmd != 0 && argc < max) {
        while (*cmd == ' ' || *cmd == '\t') cmd++;
        if (*cmd == 0) break;
        argv[argc++] = cmd;
        while (*cmd != 0 && *cmd != ' ' && *cmd != '\t') cmd++;
        if (*cmd != 0) *cmd++ = 0;
    }
    return argc;
}

static int Decimal(const char *s, DWORD *out)
{
    DWORD v = 0;
    if (*s == 0) {
        return 0;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (DWORD)(*s - '0');
        s++;
    }
    *out = v;
    return *s == 0;
}

static int DoDword(const char *name, const char *value, const char *number)
{
    static char path[300];
    const char *s;
    char *p = path;
    HKEY key;
    DWORD v, disp;
    LONG st;

    if (!Decimal(number, &v)) {
        Report("dword", "not-a-number", 0);
        return 1;
    }
    for (s = "SYSTEM\\CurrentControlSet\\Services\\"; *s; s++) *p++ = *s;
    for (s = name; *s && p < path + 200; s++) *p++ = *s;
    for (s = "\\Parameters"; *s; s++) *p++ = *s;
    *p = 0;
    st = RegCreateKeyExA(HKEY_LOCAL_MACHINE, path, 0, NULL, REG_OPTION_NON_VOLATILE,
                         KEY_ALL_ACCESS, NULL, &key, &disp);
    if (st != ERROR_SUCCESS) {
        Report("dword", "RegCreateKeyEx-failed", (DWORD)st);
        return 1;
    }
    st = RegSetValueExA(key, value, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(key);
    if (st != ERROR_SUCCESS) {
        Report("dword", "RegSetValueEx-failed", (DWORD)st);
        return 1;
    }
    Report("dword", value, v);
    return 0;
}

/* "config NAME START GROUP IMAGEPATH": the service's start type (0 boot,
   1 system, 2 automatic, 3 demand), load order group ("-" for none) and
   image path, as an installer writes them, through the service controller
   (NT 3.x's registry editor imports no .reg file). */
static int DoConfig(const char *name, const char *start, const char *group, const char *image)
{
    SC_HANDLE scm, svc;
    DWORD v;
    int rc = 0;

    if (!Decimal(start, &v)) {
        Report("config", "not-a-number", 0);
        return 1;
    }
    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (scm == NULL) {
        Report("config", "OpenSCManager-failed", GetLastError());
        return 1;
    }
    svc = OpenServiceA(scm, name, SERVICE_ALL_ACCESS);
    if (svc == NULL) {
        Report("config", "OpenService-failed", GetLastError());
        CloseServiceHandle(scm);
        return 1;
    }
    {
        /* the command line is split at spaces: a group's space is given as
           a question mark */
        static char g[128];
        int i;
        for (i = 0; group[i] != 0 && i < (int)sizeof(g) - 1; i++) {
            g[i] = group[i] == '?' ? ' ' : group[i];
        }
        g[i] = 0;
        group = g;
    }
    if (ChangeServiceConfigA(svc, SERVICE_NO_CHANGE, v, SERVICE_NO_CHANGE, image,
                             Same(group, "-") ? "" : group, NULL, NULL, NULL, NULL, NULL)) {
        Report("config", "start", v);
    } else {
        Report("config", "failed", GetLastError());
        rc = 1;
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return rc;
}

/* "pool": the system's nonpaged pool in use, in bytes, from the Memory
   object's "Pool Nonpaged Bytes" counter of the performance data
   (HKEY_PERFORMANCE_DATA), the counter Performance Monitor shows; its index
   is read by name from Perflib\009. */
static BYTE PerfBuf[262144];

static int DoPool(void)
{
    static char names[131072];
    HKEY key;
    DWORD type, size = sizeof(names);
    DWORD memIdx = 0, poolIdx = 0;
    const char *p;
    PERF_DATA_BLOCK *db;
    PERF_OBJECT_TYPE *ob;
    PERF_COUNTER_DEFINITION *cd;
    DWORD i;
    LONG st;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Perflib\\009",
                      0, KEY_READ, &key) != ERROR_SUCCESS) {
        Report("pool", "no-perflib", 0);
        return 1;
    }
    st = RegQueryValueExA(key, "Counters", NULL, &type, (BYTE *)names, &size);
    RegCloseKey(key);
    if (st != ERROR_SUCCESS) {
        Report("pool", "no-counter-names", (DWORD)st);
        return 1;
    }
    /* pairs of strings: the index, then the name */
    for (p = names; *p != 0 && p < names + size;) {
        DWORD idx = 0;
        const char *n;
        Decimal(p, &idx);
        while (*p) p++;
        n = ++p;
        while (*p) p++;
        p++;
        if (Same(n, "Memory") && memIdx == 0) memIdx = idx;
        if (Same(n, "Pool Nonpaged Bytes") && poolIdx == 0) poolIdx = idx;
    }
    if (memIdx == 0 || poolIdx == 0) {
        Report("pool", "counter-not-named", 0);
        return 1;
    }
    {
        char q[12];
        char *e = q + sizeof(q) - 1;
        DWORD v = memIdx;
        *e = 0;
        do { *--e = (char)('0' + v % 10); v /= 10; } while (v != 0);
        size = sizeof(PerfBuf);
        st = RegQueryValueExA(HKEY_PERFORMANCE_DATA, e, NULL, &type, PerfBuf, &size);
        RegCloseKey(HKEY_PERFORMANCE_DATA);
    }
    if (st != ERROR_SUCCESS) {
        Report("pool", "no-performance-data", (DWORD)st);
        return 1;
    }
    db = (PERF_DATA_BLOCK *)PerfBuf;
    ob = (PERF_OBJECT_TYPE *)(PerfBuf + db->HeaderLength);
    for (i = 0; i < db->NumObjectTypes; i++) {
        if (ob->ObjectNameTitleIndex == memIdx) {
            DWORD k;
            cd = (PERF_COUNTER_DEFINITION *)((BYTE *)ob + ob->HeaderLength);
            for (k = 0; k < ob->NumCounters; k++) {
                if (cd->CounterNameTitleIndex == poolIdx) {
                    PERF_COUNTER_BLOCK *cb = (PERF_COUNTER_BLOCK *)((BYTE *)ob + ob->DefinitionLength);
                    Report("pool", "nonpaged-bytes", *(DWORD *)((BYTE *)cb + cd->CounterOffset));
                    return 0;
                }
                cd = (PERF_COUNTER_DEFINITION *)((BYTE *)cd + cd->ByteLength);
            }
        }
        ob = (PERF_OBJECT_TYPE *)((BYTE *)ob + ob->TotalByteLength);
    }
    Report("pool", "counter-not-found", 0);
    return 1;
}

static int DoService(const char *op, const char *name, const char *image)
{
    SC_HANDLE scm, svc;
    SERVICE_STATUS st;
    int rc = 0;

    scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (scm == NULL) {
        Report(op, "OpenSCManager-failed", GetLastError());
        return 1;
    }
    if (Same(op, "install")) {
        svc = CreateServiceA(scm, name, name, SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER,
                             SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, image,
                             NULL, NULL, NULL, NULL, NULL);
        if (svc == NULL) {
            Report(op, "failed", GetLastError());
            rc = 1;
        } else {
            Report(op, "ok", 0);
            CloseServiceHandle(svc);
        }
        CloseServiceHandle(scm);
        return rc;
    }
    svc = OpenServiceA(scm, name, SERVICE_ALL_ACCESS);
    if (svc == NULL) {
        Report(op, "OpenService-failed", GetLastError());
        CloseServiceHandle(scm);
        return 1;
    }
    if (Same(op, "start")) {
        if (StartServiceA(svc, 0, NULL)) {
            Report(op, "ok", 0);
        } else {
            Report(op, "failed", GetLastError());
            rc = 1;
        }
    } else if (Same(op, "stop")) {
        if (ControlService(svc, SERVICE_CONTROL_STOP, &st)) {
            Report(op, "ok-state", st.dwCurrentState);
        } else {
            Report(op, "failed", GetLastError());
            rc = 1;
        }
    } else if (Same(op, "query")) {
        if (QueryServiceStatus(svc, &st)) {
            /* 1 stopped, 4 running */
            Report(op, "state", st.dwCurrentState);
            Report(op, "win32-exit-code", st.dwWin32ExitCode);
            Report(op, "controls-accepted", st.dwControlsAccepted);
        } else {
            Report(op, "failed", GetLastError());
            rc = 1;
        }
    } else if (Same(op, "remove")) {
        if (DeleteService(svc)) {
            Report(op, "ok", 0);
        } else {
            Report(op, "failed", GetLastError());
            rc = 1;
        }
    } else {
        Report(op, "unknown-step", 0);
        rc = 1;
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return rc;
}

void __cdecl mainCRTStartup(void)
{
    static char cmd[1024];
    char *argv[8];
    const char *src;
    int argc, i, rc;

    src = GetCommandLineA();
    for (i = 0; src[i] != 0 && i < (int)sizeof(cmd) - 1; i++) {
        cmd[i] = src[i];
    }
    cmd[i] = 0;
    if (GetEnvironmentVariableA("NTSVC_LOG", LogName, sizeof(LogName)) >= sizeof(LogName)) {
        LogName[0] = 0;
    }
    argc = Args(cmd, argv, 8);
    if (argc >= 4 && Same(argv[1], "install")) {
        rc = DoService(argv[1], argv[2], argv[3]);
    } else if (argc >= 5 && Same(argv[1], "dword")) {
        rc = DoDword(argv[2], argv[3], argv[4]);
    } else if (argc >= 6 && Same(argv[1], "config")) {
        rc = DoConfig(argv[2], argv[3], argv[4], argv[5]);
    } else if (argc >= 2 && Same(argv[1], "pool")) {
        rc = DoPool();
    } else if (argc >= 3) {
        rc = DoService(argv[1], argv[2], NULL);
    } else {
        Out("usage: ntsvc install NAME IMAGEPATH | dword NAME VALUE NUMBER | config NAME START GROUP IMAGEPATH | pool | query|start|stop|remove NAME\r\n");
        rc = 2;
    }
    ExitProcess(rc);
}
