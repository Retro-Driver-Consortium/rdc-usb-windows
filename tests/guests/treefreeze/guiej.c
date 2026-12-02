/* GUIEJ - lane treefreeze guest helper (Windows 98 SE), round 2.

   GUIEJ.EXE inventory <serial>
   GUIEJ.EXE <tree> target=<disk|device> <L:> "<model>" <serial> <stop|descriptors> <held|unheld>
   GUIEJ.EXE <tree> target=<row> <L:> "<model>" <serial> pair unheld <row2> <M:> <serial2>

   Every line goes to the rig2 journal C:\E0\SDM.TXT with the guest tick. The
   Tree window is found by class across processes; the image of the process
   that owns it is verified (Toolhelp) whenever the window changes, and the
   controls are reacquired. Safely Remove's state is read from the live Action
   popup of this window and invoked through that popup (leg D's second stop
   uses the Tree's own Del accelerator). */
#include <windows.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#define IDM_EJECT 40030
#define IDM_DESCRIPTORS 40024
#define TEXT_CAP 0x7FFF
#define JOURNAL "C:\\E0\\SDM.TXT"
#define MAX_NODES 4096
#define MN_GETHMENU_ 0x01E1
#define OBJID_MENU_ ((LONG)0xFFFFFFFD)

typedef struct {
    DWORD cbSize;
    RECT rcBar;
    HMENU hMenu;
    HWND hwndMenu;
    DWORD flags;            /* bit 0 fBarFocused, bit 1 fFocused */
} BarInfo;
typedef BOOL (WINAPI *BARINFO)(HWND, LONG, LONG, BarInfo *);
typedef HANDLE (WINAPI *SNAP)(DWORD, DWORD);
typedef BOOL (WINAPI *MODWALK)(HANDLE, MODULEENTRY32 *);
typedef BOOL (WINAPI *PROCWALK)(HANDLE, PROCESSENTRY32 *);

static DWORD treePid, launchedPid, probeSeq, lostLines;
static int descriptor, held, pair, responsive;
enum DiskRoute { DEFAULT_DISK_ROW, REQUIRE_PORT_ROW, ALLOW_PORT_ROW };
static enum DiskRoute disk_route;
static int disk_bound, disk_port_selected, disk_cli;
static HANDLE child;
static HWND mainWindow, tree, edit, statusBar;
static char treePath[MAX_PATH];
static char details[TEXT_CAP], previous[TEXT_CAP], targetText[TEXT_CAP];
static char resultText[TEXT_CAP];
static int failedMessage;
static char targetId[512];   /* the first stop's node (TARGET pass 1) */
static int quietLog;   /* leg D critical window: per-message records off */

static int arm_hold(void);
static void finish_hold(void);
static int fail(int rc, const char *phase);
static const char *find_text(const char *text, const char *word);
static void inventory(const char *serial, int hash_files);
static void scan_chain(int which, const char *serial);
static int live_target(const char *id, int disk, int which);
static int hash_tag(const char *tag, const char *path);
static const char *stop_usb_id(void);
static int stop_devnode(DWORD *cr, DWORD *status, DWORD *problem);
static int disk_confirmation(const char *body, const char *letter);
static int disk_port_label(const char *label);
static int bound_disk_row(const char *id);
static void settle_note(const char *format, ...);

/* A record is written whole or retried; a record that cannot be written is
   counted and reported (LOST) once the journal accepts writes again. */
static int emit(const char *format, ...)
{
    char line[1024];
    DWORD written, size;
    HANDLE file;
    int attempt;
    va_list args;
    va_start(args, format);
    _vsnprintf(line, sizeof(line) - 3, format, args);
    va_end(args);
    line[sizeof(line) - 3] = 0;
    strcat(line, "\r\n");
    size = (DWORD)strlen(line);
    for (attempt = 0; attempt < 40; ++attempt) {
        file = CreateFileA(JOURNAL, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            BOOL ok;
            written = 0;
            ok = SetFilePointer(file, 0, NULL, FILE_END) != (DWORD)-1 &&
                 WriteFile(file, line, size, &written, NULL) && written == size;
            if (!ok && written) {
                /* A fragment reached the journal: end it and mark it so the
                   verdict rejects the transcript, then retry the record. */
                static const char torn[] = "\r\nE0 GUIEJ TORN\r\n";
                DWORD more;
                WriteFile(file, torn, sizeof(torn) - 1, &more, NULL);
            }
            CloseHandle(file);
            if (ok) {
                if (lostLines) {
                    DWORD lost = lostLines;
                    lostLines = 0;
                    emit("E0 GUIEJ LOST %lu %lu", GetTickCount(), lost);
                }
                return 1;
            }
        }
        Sleep(10);
    }
    ++lostLines;
    return 0;
}

static int send_ms(HWND w, UINT msg, WPARAM wp, LPARAM lp, DWORD ms, DWORD *reply)
{
    DWORD pid = 0, begin, end, err;
    LRESULT ok;
    GetWindowThreadProcessId(w, &pid);
    *reply = 0;
    if (!quietLog)
        emit("E0 GUIEJ SEND %lu pid=%lu hwnd=%08lX msg=%04X wp=%08lX lp=%08lX timeout=%lu",
             GetTickCount(), pid, (DWORD)w, msg, (DWORD)wp, (DWORD)lp, ms);
    SetLastError(0);
    begin = GetTickCount();
    ok = SendMessageTimeoutA(w, msg, wp, lp, SMTO_ABORTIFHUNG | SMTO_BLOCK, ms, reply);
    end = GetTickCount();
    err = GetLastError();
    if (!quietLog || !ok)
        emit("E0 GUIEJ RET %lu pid=%lu hwnd=%08lX msg=%04X ok=%ld reply=%08lX err=%lu elapsed=%lu",
         end, pid, (DWORD)w, msg, ok, *reply, err, end - begin);
    return ok != 0;
}

static int send_timed(HWND w, UINT msg, WPARAM wp, LPARAM lp, DWORD *reply)
{
    if (send_ms(w, msg, wp, lp, 2500, reply))
        return 1;
    failedMessage = 1;
    return 0;
}

static int post(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    DWORD pid = 0, error;
    BOOL ok;
    GetWindowThreadProcessId(w, &pid);
    if (!quietLog)
        emit("E0 GUIEJ POST %lu pid=%lu hwnd=%08lX msg=%04X wp=%08lX lp=%08lX",
         GetTickCount(), pid, (DWORD)w, msg, (DWORD)wp, (DWORD)lp);
    SetLastError(0);
    ok = PostMessageA(w, msg, wp, lp);
    error = GetLastError();
    if (!quietLog || !ok)
        emit("E0 GUIEJ POSTRET %lu pid=%lu hwnd=%08lX msg=%04X ok=%d err=%lu",
         GetTickCount(), pid, (DWORD)w, msg, ok, error);
    return ok != 0;
}

static void key(BYTE vk)
{
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
}

static int fail(int rc, const char *phase)
{
    emit("E0 GUIEJ ERROR %lu phase=%s rc=%d failedMessage=%d", GetTickCount(), phase, rc,
         failedMessage);
    return rc;
}

/* The host pauses at the marker (screenshot; for "detach" it first unplugs
   leg D's first disk) and acknowledges with F11 on the PS/2 keyboard. */
static int checkpoint(const char *stage)
{
    DWORD start = GetTickCount(), acked;
    /* One press acknowledges one checkpoint: wait for F11 to be up, clear
       the "pressed since" bit, and after the press wait for its release. */
    while ((GetAsyncKeyState(VK_F11) & 0x8000) && GetTickCount() - start < 2000)
        Sleep(10);
    if (GetAsyncKeyState(VK_F11) & 0x8000) {
        emit("E0 GUIEJ ERROR %lu phase=f11-stuck-before rc=89 failedMessage=0 %s", GetTickCount(), stage);
        return 0;
    }
    GetAsyncKeyState(VK_F11);
    start = GetTickCount();
    emit("E0 GUIEJ SHOT %lu %s", start, stage);
    do {
        if (GetAsyncKeyState(VK_F11) & 0x8001) {
            acked = GetTickCount();
            while ((GetAsyncKeyState(VK_F11) & 0x8000) && GetTickCount() - acked < 2000)
                Sleep(10);
            if (GetAsyncKeyState(VK_F11) & 0x8000) {
                emit("E0 GUIEJ ERROR %lu phase=f11-stuck-after rc=89 failedMessage=0 %s", GetTickCount(),
                     stage);
                return 0;
            }
            GetAsyncKeyState(VK_F11);
            emit("E0 GUIEJ SHOTACK %lu %s", acked, stage);
            return 1;
        }
        Sleep(20);
    } while (GetTickCount() - start < 45000);
    emit("E0 GUIEJ ERROR %lu screenshot acknowledgement missing: %s", GetTickCount(), stage);
    return 0;
}

static const char *find_text(const char *text, const char *word)
{
    size_t length = strlen(word);
    for (; *text; ++text)
        if (!_strnicmp(text, word, length))
            return text;
    return NULL;
}

static int has_token(const char *text, const char *word)
{
    const char *base = text;
    size_t length = strlen(word);
    if (!length)
        return 0;
    while ((text = find_text(text, word)) != NULL) {
        if ((text == base || !isalnum((unsigned char)text[-1])) &&
            !isalnum((unsigned char)text[length]))
            return 1;
        ++text;
    }
    return 0;
}

static int same_class(HWND w, const char *expected)
{
    char name[40];
    return GetClassNameA(w, name, sizeof(name)) && !_stricmp(name, expected);
}

/* ---- the Tree process and its window --------------------------------- */

static int launch(const char *exe)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    char command[MAX_PATH + 3];
    if (strlen(exe) >= MAX_PATH || strchr(exe, '"') != NULL)
        return 0;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNORMAL;
    sprintf(command, "\"%s\"", exe);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        emit("E0 GUIEJ ERROR %lu CreateProcess %lu", GetTickCount(), GetLastError());
        return 0;
    }
    CloseHandle(pi.hThread);
    launchedPid = pi.dwProcessId;
    child = pi.hProcess;
    emit("E0 GUIEJ LAUNCH %lu pid=%lu", GetTickCount(), launchedPid);
    return 1;
}

/* The EXE of a process (Toolhelp, 98 SE and 2000/XP): its PROCESSENTRY32
   szExeFile when that is a full path (9x), else the module whose
   th32ModuleID is the process entry's (module order is not guaranteed). */
static int process_image(DWORD pid, const char *name, DWORD *pidOut, char *out, size_t cap)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    SNAP snap = (SNAP)GetProcAddress(k, "CreateToolhelp32Snapshot");
    PROCWALK pfirst = (PROCWALK)GetProcAddress(k, "Process32First");
    PROCWALK pnext = (PROCWALK)GetProcAddress(k, "Process32Next");
    MODWALK mfirst = (MODWALK)GetProcAddress(k, "Module32First");
    MODWALK mnext = (MODWALK)GetProcAddress(k, "Module32Next");
    PROCESSENTRY32 pe;
    MODULEENTRY32 me;
    HANDLE h;
    BOOL more;
    int found = 0;
    size_t n;
    out[0] = 0;
    if (!snap || !pfirst || !pnext || !mfirst || !mnext)
        return 0;
    h = snap(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    ZeroMemory(&pe, sizeof(pe));
    pe.dwSize = sizeof(pe);
    for (more = pfirst(h, &pe); more; more = pnext(h, &pe)) {
        n = strlen(pe.szExeFile);
        if (pid ? pe.th32ProcessID == pid
                : (n >= strlen(name) && !_stricmp(pe.szExeFile + n - strlen(name), name))) {
            found = 1;
            break;
        }
    }
    CloseHandle(h);
    if (!found)
        return 0;
    if (pidOut)
        *pidOut = pe.th32ProcessID;
    if (strchr(pe.szExeFile, '\\') && strlen(pe.szExeFile) < cap) {
        strcpy(out, pe.szExeFile);
        return 1;
    }
    h = snap(TH32CS_SNAPMODULE, pe.th32ProcessID);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    ZeroMemory(&me, sizeof(me));
    me.dwSize = sizeof(me);
    for (more = mfirst(h, &me); more; more = mnext(h, &me))
        if (me.th32ModuleID == pe.th32ModuleID && strlen(me.szExePath) < cap) {
            strcpy(out, me.szExePath);
            break;
        }
    CloseHandle(h);
    return out[0] != 0;
}

