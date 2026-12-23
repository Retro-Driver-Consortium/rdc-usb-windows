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

/* Task 12.12 on NT 4.0 (the "ntset" argument): what the Tree's /set and its
 * Settings window write under rdc-winwdm, read from the registry apart from
 * the Tree. The values the steps set or must leave alone: */
static const char *const ntvals[] = {
    "RdcUsbDmaStaging", "RdcUsbCmApprove", "RdcUsbInterruptMode",
    "RdcUsbLogVerbosity", "RdcUsbCmLogVerbosity", "RdcUsbVendorConfig",
    "RdcUsbForceBulkOnly"
};
#define NTVALS (sizeof(ntvals) / sizeof(ntvals[0]))
#define NT_MACHINE "System\\CurrentControlSet\\Services\\RdcUsb"
#define NT_DEVICES "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices"

/* " Name=t:v" (t the type, v the four bytes as a number), " Name=t:lenN"
 * for another length, " Name=t:big" past the buffer, " Name=absent" where
 * the value is not there, " Name=errN" for a failed read: each spelled
 * out, so that no reading can pass for another. */
static void nt_value(HANDLE h, HKEY k, const char *name)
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
        wsprintfA(line, " %s=absent", name);
    } else if (r != ERROR_SUCCESS) {
        wsprintfA(line, " %s=err%ld", name, r);
    } else if (n == 4) {
        wsprintfA(line, " %s=%lu:%lu", name, type,
                  (DWORD)data[0] | ((DWORD)data[1] << 8) |
                  ((DWORD)data[2] << 16) | ((DWORD)data[3] << 24));
    } else {
        wsprintfA(line, " %s=%lu:len%lu", name, type, n);
    }
    put(h, line);
}

/* One registry reading to NAME: "machine [<path>];" and the values, or
 * " nokey" where the machine-wide key is not there; then every subkey of
 * the host's Devices key, "device <sub> [<path>];" and the same values,
 * so that the host can tell rdcuehci's controller keys (they hold the
 * INF's RdcUsbVendorConfig) and see that no step changed any of them;
 * "devices nokey" where the host made none; any failed open or a walk not
 * ended by ERROR_NO_MORE_ITEMS as an "error" line; "end" last. */
static void nt_dump(const char *name)
{
    HANDLE h = file(name);
    HKEY k, dev, sub;
    char nm[260], line[600];
    DWORD i, j;
    LONG r;
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    put(h, "machine [" NT_MACHINE "];");
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, NT_MACHINE, 0, KEY_READ, &k);
    if (r == ERROR_SUCCESS) {
        for (j = 0; j < NTVALS; j++) nt_value(h, k, ntvals[j]);
        RegCloseKey(k);
    } else if (r == ERROR_FILE_NOT_FOUND) {
        put(h, " nokey");
    } else {
        wsprintfA(line, " err%ld", r);
        put(h, line);
    }
    put(h, "\r\n");
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, NT_DEVICES, 0, KEY_READ, &dev);
    if (r == ERROR_FILE_NOT_FOUND) {
        put(h, "devices nokey\r\n");
    } else if (r != ERROR_SUCCESS) {
        wsprintfA(line, "error open devices %ld\r\n", r);
        put(h, line);
    } else {
        for (i = 0; (r = RegEnumKeyA(dev, i, nm, sizeof(nm))) == ERROR_SUCCESS; i++) {
            if ((r = RegOpenKeyExA(dev, nm, 0, KEY_READ, &sub)) != ERROR_SUCCESS) {
                wsprintfA(line, "error open %s %ld\r\n", nm, r);
                put(h, line);
                continue;
            }
            wsprintfA(line, "device %s [" NT_DEVICES "\\%s];", nm, nm);
            put(h, line);
            for (j = 0; j < NTVALS; j++) nt_value(h, sub, ntvals[j]);
            put(h, "\r\n");
            RegCloseKey(sub);
        }
        if (r != ERROR_NO_MORE_ITEMS) {
            wsprintfA(line, "error enum %lu %ld\r\n", i, r);
            put(h, line);
        }
        RegCloseKey(dev);
    }
    put(h, "end\r\n");
    CloseHandle(h);
}

