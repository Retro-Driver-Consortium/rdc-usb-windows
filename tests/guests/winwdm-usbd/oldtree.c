/* Guest runner for record 0065. No runtime imports: NT 3.1 has no later
 * runtime bindings. The host retains each phase and closes the window.
 * Every output belongs to the disposable floppy and system overlay.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static HANDLE exits;
static DWORD child;
static HANDLE captions;
static char devices[65536];
static int ioerr;       /* writes or flushes that failed */
static int records;     /* exit records written */

static void clear(void *p, unsigned int n)
{
    volatile BYTE *b = (volatile BYTE *)p;
    while (n--) *b++ = 0;
}

/* Every write is counted: a short write, a failed write or a failed flush
 * puts the run in the error state the DONE marker reports. */
static BOOL putn(HANDLE h, const void *s, DWORD len)
{
    DWORD n = 0;
    BOOL ok = WriteFile(h, s, len, &n, NULL) && n == len &&
              FlushFileBuffers(h);
    if (!ok) ++ioerr;
    return ok;
}

static BOOL put(HANDLE h, const char *s)
{
    return putn(h, s, lstrlenA(s));
}

static HANDLE file(const char *name)
{
    return CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}

static void phase(const char *name)
{
    HANDLE h = file("A:\\PHASE.TXT");
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    put(h, name);
    CloseHandle(h);
}

static int wide;        /* NT: captions as UTF-16LE; Windows 95: ANSI */

/* One record per window text: "T|dddd|text" CR LF for a top-level window of
 * the Tree, "C|dddd|text" CR LF for a control inside one, "M|0000|" for a
 * marker, dddd the text's length in characters (four decimal digits). The
 * host reads the text by that length, so a control's text with line ends or
 * a "T|" in it cannot make a record of its own, and can tell the main
 * window's title from a control's text. On NT the file is UTF-16LE after a
 * byte order mark (the wide message returns the same text on every NT
 * version); Windows 95 has no wide message, so there it is ANSI. */
static void caption_record(int kind, const void *text, int len)
{
    char head[16];
    WCHAR wh[16];
    int i, n;
    wsprintfA(head, "%c|%04d|", kind, len);
    n = lstrlenA(head);
    if (wide) {
        for (i = 0; i <= n; i++) wh[i] = (WCHAR)(unsigned char)head[i];
        putn(captions, wh, n * 2);
        if (len) putn(captions, text, len * 2);
        putn(captions, L"\r\n", 4);
    } else {
        putn(captions, head, n);
        if (len) putn(captions, text, len);
        putn(captions, "\r\n", 2);
    }
}

static void caption_line(HWND w, int top)
{
    WCHAR s[256];
    char a[256];
    DWORD got = 0;
    clear(s, sizeof(s));
    clear(a, sizeof(a));
    if (!captions) return;
    /* GetWindowText cannot read another process's control text. */
    if (wide) {
        if (SendMessageTimeoutW(w, WM_GETTEXT, 255, (LPARAM)s,
                                SMTO_ABORTIFHUNG, 2000, &got) && got && got < 256)
            caption_record(top ? 'T' : 'C', s, (int)got);
    } else if (SendMessageTimeoutA(w, WM_GETTEXT, 255, (LPARAM)a,
                                   SMTO_ABORTIFHUNG, 2000, &got) && got && got < 256) {
        caption_record(top ? 'T' : 'C', a, (int)got);
    }
}

static BOOL CALLBACK control(HWND w, LPARAM unused)
{
    (void)unused;
    caption_line(w, 0);
    return TRUE;
}

static BOOL CALLBACK window(HWND w, LPARAM unused)
{
    DWORD pid;
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    if (pid == child) {
        caption_line(w, 1);
        EnumChildWindows(w, control, 0);
    }
    return TRUE;
}

static BOOL CALLBACK close_hidden(HWND w, LPARAM unused)
{
    DWORD pid;
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    /* Alt+F4 closes the visible window; on a taskbar shell the icon keeps
     * the process alive. Close its hidden owner only after that reading.
     */
    if (pid == child && !IsWindowVisible(w)) PostMessageA(w, WM_CLOSE, 0, 0);
    return TRUE;
}

/* gui 0: a one-shot mode; 1: the window, its captions in OUTPUT; 2: a mode
 * that shows message boxes (/eject): its text stays in OUTPUT and the boxes'
 * captions go to CAP (a file of caption records, read at 5 s and again after
 * 55 s while the Tree is still there). */