/* The image of the process that owns the window, compared by short path with
   the Tree asked for and hashed (IMAGE). The hash reads the file at that path
   now; a replacement of the file under a running process is outside it. */
static int verify_image(DWORD pid)
{
    char exe[MAX_PATH], a[MAX_PATH], b[MAX_PATH];
    int match;
    if (!process_image(pid, NULL, NULL, exe, sizeof(exe)))
        return fail(88, "toolhelp-image") && 0;
    if (!GetShortPathNameA(exe, a, sizeof(a)))
        strcpy(a, exe);
    if (!GetShortPathNameA(treePath, b, sizeof(b)))
        strcpy(b, treePath);
    match = !_stricmp(a, b);
    emit("E0 GUIEJ TREE_IMAGE %lu pid=%lu launched=%lu path=%s match=%d", GetTickCount(), pid,
         launchedPid, exe, match);
    hash_tag("IMAGE", exe);
    if (!match)
        return fail(88, "tree-image") && 0;
    return 1;
}

/* How many processes run an EXE whose name ends with `name`. */
static int process_count(const char *name)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    SNAP snap = (SNAP)GetProcAddress(k, "CreateToolhelp32Snapshot");
    PROCWALK pfirst = (PROCWALK)GetProcAddress(k, "Process32First");
    PROCWALK pnext = (PROCWALK)GetProcAddress(k, "Process32Next");
    PROCESSENTRY32 pe;
    HANDLE h;
    BOOL more;
    int n = 0;
    size_t len;
    if (!snap || !pfirst || !pnext)
        return -1;
    h = snap(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    ZeroMemory(&pe, sizeof(pe));
    pe.dwSize = sizeof(pe);
    for (more = pfirst(h, &pe); more; more = pnext(h, &pe)) {
        len = strlen(pe.szExeFile);
        if (len >= strlen(name) && !_stricmp(pe.szExeFile + len - strlen(name), name))
            ++n;
    }
    CloseHandle(h);
    return n;
}

/* The running helper's own image (the E0HELP process), hashed as RUNHELP. */
static void helper_image(void)
{
    char exe[MAX_PATH];
    DWORD pid = 0;
    if (process_image(0, "\\E0HELP.EXE", &pid, exe, sizeof(exe))) {
        emit("E0 GUIEJ HELPER_IMAGE %lu pid=%lu path=%s count=%d", GetTickCount(), pid, exe,
             process_count("\\E0HELP.EXE"));
        hash_tag("RUNHELP", exe);
    } else {
        emit("E0 GUIEJ ERROR %lu phase=helper-image rc=88 failedMessage=0", GetTickCount());
    }
}

struct mains {
    HWND first;
    int count;
};

static BOOL CALLBACK find_main(HWND w, LPARAM param)
{
    struct mains *m = (struct mains *)param;
    if (IsWindowVisible(w) && same_class(w, "RdcuTrMain")) {
        if (!m->first)
            m->first = w;
        ++m->count;
    }
    return TRUE;
}

static BOOL CALLBACK find_controls(HWND w, LPARAM param)
{
    (void)param;
    if (!tree && same_class(w, "SysTreeView32"))
        tree = w;
    if (!edit && same_class(w, "Edit"))
        edit = w;
    if (!statusBar && same_class(w, STATUSCLASSNAMEA))
        statusBar = w;
    return !tree || !edit || !statusBar;
}

/* Exactly one visible RdcuTrMain. When it is a new window (first sight or a
   tray handoff), the owning image is verified and the controls reacquired.
   Returns 1 ready, 0 not yet, negative a GUIEJ return code. */
static int acquire(const char *phase)
{
    struct mains m = {NULL, 0};
    DWORD pid = 0, reply;
    EnumWindows(find_main, (LPARAM)&m);
    if (m.count > 1)
        return -fail(88, "two-tree-windows");
    if (!m.count)
        return mainWindow ? -fail(93, "tree-window-gone") : 0;
    if (m.first != mainWindow) {
        GetWindowThreadProcessId(m.first, &pid);
        emit("E0 GUIEJ WINDOW %lu pid=%lu hwnd=%08lX class=RdcuTrMain launched=%lu phase=%s",
             GetTickCount(), pid, (DWORD)m.first, launchedPid, phase);
        mainWindow = m.first;
        treePid = pid;
        tree = edit = statusBar = NULL;
        if (!verify_image(pid))
            return -88;
    }
    if (!tree || !edit) {
        if (!send_ms(mainWindow, WM_NULL, 0, 0, 150, &reply))
            return 0;
        EnumChildWindows(mainWindow, find_controls, 0);
        if (!tree || !edit)
            return 0;
        emit("E0 GUIEJ CONTROLS %lu pid=%lu tree=%08lX edit=%08lX", GetTickCount(), treePid,
             (DWORD)tree, (DWORD)edit);
    }
    return 1;
}

static int ready(void)
{
    DWORD start = GetTickCount(), reply;
    int got;
    do {
        got = acquire("ready");
        if (got < 0)
            return -got;
        if (got)
            return 0;
        Sleep(200);
    } while (GetTickCount() - start < 60000);
    if (!mainWindow)
        return fail(91, "ready-no-main");
    if (!send_ms(mainWindow, WM_NULL, 0, 0, 150, &reply))
        return fail(92, "ready-no-answer");
    return fail(93, "ready-no-controls");
}

/* The same window as the scan used: item handles would not survive another. */
static int same_main(const char *phase)
{
    HWND before = mainWindow;
    int got = acquire(phase);
    if (got < 0)
        return -got;
    if (mainWindow != before || !got)
        return fail(93, phase);
    return 0;
}

/* ---- tree and details ------------------------------------------------- */

static HTREEITEM relative_item(UINT relation, HTREEITEM item)
{
    DWORD reply;
    if (!send_timed(tree, TVM_GETNEXTITEM, relation, (LPARAM)item, &reply))
        return NULL;
    return (HTREEITEM)reply;
}

static HTREEITEM next_item(HTREEITEM item)
{
    HTREEITEM next = relative_item(TVGN_CHILD, item);
    if (next)
        return next;
    while (item && !failedMessage) {
        next = relative_item(TVGN_NEXT, item);
        if (next)
            return next;
        item = relative_item(TVGN_PARENT, item);
    }
    return NULL;
}

/* Bounded ANSI WM_GETTEXT: measured length + 1, capped at 0x7FFF; a longer
   text is reported truncated and fails the read. */
static int get_text(HWND w, char *out, DWORD cap)
{
    DWORD length, copied, requested;
    int ok;
    if (!cap || !send_timed(w, WM_GETTEXTLENGTH, 0, 0, &length))
        return 0;
    requested = length < cap ? length + 1 : cap;
    if (requested > 0x7FFF)
        requested = 0x7FFF;
    out[0] = 0;
    ok = send_timed(w, WM_GETTEXT, requested, (LPARAM)out, &copied);
    out[requested - 1] = 0;
    if (!quietLog || !ok)
        emit("E0 GUIEJ TEXT %lu hwnd=%08lX length=%lu requested=%lu copied=%lu actual=%lu truncated=%d",
         GetTickCount(), (DWORD)w, length, requested, copied, (DWORD)strlen(out),
         length >= requested);
    return ok && length < requested && copied < requested && copied == strlen(out);
}

static int select_item(HTREEITEM item)
{
    DWORD reply, start = GetTickCount();
    int stable = 0, changed = 0;
    if (!get_text(edit, previous, sizeof(previous)) ||
        !send_timed(tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)item, &reply) ||
        relative_item(TVGN_CARET, NULL) != item)
        return 0;
    do {
        Sleep(80);
        if (!get_text(edit, details, sizeof(details)))
            return 0;
        if (strcmp(details, previous)) {
            strcpy(previous, details);
            changed = 1;
            stable = 0;
        } else {
            ++stable;
        }
        if (*details && stable >= 2 && (changed || GetTickCount() - start >= 240))
            return relative_item(TVGN_CARET, NULL) == item;
    } while (GetTickCount() - start < 4000);
    return 0;
}

static void excerpt(char *out, size_t cap, const char *text)
{
    size_t i;
    for (i = 0; i + 1 < cap && text[i]; ++i) {
        unsigned char c = (unsigned char)text[i];
        out[i] = c == '\r' || c == '\n' || c == '\t' ? ' ' :
                 c < 32 || c > 126 ? '?' : (char)c;
    }
    out[i] = 0;
}

static void one_line(char *out, size_t cap, const char *text)
{
    size_t length = strcspn(text, "\r\n");
    if (length >= cap)
        length = cap - 1;
    excerpt(out, length + 1, text);
}

static void text_lines(const char *tag, const char *body)
{
    char line[820];
    int index = 0;
    while (*body) {
        one_line(line, sizeof(line), body);
        emit("E0 GUIEJ %s %lu %d %s", tag, GetTickCount(), ++index, line);
        body += strcspn(body, "\r\n");
        if (*body == '\r') ++body;
        if (*body == '\n') ++body;
    }
}

static void instance_of(char *id, size_t cap);
static void zero_match_evidence(int pass, HTREEITEM port, int portIndex,
                                const HTREEITEM *items, int n);
static int row_labels(int pass, const HTREEITEM *items, int first, int end, int verify_disk);

static void record_item(int pass, int n)
{
    char iid[512];
    char first[71], sr[700], line[800];
    const char *s = strstr(details, "Safely Remove:");
    const char *p = details;
    int i;
    one_line(first, sizeof(first), details);
    one_line(sr, sizeof(sr), s ? s : "none");
    emit("E0 GUIEJ ITEM %lu %d %d %s | SR: %s", GetTickCount(), pass, n, first, sr);
    for (i = 1; *p && i <= 12; ++i) {
        one_line(line, sizeof(line), p);
        emit("E0 GUIEJ DETAIL %lu %d %d %02d %s", GetTickCount(), pass, n, i, line);
        p += strcspn(p, "\r\n");
        if (*p == '\r') ++p;
        if (*p == '\n') ++p;
    }
    instance_of(iid, sizeof(iid));
    emit("E0 GUIEJ ITEMID %lu %d %d %s", GetTickCount(), pass, n, iid[0] ? iid : "-");
}

static void instance_of(char *id, size_t cap)
{
    const char *instance = find_text(details, "Instance ID:");
    id[0] = 0;
    if (instance) {
        instance += strlen("Instance ID:");
        instance += strspn(instance, " \t");
        one_line(id, cap, instance);
    }
}

/* Expands every node, then selects each visible node and records it; returns
   the single node whose Instance ID is the wanted live devnode of chain
   `which` (row disk or device). pass 1 is the first scan, pass 2 leg D's. */