/* A window text as a caption record, up to 1023 characters: the Settings
 * window's note and a message box's text are longer than caption_line's
 * 255, and the checks read their ends. */
static void caption_long(HWND w, int top)
{
    static WCHAR s[1024];
    DWORD got = 0;
    clear(s, sizeof(s));
    if (captions && SendMessageTimeoutW(w, WM_GETTEXT, 1024, (LPARAM)s,
                                        SMTO_ABORTIFHUNG, 2000, &got) && got && got < 1024)
        caption_record(top ? 'T' : 'C', s, (int)got);
}

static BOOL CALLBACK control_long(HWND w, LPARAM unused)
{
    (void)unused;
    caption_long(w, 0);
    return TRUE;
}

/* The captions of window W and its controls to NAME (UTF-16LE). */
static void cap_window(const char *name, HWND w)
{
    HANDLE h = file(name);
    if (h == INVALID_HANDLE_VALUE) { ++ioerr; return; }
    putn(h, "\xff\xfe", 2);
    captions = h;
    if (w && IsWindow(w)) {
        caption_long(w, 1);
        EnumChildWindows(w, control_long, 0);
    }
    captions = NULL;
    CloseHandle(h);
}

static HANDLE wlog;     /* NSWLOG.TXT: what the window step found and did */

static void wsay(const char *line)
{
    if (wlog) put(wlog, line);
}

static int is_class(HWND w, const char *name)
{
    char c[64];
    clear(c, sizeof(c));
    GetClassNameA(w, c, sizeof(c) - 1);
    return lstrcmpiA(c, name) == 0;
}

/* IDM_SETTINGS (rdcu_tr_res.h) and the Settings window's controls. */
#define TR_IDM_SETTINGS 40032
#define TR_IDC_S_FIND   1124
#define TR_IDC_S_LIST   1106
#define TR_IDC_S_NOTE   1109
#define TR_IDC_S_CHOICE 1110

static HWND found;
static HWND owner;

/* The Tree's main window: visible, titled "RDC USB Tree <digit>...". */
static BOOL CALLBACK find_main(HWND w, LPARAM unused)
{
    DWORD pid = 0, got = 0;
    char s[64];
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    clear(s, sizeof(s));
    if (pid == child && IsWindowVisible(w) &&
        SendMessageTimeoutA(w, WM_GETTEXT, sizeof(s) - 1, (LPARAM)s,
                            SMTO_ABORTIFHUNG, 2000, &got) &&
        prefix(s, "RDC USB Tree ") && s[13] >= '0' && s[13] <= '9') {
        found = w;
        return FALSE;
    }
    return TRUE;
}

/* The Settings window: a dialog of the Tree holding its settings list. */
static BOOL CALLBACK find_settings(HWND w, LPARAM unused)
{
    DWORD pid = 0;
    HWND lv;
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    lv = GetDlgItem(w, TR_IDC_S_LIST);
    if (pid == child && IsWindowVisible(w) && is_class(w, "#32770") &&
        lv && is_class(lv, "SysListView32")) {
        found = w;
        return FALSE;
    }
    return TRUE;
}

/* A message box the Settings window owns. */
static BOOL CALLBACK find_box(HWND w, LPARAM unused)
{
    DWORD pid = 0;
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    if (pid == child && IsWindowVisible(w) && is_class(w, "#32770") &&
        w != owner && GetWindow(w, GW_OWNER) == owner &&
        !GetDlgItem(w, TR_IDC_S_LIST)) {
        found = w;
        return FALSE;
    }
    return TRUE;
}

static HWND wait_for(WNDENUMPROC how, int seconds)
{
    int i;
    for (i = 0; i < seconds; i++) {
        found = NULL;
        EnumWindows(how, 0);
        if (found) return found;
        Sleep(1000);
    }
    return NULL;
}

/* A phase the host keeps a screen at: the state is settled first, then
 * held long enough for the host's polling to see it. */
static void hold(const char *name)
{
    Sleep(3000);
    phase(name);
    Sleep(15000);
}