static DWORD run(const char *step, const char *args, const char *output, int gui, const char *cap)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    HANDLE h, ch = NULL;
    DWORD code;
    int interactive = gui || step[0] == 'e';
    char cmd[2048], line[80];
    clear(&si, sizeof(si));
    clear(&pi, sizeof(pi));
    clear(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    h = CreateFileA(output, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; h = NULL; }
    if (gui == 1 && wide && h) putn(h, "\xff\xfe", 2);
    if (gui == 2 && cap) {
        ch = CreateFileA(cap, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (ch == INVALID_HANDLE_VALUE) { ++ioerr; ch = NULL; }
        else if (wide) putn(ch, "\xff\xfe", 2);
    }
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = h;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    wsprintfA(cmd, "C:\\RDCUTR32.EXE %s", args);
    wsprintfA(line, "launch-%s", step);
    phase(interactive ? line : step);
    /* Leave every phase visible to the host's conservative polling. */
    Sleep(10000);
    code = 0xffffffff;
    if (CreateProcessA(NULL, cmd, NULL, NULL, TRUE, 0, NULL, "C:\\", &si, &pi)) {
        child = pi.dwProcessId;
        if (interactive) phase(step);
        if (gui == 2) {
            /* the confirmation box at 5 s; the host presses Enter at 40 s
             * and again while the Tree is still there; what is on the screen
             * at 55 s is read again */
            Sleep(5000);
            captions = ch;
            if (captions) EnumWindows(window, 0);
            if (WaitForSingleObject(pi.hProcess, 50000) == WAIT_TIMEOUT && captions) {
                caption_record('M', NULL, 0);
                EnumWindows(window, 0);
            }
            captions = NULL;
        } else if (gui) {
            Sleep(5000);
            captions = h;
            EnumWindows(window, 0);
            if (WaitForSingleObject(pi.hProcess, 65000) == WAIT_TIMEOUT)
                EnumWindows(close_hidden, 0);
        }
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (h) CloseHandle(h);
    if (ch) CloseHandle(ch);
    wsprintfA(line, "%s %ld\r\n", step, code);
    if (put(exits, line)) ++records;
    Sleep(10000);
    return code;
}

static int prefix(const char *s, const char *part)
{
    while (*part) {
        if (*s++ != *part++) return 0;
    }
    return 1;
}

static char *find(char *s, const char *part)
{
    while (*s) {
        if (prefix(s, part)) return s;
        ++s;
    }
    return NULL;
}

/* The id of the first entry of LIST that is this rig's stick (VID_46F4&PID_0001)
 * and that the Tree's own entry offers ("can be stopped now"). The host
 * independently parses the saved list and checks the chosen id. Writes it to
 * IDFILE and gives the /eject arguments in ARG; 1, else 0. */
static int pick_stick(const char *list, const char *idfile, char *arg)
{
    HANDLE h;
    DWORD n;
    char *p, *end, *id, *stop;
    h = CreateFileA(list, GENERIC_READ, FILE_SHARE_READ,
                    NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(h, devices, sizeof(devices) - 1, &n, NULL)) n = 0;
    CloseHandle(h);
    devices[n] = 0;
    p = devices;
    while ((p = find(p, "    id=")) != NULL) {
        id = p + 7;
        end = find(id, "\r\n");
        if (!end) return 0;
        *end = 0;
        stop = end + 2;
        if (find(id, "VID_46F4&PID_0001") &&
            prefix(stop, "    can be stopped now\r\n") &&
            lstrlenA(id) < 1000 && !find(id, "\"")) {
            h = file(idfile);
            put(h, id);
            CloseHandle(h);
            wsprintfA(arg, "/eject \"id=%s\"", id);
            return 1;
        }
        p = stop;
    }
    return 0;
}

/* Windows 95: the removal of this rig's stick and the list after it. */
static void eject_stick(void)
{
    char arg[1600];
    if (pick_stick("A:\\DEVICES.TXT", "A:\\EJECT.ID", arg)) {
        run("eject", arg, "A:\\EJECT.TXT", 0, NULL);
        run("after", "/devices", "A:\\AFTER.TXT", 0, NULL);
    }
}

/* The entries of the list in LIST whose id is this rig's stick's make;
 * -1 when the list cannot be read. */
static int count_sticks(const char *list)
{
    HANDLE h;
    DWORD n = 0;
    char *p;
    int count = 0;
    h = CreateFileA(list, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!ReadFile(h, devices, sizeof(devices) - 1, &n, NULL)) n = 0;
    CloseHandle(h);
    devices[n] = 0;
    for (p = devices; (p = find(p, "id=USB\\VID_46F4&PID_0001\\")) != NULL; ++p) ++count;
    return count;
}

/* Probes of drive letters make no system box for a drive that cannot be
 * read (NT 3.51 raised one for the unformatted stick and the run waited on
 * it); the mode is set around the probes only, so the Tree keeps its own. */
static UINT quiet(void)
{
    return SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
}

/* The stick's drive letter: the first of D: to H: whose root holds the
 * stick's STICK.TAG (the harness writes it on the image); 0 if none. */
static char stick_letter(void)
{
    char name[] = "D:\\STICK.TAG";
    UINT mode = quiet();
    for (; name[0] <= 'H'; ++name[0]) {
        if (GetFileAttributesA(name) != 0xFFFFFFFF) break;
    }
    SetErrorMode(mode);
    return name[0] <= 'H' ? name[0] : 0;
}

static int has_tag(char letter)
{
    char name[] = "?:\\STICK.TAG";
    UINT mode = quiet();
    int has;
    name[0] = letter;
    has = letter && GetFileAttributesA(name) != 0xFFFFFFFF;
    SetErrorMode(mode);
    return has;
}

static void put_file(const char *name, const char *line)
{
    HANDLE h = file(name);
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    put(h, line);
    CloseHandle(h);
}

/* The stick plugged in again after its removal (record 0246): PHASE.TXT
 * "unplug" asks the host to take the stick out of the machine and put it
 * back, adding the file REPLUG.TAG (a line with the run's own nonce) to the
 * stick while it is out. The runner looks for that file on D: to H: every
 * 5 s for up to 240 s, writes what it found to REPLUGF.TXT ("TAG <letter>:
 * <first line>" or "TAG none") and lists the devices again. The file exists
 * only on the stick put back; the host's own record says when it was out
 * and back, and the checks compare the nonce. */
static void replug(void)
{
    char name[] = "D:\\REPLUG.TAG", text[64], line[96];
    HANDLE h;
    DWORD n;
    UINT mode;
    int i, found = 0;
    phase("unplug");
    for (i = 0; i < 48 && !found; i++) {
        Sleep(5000);
        mode = quiet();
        for (name[0] = 'D'; name[0] <= 'H'; ++name[0]) {
            h = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            NULL, OPEN_EXISTING, 0, NULL);
            if (h == INVALID_HANDLE_VALUE) continue;
            clear(text, sizeof(text));
            n = 0;
            found = ReadFile(h, text, sizeof(text) - 1, &n, NULL) && n;
            CloseHandle(h);
            if (found) break;
        }
        SetErrorMode(mode);
    }
    if (found) {
        for (n = 0; text[n] && text[n] != '\r' && text[n] != '\n'; ++n) {}
        text[n] = 0;
        wsprintfA(line, "TAG %c: %s\r\n", name[0], text);
    } else {
        wsprintfA(line, "TAG none\r\n");
    }
    put_file("A:\\REPLUGF.TXT", line);
    run("replug", "/devices", "A:\\REPLUG.TXT", 0, NULL);
}

/* NT with a hosted disk class driver (the "disk" argument): the first two
 * physical drives opened (disk handles: they do not hold a volume) and a
 * file created on the stick's volume (the letter whose root holds
 * STICK.TAG), written, flushed and held open with no sharing: the only
 * handle on the volume. The removal is asked while it is open (a driver
 * refuses it; the boxes the Tree shows are read at 5 s and at 55 s), the
 * list after it, then the file read back through its handle and the tag
 * looked for by name (HOLD.TXT) before the file is closed and deleted. Then
 * the removal
 * with nothing open, the list after it, whether the stick's volume is gone
 * (GONE.TXT), the second report, and only after a removal that ended 0 with
 * the volume gone, the stick plugged in again and read. A stick the list
 * does not offer is not ejected; the checks read what was done.
 * With a write-protected stick (the "ro" argument) nothing can be written
 * to it: the write is tried and its error kept (WPROT in HANDLES.TXT), and
 * the file held is the stick's own STICK.TAG, opened for reading with no
 * sharing. */
static int ro;
static void disk_steps(void)
{
    static const char payload[] = "rdc nteject hold\r\n", tag[] = "rdc nteject stick\r\n";
    HANDLE d1, d2, vf = INVALID_HANDLE_VALUE;
    char arg[1600], line[160], got[32], hold[] = "?:\\VETOHOLD.TMP", tagname[] = "?:\\STICK.TAG", letter;
    const char *want = ro ? tag : payload;
    DWORD e1 = 0, e2 = 0, e5 = 0, e6 = 0, n = 0, code, after;
    UINT mode;
    int gone, vetoed;
    d1 = CreateFileA("\\\\.\\PhysicalDrive1", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                     NULL, OPEN_EXISTING, 0, NULL);
    if (d1 == INVALID_HANDLE_VALUE) e1 = GetLastError();
    d2 = CreateFileA("\\\\.\\PhysicalDrive2", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                     NULL, OPEN_EXISTING, 0, NULL);
    if (d2 == INVALID_HANDLE_VALUE) e2 = GetLastError();
    letter = stick_letter();
    if (!letter) {
        e5 = ERROR_FILE_NOT_FOUND;
    } else {
        hold[0] = letter;
        tagname[0] = letter;
        mode = quiet();
        vf = CreateFileA(hold, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (ro) {
            /* the write must fail; a file made anyway is removed and WPROT 0 fails the run */
            if (vf == INVALID_HANDLE_VALUE) {
                e6 = GetLastError();
            } else {
                CloseHandle(vf);
                DeleteFileA(hold);
            }
            vf = CreateFileA(tagname, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (vf == INVALID_HANDLE_VALUE) e5 = GetLastError();
        } else if (vf == INVALID_HANDLE_VALUE) {
            e5 = GetLastError();
        } else if (!WriteFile(vf, payload, sizeof(payload) - 1, &n, NULL) ||
                   n != sizeof(payload) - 1 || !FlushFileBuffers(vf)) {
            e5 = GetLastError();
            if (e5 == 0) e5 = ERROR_WRITE_FAULT;
        }
        SetErrorMode(mode);
    }
    wsprintfA(line, "PhysicalDrive1 %lu\r\nPhysicalDrive2 %lu\r\nSTICK %c:\r\nEFILE %lu\r\n",
              e1, e2, letter ? letter : '-', e5);
    if (ro) wsprintfA(line + lstrlenA(line), "WPROT %lu\r\n", e6);
    put_file("A:\\HANDLES.TXT", line);
    /* two sticks of one make (the identical-devices reading): no removal is
     * asked, as the runner cannot tell which entry holds the file */
    if (count_sticks("A:\\DEVICES.TXT") > 1) {
        if (d1 != INVALID_HANDLE_VALUE) CloseHandle(d1);
        if (d2 != INVALID_HANDLE_VALUE) CloseHandle(d2);
        if (vf != INVALID_HANDLE_VALUE) CloseHandle(vf);
        run("report2", "/report A:\\REPORT2.TXT", "A:\\REPLOG2.TXT", 0, NULL);
        return;
    }
    vetoed = pick_stick("A:\\DEVICES.TXT", "A:\\VETO.ID", arg);
    if (vetoed) {
        run("eject-veto", arg, "A:\\VETO.TXT", 2, "A:\\VETOCAP.TXT");
        run("devices2", "/devices", "A:\\VETODEV.TXT", 0, NULL);
    }
    if (d1 != INVALID_HANDLE_VALUE) CloseHandle(d1);
    if (d2 != INVALID_HANDLE_VALUE) CloseHandle(d2);
    if (vf != INVALID_HANDLE_VALUE && !vetoed) {
        CloseHandle(vf);
        mode = quiet();
        if (!ro) DeleteFileA(hold);
        SetErrorMode(mode);
    }
    if (vf != INVALID_HANDLE_VALUE && vetoed) {
        /* the held file read back through its own handle, after the refusal */
        clear(got, sizeof(got));
        n = 0;
        mode = quiet();
        if (SetFilePointer(vf, 0, NULL, FILE_BEGIN) != 0 ||
            !ReadFile(vf, got, sizeof(got) - 1, &n, NULL)) n = 0;
        SetErrorMode(mode);
        wsprintfA(line, "HOLD %c: %s %s\r\n", letter,
                  n == (DWORD)lstrlenA(want) && prefix(got, want) ? "same" : "differs",
                  has_tag(letter) ? "tag" : "notag");
        put_file("A:\\HOLD.TXT", line);
        CloseHandle(vf);
        mode = quiet();
        if (!ro) DeleteFileA(hold);
        SetErrorMode(mode);
    }
    /* the removal follows the list after the refusal (or the removal) */
    if (pick_stick("A:\\VETODEV.TXT", "A:\\EJECT.ID", arg)) {
        code = run("eject", arg, "A:\\EJECT.TXT", 2, "A:\\EJCAP.TXT");
        after = run("after", "/devices", "A:\\AFTER.TXT", 0, NULL);
        /* gone: the list after it ended 0 and names no stick of this make, and
         * the stick's tag is no longer read from its letter */
        gone = letter && !has_tag(letter) && after == 0 && count_sticks("A:\\AFTER.TXT") == 0;
        wsprintfA(line, "GONE %c: %s\r\n", letter ? letter : '-', gone ? "yes" : "no");
        put_file("A:\\GONE.TXT", line);
        run("report2", "/report A:\\REPORT2.TXT", "A:\\REPLOG2.TXT", 0, NULL);
        if (code == 0 && gone) replug();
        return;
    }
    run("report2", "/report A:\\REPORT2.TXT", "A:\\REPLOG2.TXT", 0, NULL);
}

/* Design record 0255: one value as the registry holds it, " Name=t:v"
 * (t the type, v the four bytes as a number, or "lenN" for another
 * length), " Name=t:big" for one longer than the buffer, " Name=-" where it
 * is absent (ERROR_FILE_NOT_FOUND alone), " Name=errN" for a failed read. */
static void reg_value(HANDLE h, HKEY k, const char *name)
{
    BYTE data[16];
    DWORD type = 0, n = sizeof(data);
    char line[96];
    LONG r;
    clear(data, sizeof(data));
    r = RegQueryValueExA(k, name, NULL, &type, data, &n);
    if (r == ERROR_MORE_DATA) {
        wsprintfA(line, " %s=%lu:big", name, type);
    } else if (r == ERROR_FILE_NOT_FOUND) {
        wsprintfA(line, " %s=-", name);
    } else if (r != ERROR_SUCCESS) {
        wsprintfA(line, " %s=err%ld", name, r);
    } else if (n == 4 && (type == REG_DWORD || type == REG_BINARY)) {
        wsprintfA(line, " %s=%lu:%lu", name, type,
                  (DWORD)data[0] | ((DWORD)data[1] << 8) |
                  ((DWORD)data[2] << 16) | ((DWORD)data[3] << 24));
    } else {
        wsprintfA(line, " %s=%lu:len%lu", name, type, n);
    }
    put(h, line);
}

/* Design record 0255: known machine-wide values, the INF's, put in
 * Services\\RdcUsb before the first reading, so that each reading shows
 * the machine-wide key read whole and unchanged, and that a machine-wide
 * value does not stop the controllers' own from being set. "SEED 0" or the
 * failing step to REG0.TXT. */
static void reg_seed(void)
{
    HANDLE h = file("A:\\REG0.TXT");
    HKEY k;
    DWORD one = 1, zero = 0, disp = 0;
    LONG r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\RdcUsb",
                             0, NULL, 0, KEY_SET_VALUE, NULL, &k, &disp);
    if (r == ERROR_SUCCESS) {
        r = RegSetValueExA(k, "RdcUsbVendorConfig", 0, REG_DWORD, (const BYTE *)&one, 4);
        if (r == ERROR_SUCCESS)
            r = RegSetValueExA(k, "RdcUsbForceBulkOnly", 0, REG_DWORD, (const BYTE *)&zero, 4);
        RegCloseKey(k);
    }
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    put(h, r == ERROR_SUCCESS ? "SEED 0\r\n" : "SEED failed\r\n");
    CloseHandle(h);
}

/* Design record 0255: the fallback phase. RdcUsbVendorConfig deleted from
 * every PCI controller's rdcuehci driver key of the USB class (pci_key;
 * the root hubs' keys are left as they are) and set machine-wide to 0,
 * not the absent default 1, so that the list must show the machine-wide
 * number; "FALLBACK 0" or the failing step to REGF.TXT. */
/* 1 where some PCI device in Enum\PCI names USB class key SUB ("USB\SUB")
 * as its Driver: a controller's key, not a root hub's. */
static int pci_key(const char *sub)
{
    HKEY pci, dev, inst;
    char dn[160], in[160], got[80], want[80];
    DWORD i, j, n;
    int found = 0;
    wsprintfA(want, "USB\\%s", sub);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Enum\\PCI", 0, KEY_READ, &pci) != ERROR_SUCCESS) return 0;
    for (i = 0; !found && RegEnumKeyA(pci, i, dn, sizeof(dn)) == ERROR_SUCCESS; i++) {
        if (RegOpenKeyExA(pci, dn, 0, KEY_READ, &dev) != ERROR_SUCCESS) continue;
        for (j = 0; !found && RegEnumKeyA(dev, j, in, sizeof(in)) == ERROR_SUCCESS; j++) {
            if (RegOpenKeyExA(dev, in, 0, KEY_READ, &inst) != ERROR_SUCCESS) continue;
            clear(got, sizeof(got));
            n = sizeof(got) - 1;
            RegQueryValueExA(inst, "Driver", NULL, NULL, (BYTE *)got, &n);
            RegCloseKey(inst);
            if (lstrcmpiA(got, want) == 0) found = 1;
        }
        RegCloseKey(dev);
    }
    RegCloseKey(pci);
    return found;
}

static void reg_fallback(void)
{
    HANDLE h = file("A:\\REGF.TXT");
    HKEY cls = NULL, k;
    char sub[64], drv[64], line[96];
    DWORD i, n, zero = 0;
    LONG r, bad = 0;
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\Class\\USB",
                      0, KEY_READ, &cls);
    if (r != ERROR_SUCCESS) { bad = r; cls = NULL; }
    for (i = 0; !bad && (r = RegEnumKeyA(cls, i, sub, sizeof(sub))) == ERROR_SUCCESS; i++) {
        if ((r = RegOpenKeyExA(cls, sub, 0, KEY_READ | KEY_SET_VALUE, &k)) != ERROR_SUCCESS) {
            bad = r;
            break;
        }
        clear(drv, sizeof(drv));
        n = sizeof(drv) - 1;
        RegQueryValueExA(k, "NTMPDriver", NULL, NULL, (BYTE *)drv, &n);
        /* the controllers' keys alone; a root hub's is left as it is */
        if (lstrcmpiA(drv, "rdcuehci.sys") == 0 && pci_key(sub)) {
            r = RegDeleteValueA(k, "RdcUsbVendorConfig");
            if (r != ERROR_SUCCESS && r != ERROR_FILE_NOT_FOUND) bad = r;
        }
        RegCloseKey(k);
    }
    if (!bad && r != ERROR_NO_MORE_ITEMS) bad = r;
    if (cls) RegCloseKey(cls);
    if (!bad) {
        r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\RdcUsb",
                            0, NULL, 0, KEY_SET_VALUE, NULL, &k, &n);
        if (r == ERROR_SUCCESS) {
            r = RegSetValueExA(k, "RdcUsbVendorConfig", 0, REG_DWORD, (const BYTE *)&zero, 4);
            RegCloseKey(k);
        }
        if (r != ERROR_SUCCESS) bad = r;
    }
    if (bad) wsprintfA(line, "FALLBACK failed %ld\r\n", bad);
    else lstrcpyA(line, "FALLBACK 0\r\n");
    put(h, line);
    CloseHandle(h);
}