static int scan(int pass, int which, const char *row, HTREEITEM *found, char *text)
{
    static HTREEITEM items[MAX_NODES];
    HTREEITEM item, port = NULL;
    DWORD reply;
    char id[512], chosenId[512];
    int n = 0, expanded, matches = 0, chosen = 0, ports = 0, portIndex = 0;
    int disk = !_stricmp(row, "disk");
    chosenId[0] = 0;
    for (item = relative_item(TVGN_ROOT, NULL); item && !failedMessage; item = next_item(item)) {
        if (++n > MAX_NODES ||
            !send_timed(tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)item, &reply))
            return fail(92, "expand");
    }
    if (!n || failedMessage)
        return fail(failedMessage ? 92 : 93, "expand-walk");
    expanded = n;
    n = 0;
    for (item = relative_item(TVGN_ROOT, NULL); item && !failedMessage;
         item = relative_item(TVGN_NEXTVISIBLE, item)) {
        if (++n > MAX_NODES || !select_item(item))
            return fail(92, "scan-select");
        items[n - 1] = item;
        record_item(pass, n);
        instance_of(id, sizeof(id));
        if (disk && live_target(id, 0, which) && !strncmp(details, "USB port ", 9)) {
            ++ports;
            port = item;
            portIndex = n;
        }
        if (live_target(id, disk, which)) {
            if (disk_route == REQUIRE_PORT_ROW)
                return fail(94, "unexpected-bot-disk-row");
            if (disk_route != DEFAULT_DISK_ROW && disk && !bound_disk_row(id))
                continue;
            ++matches;
            *found = item;
            chosen = n;
            strcpy(text, details);
            strcpy(chosenId, id);
        }
    }
    if (failedMessage)
        return fail(92, "scan-walk");
    if (n != expanded) {
        emit("E0 GUIEJ ERROR %lu phase=scan-count rc=92 failedMessage=0 expand=%d scan=%d",
             GetTickCount(), expanded, n);
        return 92;
    }
    emit("E0 GUIEJ SCAN %lu %d %d", GetTickCount(), pass, n);
    if (disk_route != DEFAULT_DISK_ROW && pass == 1 && !matches && ports == 1) {
        if (!disk_bound)
            return fail(94, "disk-binding");
        if (!select_item(port))
            return fail(94, "disk-port-select");
        if (row_labels(pass, items, portIndex - 1, portIndex, 1) == 1) {
            instance_of(chosenId, sizeof(chosenId));
            if (!live_target(chosenId, 0, which) || strncmp(details, "USB port ", 9))
                return fail(94, "disk-port-identity");
            disk_port_selected = 1;
            *found = port;
            chosen = portIndex;
            strcpy(text, details);
            matches = 1;
        }
    }
    if (matches != 1) {
        emit("E0 GUIEJ ERROR %lu target matches=%d", GetTickCount(), matches);
        if (!matches) {
            emit("E0 GUIEJ NO_MATCH %lu %d %s ports=%d", GetTickCount(), pass, row, ports);
            zero_match_evidence(pass, ports == 1 ? port : NULL, portIndex, items, n);
        }
        return 94;
    }
    emit("E0 GUIEJ TARGET %lu %d %d %s id=%s", GetTickCount(), pass, chosen,
         disk_port_selected ? "disk-port" : row, chosenId);
    if (pass == 1)
        strcpy(targetId, chosenId);
    return 0;
}

/* ---- foreground and the live Action popup ----------------------------- */

static int bring_front(const char *phase)
{
    DWORD start = GetTickCount(), self = GetCurrentThreadId(), other = 0, pid = 0;
    HWND front = GetForegroundWindow();
    BOOL attached = FALSE, set = TRUE;
    if (front != mainWindow) {
        if (front)
            other = GetWindowThreadProcessId(front, &pid);
        if (other && other != self)
            attached = AttachThreadInput(self, other, TRUE);
        key(VK_SHIFT);
        set = SetForegroundWindow(mainWindow);
        if (attached)
            AttachThreadInput(self, other, FALSE);
        while (GetForegroundWindow() != mainWindow && GetTickCount() - start < 3000)
            Sleep(50);
    }
    if (!quietLog || GetForegroundWindow() != mainWindow)
        emit("E0 GUIEJ FOREGROUND %lu phase=%s was=%08lX pid=%lu attached=%d set=%d now=%08lX ok=%d",
         GetTickCount(), phase, (DWORD)front, pid, attached, set, (DWORD)GetForegroundWindow(),
         GetForegroundWindow() == mainWindow);
    return GetForegroundWindow() == mainWindow;
}

static BOOL CALLBACK find_popup(HWND w, LPARAM param)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == treePid && IsWindowVisible(w) && same_class(w, "#32768")) {
        *(HWND *)param = w;
        return FALSE;
    }
    return TRUE;
}

static int action_position(HMENU bar)
{
    char text[64];
    int pos, count = GetMenuItemCount(bar);
    for (pos = 0; pos < count; ++pos)
        if (GetMenuStringA(bar, pos, text, sizeof(text), MF_BYPOSITION) && !strcmp(text, "&Action"))
            return pos;
    return -1;
}

/* Open the Action submenu and prove its identity before reading state.
   Inspection addresses the Tree directly and does not inject keyboard input.
   The dispatch path still opens it via Alt+A. */
static HMENU actionBar, actionSub;
static int actionPos;
static int popup_check(const char *tag, HWND popup, UINT *stateOut);

static int open_action(const char *suffix, HWND *popupOut, int *opened)
{
    HMENU bar, sub;
    HWND popup = NULL;
    DWORD start;
    int pos, live, rc;
    UINT state = 0;
    if ((rc = same_main("menu")) != 0)
        return -rc;
    if (!bring_front("menu"))
        return -fail(90, "foreground-menu");
    bar = GetMenu(mainWindow);
    pos = action_position(bar);
    sub = pos >= 0 ? GetSubMenu(bar, pos) : NULL;
    if (!sub)
        return -fail(92, "no-action-menu");
    if (opened) {
        EnumWindows(find_popup, (LPARAM)&popup);
        if (popup) {
            *popupOut = popup;
            *opened = 1;
            return -fail(90, "menu-already-open");
        }
        if (!post(mainWindow, WM_SYSCOMMAND, SC_KEYMENU, 'a'))
            return -fail(90, "menu-inspection-open");
        *opened = 1;
    } else {
        keybd_event(VK_MENU, 0, 0, 0);
        key('A');
        keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    }
    start = GetTickCount();
    do {
        EnumWindows(find_popup, (LPARAM)&popup);
        if (popup)
            break;
        Sleep(50);
    } while (GetTickCount() - start < 3000);
    if (!popup)
        return -fail(90, "menu-popup");
    *popupOut = popup;
    Sleep(150);
    actionBar = bar;
    actionSub = sub;
    actionPos = pos;
    live = popup_check("MENUPOPUP", popup, &state);
    if (live < 0)
        return live;
    if (!live)
        return -fail(90, "menu-not-live");
    emit("E0 GUIEJ MENU%s %lu %s via=popup popup=%08lX", suffix, GetTickCount(),
         state & (MF_GRAYED | MF_DISABLED) ? "GRAYED" : "ENABLED", (DWORD)popup);
    return (int)state;
}

/* Is `popup` this window's open Action submenu, in front, and what does the
   submenu say of Safely Remove? MN_GETHMENU may answer 0 on 98 SE; then
   GetMenuBarInfo (resolved at run time) must name the popup with the Action
   item focused. Emits one `tag` line; returns 1 live, 0 not, negative rc. */
static int popup_check(const char *tag, HWND popup, UINT *stateOut)
{
    BARINFO barinfo = (BARINFO)GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetMenuBarInfo");
    BarInfo mbi;
    DWORD mn = 0, e1, e2;
    int live, bi = 0, front;
    UINT state;
    BOOL info;
    MENUITEMINFOA item;
    SendMessageTimeoutA(popup, MN_GETHMENU_, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 500, &mn);
    ZeroMemory(&mbi, sizeof(mbi));
    mbi.cbSize = sizeof(mbi);
    if (barinfo)
        bi = barinfo(mainWindow, OBJID_MENU_, actionPos + 1, &mbi);
    front = GetForegroundWindow() == mainWindow;
    live = IsWindowVisible(popup) && front && GetMenu(mainWindow) == actionBar &&
           ((HMENU)mn == actionSub || (bi && mbi.hwndMenu == popup && (mbi.flags & 2)));
    ZeroMemory(&item, sizeof(item));
    item.cbSize = sizeof(item);
    item.fMask = MIIM_STATE | MIIM_ID;
    SetLastError(0);
    info = GetMenuItemInfoA(actionSub, IDM_EJECT, FALSE, &item);
    e1 = GetLastError();
    SetLastError(0);
    state = GetMenuState(actionSub, IDM_EJECT, MF_BYCOMMAND);
    e2 = GetLastError();
    emit("E0 GUIEJ %s %lu pos=%d popup=%08lX mn=%08lX sub=%08lX bi=%d barpopup=%08lX focused=%lu front=%d live=%d state=%04X getinfo=%d info=%04X err=%lu/%lu",
         tag, GetTickCount(), actionPos, (DWORD)popup, mn, (DWORD)actionSub, bi,
         (DWORD)mbi.hwndMenu, (mbi.flags >> 1) & 1, front, live, state, info, item.fState, e1, e2);
    if (state == (UINT)-1 || (info && ((state ^ item.fState) & (MF_GRAYED | MF_DISABLED))))
        return -fail(92, "menu-state");
    *stateOut = state;
    return live;
}

/* Cancel only the Tree menu loop, even if another window took focus. */
static void cancel_inspection(HWND popup)
{
    DWORD pid = 0, reply = 0, start;
    int sent;
    GetWindowThreadProcessId(mainWindow, &pid);
    sent = pid == treePid && same_class(mainWindow, "RdcuTrMain") &&
           SendMessageTimeoutA(mainWindow, WM_CANCELMODE, 0, 0,
                               SMTO_ABORTIFHUNG | SMTO_BLOCK, 500, &reply);
    start = GetTickCount();
    while (sent && popup && IsWindowVisible(popup) && GetTickCount() - start < 500)
        Sleep(50);
    emit("E0 GUIEJ PORT_MENU_CLOSED %lu sent=%d visible=%d", GetTickCount(), sent,
         popup && IsWindowVisible(popup));
}

static void close_menu(void)
{
    key(VK_ESCAPE);
    Sleep(150);
    key(VK_ESCAPE);
    Sleep(250);
}

struct row_text {
    TVITEMA item;
    char label[512];
};

/* TVM_GETITEMA does not marshal pointers. On 9x only, both its argument and
   text buffer can live in a file view in the shared 2-3 GB arena (KB 125713). */
static int row_labels(int pass, const HTREEITEM *items, int first, int end, int verify_disk)
{
    struct row_text *view = NULL;
    HANDLE mapping = NULL;
    DWORD begin = GetTickCount(), reply;
    int i = first;
    if (GetVersion() & 0x80000000UL) {
        mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
                                     sizeof(*view), NULL);
        if (mapping)
            view = (struct row_text *)MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(*view));
    }
    if (view && (DWORD)view >= 0x80000000UL && (DWORD)view < 0xC0000000UL) {
        for (; i < end && GetTickCount() - begin < 8000; ++i) {
            char label[512];
            ZeroMemory(view, sizeof(*view));
            view->item.mask = TVIF_TEXT;
            view->item.hItem = items[i];
            view->item.pszText = view->label;
            view->item.cchTextMax = sizeof(view->label);
            if (!send_ms(tree, TVM_GETITEMA, 0, (LPARAM)&view->item, 500, &reply)) {
                /* A receiver that timed out may still be using this view. */
                view = NULL;
                break;
            }
            if (!reply || view->item.pszText != view->label ||
                !memchr(view->label, 0, sizeof(view->label)))
                break;
            excerpt(label, sizeof(label), view->label);
            emit("E0 GUIEJ ROW_LABEL %lu %d %d %s", GetTickCount(), pass, i + 1, label);
            if (verify_disk && !disk_port_label(label))
                break;
        }
    }
    if (view)
        UnmapViewOfFile(view);
    if (mapping)
        CloseHandle(mapping);
    emit("E0 GUIEJ ROW_LABELS %lu %d %d/%d", GetTickCount(), pass, i - first, end - first);
    return i - first;
}

/* The scan already journaled each item's details heading and Instance ID.
   On zero matches a unique USB port can supply additional read-only evidence. */