/* The note under the list names the selected row ("<Name>: <meaning>."). */
static int note_is(HWND dlg, const char *name)
{
    char s[128];
    DWORD got = 0;
    HWND note = GetDlgItem(dlg, TR_IDC_S_NOTE);
    clear(s, sizeof(s));
    return note && SendMessageTimeoutA(note, WM_GETTEXT, sizeof(s) - 1, (LPARAM)s,
                                       SMTO_ABORTIFHUNG, 2000, &got) &&
           prefix(s, name) && s[lstrlenA(name)] == ':';
}

/* Every box the Settings window shows now, its captions to the open
 * caption file after a marker each, answered with ANSWER where the box has
 * that button and OK otherwise; the count of boxes. */
static int answer_boxes(HWND dlg, int answer, int seconds)
{
    HWND box;
    char line[80];
    int n = 0, id, k;
    owner = dlg;
    while (n < 4 && (box = wait_for(find_box, seconds)) != NULL) {
        if (captions) caption_record('M', NULL, 0);
        caption_long(box, 1);
        EnumChildWindows(box, control_long, 0);
        id = GetDlgItem(box, answer) ? answer : IDOK;
        ++n;
        /* answered only when the click was posted and the box went away:
         * a box left on the screen is said so, and not answered again */
        if (!PostMessageA(box, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)GetDlgItem(box, id))) {
            wsprintfA(line, "box %d post failed\r\n", n);
            wsay(line);
            break;
        }
        for (k = 0; k < 20 && IsWindow(box); k++) Sleep(500);
        if (IsWindow(box)) {
            wsprintfA(line, "box %d not closed\r\n", n);
            wsay(line);
            break;
        }
        wsprintfA(line, "box %d answered %d\r\n", n, id);
        wsay(line);
        Sleep(2000);
        seconds = 10;
    }
    return n;
}

/* The Logging level window the Settings window opens (IDD_LEVEL: its
 * rdcucm level 2 radio button). */
#define TR_IDC_S_LEVEL  1108
#define TR_IDC_LV_CM0   1020
#define TR_IDC_LV_CM2   1022
/* each driver's "Now:" line (rdcu_tr_res.h IDC_LV_NOW0, rdcucm's 1006,
 * IDC_LV_NOW2) */
#define TR_IDC_LV_NOWX  1005
#define TR_IDC_LV_NOWCM 1006
#define TR_IDC_LV_NOWE  1040

static BOOL CALLBACK find_level(HWND w, LPARAM unused)
{
    DWORD pid = 0;
    (void)unused;
    GetWindowThreadProcessId(w, &pid);
    if (pid == child && IsWindowVisible(w) && is_class(w, "#32770") &&
        GetWindow(w, GW_OWNER) == owner && GetDlgItem(w, TR_IDC_LV_CM2)) {
        found = w;
        return FALSE;
    }
    return TRUE;
}

/* The Logging level window from the Settings window's button: rdcucm's
 * level 2 checked as its radio buttons report it (BM_SETCHECK on the
 * group, read back with BM_GETCHECK), Set, the restart question answered
 * No (NSW7.TXT), the window closed. NSW6.TXT holds its captions after the
 * choice. */
/* One driver's "Now:" line, read from its own control, into the log as
 * "level now <driver> <text>", so the check holds each text to its driver. */
static void level_now(HWND lvd, int id, const char *driver)
{
    char text[160], line[200];
    DWORD res = 0;
    HWND w = GetDlgItem(lvd, id);
    text[0] = 0;
    if (!w || !SendMessageTimeoutA(w, WM_GETTEXT, sizeof(text), (LPARAM)text, SMTO_ABORTIFHUNG, 2000, &res)) {
        lstrcpyA(text, "(not read)");
    }
    text[sizeof(text) - 1] = 0;
    wsprintfA(line, "level now %s %s\r\n", driver, text);
    wsay(line);
}

