/*
 * ldtestu.exe: the console program of the load test (test code only). It
 * runs on Windows NT 3.1 to 4.0, with no C run time library: its imports are
 * kernel32.dll and advapi32.dll calls that NT 3.1 has.
 *
 *   ldtestu install NAME IMAGEPATH   create the service (kernel driver,
 *                                    demand start), as regini or sc would
 *   ldtestu ioctl                    open \\.\LdTest, send the IOCTL, print
 *                                    the value it returns
 *   ldtestu query NAME               print the service's state
 *   ldtestu start NAME / stop NAME   start or stop it through the service
 *                                    controller, where net is not used
 *   ldtestu remove NAME              delete the service
 *
 * Every step prints one line, "LDTESTU <step> <result>", to the console and
 * appends it to the file named by the environment variable LDTEST_LOG when
 * that is set (a file on the floppy, read back on the host).
 */

#include <windows.h>
#include <winioctl.h>

#define LDTEST_DEVICE_TYPE  0x8000
#define IOCTL_LDTEST_GET    CTL_CODE(LDTEST_DEVICE_TYPE, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)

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

/* One line: "LDTESTU <step> <text> <hex>" and CR LF. */
static void Report(const char *step, const char *text, DWORD value)
{
    char line[200];
    char *p = line;
    const char *s;

    for (s = "LDTESTU "; *s; s++) *p++ = *s;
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

static int DoIoctl(void)
{
    HANDLE h;
    DWORD value = 0, got = 0;

    h = CreateFileA("\\\\.\\LdTest", GENERIC_READ | GENERIC_WRITE, 0, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        Report("open", "failed", GetLastError());
        return 1;
    }
    Report("open", "ok", 0);
    if (!DeviceIoControl(h, IOCTL_LDTEST_GET, NULL, 0, &value, sizeof(value), &got, NULL)) {
        Report("ioctl", "failed", GetLastError());
        CloseHandle(h);
        return 1;
    }
    Report("ioctl-bytes", "returned", got);
    Report("ioctl-value", value == 0x4C445431UL ? "expected" : "unexpected", value);
    CloseHandle(h);
    Report("close", "ok", 0);
    return value == 0x4C445431UL && got == sizeof(value) ? 0 : 1;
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
    if (GetEnvironmentVariableA("LDTEST_LOG", LogName, sizeof(LogName)) >= sizeof(LogName)) {
        LogName[0] = 0;
    }
    argc = Args(cmd, argv, 8);
    if (argc >= 2 && Same(argv[1], "ioctl")) {
        rc = DoIoctl();
    } else if (argc >= 4 && Same(argv[1], "install")) {
        rc = DoService(argv[1], argv[2], argv[3]);
    } else if (argc >= 3) {
        rc = DoService(argv[1], argv[2], NULL);
    } else {
        Out("usage: ldtestu install NAME IMAGEPATH | ioctl | query|start|stop|remove NAME\r\n");
        rc = 2;
    }
    ExitProcess(rc);
}