static void zero_match_evidence(int pass, HTREEITEM port, int portIndex,
                                const HTREEITEM *items, int n)
{
    HWND popup = NULL;
    int opened = 0;
    char id[512];
    if (same_main("no-match") || !bring_front("no-match")) {
        fail(89, "shot-no-match");
        return;
    }
    row_labels(pass, items, 0, n, 0);
    if (port && select_item(port)) {
        instance_of(id, sizeof(id));
        if (live_target(id, 0, pass - 1) && !strncmp(details, "USB port ", 9)) {
            emit("E0 GUIEJ PORT_ROW %lu %d %d id=%s", GetTickCount(), pass, portIndex, id);
            text_lines(pass == 1 ? "PORT_DETAIL" : "PORT_DETAIL2", details);
        } else {
            port = NULL;
        }
    } else {
        port = NULL;
    }
    if (!checkpoint(pass == 1 ? "no-match" : "no-match2"))
        fail(89, "shot-no-match");
    if (port && relative_item(TVGN_CARET, NULL) == port) {
        open_action(pass == 1 ? "_PORT" : "_PORT2", &popup, &opened);
        if (opened)
            cancel_inspection(popup);
    }
}

/* ---- dialogs ---------------------------------------------------------- */

struct dialog_search {
    HWND dialog;
    int confirm;
    int quiet;
};

static int dialog_identity(HWND w, int confirm, char *title, DWORD cap)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == treePid && GetWindow(w, GW_OWNER) == mainWindow &&
           IsWindowVisible(w) && same_class(w, "#32770") &&
           GetWindowTextA(w, title, cap) &&
           !_stricmp(title, confirm ? "Stop a USB device" : "RDC USB Tree");
}

static BOOL CALLBACK find_dialog(HWND w, LPARAM param)
{
    struct dialog_search *search = (struct dialog_search *)param;
    char title[128];
    if (!dialog_identity(w, search->confirm, title, sizeof(title)))
        return TRUE;
    if (!search->quiet && !quietLog)
        emit("E0 GUIEJ WINDOW %lu pid=%lu hwnd=%08lX class=#32770 title=%s", GetTickCount(), treePid,
             (DWORD)w, title);
    search->dialog = w;
    return FALSE;
}

static BOOL CALLBACK dialog_body(HWND w, LPARAM param)
{
    char *out = (char *)param;
    size_t used = strlen(out);
    if (same_class(w, "Static") && (GetWindowLongA(w, GWL_STYLE) & 0x1f) != SS_ICON) {
        if (used) {
            if (used >= TEXT_CAP - 2) return FALSE;
            out[used++] = '\n';
            out[used] = 0;
        }
        if (!get_text(w, out + used, (DWORD)(TEXT_CAP - used))) {
            failedMessage = 1;
            return FALSE;
        }
    }
    return TRUE;
}

static HWND visible_dialog(int confirm)
{
    struct dialog_search search;
    search.confirm = confirm;
    search.quiet = 0;
    search.dialog = NULL;
    EnumWindows(find_dialog, (LPARAM)&search);
    return search.dialog;
}

static HWND visible_dialog_quiet(void)
{
    struct dialog_search search;
    search.confirm = 0;
    search.quiet = 1;
    search.dialog = NULL;
    EnumWindows(find_dialog, (LPARAM)&search);
    return search.dialog;
}

static int read_dialog(HWND dialog, char *body)
{
    body[0] = 0;
    EnumChildWindows(dialog, dialog_body, (LPARAM)body);
    return !failedMessage && *body;
}

/* One numbered WM_NULL sample, timed on the send alone (the journal write
   comes after). The last field says what the sample may stand for:
   0 a sample of the Tree's work, 1 a result box was up right after the send
   (its modal loop may have answered), 2 taken right after the click or post,
   before the Tree can have started the work (a pre-handler answer). Only 0
   counts as an answer of the work. */
/* The stop devnode must still be started after the WM_NULL returned.
   A removal observed during the polling gap cannot credit that reply. */
static DWORD stopComplete;
static int stopWatching;

static void stop_state(DWORD seq)
{
    DWORD cr, status, problem, tick;
    int state;
    if (!stopWatching || stopComplete)
        return;
    state = stop_devnode(&cr, &status, &problem);
    tick = GetTickCount();
    if (state < 0) {
        stopComplete = tick;
        emit("E0 GUIEJ STOP_COMPLETE %lu cr=%08lX status=%08lX problem=%lu id=%s",
             tick, cr, status, problem, stop_usb_id());
    } else if (state > 0 && seq) {
        emit("E0 GUIEJ STOP_PENDING %lu seq=%lu id=%s", tick, seq, stop_usb_id());
    }
}

static DWORD probe(const char *kind, int flag)
{
    DWORD reply, begin, end;
    LRESULT ok;
    begin = GetTickCount();
    ok = SendMessageTimeoutA(mainWindow, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 100, &reply);
    end = GetTickCount();
    if (!flag && !strcmp(kind, "stop") && visible_dialog_quiet() != NULL)
        flag = 1;
    emit("E0 GUIEJ PROBE %s %lu %lu %d %lu %d", kind, ++probeSeq, begin, ok != 0, end - begin, flag);
    if (!flag && !strcmp(kind, "stop"))
        stop_state(probeSeq);
    return begin;
}

/* Waits out the 250 ms cadence; while the stop's confirmation is still up
   it looks every 10 ms, so STOP_BEGIN is stamped when the box closes. */
static void pace_watch(DWORD begin, HWND confirmation, DWORD *began, const char *suffix)
{
    while (GetTickCount() - begin < 250) {
        if (began && !*began && confirmation && !IsWindow(confirmation)) {
            *began = GetTickCount();
            emit("E0 GUIEJ STOP_BEGIN%s %lu", suffix, *began);
        }
        Sleep(10);
    }
}

static void pace(DWORD begin)
{
    pace_watch(begin, NULL, NULL, "");
}

static int click_default(HWND dialog, int confirm)
{
    DWORD reply;
    HWND button;
    UINT id;
    if (!send_timed(dialog, DM_GETDEFID, 0, 0, &reply) || HIWORD(reply) != DC_HASDEFID)
        return 0;
    id = LOWORD(reply);
    if (id != IDOK && (!confirm || id != IDYES))
        return 0;
    if (confirm && !GetDlgItem(dialog, IDCANCEL) && !GetDlgItem(dialog, IDNO))
        return 0;
    button = GetDlgItem(dialog, id);
    if (!button || !same_class(button, "Button") || !IsWindowEnabled(button))
        return 0;
    return post(dialog, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)button);
}

static int result_in_front(HWND dialog, const char *suffix)
{
    char title[128] = "", klass[64] = "", excerpt_title[128];
    DWORD pid = 0;
    HWND owner, front;
    int visible;
    if (!IsWindow(dialog))
        return 0;
    GetWindowThreadProcessId(dialog, &pid);
    owner = GetWindow(dialog, GW_OWNER);
    front = GetForegroundWindow();
    visible = IsWindowVisible(dialog);
    GetClassNameA(dialog, klass, sizeof(klass));
    GetWindowTextA(dialog, title, sizeof(title));
    if (pid == treePid && owner == mainWindow && front == dialog && visible &&
        !_stricmp(klass, "#32770") && !_stricmp(title, "RDC USB Tree"))
        return 1;
    excerpt(excerpt_title, sizeof(excerpt_title), title);
    emit("E0 GUIEJ RESULT_MISMATCH%s %lu hwnd=%08lX pid=%lu expectedPid=%lu owner=%08lX expectedOwner=%08lX front=%08lX visible=%d class=%s title=%s",
         suffix, GetTickCount(), (DWORD)dialog, pid, treePid, (DWORD)owner, (DWORD)mainWindow,
         (DWORD)front, visible, klass[0] ? klass : "-", excerpt_title[0] ? excerpt_title : "-");
    return 0;
}

static int dismiss(HWND dialog, const char *suffix)
{
    DWORD reply, start;
    HWND button;
    char klass[64] = "";
    int visible, enabled, valid;
    if (!result_in_front(dialog, suffix) ||
        !send_timed(dialog, DM_GETDEFID, 0, 0, &reply) ||
        HIWORD(reply) != DC_HASDEFID || LOWORD(reply) != IDOK)
        goto wait_closed;
    button = GetDlgItem(dialog, IDOK);
    if (button)
        GetClassNameA(button, klass, sizeof(klass));
    visible = button && IsWindowVisible(button);
    enabled = button && IsWindowEnabled(button);
    valid = visible && enabled && GetParent(button) == dialog && !_stricmp(klass, "Button");
    emit("E0 GUIEJ RESULT_OK%s %lu hwnd=%08lX class=%s visible=%d enabled=%d valid=%d",
         suffix, GetTickCount(), (DWORD)button, klass[0] ? klass : "-", visible, enabled, valid);
    if (valid) {
        if (!result_in_front(dialog, suffix))
            goto wait_closed;
        if (post(dialog, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), (LPARAM)button)) {
            start = GetTickCount();
            while (IsWindow(dialog) && GetTickCount() - start < 1500)
                Sleep(50);
        }
    }
    if (result_in_front(dialog, suffix)) {
        key(VK_RETURN);
        emit("E0 GUIEJ RESULT_ENTER%s %lu hwnd=%08lX", suffix, GetTickCount(), (DWORD)dialog);
    }
wait_closed:
    start = GetTickCount();
    while (IsWindow(dialog) && GetTickCount() - start < 5000)
        Sleep(50);
    emit("E0 GUIEJ RESULT_CLOSED%s %lu %d", suffix, GetTickCount(), !IsWindow(dialog));
    return !IsWindow(dialog);
}

static void first_gone(const char *when);
static void dev_mark(const char *when);

/* The confirmation's identity record: read from the live dialog by window
   text (WM_GETTEXT, never OCR), with its HWND, owner HWND, process and the
   Instance ID of the node the stop was started for. */
struct confirmation {
    DWORD tick, pid;
    HWND dialog, owner;
    char body[TEXT_CAP];
};

static int capture_confirmation(HWND dialog, struct confirmation *record)
{
    if (!read_dialog(dialog, record->body))
        return 0;
    record->tick = GetTickCount();
    record->dialog = dialog;
    record->owner = GetWindow(dialog, GW_OWNER);
    record->pid = 0;
    GetWindowThreadProcessId(dialog, &record->pid);
    return IsWindow(dialog) && record->pid != 0;
}

static void confirm_record(const char *suffix, const struct confirmation *record, const char *id)
{
    char tag[24], ask[700];
    emit("E0 GUIEJ CONFIRMDLG%s %lu hwnd=%08lX owner=%08lX pid=%lu id=%s", suffix, record->tick,
         (DWORD)record->dialog, (DWORD)record->owner, record->pid, id);
    sprintf(tag, "CONFIRM_LINE%s", suffix);
    text_lines(tag, record->body);
    excerpt(ask, sizeof(ask), record->body);
    emit("E0 GUIEJ CONFIRM%s %lu %s", suffix, GetTickCount(), ask);
}

static void dev_receipts(void);
static int soft_text(char *out, DWORD cap);

/* WM_GETTEXT is a bounded system message. If this common control does
   not expose its status string on the guest, the verdict stays unproven. */
static int stop_busy(void)
{
    char text[192];
    DWORD copied = 0;
    text[0] = 0;
    return statusBar && SendMessageTimeoutA(statusBar, WM_GETTEXT, sizeof(text), (LPARAM)text,
                 SMTO_ABORTIFHUNG | SMTO_BLOCK, 100, &copied) &&
           copied == sizeof("Stopping the USB device...") - 1 &&
           !strcmp(text, "Stopping the USB device...");
}

/* The confirmation, answer, stop probes, result
   and the drive letter's removal. First stop: ANSWER is journaled before the
   click is posted (the hold compares receipts after it). Leg D's second stop
   ("2") is answered at once with the per-message records off, ANSWER2 after
   the click is posted (its 1.5 s bound ends at the posted click); there is no
   time for its confirmation screenshot, so its evidence is the confirmation
   text record. */