static void nt_level(HWND dlg)
{
    HWND lvd, b;
    HANDLE h;
    DWORD res = 0;
    int i, ok = 1;
    char line[96];
    PostMessageA(dlg, WM_COMMAND, MAKEWPARAM(TR_IDC_S_LEVEL, BN_CLICKED),
                 (LPARAM)GetDlgItem(dlg, TR_IDC_S_LEVEL));
    owner = dlg;
    lvd = wait_for(find_level, 60);
    wsay(lvd ? "level found\r\n" : "level missing\r\n");
    if (!lvd) return;
    level_now(lvd, TR_IDC_LV_NOWX, "rdcuxhci");
    level_now(lvd, TR_IDC_LV_NOWE, "rdcuehci");
    level_now(lvd, TR_IDC_LV_NOWCM, "rdcucm");
    for (i = 0; i <= 2; i++) {
        b = GetDlgItem(lvd, TR_IDC_LV_CM0 + i);
        if (!b || !SendMessageTimeoutA(b, BM_SETCHECK, i == 2 ? BST_CHECKED : BST_UNCHECKED, 0,
                                       SMTO_ABORTIFHUNG, 2000, &res)) ok = 0;
    }
    b = GetDlgItem(lvd, TR_IDC_LV_CM2);
    res = BST_UNCHECKED;
    if (!b || !SendMessageTimeoutA(b, BM_GETCHECK, 0, 0, SMTO_ABORTIFHUNG, 2000, &res) ||
        res != BST_CHECKED) ok = 0;
    wsprintfA(line, "level rdcucm 2 checked %s enabled %s\r\n", ok ? "yes" : "no",
              b && IsWindowEnabled(b) ? "yes" : "no");
    wsay(line);
    hold("ntwin-level");
    cap_window("A:\\NSW6.TXT", lvd);
    if (ok) {
        h = file("A:\\NSW7.TXT");
        if (h == INVALID_HANDLE_VALUE) { ++ioerr; h = NULL; }
        else putn(h, "\xff\xfe", 2);
        PostMessageA(lvd, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), (LPARAM)GetDlgItem(lvd, IDOK));
        owner = lvd;
        if (wait_for(find_box, 60)) hold("ntwin-levelbox");
        captions = h;
        wsprintfA(line, "level boxes %d\r\n", answer_boxes(lvd, IDNO, 5));
        wsay(line);
        captions = NULL;
        if (h) CloseHandle(h);
    }
    PostMessageA(lvd, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), (LPARAM)GetDlgItem(lvd, IDCANCEL));
    for (i = 0; i < 20 && IsWindow(lvd); i++) Sleep(1000);
    wsay(IsWindow(lvd) ? "level not closed\r\n" : "level closed\r\n");
}

/* The window route: the plain window, its Settings window opened by the
 * main window's own command, the list narrowed by Find to RdcUsbDmaStaging
 * (the list then selects its first setting, set_fill_list), the selection
 * read back from the note, the choice whose item data is 0 picked as the
 * combo box reports it (CBN_SELCHANGE), Apply, the boxes it shows (a
 * restart question answered No), then the window closed. NSW1 to NSW5 hold
 * the captions at each stage, NSWLOG.TXT the runner's own findings; the
 * Tree's exit is the step "ntwin". */