/* Design record 0255 on Windows 95: the two values the run sets, read
 * from the registry apart from the Tree: in each driver key of the USB
 * class whose NTMPDriver is rdcuehci.sys ("key NNNN desc=<DriverDesc>"),
 * and machine-wide ("machine"); "end" last. */
static void reg_dump(const char *name)
{
    static const char *const vals[] = { "RdcUsbVendorConfig", "RdcUsbForceBulkOnly" };
    HANDLE h = file(name);
    HKEY cls, k;
    char sub[64], drv[64], desc[128], line[256];
    DWORD i, n, j;
    LONG r;
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\Class\\USB",
                      0, KEY_READ, &cls);
    if (r != ERROR_SUCCESS) {
        wsprintfA(line, "error open class %ld\r\n", r);
        put(h, line);
    } else {
        /* every subkey read, the walk's end ERROR_NO_MORE_ITEMS alone: any
         * other outcome is written as an error, which the judge fails */
        for (i = 0; (r = RegEnumKeyA(cls, i, sub, sizeof(sub))) == ERROR_SUCCESS; i++) {
            if ((r = RegOpenKeyExA(cls, sub, 0, KEY_READ, &k)) != ERROR_SUCCESS) {
                wsprintfA(line, "error open %s %ld\r\n", sub, r);
                put(h, line);
                continue;
            }
            clear(drv, sizeof(drv));
            clear(desc, sizeof(desc));
            n = sizeof(drv) - 1;
            RegQueryValueExA(k, "NTMPDriver", NULL, NULL, (BYTE *)drv, &n);
            n = sizeof(desc) - 1;
            RegQueryValueExA(k, "DriverDesc", NULL, NULL, (BYTE *)desc, &n);
            if (lstrcmpiA(drv, "rdcuehci.sys") == 0) {
                wsprintfA(line, "key %s desc=%s;", sub, desc);
                put(h, line);
                for (j = 0; j < 2; j++) reg_value(h, k, vals[j]);
                put(h, "\r\n");
            }
            RegCloseKey(k);
        }
        if (r != ERROR_NO_MORE_ITEMS) {
            wsprintfA(line, "error enum %lu %ld\r\n", i, r);
            put(h, line);
        }
        RegCloseKey(cls);
    }
    put(h, "machine;");
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\RdcUsb",
                      0, KEY_READ, &k) == ERROR_SUCCESS) {
        for (j = 0; j < 2; j++) reg_value(h, k, vals[j]);
        RegCloseKey(k);
    } else {
        put(h, " nokey");
    }
    put(h, "\r\nend\r\n");
    CloseHandle(h);
}