static int run_stop(const char *suffix, const char *letter, const char *model, const char *serial,
                    const char *id)
{
    static struct confirmation saved;
    HWND confirmation, dialog = NULL;
    DWORD start, began = 0, at, seen, working = 0;
    int second = !strcmp(suffix, "2");
    int watch = responsive && !second, idle = 0, rc = 0;
    DWORD cr, status, problem, mask, bit;
    UINT driveType;
    char answer[700], shot[24], tag[24];
    char root[] = "X:\\";
    confirmation = NULL;
    start = GetTickCount();
    do {
        confirmation = visible_dialog(1);
        if (confirmation && capture_confirmation(confirmation, &saved))
            break;
        confirmation = NULL;
        Sleep(second ? 20 : 100);
    } while (!failedMessage && GetTickCount() - start < 45000);
    if (!confirmation)
        return fail(failedMessage ? 92 : 95, "confirm-wait");
    if (saved.pid != treePid || saved.owner != mainWindow || !find_text(saved.body, "These devices will stop:") || !has_token(saved.body, letter) ||
        (!has_token(saved.body, model) && !has_token(saved.body, serial)) ||
        (disk_bound && !disk_confirmation(saved.body, letter))) {
        quietLog = 0;
        confirm_record(suffix, &saved, id);
        return fail(95, "confirm-identity");
    }
    if (!second) {
        confirm_record(suffix, &saved, id);
        sprintf(shot, "confirm%s", suffix);
        if (!checkpoint(shot))
            return fail(89, "shot-confirm");
        if (held && !arm_hold())
            return fail(98, "hold-arm");
        if (watch)
            idle = !stop_busy() && stop_devnode(&cr, &status, &problem) > 0;
        stopWatching = watch && idle;
        stopComplete = 0;
        emit("E0 GUIEJ ANSWER%s %lu", suffix, GetTickCount());
        if (!click_default(confirmation, 1)) {
            return fail(95, "confirm-click");
        }
    } else {
        dev_mark("preanswer");
        if (!click_default(confirmation, 1)) {
            quietLog = 0;
            return fail(95, "confirm-click");
        }
        emit("E0 GUIEJ ANSWER%s %lu", suffix, GetTickCount());
        quietLog = 0;
    }
    at = probe("stop", 2);
    if (second) {
        dev_mark("answer");
        first_gone("answer");
        confirm_record(suffix, &saved, id);
    }
    pace_watch(at, confirmation, &began, suffix);
    start = GetTickCount();
    for (;;) {
        if (!began && !IsWindow(confirmation)) {
            began = GetTickCount();
            emit("E0 GUIEJ STOP_BEGIN%s %lu", suffix, began);
        }
        if (began && stopWatching && !working && !stopComplete && stop_busy()) {
            working = GetTickCount();
            emit("E0 GUIEJ STOP_STARTED %lu id=%s", working, stop_usb_id());
        }
        stop_state(0);
        if (began && (dialog = visible_dialog(0)) != NULL)
            break;
        if (GetTickCount() - start >= 180000) {
            rc = fail(96, "result-wait");
            goto drive_map;
        }
        at = probe("stop", watch && (!working || stopComplete) ? 2 : 0);
        pace_watch(at, confirmation, &began, suffix);
    }
    seen = GetTickCount();
    stopWatching = 0;
    emit("E0 GUIEJ RESULT_SEEN%s %lu", suffix, seen);
    if (second) {
        dev_mark("result");
        first_gone("result");
        dev_receipts();
    }
    if (read_dialog(dialog, resultText)) {
        sprintf(tag, "RESULT_LINE%s", suffix);
        text_lines(tag, resultText);
        excerpt(answer, sizeof(answer), resultText);
        emit("E0 GUIEJ RESULT%s %lu %s", suffix, GetTickCount(), answer);
    } else {
        rc = fail(92, "result-read");
    }
    sprintf(shot, "result%s", suffix);
    if (!checkpoint(shot) && !rc)
        rc = fail(89, "shot-result");
    if (!dismiss(dialog, suffix) && !rc)
        rc = fail(96, "result-click");

drive_map:
    stopWatching = 0;
    root[0] = letter[0];
    bit = 1UL << (toupper((unsigned char)letter[0]) - 'A');
    start = GetTickCount();
    for (;;) {
        driveType = GetDriveTypeA(root);
        mask = GetLogicalDrives();
        if ((driveType == DRIVE_NO_ROOT_DIR && mask && !(mask & bit)) ||
            GetTickCount() - start >= 60000)
            break;
        Sleep(250);
    }
    emit("E0 GUIEJ DRIVE_MAP%s %lu %s type=%u mask=%08lX", suffix, GetTickCount(),
         letter, driveType, mask);
    if (driveType != DRIVE_NO_ROOT_DIR || !mask || (mask & bit)) {
        emit("E0 GUIEJ DRIVE_PRESENT%s %lu %s", suffix, GetTickCount(), letter);
        return rc ? rc : 96;
    }
    emit("E0 GUIEJ DRIVE_GONE%s %lu %s", suffix, GetTickCount(), letter);
    sprintf(shot, "drive-gone%s", suffix);
    if (!checkpoint(shot) && !rc)
        rc = fail(89, "shot-drive-gone");
    return rc;
}

/* The Details text without failing the run on a slow read: a timed-out
   read here is retried at the next sample (the bounded rules of get_text). */
static int soft_text(char *out, DWORD cap)
{
    DWORD length = 0, copied = 0, requested;
    if (!SendMessageTimeoutA(edit, WM_GETTEXTLENGTH, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 100, &length))
        return 0;
    requested = length < cap ? length + 1 : cap;
    if (requested > 0x7FFF)
        requested = 0x7FFF;
    out[0] = 0;
    if (!SendMessageTimeoutA(edit, WM_GETTEXT, requested, (LPARAM)out, SMTO_ABORTIFHUNG | SMTO_BLOCK, 100,
                             &copied))
        return 0;
    out[requested - 1] = 0;
    return length < requested && copied == strlen(out);
}

/* View > Descriptors is synchronous. Changed Details proves the handler
   ran, but the pane is written at the end. No probe during the read can
   be certified on this build. Poll the pane independently of WM_NULL. */
static int read_descriptors(void)
{
    DWORD posted, seen;
    if (held) {
        emit("E0 GUIEJ ERROR %lu phase=descriptor-held rc=98 failedMessage=0", GetTickCount());
        return 98;
    }
    if (!get_text(edit, previous, sizeof(previous)))
        return fail(92, "descriptor-before");
    if (find_text(previous, "Device descriptor"))
        return fail(97, "descriptor-already-on");
    posted = GetTickCount();
    if (!post(mainWindow, WM_COMMAND, IDM_DESCRIPTORS, 0))
        return fail(97, "descriptor-post");
    emit("E0 GUIEJ DESC_POST %lu", posted);
    pace(probe("desc", 2));
    do {
        if (soft_text(details, sizeof(details)) && strcmp(details, previous) &&
            find_text(details, "Device descriptor")) {
            seen = GetTickCount();
            emit("E0 GUIEJ DESC_BEGIN %lu before=%lu source=pane", seen, (DWORD)strlen(previous));
            emit("E0 GUIEJ DESC_SEEN %lu", seen);
            text_lines("DESCRIPTORS", details);
            emit("E0 GUIEJ DESC_FRESH %lu changed=1 length=%lu", GetTickCount(), (DWORD)strlen(details));
            emit("E0 GUIEJ DESC_END %lu", GetTickCount());
            return checkpoint("descriptors") ? 0 : fail(97, "descriptor-shot");
        }
        Sleep(10);
    } while (GetTickCount() - posted < 30000);
    return fail(97, "descriptor-text");
}

/* ---- the legs --------------------------------------------------------- */

static int first_stop(HTREEITEM selected, const char *letter, const char *model, const char *serial)
{
    HWND popup = NULL;
    UINT now = 0;
    int state, rc, live;
    if (!select_item(selected))
        return fail(92, "reselect");
    if (strcmp(details, targetText))
        return fail(94, "target-details-changed");
    if ((rc = same_main("before-menu")) != 0)
        return rc;
    if (!bring_front("selected"))
        return fail(90, "foreground");
    if (!checkpoint("selected"))
        return fail(89, "shot-selected");
    state = open_action("", &popup, NULL);
    if (state < 0)
        return -state;
    if (!checkpoint("menu"))
        return fail(89, "shot-menu");
    if (state & (MF_GRAYED | MF_DISABLED)) {
        close_menu();
        return fail(94, "menu-grayed");
    }
    if (descriptor) {
        close_menu();
        return read_descriptors();
    }
    /* At dispatch: the same window, the same popup still this window's live
       Action submenu in front, Safely Remove still enabled, the caret on the
       target. Then its mnemonic S. */
    if ((rc = same_main("dispatch")) != 0)
        return rc;
    live = popup_check("MENUCHECK", popup, &now);
    if (live < 0)
        return -live;
    if (!live || (now & (MF_GRAYED | MF_DISABLED)) || relative_item(TVGN_CARET, NULL) != selected) {
        close_menu();
        return fail(92, "menu-changed-before-dispatch");
    }
    key('S');
    emit("E0 GUIEJ INVOKE %lu via=popup-key", GetTickCount());
    return run_stop("", letter, model, serial, targetId);
}

/* Leg D: the second disk is located and selected before the first is
   unplugged; "before" device-change counts are stamped; the host takes the
   detach screenshot, unplugs the first disk and presses F11 as soon as QEMU
   no longer lists it; from the acknowledgement to ANSWER2 the per-message
   records are off; the selected node is checked to still be the second
   disk's own node (its Instance ID) and Del (the Tree's accelerator) is
   pressed at once. */
static int second_stop(const char *row2, const char *letter2, const char *model,
                       const char *serial2)
{
    HTREEITEM item2 = NULL, caret;
    DWORD acked, sent;
    char id[512], want[512];
    int rc;
    rc = scan(2, 1, row2, &item2, targetText);
    if (rc)
        return rc;
    if (!select_item(item2) || strcmp(details, targetText))
        return fail(94, "second-select");
    instance_of(want, sizeof(want));
    if (!bring_front("second"))
        return fail(90, "foreground-second");
    dev_mark("before");
    first_gone("before");
    if (!checkpoint("detach"))
        return fail(89, "shot-detach");
    acked = GetTickCount();
    quietLog = 1;
    dev_mark("ack");
    if (GetForegroundWindow() != mainWindow && !bring_front("second-fast")) {
        quietLog = 0;
        return fail(90, "foreground-second-fast");
    }
    caret = relative_item(TVGN_CARET, NULL);
    if (caret != item2 || !get_text(edit, details, sizeof(details))) {
        quietLog = 0;
        return fail(94, "second-caret-moved");
    }
    instance_of(id, sizeof(id));
    if (_stricmp(id, want) || !live_target(id, !_stricmp(row2, "disk"), 1)) {
        quietLog = 0;
        return fail(94, "second-identity");
    }
    key(VK_DELETE);
    sent = GetTickCount();
    emit("E0 GUIEJ DISPATCH %lu after=%lu via=del id=%s", sent, sent - acked, id);
    dev_mark("dispatch");
    rc = run_stop("2", letter2, model, serial2, id);
    quietLog = 0;
    return rc;
}

#include "guest_probe.h"

static int bound_disk_row(const char *id)
{
    return disk_bound && (!_stricmp(id, disk_proof.id) || !_stricmp(id, disk_proof.bridge));
}

static int disk_port_label(const char *label)
{
    char prefix[24], *end;
    unsigned long port;
    if (strncmp(details, "USB port ", 9) || !isdigit((unsigned char)details[9]))
        return 0;
    port = strtoul(details + 9, &end, 10);
    if (!port || strncmp(end, " on ", 4))
        return 0;
    sprintf(prefix, "[Port %lu", port);
    return !strncmp(label, prefix, strlen(prefix)) &&
           (label[strlen(prefix)] == ',' || label[strlen(prefix)] == ']') &&
           (has_token(label, disk_proof.name) ||
            (disk_proof.friendly[0] && has_token(label, disk_proof.friendly)));
}

