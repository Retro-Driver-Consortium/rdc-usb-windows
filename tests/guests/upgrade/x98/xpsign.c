/* Accept the observed XP signing prompt for the pinned upgrade installers. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <stdio.h>
#include <string.h>

struct dialog {
    HWND accept;
    HWND stop;
    int describe;
    int setup;
    DWORD pid;
    int hardware_heading;
    const char *hardware_device;
    char caption[64];
    char accept_text[32];
    char stop_text[32];
    char warning[512];
};

static const char title[] = "Software Installation";
static const char hw_title[] = "Hardware Installation";
static const char hw_heading[] = "The software you are installing for this hardware:";
static const char *const hardware_devices[] = {
    "xHCI98 USB 3 Controller (Red Hat QEMU xHCI)",
    "xHCI98 USB 3 Root Hub",
    "xHCI98 USB Hub",
    "xHCI98 USB Attached SCSI Storage"
};
static const char *const setup_devices[] = {
    "USB 3 Controller (Red Hat QEMU xHCI) (RDC)",
    "USB 3 Controller (RDC)",
    "USB 3 Root Hub (RDC)",
    "USB Hub (RDC)",
    "USB Attached SCSI Storage (RDC)"
};
typedef BOOL (WINAPI *in_job_fn)(HANDLE, HANDLE, PBOOL);

static const char accept_label[] = "Continue Anyway";
static const char stop_label[] = "STOP Installation";
static const char logo[] = "has not passed Windows Logo testing";

static int window_matches(DWORD pid, DWORD expected, const char *kind, const struct dialog *d)
{
    return pid == expected && !strcmp(kind, "#32770") &&
           (!strcmp(d->caption, title) || (!strcmp(d->caption, hw_title) &&
            d->hardware_heading && d->hardware_device));
}

static const char *hardware_device_name(const char *label, int setup)
{
    unsigned i;
    if (setup) {
        for (i = 0; i < sizeof(setup_devices) / sizeof(setup_devices[0]); ++i)
            if (!strcmp(label, setup_devices[i])) return setup_devices[i];
        return NULL;
    }
    for (i = 0; i < sizeof(hardware_devices) / sizeof(hardware_devices[0]); ++i)
        if (!strcmp(label, hardware_devices[i])) return hardware_devices[i];
    return NULL;
}

static int button_matches(const char *caption, const char *expected)
{
    while (*caption && *expected) {
        if (*caption == '&') ++caption;
        if (*caption++ != *expected++) return 0;
    }
    return !*caption && !*expected;
}

static int logo_matches(char *caption)
{
    char *source = caption, *dest = caption;
    while (*source) {
        if (strchr(" \t\r\n", *source)) {
            if (dest != caption && dest[-1] != ' ') *dest++ = ' ';
        } else {
            *dest++ = *source;
        }
        ++source;
    }
    if (dest != caption && dest[-1] == ' ') --dest;
    *dest = 0;
    return strstr(caption, logo) != NULL;
}

static BOOL CALLBACK read_controls(HWND control, LPARAM context)
{
    struct dialog *d = (struct dialog *)context;
    char kind[32], label[512];
    const char *device;
    DWORD length;
    if (!IsWindowVisible(control) || !GetClassNameA(control, kind, sizeof(kind)) ||
        !SendMessageTimeoutA(control, WM_GETTEXT, sizeof(label), (LPARAM)label,
                             SMTO_ABORTIFHUNG, 300, &length) || !length || length >= sizeof(label))
        return TRUE;
    if (d->describe) printf("XP signing control %s: %s\n", kind, label);
    if (!strcmp(kind, "Button") && IsWindowEnabled(control)) {
        if (length < sizeof(d->accept_text) && button_matches(label, accept_label)) {
            d->accept = control;
            strcpy(d->accept_text, label);
        }
        if (length < sizeof(d->stop_text) && button_matches(label, stop_label)) {
            d->stop = control;
            strcpy(d->stop_text, label);
        }
    } else if (!strcmp(kind, "Static") || !strcmp(kind, "SysLink")) {
        if (logo_matches(label)) strcpy(d->warning, label);
        if (!strcmp(label, hw_heading)) d->hardware_heading = 1;
        device = hardware_device_name(label, d->setup);
        if (device) d->hardware_device = device;
    }
    return TRUE;
}

static HWND read_prompt(HWND prompt, DWORD expected_pid, struct dialog *d, HWND *described,
                        HANDLE job, in_job_fn in_job)
{
    char kind[32], caption[64];
    DWORD pid;
    HANDLE owner;
    BOOL member = FALSE;
    if (!prompt || !GetWindowThreadProcessId(prompt, &pid) ||
        !GetClassNameA(prompt, kind, sizeof(kind)) ||
        !GetWindowTextA(prompt, caption, sizeof(caption)) ||
        (strcmp(caption, title) && strcmp(caption, hw_title)))
        return NULL;
    ZeroMemory(d, sizeof(*d));
    strcpy(d->caption, caption);
    d->pid = pid;
    d->setup = job != NULL;
    if (*described != prompt) {
        d->describe = 1;
        *described = prompt;
        printf("XP signing foreground: %s %s, PID %lu, installer PID %lu\n",
               kind, caption, pid, expected_pid);
    }
    EnumChildWindows(prompt, read_controls, (LPARAM)d);
    if (d->describe) fflush(stdout);
    if (pid != expected_pid && job) {
        owner = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (owner) {
            if (!in_job(owner, job, &member)) member = FALSE;
            CloseHandle(owner);
        }
    }
    return window_matches(pid, member ? pid : expected_pid, kind, d) && d->stop &&
           d->warning[0] && GetForegroundWindow() == prompt ? d->accept : NULL;
}

/* XP's software warning has no INF label. Require a new, currently
 * pending staging entry from this Setup invocation in the flushed log. */