static void nt_window(void)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HWND top = NULL, dlg = NULL, tree, ctl;
    HANDLE h;
    DWORD code = 0xffffffff, res = 0, n = 0, k, data, cur = 0;
    int i, zero = -1;
    char line[160];
    clear(&si, sizeof(si));
    clear(&pi, sizeof(pi));
    si.cb = sizeof(si);
    wlog = file("A:\\NSWLOG.TXT");
    if (wlog == INVALID_HANDLE_VALUE) { ++ioerr; wlog = NULL; }
    phase("launch-ntwin");
    Sleep(10000);
    if (!CreateProcessA(NULL, "C:\\RDCUTR32.EXE", NULL, NULL, FALSE, 0, NULL, "C:\\", &si, &pi)) {
        wsay("start failed\r\n");
        goto record;
    }
    child = pi.dwProcessId;
    top = wait_for(find_main, 90);
    wsay(top ? "main found\r\n" : "main missing\r\n");
    if (!top) goto close;
    /* the walk ends and the tree is filled before the menu is used */
    Sleep(20000);
    /* My Computer selected (the tree's first item), so that Settings opens
     * on its first tab as from the View menu, not a controller's tab */
    for (tree = GetWindow(top, GW_CHILD); tree; tree = GetWindow(tree, GW_HWNDNEXT))
        if (is_class(tree, "SysTreeView32")) break;
    if (tree) {
        PostMessageA(tree, WM_KEYDOWN, VK_HOME, 1);
        PostMessageA(tree, WM_KEYUP, VK_HOME, (LPARAM)0xC0000001UL);
        Sleep(3000);
    }
    wsay(tree ? "tree home\r\n" : "tree none\r\n");
    PostMessageA(top, WM_COMMAND, MAKEWPARAM(TR_IDM_SETTINGS, 0), 0);
    dlg = wait_for(find_settings, 90);
    wsay(dlg ? "settings found\r\n" : "settings missing\r\n");
    if (!dlg) goto close;
    hold("ntwin-open");
    cap_window("A:\\NSW1.TXT", dlg);
    ctl = GetDlgItem(dlg, TR_IDC_S_FIND);
    if (ctl) {
        /* WM_SETTEXT raises EN_CHANGE, which narrows the list */
        SendMessageTimeoutA(ctl, WM_SETTEXT, 0, (LPARAM)"RdcUsbDmaStaging",
                            SMTO_ABORTIFHUNG, 5000, &res);
        Sleep(3000);
    }
    /* a list that kept another selection: moved down until the note names the row */
    for (i = 0; i < 6 && !note_is(dlg, "RdcUsbDmaStaging"); i++) {
        ctl = GetDlgItem(dlg, TR_IDC_S_LIST);
        PostMessageA(ctl, WM_KEYDOWN, VK_DOWN, 1);
        PostMessageA(ctl, WM_KEYUP, VK_DOWN, (LPARAM)0xC0000001UL);
        Sleep(2000);
    }
    wsprintfA(line, "selected %s after %d moves\r\n", note_is(dlg, "RdcUsbDmaStaging") ? "yes" : "no", i);
    wsay(line);
    hold("ntwin-found");
    cap_window("A:\\NSW2.TXT", dlg);
    ctl = GetDlgItem(dlg, TR_IDC_S_CHOICE);
    if (ctl && note_is(dlg, "RdcUsbDmaStaging")) {
        if (!SendMessageTimeoutA(ctl, CB_GETCOUNT, 0, 0, SMTO_ABORTIFHUNG, 2000, &n) || n > 64) n = 0;
        SendMessageTimeoutA(ctl, CB_GETCURSEL, 0, 0, SMTO_ABORTIFHUNG, 2000, &cur);
        for (k = 0; k < n; k++) {
            data = 0xffffffff;
            if (SendMessageTimeoutA(ctl, CB_GETITEMDATA, k, 0, SMTO_ABORTIFHUNG, 2000, &data) && data == 0) {
                zero = (int)k;
                break;
            }
        }
        wsprintfA(line, "choices %lu current %ld zero %d\r\n", n, (LONG)cur, zero);
        wsay(line);
        if (zero >= 0) {
            /* the selection set and read back before the dialog is told of it */
            cur = 0xffffffff;
            if (!SendMessageTimeoutA(ctl, CB_SETCURSEL, (WPARAM)zero, 0, SMTO_ABORTIFHUNG, 2000, &res) ||
                res != (DWORD)zero ||
                !SendMessageTimeoutA(ctl, CB_GETCURSEL, 0, 0, SMTO_ABORTIFHUNG, 2000, &cur) ||
                cur != (DWORD)zero) {
                wsprintfA(line, "pick failed %ld\r\n", (LONG)cur);
                wsay(line);
                zero = -1;
            } else if (!PostMessageA(dlg, WM_COMMAND, MAKEWPARAM(TR_IDC_S_CHOICE, CBN_SELCHANGE), (LPARAM)ctl)) {
                wsay("pick post failed\r\n");
                zero = -1;
            } else {
                wsay("picked 0\r\n");
            }
        }
    }
    hold("ntwin-picked");
    cap_window("A:\\NSW3.TXT", dlg);
    if (zero >= 0) {
        h = file("A:\\NSW4.TXT");
        if (h == INVALID_HANDLE_VALUE) { ++ioerr; h = NULL; }
        else putn(h, "\xff\xfe", 2);
        PostMessageA(dlg, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), (LPARAM)GetDlgItem(dlg, IDOK));
        owner = dlg;
        /* Apply walks the devices again first (set_model_stale) */
        if (wait_for(find_box, 120)) hold("ntwin-box");
        captions = h;
        wsprintfA(line, "boxes %d\r\n", answer_boxes(dlg, IDNO, 5));
        wsay(line);
        captions = NULL;
        if (h) CloseHandle(h);
    }
    hold("ntwin-after");
    cap_window("A:\\NSW5.TXT", dlg);
    nt_level(dlg);

    PostMessageA(dlg, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), (LPARAM)GetDlgItem(dlg, IDCANCEL));
    for (i = 0; i < 20 && IsWindow(dlg); i++) Sleep(1000);
    if (IsWindow(dlg)) {
        /* "Discard the changes not applied?": a change was left staged */
        wsay("settings still open\r\n");
        captions = NULL;
        answer_boxes(dlg, IDYES, 5);
        for (i = 0; i < 20 && IsWindow(dlg); i++) Sleep(1000);
    }
    wsay(IsWindow(dlg) ? "settings not closed\r\n" : "settings closed\r\n");