/* Match separate indented stop-set members to the live bridge and disk. */
static int disk_stop_set(const char *body, const char *letter, const char *usb)
{
    char line[820], name[256], bridge[256];
    const char *p = strstr(body, "\nThese devices will stop:");
    int bridge_seen = 0, disk_seen = 0, usb_seen = 0, members = 0;
    one_line(line, sizeof(line), body);
    if (!p || !has_token(line, letter))
        return 0;
    excerpt(name, sizeof(name), disk_proof.name);
    excerpt(bridge, sizeof(bridge), disk_proof.bridge_name);
    while ((p = strchr(p + 1, '\n')) != NULL && !strncmp(p + 1, "    ", 4)) {
        ++members;
        one_line(line, sizeof(line), p + 5);
        trim_disk_name(line);
        if (!_stricmp(line, bridge))
            ++bridge_seen;
        if (!_stricmp(line, name))
            ++disk_seen;
        if (usb && !_stricmp(line, usb))
            ++usb_seen;
    }
    return bridge_seen == 1 && disk_seen == 1 && _stricmp(name, bridge) &&
           (!usb || (members == 3 && usb_seen == 1 &&
                     _stricmp(usb, name) && _stricmp(usb, bridge)));
}

static int disk_confirmation(const char *body, const char *letter)
{
    return disk_stop_set(body, letter, NULL);
}

static int disk_cli_confirmation(const char *body, const char *letter)
{
    char usb[256], heading[820];
    const char *p;
    if (!disk_property(chains[0].usb, "DeviceDesc", usb, sizeof(usb)) || !*usb)
        return 0;
    trim_disk_name(usb);
    one_line(heading, sizeof(heading), body);
    if (!has_token(heading, disk_proof.name) &&
        !(disk_proof.friendly[0] && has_token(heading, disk_proof.friendly)))
        return 0;
    for (p = heading; p[0] && p[1]; ++p)
        if (p[0] >= 'A' && p[0] <= 'Z' && p[1] == ':' && p[0] != letter[0])
            return 0;
    return disk_stop_set(body, letter, usb);
}
#include "guest_hold.h"

static const char *stop_usb_id(void)
{
    return chains[0].usb;
}

/* Started -> removed or no longer started is the worker's CONFIGMG
   transition. Treat other CONFIGMG errors as unknown. */
static int stop_devnode(DWORD *cr, DWORD *status, DWORD *problem)
{
    DWORD node;
    *status = *problem = 0;
    if (!cm_locate || !cm_status || !*stop_usb_id())
        return 0;
    *cr = cm_locate(&node, (char *)stop_usb_id(), 0);
    if (*cr == 0) {
        *cr = cm_status(status, problem, node, 0);
        if (*cr == 0)
            return (*status & 8) ? (*problem ? 0 : 1) : -1;
    }
    return *cr == 0x0DUL ? -1 : 0;
}

/* ---- leg E: RDCUTR32 /eject from the command line --------------------- */

static DWORD cliPid;

struct window_reading {
    DWORD pid, ownerPid;
    HWND owner;
    int visible, minimized;
    char klass[64], title[256];
};

static void window_reading(HWND w, struct window_reading *r)
{
    ZeroMemory(r, sizeof(*r));
    GetWindowThreadProcessId(w, &r->pid);
    r->owner = GetWindow(w, GW_OWNER);
    if (r->owner)
        GetWindowThreadProcessId(r->owner, &r->ownerPid);
    r->visible = IsWindowVisible(w) != 0;
    r->minimized = IsIconic(w) != 0;
    GetClassNameA(w, r->klass, sizeof(r->klass));
    /* Foreign top-level captions are retrieved without sending WM_GETTEXT. */
    GetWindowTextA(w, r->title, sizeof(r->title));
}

/* ASCII E9 diagnostics remain independent of E0HELP's framed heartbeat
   and its journal, which it does not drain until after SD GO. */
static void settle_note(const char *format, ...)
{
    char line[512];
    char *p;
    va_list args;
    strcpy(line, "TFSETTLE ");
    va_start(args, format);
    _vsnprintf(line + 9, sizeof(line) - 11, format, args);
    va_end(args);
    line[sizeof(line) - 2] = 0;
    strcat(line, "\n");
    for (p = line; *p; ++p) {
        unsigned char value = (unsigned char)*p;
        __asm {
            mov dx, 0e9h
            mov al, value
            out dx, al
        }
    }
}

struct settle_windows {
    DWORD start;
    unsigned count;
};

static BOOL CALLBACK settle_window(HWND w, LPARAM param)
{
    struct settle_windows *s = (struct settle_windows *)param;
    struct window_reading info;
    char title[256], image[MAX_PATH], process[64];
    const char *name;
    if (s->count == 192 || GetTickCount() - s->start >= 4000)
        return FALSE;
    window_reading(w, &info);
    if (!IsWindow(w))
        return TRUE;
    excerpt(title, sizeof(title), info.title);
    image[0] = 0;
    if (info.pid)
        process_image(info.pid, NULL, NULL, image, sizeof(image));
    name = strrchr(image, '\\');
    excerpt(process, sizeof(process), name ? name + 1 : image);
    settle_note("WINDOW %u hwnd=%08lX owner=%08lX ownerPid=%lu pid=%lu visible=%d minimized=%d process=%s class=%s title=%s",
                ++s->count, (DWORD)w, (DWORD)info.owner, info.ownerPid, info.pid,
                info.visible, info.minimized, process, info.klass, title);
    return TRUE;
}

static DWORD WINAPI settle_inventory(LPVOID unused)
{
    struct settle_windows s;
    BOOL complete;
    (void)unused;
    s.start = GetTickCount();
    s.count = 0;
    settle_note("BEGIN tick=%lu", s.start);
    complete = EnumWindows(settle_window, (LPARAM)&s);
    settle_note("WINDOWS count=%u complete=%d", s.count, complete != 0);
    settle_cm_inventory();
    settle_note("END tick=%lu", GetTickCount());
    return 0;
}

static int settle_watch(void)
{
    /* The host sends this system hotkey only after 300 s without SD GO.
       No keyboard input is forwarded or injected by the guest probe. */
    DWORD start = GetTickCount(), id, wait;
    MSG msg;
    HANDLE thread;
    unsigned char port;
    if (!(GetVersion() & 0x80000000UL))
        return 0;
    __try {
        __asm {
            mov dx, 0e9h
            in al, dx
            mov port, al
        }
    } __except (GetExceptionCode() == EXCEPTION_PRIV_INSTRUCTION ?
                EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return 0;
    }
    if (port != 0xe9)
        return 0;
    FreeConsole();
    PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE);
    if (!RegisterHotKey(NULL, 1, MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_F10)) {
        settle_note("UNAVAILABLE hotkeyError=%lu", GetLastError());
        return 0;
    }
    settle_note("READY tick=%lu", start);
    while (GetTickCount() - start < 2700000UL) {
        if (PeekMessageA(&msg, NULL, WM_HOTKEY, WM_HOTKEY, PM_REMOVE) && msg.wParam == 1) {
            thread = CreateThread(NULL, 0, settle_inventory, NULL, 0, &id);
            if (thread) {
                wait = WaitForSingleObject(thread, 12000);
                CloseHandle(thread);
                if (wait != WAIT_OBJECT_0)
                    settle_note("INCOMPLETE workerWait=%08lX", wait);
            } else {
                settle_note("UNAVAILABLE workerError=%lu", GetLastError());
            }
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 500, QS_HOTKEY);
    }
    UnregisterHotKey(NULL, 1);
    return 0;
}

static BOOL CALLBACK find_cli_dialog(HWND w, LPARAM param)
{
    DWORD pid = 0;
    HWND *dialog = (HWND *)param;
    GetWindowThreadProcessId(w, &pid);
    if (pid == cliPid && IsWindowVisible(w) && same_class(w, "#32770")) {
        if (*dialog) {
            *dialog = NULL;
            return FALSE;
        }
        *dialog = w;
    }
    return TRUE;
}

static int cli_confirmation(const char *title, const struct confirmation *record, const char *letter)
{
    char head[820];
    size_t length;
    one_line(head, sizeof(head), record->body);
    length = strlen(head);
    return !_stricmp(title, "Stop a USB device") && !strncmp(head, "Stop ", 5) &&
           length > 6 && head[length - 1] == '?' && has_token(head, letter) &&
           find_text(record->body, "These devices will stop:") &&
           find_text(record->body, "Close any program that uses them first.") &&
           ((GetDlgItem(record->dialog, IDOK) && GetDlgItem(record->dialog, IDCANCEL) &&
             !GetDlgItem(record->dialog, IDYES) && !GetDlgItem(record->dialog, IDNO)) ||
            (GetDlgItem(record->dialog, IDYES) && GetDlgItem(record->dialog, IDNO) &&
             !GetDlgItem(record->dialog, IDOK) && !GetDlgItem(record->dialog, IDCANCEL)));
}

struct cli_reading {
    const char *suffix;
    DWORD number, started;
    unsigned windows, dialogs, children;
    int complete;
};

static int cli_budget(struct cli_reading *r, unsigned count, unsigned limit)
{
    if (count < limit && GetTickCount() - r->started < 750)
        return 1;
    r->complete = 0;
    return 0;
}

static BOOL CALLBACK cli_child_window(HWND w, LPARAM param)
{
    struct cli_reading *r = (struct cli_reading *)param;
    char klass[64] = "", text[384] = "", flat[384];
    DWORD pid = 0, reply;
    int ok;
    GetWindowThreadProcessId(w, &pid);
    if (pid != cliPid)
        return TRUE;
    GetClassNameA(w, klass, sizeof(klass));
    if (_stricmp(klass, "Static") && _stricmp(klass, "Button"))
        return TRUE;
    if (!cli_budget(r, r->children, 96))
        return FALSE;
    ++r->children;
    ok = SendMessageTimeoutA(w, WM_GETTEXT, sizeof(text), (LPARAM)text,
                            SMTO_ABORTIFHUNG | SMTO_BLOCK, 30, &reply) != 0;
    excerpt(flat, sizeof(flat), text);
    if (!emit("E0 GUIEJ CLI_CONTROL%s %lu sample=%lu hwnd=%08lX parent=%08lX class=%s textOK=%d text=%s",
              r->suffix, GetTickCount(), r->number, (DWORD)w, (DWORD)GetParent(w), klass, ok, flat))
        r->complete = 0;
    return TRUE;
}

static BOOL CALLBACK cli_window(HWND w, LPARAM param)
{
    struct cli_reading *r = (struct cli_reading *)param;
    struct window_reading info;
    char title[256];
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != cliPid)
        return TRUE;
    if (!cli_budget(r, r->windows, 64))
        return FALSE;
    ++r->windows;
    window_reading(w, &info);
    /* Treat a custom visible or owned top-level window as a possible modal. */
    if (info.visible || info.owner || !_stricmp(info.klass, "#32770"))
        ++r->dialogs;
    excerpt(title, sizeof(title), info.title);
    if (!emit("E0 GUIEJ CLI_WINDOW%s %lu sample=%lu hwnd=%08lX pid=%lu owner=%08lX ownerPid=%lu visible=%d minimized=%d class=%s title=%s",
              r->suffix, GetTickCount(), r->number, (DWORD)w, pid, (DWORD)info.owner, info.ownerPid,
              info.visible, info.minimized, info.klass, title))
        r->complete = 0;
    EnumChildWindows(w, cli_child_window, param);
    return TRUE;
}