static const char *stage_inf(const char *line)
{
    static const char time_shape[] = "[00:00:00.000] ";
    static const char attempt[] = "Stage attempt: \"";
    static const char copy[] = "SetupCopyOEMInf(\"";
    static char inf_name[32];
    const char *end, *base, *suffix;
    size_t length;
    unsigned i;
    for (i = 0; i < sizeof(time_shape) - 1; ++i) {
        if (time_shape[i] == '0') {
            if (line[i] < '0' || line[i] > '9') return NULL;
        } else if (line[i] != time_shape[i]) {
            return NULL;
        }
    }
    line += sizeof(time_shape) - 1;
    if (!strncmp(line, attempt, sizeof(attempt) - 1)) {
        base = line + sizeof(attempt) - 1;
        suffix = "\" from \"";
    } else if (!strncmp(line, copy, sizeof(copy) - 1)) {
        base = line + sizeof(copy) - 1;
        suffix = "\", \"";
    } else {
        return NULL;
    }
    end = strchr(base, '"');
    if (!end || strncmp(end, suffix, strlen(suffix))) return NULL;
    while (end > base && end[-1] != '\\') --end;
    /* Any of this package's own INFs (rdcu*.inf) can stage under a
     * warning: the class set grows between releases (rdcuvdu.inf was the
     * unanswered prompt of the RC4 XP legs). The name must end exactly at
     * the closing quote, so a backup copy never matches. */
    if (_strnicmp(end, "rdcu", 4)) return NULL;
    /* ... staged from one of this package's folders (C:\RDCU, C:\RDCUSB\CLASS). */
    for (suffix = base; suffix + 5 <= end && _strnicmp(suffix, "\\RDCU", 5); ++suffix) {}
    if (suffix + 5 > end) return NULL;
    base = strchr(end, '"');
    length = (size_t)(base - end);
    if (length < 9 || length >= sizeof(inf_name) || _strnicmp(end + length - 4, ".inf", 4))
        return NULL;
    for (i = 0; i < length - 4; ++i) {
        char c = end[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return NULL;
        inf_name[i] = (char)((c >= 'A' && c <= 'Z') ? c + 32 : c);
    }
    strcpy(inf_name + length - 4, ".inf");
    return inf_name;
}

static FILE *open_setup_log(void)
{
    return fopen("C:\\RDCUINST.LOG", "rb");
}

static const char *pending_inf(long baseline, long answered, long *position)
{
    char line[1024], last[1024] = "";
    FILE *file = open_setup_log();
    *position = 0;
    if (!file) return NULL;
    if (fseek(file, baseline, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    while (fgets(line, sizeof(line), file)) {
        if (!strchr(line, '\n')) break;
        if (line[0] != '\r' && line[0] != '\n') {
            strcpy(last, line);
            *position = ftell(file);
        }
    }
    fclose(file);
    return *position > answered ? stage_inf(last) : NULL;
}

/* Replay the native controls read from the RC13 setup-after frames,
 * paired with the last complete Setup log line for each capture. */
static int replay_audio(const char *path)
{
    static const char *const prefix[] = {
        "XP signing control SysLink: ",
        "XP signing control Button: ",
        "XP signing control Button: "
    };
    FILE *file = fopen(path, "r");
    struct dialog d;
    char frame[5][512], kind[32];
    DWORD installer_pid;
    unsigned i;
    const char *subject;
    if (!file) return 1;
    for (i = 0; i < sizeof(frame) / sizeof(frame[0]); ++i) {
        if (!fgets(frame[i], sizeof(frame[i]), file)) break;
        frame[i][strcspn(frame[i], "\r\n")] = 0;
    }
    fclose(file);
    if (i != sizeof(frame) / sizeof(frame[0])) return 1;
    ZeroMemory(&d, sizeof(d));
    if (sscanf(frame[0], "XP signing foreground: %31s %63[^,], PID %lu, installer PID %lu",
               kind, d.caption, &d.pid, &installer_pid) != 4) return 1;
    for (i = 0; i < sizeof(prefix) / sizeof(prefix[0]); ++i)
        if (strncmp(frame[i + 1], prefix[i], strlen(prefix[i]))) return 1;
    subject = stage_inf(frame[4]);
    return !window_matches(d.pid, installer_pid, kind, &d) ||
           window_matches(d.pid, installer_pid + 1, kind, &d) ||
           strcmp(d.caption, title) ||
           !logo_matches(frame[1] + strlen(prefix[0])) ||
           !button_matches(frame[2] + strlen(prefix[1]), accept_label) ||
           !button_matches(frame[3] + strlen(prefix[2]), stop_label) ||
           !subject || strcmp(subject, "rdcuaud.inf");
}

int main(int argc, char **argv)
{
    /* Identical to the x86 NT console branch of the pinned package launcher. */
    char cmd[] = "TOOLS\\XHCIINST\\XHCIINST.EXE /dir nt-x86 /yes /nopause /log C:\\X98INST.LOG";
    char setup_cmd[300];
    char *command = cmd;
    const char *subject;
    HANDLE job = NULL;
    in_job_fn in_job = NULL;
    FILE *log;
    long baseline = 0, answered = 0, position = 0, audio_retry = -1;
    int install = argc == 4 && !strcmp(argv[1], "--setup") && !strcmp(argv[3], "--install");
    int setup = (argc == 3 && !strcmp(argv[1], "--setup")) || install;
    PROCESS_INFORMATION child;
    STARTUPINFOA start;
    struct dialog prompt;
    HWND seen[24], window, button, described = NULL;
    unsigned count = 0, software_clicks = 0, hardware_clicks = 0, *clicks, limit, i;
    DWORD began, result = 124, click_result;
    unsigned sent = 0;
    LRESULT click;
    if (argc == 3 && !strcmp(argv[1], "--selftest"))
        return replay_audio(argv[2]);
    if (argc == 2 && !strcmp(argv[1], "--selftest")) {
        char wrapped[] = "It has not passed Windows Logo\r\n testing.";
        char unrelated[] = "It has passed Windows Logo testing.";
        ZeroMemory(&prompt, sizeof(prompt));
        strcpy(prompt.caption, title);
        if (!window_matches(10, 10, "#32770", &prompt) ||
             window_matches(10, 11, "#32770", &prompt) ||
             window_matches(10, 10, "Button", &prompt)) return 1;
        strcpy(prompt.caption, hw_title);
        if (window_matches(10, 10, "#32770", &prompt)) return 1;
        prompt.hardware_heading = 1;
        if (window_matches(10, 10, "#32770", &prompt)) return 1;
        prompt.hardware_device = hardware_devices[0];
        return !window_matches(10, 10, "#32770", &prompt) ||
            window_matches(10, 11, "#32770", &prompt) ||
            !button_matches("&Continue Anyway", accept_label) ||
            !button_matches("STOP Installation", stop_label) ||
            !button_matches("S&TOP Installation", stop_label) ||
            button_matches("Continue", accept_label) ||
            button_matches("&Continue Anyway", stop_label) ||
            !logo_matches(wrapped) || logo_matches(unrelated) ||
            !hardware_device_name("xHCI98 USB 3 Controller (Red Hat QEMU xHCI)", 0) ||
            !hardware_device_name("xHCI98 USB 3 Root Hub", 0) ||
            !hardware_device_name("xHCI98 USB Hub", 0) ||
            !hardware_device_name("xHCI98 USB Attached SCSI Storage", 0) ||
            hardware_device_name("xHCI98 USB 3 Hub", 0) ||
            hardware_device_name("xHCI98 USB 3 Root Hub (other)", 0) ||
            !hardware_device_name("USB 3 Root Hub (RDC)", 1) ||
            !hardware_device_name("USB 3 Controller (RDC)", 1) ||
            hardware_device_name("USB 3 Controller", 1) ||
            hardware_device_name("xHCI98 USB 3 Root Hub", 1) ||
            !stage_inf("[04:00:32.385] Stage attempt: \"C:\\RDCU\\rdcuas.inf\" from \"C:\\RDCU\"") ||
            stage_inf("[04:00:32.385] Stage attempt: \"C:\\RDCU\\rdcuas.inf.bak\" from \"C:\\RDCU\"") ||
            !stage_inf("[04:00:32.448] SetupCopyOEMInf(\"C:\\RDCU\\rdcuas.inf\", \"C:\\RDCU\", SPOST_PATH, 0)") ||
            stage_inf("[04:00:32.448] Staged rdcuas.inf as oem5.inf.") ||
            stage_inf("[04:00:32.448] SetupCopyOEMInf(\"C:\\RDCU\\rdcuaud.inf.bak\", \"C:\\RDCU\", SPOST_PATH, 0)") ||
            stage_inf("[04:00:32.448] Copied rdcuaud.inf to C:\\RDCU.") ||
            !stage_inf("[08:48:48.062] SetupCopyOEMInf(\"C:\\RDCUSB\\CLASS\\rdcuvdu.inf\", \"C:\\RDCUSB\\CLASS\", SPOST_PATH, 0)") ||
            strcmp(stage_inf("[08:48:48.062] SetupCopyOEMInf(\"C:\\RDCUSB\\CLASS\\RDCUVDU.INF\", \"C:\\RDCUSB\\CLASS\", SPOST_PATH, 0)"), "rdcuvdu.inf") ||
            stage_inf("[08:48:48.062] SetupCopyOEMInf(\"C:\\TEMP\\rdcuvdu.inf\", \"C:\\TEMP\", SPOST_PATH, 0)") ||
            stage_inf("[08:48:48.062] SetupCopyOEMInf(\"C:\\RDCUSB\\CLASS\\other.inf\", \"C:\\RDCUSB\\CLASS\", SPOST_PATH, 0)") ||
            stage_inf("[08:48:48.062] SetupCopyOEMInf(\"C:\\RDCUSB\\CLASS\\rdcu.inf\", \"C:\\RDCUSB\\CLASS\", SPOST_PATH, 0)") ||
            stage_inf("[08:48:48.062] SetupCopyOEMInf(\"C:\\RDCUSB\\CLASS\\rdcu x.inf\", \"C:\\RDCUSB\\CLASS\", SPOST_PATH, 0)");
    }
    if (argc != 1 && !setup) return 125;
    if (setup) {
        if (strlen(argv[2]) != 1 || argv[2][0] < 'A' || argv[2][0] > 'Z')
            return 125;
        sprintf(setup_cmd, "%c:\\PKG\\TOOLS\\RDCUINST\\RDCUWIZ.EXE /unattended%s", argv[2][0],
                install ? "" : " /upgrade");
        command = setup_cmd;
        in_job = (in_job_fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "IsProcessInJob");
        job = CreateJobObjectA(NULL, NULL);
        if (!job || !in_job) return 125;
        log = open_setup_log();
        if (log) {
            if (fseek(log, 0, SEEK_END) == 0) baseline = ftell(log);
            fclose(log);
        }
    }
    ZeroMemory(&start, sizeof(start));
    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    start.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    start.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    if (!CreateProcessA(NULL, command, NULL, NULL, TRUE, setup ? CREATE_SUSPENDED : 0, NULL, NULL, &start, &child)) {
        printf("XP signing companion could not launch installer: %lu\n", GetLastError());
        return 125;
    }
    if (setup && (!AssignProcessToJobObject(job, child.hProcess) ||
                  ResumeThread(child.hThread) == (DWORD)-1)) {
        printf("XP signing companion could not pin Setup process tree: %lu\n", GetLastError());
        TerminateProcess(child.hProcess, 125);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
        CloseHandle(job);
        return 125;
    }
    CloseHandle(child.hThread);
    began = GetTickCount();
    while (GetTickCount() - began < 360000UL) {
        if (WaitForSingleObject(child.hProcess, 500) == WAIT_OBJECT_0) {
            GetExitCodeProcess(child.hProcess, &result);
            break;
        }
        window = GetForegroundWindow();
        for (i = 0; i < count && seen[i] != window; ++i) {}
        if (i < count) continue;
        button = read_prompt(window, child.dwProcessId, &prompt, &described, job, in_job);
        if (!button) continue;
        subject = prompt.hardware_device;
        if (setup && !strcmp(prompt.caption, title)) {
            subject = pending_inf(baseline, answered, &position);
            if (!subject) continue;
        }
        if (!strcmp(prompt.caption, hw_title)) {
            clicks = &hardware_clicks;
            limit = setup ? 12 : 4;
        } else {
            clicks = &software_clicks;
            limit = setup ? 12 : 2;
        }
        if (*clicks == limit) continue;
        if (GetForegroundWindow() != window) continue;
        ++*clicks;
        printf("XP signing prompt after %lu ms, PID %lu, %s\n%s\nButtons: %s, %s\n",
               GetTickCount() - began, prompt.pid, prompt.caption, prompt.warning,
               prompt.accept_text, prompt.stop_text);
        if (subject) printf("XP signing subject: %s\n", subject);
        click = SendMessageTimeoutA(button, BM_CLICK, 0, 0, SMTO_ABORTIFHUNG, 1000, &click_result);
        if (click) ++sent;
        /* Recheck the pinned PID, controls, foreground and pending log entry
         * on the next poll before retrying an unconfirmed audio click. */
        if (!click && subject && !strcmp(subject, "rdcuaud.inf") && audio_retry != position) {
            audio_retry = position;
        } else {
            if (setup && !strcmp(prompt.caption, title)) answered = position;
            seen[count++] = window;
        }
        printf("XP signing click %s\n", click ? "sent" : "unconfirmed");
        fflush(stdout);
        result = 124;
    }
    CloseHandle(child.hProcess);
    if (job) CloseHandle(job);
    printf("XP %s process result %lu (124 means timed out), prompts answered %u\n",
           setup ? "Setup" : "source", result, sent);
    return (int)result;
}