/* Design record 0255: the controller a scoped /set names, and the map the
 * host checks every registry reading against. Each PCI device in
 * Enum\PCI whose Driver value ("USB\NNNN") names a driver key of the USB
 * class whose NTMPDriver is rdcuehci.sys: "map <NNNN> <instance id>" to
 * ON.TXT; the first of them is the one the scoped write names, its id to
 * id and "on <NNNN> <id>" last; "on failed <error>" where none is found
 * (id empty). A root hub's key is never taken: its device is not under
 * Enum\PCI. */
static void pick_on(char *id)
{
    HANDLE h = file("A:\\ON.TXT");
    HKEY pci = NULL, dev, inst, k;
    char dn[160], in[160], got[80], first[80], path[128], drv[64], line[600];
    DWORD i, j, n;
    LONG r;
    id[0] = '\0';
    first[0] = '\0';
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Enum\\PCI", 0, KEY_READ, &pci);
    for (i = 0; r == ERROR_SUCCESS &&
                RegEnumKeyA(pci, i, dn, sizeof(dn)) == ERROR_SUCCESS; i++) {
        if (RegOpenKeyExA(pci, dn, 0, KEY_READ, &dev) != ERROR_SUCCESS) continue;
        for (j = 0; RegEnumKeyA(dev, j, in, sizeof(in)) == ERROR_SUCCESS; j++) {
            if (RegOpenKeyExA(dev, in, 0, KEY_READ, &inst) != ERROR_SUCCESS) continue;
            clear(got, sizeof(got));
            n = sizeof(got) - 1;
            RegQueryValueExA(inst, "Driver", NULL, NULL, (BYTE *)got, &n);
            RegCloseKey(inst);
            if (lstrlenA(got) != 8 || !prefix(got, "USB\\")) continue;
            wsprintfA(path, "System\\CurrentControlSet\\Services\\Class\\%s", got);
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
            clear(drv, sizeof(drv));
            n = sizeof(drv) - 1;
            RegQueryValueExA(k, "NTMPDriver", NULL, NULL, (BYTE *)drv, &n);
            RegCloseKey(k);
            if (lstrcmpiA(drv, "rdcuehci.sys") != 0) continue;
            wsprintfA(line, "map %s PCI\\%s\\%s\r\n", got + 4, dn, in);
            put(h, line);
            if (!id[0]) {
                wsprintfA(id, "PCI\\%s\\%s", dn, in);
                lstrcpyA(first, got + 4);
            }
        }
        RegCloseKey(dev);
    }
    if (pci) RegCloseKey(pci);
    if (id[0]) wsprintfA(line, "on %s %s\r\n", first, id);
    else wsprintfA(line, "on failed %ld\r\n", r);
    put(h, line);
    CloseHandle(h);
}