static void cli_partial(const char *n, const char *path, DWORD sample, DWORD *offset)
{
    static const char hex[] = "0123456789abcdef";
    BYTE buf[240];
    char encoded[sizeof(buf) * 2 + 1];
    DWORD size = 0, high = 0, got, i, want;
    int ok = 0;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, &high);
        ok = !high && size != (DWORD)-1 && size >= *offset &&
             SetFilePointer(file, (LONG)*offset, NULL, FILE_BEGIN) == *offset;
        while (ok && *offset < size && *offset < 4096) {
            want = min(sizeof(buf), min(size, 4096UL) - *offset);
            ok = ReadFile(file, buf, want, &got, NULL) && got != 0;
            if (!ok)
                break;
            for (i = 0; i < got; ++i) {
                encoded[2 * i] = hex[buf[i] >> 4];
                encoded[2 * i + 1] = hex[buf[i] & 15];
            }
            encoded[2 * got] = 0;
            ok = emit("E0 GUIEJ CLI_PARTIAL%s %lu sample=%lu offset=%lu %s",
                      n, GetTickCount(), sample, *offset, encoded);
            if (ok)
                *offset += got;
        }
        CloseHandle(file);
    }
    emit("E0 GUIEJ CLI_STDOUT%s %lu sample=%lu ok=%d bytes=%lu captured=%lu",
         n, GetTickCount(), sample, ok, size, *offset);
}

static void cli_snapshot(const char *n, const char *path, DWORD number, DWORD status,
                         int final, DWORD *offset)
{
    struct cli_reading r;
    ZeroMemory(&r, sizeof(r));
    r.suffix = n;
    r.number = number;
    r.started = GetTickCount();
    r.complete = 1;
    if (!EnumWindows(cli_window, (LPARAM)&r))
        r.complete = 0;
    cli_partial(n, path, number, offset);
    emit("E0 GUIEJ CLI_POLL%s %lu pid=%lu sample=%lu final=%d wait=%08lX windows=%u dialogs=%u complete=%d",
         n, GetTickCount(), cliPid, number, final, status, r.windows, r.dialogs, r.complete);
    emit("E0 GUIEJ CLI_SHOT%s %lu sample=%lu", n, GetTickCount(), number);
}

static void cli_terminate(const char *n, HANDLE process, DWORD status, DWORD waitError)
{
    BOOL ok = TerminateProcess(process, 255);
    DWORD error = ok ? 0 : GetLastError();
    emit("E0 GUIEJ CLI_TERMINATE%s %lu pid=%lu wait=%08lX waitError=%lu ok=%d error=%lu",
         n, GetTickCount(), cliPid, status, waitError, ok != 0, error);
    CloseHandle(process);
}

/* Hex records are an exact copy of the file, with absolute offsets. The
   independent file hash and size let the host detect any lost bytes. */
static int cli_output(const char *suffix, const char *path, DWORD pid, DWORD code)
{
    static const char hex[] = "0123456789abcdef";
    BYTE buf[240];
    char encoded[sizeof(buf) * 2 + 1], tag[24];
    DWORD size, high, got, offset = 0, i;
    BOOL ok;
    HANDLE out = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE)
        return 0;
    size = GetFileSize(out, &high);
    if (high || size == (DWORD)-1) {
        CloseHandle(out);
        return 0;
    }
    while ((ok = ReadFile(out, buf, sizeof(buf), &got, NULL)) && got) {
        for (i = 0; i < got; ++i) {
            encoded[2 * i] = hex[buf[i] >> 4];
            encoded[2 * i + 1] = hex[buf[i] & 15];
        }
        encoded[2 * got] = 0;
        if (!emit("E0 GUIEJ CLI_RAW%s %lu offset=%lu %s", suffix, GetTickCount(), offset, encoded)) {
            ok = FALSE;
            break;
        }
        offset += got;
    }
    sprintf(tag, "CLI_HASH%s", suffix);
    if (ok && offset == size)
        ok = hash_tag(tag, path);
    CloseHandle(out);
    return ok && offset == size &&
           emit("E0 GUIEJ CLI_EXIT%s %lu pid=%lu code=%lu bytes=%lu", suffix, GetTickCount(), pid, code, size);
}

/* Sample the drive and full ConfigMgr chain over a single 60 s window. */
static int settle_disk_cli(const char *letter, const Chain *c, UINT *driveType,
                           DWORD *mask, DWORD codes[64])
{
    char root[] = "X:\\";
    DWORD bit = 1UL << (letter[0] - 'A');
    DWORD start = GetTickCount(), elapsed, last = 0, node;
    unsigned i;
    int gone, absent;
    root[0] = letter[0];
    for (;;) {
        *driveType = GetDriveTypeA(root);
        *mask = GetLogicalDrives();
        gone = *driveType == DRIVE_NO_ROOT_DIR && *mask && !(*mask & bit);
        absent = 1;
        for (i = 0; i < c->n; ++i) {
            codes[i] = cm_locate(&node, (char *)c->ids[i], 0);
            if (codes[i] != 0x0DUL /* CR_NO_SUCH_DEVNODE */)
                absent = 0;
        }
        elapsed = GetTickCount() - start;
        if ((gone && absent) || elapsed >= 60000)
            return gone;
        /* Keep the host journal live while Windows removes the chain. */
        if (elapsed - last >= 5000) {
            emit("E0 GUIEJ CLI_SETTLE1 %lu driveGone=%d chainAbsent=%d", GetTickCount(), gone, absent);
            last = elapsed;
        }
        Sleep(250);
    }
}

/* Runs the redirected child. Only the product's USB confirmation can be
   answered. A modal output fallback is held in its own receipt. */
static int cli_eject(const char *n, const char *id, const char *letter)
{
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    static struct confirmation saved;
    HANDLE out, in;
    HWND dialog;
    DWORD start, code, status, elapsed, waitError, nextPoll = 0, samples = 0, offset = 0;
    int gone;
    HWND answered = NULL;
    char path[64], cmd[900], tag[24], title[128];
    struct window_reading current;
    char root[] = "X:\\";
    sprintf(path, "C:\\E0\\CLI%s.TXT", n);
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;
    if (strlen(id) > 500)
        return fail(97, "cli-instance");
    out = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS,
                      FILE_ATTRIBUTE_NORMAL, NULL);
    in = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    if (out == INVALID_HANDLE_VALUE || in == INVALID_HANDLE_VALUE) {
        if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
        if (in != INVALID_HANDLE_VALUE) CloseHandle(in);
        return fail(97, "cli-files");
    }
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = disk_cli ? SW_SHOWNORMAL : SW_HIDE;
    si.hStdInput = in;
    si.hStdOutput = si.hStdError = out;
    sprintf(cmd, "\"%s\" /eject \"id=%s\"", treePath, id);
    start = GetTickCount();
    if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(out);
        CloseHandle(in);
        return fail(97, "cli-launch");
    }
    CloseHandle(out);
    CloseHandle(in);
    CloseHandle(pi.hThread);
    cliPid = pi.dwProcessId;
    emit("E0 GUIEJ CLI_BEGIN%s %lu pid=%lu id=%s cmd=%s", n, start, cliPid, id, cmd);
    while ((status = WaitForSingleObject(pi.hProcess, 50)) == WAIT_TIMEOUT) {
        elapsed = GetTickCount() - start;
        if (elapsed >= (answered ? 180000UL : 60000UL))
            break;
        if (disk_cli && elapsed >= nextPoll) {
            cli_snapshot(n, path, ++samples, status, 0, &offset);
            nextPoll = elapsed + 3000;
        }
        dialog = NULL;
        if (!EnumWindows(find_cli_dialog, (LPARAM)&dialog))
            dialog = NULL;
        if (dialog && GetWindowTextA(dialog, title, sizeof(title)) && capture_confirmation(dialog, &saved)) {
            if (answered && dialog == answered && !_stricmp(title, "Stop a USB device")) {
                Sleep(10);
                continue;
            }
            if (answered || saved.pid != cliPid || !cli_confirmation(title, &saved, letter) ||
                (disk_cli && !disk_cli_confirmation(saved.body, letter))) {
                int fallback = !_stricmp(title, "RDC USB Tree") && GetDlgItem(dialog, IDOK) &&
                               !GetDlgItem(dialog, IDCANCEL);
                sprintf(tag, "CLI_%s_LINE%s", fallback ? "FALLBACK" : "UNEXPECTED", n);
                text_lines(tag, saved.body);
                emit("E0 GUIEJ CLI_%s%s %lu pid=%lu hwnd=%08lX title=%s",
                     fallback ? "FALLBACK" : "UNEXPECTED", n, saved.tick, saved.pid, (DWORD)dialog, title);
                if (disk_cli)
                    cli_snapshot(n, path, ++samples, status, 1, &offset);
                cli_terminate(n, pi.hProcess, status, 0);
                return fail(96, fallback ? "cli-output-fallback" : "cli-unexpected-dialog");
            }
            if (disk_cli && GetForegroundWindow() != dialog) {
                Sleep(10);
                continue;
            }
            confirm_record(n, &saved, id);
            window_reading(dialog, &current);
            if (current.pid != cliPid || current.owner != saved.owner ||
                (current.owner && current.ownerPid != cliPid) || !current.visible ||
                _stricmp(current.klass, "#32770") || _stricmp(current.title, title) ||
                (disk_cli && GetForegroundWindow() != dialog) || !click_default(dialog, 1)) {
                cli_terminate(n, pi.hProcess, status, 0);
                return fail(95, "cli-confirm-click");
            }
            emit("E0 GUIEJ CLI_ANSWER%s %lu pid=%lu hwnd=%08lX", n, GetTickCount(), cliPid, (DWORD)dialog);
            answered = dialog;
        }
        failedMessage = 0;
    }
    waitError = status == WAIT_FAILED ? GetLastError() : 0;
    if (status != WAIT_OBJECT_0 && disk_cli) {
        cli_snapshot(n, path, ++samples, status, 1, &offset);
        if (status == WAIT_TIMEOUT) {
            status = WaitForSingleObject(pi.hProcess, 0);
            waitError = status == WAIT_FAILED ? GetLastError() : 0;
        }
    }
    if (status != WAIT_OBJECT_0) {
        cli_terminate(n, pi.hProcess, status, waitError);
        return fail(96, "cli-no-exit");
    }
    if (!GetExitCodeProcess(pi.hProcess, &code)) {
        CloseHandle(pi.hProcess);
        return fail(97, "cli-exit-code");
    }
    CloseHandle(pi.hProcess);
    if (!cli_output(n, path, cliPid, code))
        return fail(97, "cli-output-read");
    if (disk_cli)
        return 0; /* disk_cli_stop reads the drive and chain together */
    root[0] = letter[0];
    start = GetTickCount();
    while (!code && GetDriveTypeA(root) > DRIVE_NO_ROOT_DIR && GetTickCount() - start < 30000)
        Sleep(250);
    gone = GetDriveTypeA(root) == DRIVE_NO_ROOT_DIR &&
           !(GetLogicalDrives() & (1UL << (toupper((unsigned char)letter[0]) - 'A')));
    emit("E0 GUIEJ CLI_GONE%s %lu %s gone=%d", n, GetTickCount(), letter, gone);
    return 0;
}

static int disk_cli_stop(const char *letter)
{
    Chain *c = &chains[0];
    DWORD codes[64], mask;
    UINT driveType;
    unsigned i;
    int gone, rc = cli_eject("1", disk_proof.id, letter);
    if (rc)
        return rc;
    gone = settle_disk_cli(letter, c, &driveType, &mask, codes);
    emit("E0 GUIEJ CLI_GONE1 %lu %s gone=%d", GetTickCount(), letter, gone);
    emit("E0 GUIEJ DRIVE_MAP1 %lu %s type=%u mask=%08lX", GetTickCount(), letter, driveType, mask);
    for (i = 0; i < c->n; ++i)
        emit("E0 GUIEJ CLI_TREE1 %lu cr=%08lX id=%s", GetTickCount(), codes[i], c->ids[i]);
    return 0;
}

/* 0: absent. -1: ambiguous. Otherwise the drive whose root holds this tag. */
static int tag_letter(const char *tag)
{
    char path[32];
    char d;
    int result = 0;
    for (d = 'D'; d <= 'Z'; ++d) {
        sprintf(path, "%c:\\%s", d, tag);
        if (GetFileAttributesA(path) != (DWORD)-1) {
            if (result)
                return -1;
            result = d;
        }
    }
    return result;
}