close:
    if (top) PostMessageA(top, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_TIMEOUT) {
        EnumWindows(close_hidden, 0);
        if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_TIMEOUT) {
            /* the runner's own child, left running: the step's exit says so */
            TerminateProcess(pi.hProcess, 0xDEAD);
            wsay("terminated\r\n");
            WaitForSingleObject(pi.hProcess, 30000);
        }
    }
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
record:
    if (wlog) CloseHandle(wlog);
    wlog = NULL;
    wsprintfA(line, "ntwin %ld\r\n", code);
    if (put(exits, line)) ++records;
    Sleep(10000);
}

/* Task 12.12 (design record 0278) on NT 4.0: the registry read before, the
 * Tree's /set on an xHCI and two CM machine rows and an rdcuehci row, the
 * logging levels of rdcuxhci and rdcuehci by /setlevel, read again, the
 * list, the window route (rdcucm's level by the Logging level window
 * too), read again, the put-backs, rdcucm's level by /setlevel, each read
 * again. */

static void nt_settings(void)
{
    nt_dump("A:\\NTREG1.TXT");
    run("ntdma", "/set RdcUsbDmaStaging=1", "A:\\NSDMA.TXT", 0, NULL);
    run("ntcmirq", "/set cm:RdcUsbInterruptMode=1", "A:\\NSCMIRQ.TXT", 0, NULL);
    run("ntcmap", "/set RdcUsbCmApprove=0", "A:\\NSCMAP.TXT", 0, NULL);
    run("ntvend", "/set ehci:RdcUsbVendorConfig=0", "A:\\NSVEND.TXT", 0, NULL);
    run("ntlevel", "/setlevel rdcuxhci=2 rdcuehci=2", "A:\\NSLEVEL.TXT", 0, NULL);
    nt_dump("A:\\NTREG2.TXT");
    run("ntshow", "/set /show", "A:\\NSSHOW.TXT", 0, NULL);
    nt_window();
    nt_dump("A:\\NTREG3.TXT");
    run("ntback", "/set RdcUsbDmaStaging=default RdcUsbCmApprove=default cm:RdcUsbInterruptMode=default",
        "A:\\NSBACK.TXT", 0, NULL);
    run("ntlvback", "/setlevel rdcuxhci=1 rdcuehci=1", "A:\\NSLVBACK.TXT", 0, NULL);
    /* rdcucm's level by the command line: the window's 2 put back to 1,
     * then 2 and 1 again, each change read apart from the Tree */
    run("ntcmreset", "/setlevel rdcucm=1", "A:\\NSCMRST.TXT", 0, NULL);
    nt_dump("A:\\NTREG4.TXT");
    run("ntcmlevel", "/setlevel rdcucm=2", "A:\\NSCMLV.TXT", 0, NULL);
    nt_dump("A:\\NTREG5.TXT");
    run("ntcmlvback", "/setlevel rdcucm=1", "A:\\NSCMLVB.TXT", 0, NULL);
    nt_dump("A:\\NTREG6.TXT");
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
    int ntset = nt && find(cmd, " ntset") != NULL;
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
        if (ntset && !disk) nt_settings();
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