/* The medium's file NAME holds exactly WANT (read back after the writes). */
static int verify(const char *name, const char *want)
{
    HANDLE h;
    char buf[64];
    DWORD n = 0;
    int ok;
    h = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    clear(buf, sizeof(buf));
    ok = ReadFile(h, buf, sizeof(buf) - 1, &n, NULL) &&
         n == (DWORD)lstrlenA(want) && prefix(buf, want);
    CloseHandle(h);
    return ok;
}

void __cdecl entry(void)
{
    char *cmd = GetCommandLineA();
    int old = find(cmd, "nt31") != NULL || find(cmd, "nt35-report") != NULL;
    int nt = find(cmd, "nt") != NULL;
    int disk = find(cmd, " disk") != NULL;
    HANDLE h;
    char line[40];
    char onid[400], onargs[512];
    int had;
    wide = nt;
    ro = disk && find(cmd, " disk ro") != NULL;
    /* On NT, RUN.CMD has verified a fresh copy on C: and taken the Tree off
     * the full medium. The medium's copy only exists on the Windows 95 leg:
     * copy it and stop if that fails (an old C: copy is not the Tree under
     * test), then free the space for the reports.
     */
    if (GetFileAttributesA("A:\\RDCUTR32.EXE") != 0xFFFFFFFF) {
        if (!CopyFileA("A:\\RDCUTR32.EXE", "C:\\RDCUTR32.EXE", FALSE)) ExitProcess(2);
        DeleteFileA("A:\\RDCUTR32.EXE");
    } else if (!nt || GetFileAttributesA("C:\\RDCUTR32.EXE") == 0xFFFFFFFF) {
        ExitProcess(2);
    }
    exits = file("A:\\EXITS.TXT");
    if (exits == INVALID_HANDLE_VALUE) ExitProcess(3);
    run("report", "/report A:\\REPORT.TXT", "A:\\REPLOG.TXT", 0, NULL);
    if (!old || disk) {
        run("devices", "/devices", "A:\\DEVICES.TXT", 0, NULL);
        run("settings", "/set /show", "A:\\SETTINGS.TXT", 0, NULL);
        if (!nt && !disk) {
            /* Design record 0255: on Windows 95 the Settings' rdcuehci
             * tab, two values set in the controllers' driver keys (each
             * read at a controller's next start), listed again, then put
             * back as the INF wrote them. */
            reg_seed();
            reg_dump("A:\\REG1.TXT");
            run("setehci", "/set RdcUsbVendorConfig=0 RdcUsbForceBulkOnly=1",
                "A:\\SETEHCI.TXT", 0, NULL);
            run("settings2", "/set /show", "A:\\TSET2.TXT", 0, NULL);
            reg_dump("A:\\REG2.TXT");
            run("setback", "/set RdcUsbVendorConfig=1 RdcUsbForceBulkOnly=0",
                "A:\\SETBACK.TXT", 0, NULL);
            run("settings3", "/set /show", "A:\\TSET3.TXT", 0, NULL);
            reg_dump("A:\\REG3.TXT");
            /* the fallback: a controller key with no number shows the
             * machine-wide one, and setting that same number writes it to
             * each controller's key */
            reg_fallback();
            reg_dump("A:\\REG4.TXT");
            run("settings4", "/set /show", "A:\\TSET4.TXT", 0, NULL);
            run("setfb", "/set RdcUsbVendorConfig=0", "A:\\SETFB.TXT", 0, NULL);
            reg_dump("A:\\REG5.TXT");
            /* a scoped write by the plain shared name: /on one rdcuehci
             * controller; its key changes, every other key stays */
            pick_on(onid);
            if (onid[0]) {
                wsprintfA(onargs, "/set RdcUsbForceBulkOnly=1 /on %s", onid);
                run("seton", onargs, "A:\\SETON.TXT", 0, NULL);
                reg_dump("A:\\REG6.TXT");
            }
        }
        if (disk) disk_steps();
        else if (!nt) eject_stick();
    }
    run("gui1", "", "A:\\GUI1.TXT", 1, NULL);
    if (find(cmd, "nt351")) run("gui2", "/tray", "A:\\GUI2.TXT", 1, NULL);
    CloseHandle(exits);
    phase("done");
    /* "DONE <records>" only when every write and flush succeeded; the host
     * compares the count with EXITS.TXT and the steps the system needs. */
    h = file("A:\\DONE.TXT");
    if (h == INVALID_HANDLE_VALUE) ExitProcess(3);
    had = ioerr;
    if (ioerr) wsprintfA(line, "FAILED io %d\r\n", ioerr);
    else wsprintfA(line, "DONE %d\r\n", records);
    put(h, line);
    CloseHandle(h);
    /* The marker's own write or flush failing, or what is on the medium not
     * being the marker, ends in a failure marker and the exit status 3; the
     * host reads that status too (RUN.CMD's RUNOK.TXT). */
    if (!ioerr && !verify("A:\\DONE.TXT", line)) ++ioerr;
    if (!had && ioerr) {
        /* a marker that cannot be trusted is removed; if it cannot be
         * replaced by the failure marker the file stays absent */
        DeleteFileA("A:\\DONE.TXT");
        h = file("A:\\DONE.TXT");
        if (h != INVALID_HANDLE_VALUE) {
            put(h, "FAILED io 1\r\n");
            CloseHandle(h);
        }
    }
    ExitProcess(ioerr ? 3 : 0);
}