static int leg_e(const char *serial1, const char *letter1)
{
    char l1[3] = "X:";
    const char *tags[4] = {"S1.TAG", "S2.TAG", "S3.TAG", "UAS.TAG"};
    const char *names[4] = {"S1", "S2", "S3", "UAS"};
    DWORD start;
    int i, j, rc, uas, ready, got[4];
    if (!*chains[0].usb || !*chains[1].usb || tag_letter(tags[0]) != letter1[0])
        return fail(94, "cli-initial-chain");
    start = GetTickCount();
    do {
        uas = tag_letter(tags[3]);
        if (uas)
            break;
        Sleep(50);
    } while (GetTickCount() - start < 30000);
    if (uas <= 0 || uas == letter1[0] || tag_letter(tags[1]) || tag_letter(tags[2]))
        return fail(94, "cli-initial-tags");
    emit("E0 GUIEJ CLI_INITIAL %lu S1=%s UAS=%c:", GetTickCount(), letter1, uas);
    rc = cli_eject("1", chains[0].usb, letter1);
    if (rc)
        return rc;
    if (!checkpoint("unplug-s1"))
        return fail(89, "shot-unplug");
    if (!checkpoint("plug-all"))
        return fail(89, "shot-plug");
    start = GetTickCount();
    do {
        ready = 1;
        for (i = 0; i < 4; ++i) {
            got[i] = tag_letter(tags[i]);
            if (got[i] < 0)
                return fail(11, "remount-ambiguous-tag");
            if (!got[i])
                ready = 0;
        }
        if (ready)
            break;
        Sleep(50);
    } while (GetTickCount() - start < 180000);
    if (!ready || got[3] != uas)
        return fail(11, "remount");
    for (i = 0; i < 4; ++i) {
        for (j = 0; j < i; ++j) {
            if (got[i] == got[j])
                return fail(11, "remount-shared-letter");
        }
        emit("E0 GUIEJ REMOUNT %lu %s %c:", GetTickCount(), names[i], got[i]);
    }
    hashed_n = 0;   /* new phase: take fresh ACTIVE and AHASH receipts */
    scan_chain(0, serial1);
    if (!*chains[0].usb || failedMessage)
        return fail(94, "cli-no-usb-instance-2");
    l1[0] = (char)got[0];
    emit("E0 GUIEJ LETTERS %lu first=%s now=%s changed=%d", GetTickCount(), letter1, l1, l1[0] != letter1[0]);
    if (l1[0] == letter1[0])
        return 0;
    return cli_eject("2", chains[0].usb, l1);
}

/* Leg D: is the first disk's USB devnode still in CONFIGMG's tree? On 98 SE
   the first stop's CM_Remove_SubTree already took it out, so this is
   context only; a locate error other than no-such-devnode is unknown. */
static void first_gone(const char *when)
{
    DWORD node = 0, cr = 0xFFFFFFFFUL;
    const char *state = "unknown";
    if (cm_locate && *chains[0].usb) {
        cr = cm_locate(&node, chains[0].usb, 0);
        state = cr == 0 ? "present" : cr == 0x0DUL ? "absent" : "unknown";
    }
    emit("E0 GUIEJ FIRST_GONE %lu %s state=%s cr=%08lX id=%s", GetTickCount(), when, state, cr,
         chains[0].usb);
}

/* Preserve each broadcast from the watcher. Only the GUI thread writes
   the journal. Copying the receipts off the critical path avoids adding
   serial output to the unplug-to-click window. */
struct dev_receipt {
    DWORD tick, event, type, mask, flags;
};
#define DEV_LIMIT 256
static struct dev_receipt devRows[DEV_LIMIT];
static DWORD devAny, devNodes, devRemove;
static HANDLE devThread;
static CRITICAL_SECTION devLock;

static LRESULT CALLBACK dev_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_DEVICECHANGE) {
        struct dev_receipt item;
        const DWORD *hdr = (const DWORD *)lp;
        item.tick = GetTickCount();
        item.event = wp;
        item.type = (DWORD)-1;
        item.mask = item.flags = 0;
        if ((wp == 0x8000 || wp == 0x8004) && hdr && hdr[0] >= 12) {
            item.type = hdr[1];
            if (item.type == 2 && hdr[0] >= 18) {
                item.mask = hdr[3];
                item.flags = *(const WORD *)(hdr + 4);
            }
        }
        EnterCriticalSection(&devLock);
        if (devAny < DEV_LIMIT)
            devRows[devAny] = item;
        ++devAny;
        if (wp == 0x0007)
            ++devNodes;
        if (wp == 0x8004)
            ++devRemove;
        LeaveCriticalSection(&devLock);
        return TRUE;
    }
    return DefWindowProcA(w, msg, wp, lp);
}

static void dev_receipts(void)
{
    DWORD total, i;
    EnterCriticalSection(&devLock);
    total = devAny;
    LeaveCriticalSection(&devLock);
    if (total > DEV_LIMIT) {
        emit("E0 GUIEJ ERROR %lu device broadcast ledger overflow", GetTickCount());
        return;
    }
    for (i = 0; i < total; ++i) {
        const struct dev_receipt *r = &devRows[i];
        emit("E0 GUIEJ DBT %lu seq=%lu wp=%04lX type=%08lX mask=%08lX flags=%04lX", r->tick,
             i + 1, r->event, r->type, r->mask, r->flags);
    }
}

static DWORD WINAPI dev_watch(void *ready)
{
    WNDCLASSA wc;
    MSG m;
    HWND w;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = dev_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "GuiejDevWatch";
    RegisterClassA(&wc);
    w = CreateWindowA("GuiejDevWatch", "GUIEJ device watch", WS_OVERLAPPED, 0, 0, 1, 1, NULL, NULL,
                      wc.hInstance, NULL);
    *(HWND *)ready = w ? w : (HWND)1;
    if (!w)
        return 1;
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    return 0;
}

static void dev_start(void)
{
    static volatile HWND ready;
    DWORD id, start = GetTickCount();
    InitializeCriticalSection(&devLock);
    devThread = CreateThread(NULL, 0, dev_watch, (void *)&ready, 0, &id);
    while (devThread && !ready && GetTickCount() - start < 3000)
        Sleep(10);
    emit("E0 GUIEJ DEVWATCH %lu window=%08lX", GetTickCount(), (DWORD)ready);
}

static void dev_mark(const char *when)
{
    DWORD any, nodes, remove, tick;
    EnterCriticalSection(&devLock);
    tick = GetTickCount();
    any = devAny;
    nodes = devNodes;
    remove = devRemove;
    LeaveCriticalSection(&devLock);
    emit("E0 GUIEJ DEVCHANGE %lu %s n=%lu devnodes=%lu removecomplete=%lu any=%lu", tick,
         when, nodes + remove, nodes, remove, any);
}

/* argv: tree target=<row> <L:> "<model>" <serial> <op> <hold> <leg> <run> <transport>
         [<row2> <M:> <serial2> <transport2>]
   leg E: tree cli <leg> <run> <serial1> <serial2> <serial3> <L:> */
int main(int argc, char **argv)
{
    HTREEITEM selected = NULL;
    int rc = 91;
    if (argc == 2 && !strcmp(argv[1], "settle-watch"))
        return settle_watch();
    if (argc == 3 && !strcmp(argv[1], "inventory")) {
        inventory(argv[2], 0);
        return *chains[0].usb && chains[0].n > 1 ? 0 : 99;
    }
    if (argc == 9 && !strcmp(argv[2], "cli")) {
        if (strlen(argv[1]) >= MAX_PATH || strlen(argv[8]) != 2 || argv[8][1] != ':')
            return 94;
        strcpy(treePath, argv[1]);
        emit("E0 GUIEJ BEGIN %lu leg=%s run=%s cli %s transport=bot serial=%s serial2=%s serial3=%s",
             GetTickCount(), argv[3], argv[4], argv[8], argv[5], argv[6], argv[7]);
        inventory(argv[5], 1);
        scan_chain(1, "X98UAS01");
        helper_image();
        hash_tag("IMAGE", treePath);
        rc = leg_e(argv[5], argv[8]);
        emit("E0 GUIEJ RETURN %lu %d", GetTickCount(), rc);
        return rc;
    }
    if ((argc != 11 && argc != 15) || strncmp(argv[2], "target=", 7) ||
        (_stricmp(argv[2] + 7, "disk") && _stricmp(argv[2] + 7, "device")) ||
        strlen(argv[3]) != 2 || argv[3][1] != ':' || !argv[4][0] || !argv[5][0] ||
        strlen(argv[1]) >= MAX_PATH)
        return 94;
    pair = !strcmp(argv[6], "pair");
    disk_cli = !strcmp(argv[6], "disk-cli") && !strcmp(argv[2], "target=disk") &&
               (!strcmp(argv[8], "a-bot-disk-cli") || !strcmp(argv[8], "a-uas-disk-cli"));
    if (pair != (argc == 15) || (!pair && !disk_cli && strcmp(argv[6], "stop") && strcmp(argv[6], "descriptors")) ||
        (strcmp(argv[7], "held") && strcmp(argv[7], "unheld")) ||
        (pair && (strlen(argv[12]) != 2 || argv[12][1] != ':' ||
                  (_stricmp(argv[11], "disk") && _stricmp(argv[11], "device")))))
        return 94;
    responsive = !strncmp(argv[8], "b-", 2);
    descriptor = !strcmp(argv[6], "descriptors");
    held = !strcmp(argv[7], "held");
    if (held && (pair || disk_cli))
        return 94;
    if (!strcmp(argv[6], "stop") && !strcmp(argv[2], "target=disk")) {
        if (!strcmp(argv[8], "a-bot-disk"))
            disk_route = REQUIRE_PORT_ROW;
        if (!strcmp(argv[8], "a-uas-disk"))
            disk_route = ALLOW_PORT_ROW;
    }
    strcpy(treePath, argv[1]);
    if (pair)
        emit("E0 GUIEJ BEGIN %lu leg=%s run=%s %s %s %s %s transport=%s serial=%s second=%s %s transport2=%s serial2=%s",
             GetTickCount(), argv[8], argv[9], argv[2], argv[3], argv[6], argv[7], argv[10], argv[5],
             argv[11], argv[12], argv[14], argv[13]);
    else
        emit("E0 GUIEJ BEGIN %lu leg=%s run=%s %s %s %s %s transport=%s serial=%s", GetTickCount(),
             argv[8], argv[9], argv[2], argv[3], argv[6], argv[7], argv[10], argv[5]);
    if (pair)
        dev_start();
    inventory(argv[5], 1);
    helper_image();
    if (disk_route != DEFAULT_DISK_ROW || disk_cli) {
        disk_bound = bind_disk(argv[3], argv[10]);
        if (disk_cli || !disk_bound) {
            if (!disk_bound)
                rc = fail(94, "disk-binding");
            else if (!hash_tag("IMAGE", treePath))
                rc = fail(97, "cli-image");
            else
                rc = disk_cli_stop(argv[3]);
            emit("E0 GUIEJ RETURN %lu %d", GetTickCount(), rc);
            return rc;
        }
    }
    if (pair)
        scan_chain(1, argv[13]);
    if (launch(argv[1])) {
        rc = ready();
        if (!rc)
            rc = scan(1, 0, argv[2] + 7, &selected, targetText);
        if (!rc)
            rc = first_stop(selected, argv[3], argv[4], argv[5]);
        if (!rc && pair)
            rc = second_stop(argv[11], argv[12], argv[4], argv[13]);
        {
            DWORD code = 0;
            GetExitCodeProcess(child, &code);
            emit("E0 GUIEJ TREE_STATE %lu launched=%lu exit=%lu main=%08lX alive=%d", GetTickCount(),
                 launchedPid, code, (DWORD)mainWindow, IsWindow(mainWindow));
        }
        CloseHandle(child);
    }
    finish_hold();
    emit("E0 GUIEJ RETURN %lu %d", GetTickCount(), rc);
    return rc;
}
