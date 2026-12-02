#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#pragma warning(push)
#pragma warning(disable:4201) /* Anonymous unions in the VC6 SDK. */
#include <commctrl.h>
#pragma warning(pop)
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#define IDM_EJECT 40030
#define TEXT_CAP 131072
#define MAX_NODES 4096

#ifdef _WIN64
typedef DWORD_PTR MENU_REPLY;
/* WDK 7.1 casts the two negative constants straight from int. */
#undef HWND_TOPMOST
#undef HWND_NOTOPMOST
#define HWND_TOPMOST ((HWND)(LONG_PTR)-1)
#define HWND_NOTOPMOST ((HWND)(LONG_PTR)-2)
#else
typedef DWORD MENU_REPLY;
#endif

static DWORD treePid, trayPid;
static HWND priorWindow;
static HANDLE child;
static HWND mainWindow, tree, edit;
static char details[TEXT_CAP], previous[TEXT_CAP];
static int failedMessage;

static void emit(const char *format, ...)
{
    char line[1024];
    DWORD written;
    va_list args;
    va_start(args, format);
    _vsnprintf(line, sizeof(line) - 3, format, args);
    va_end(args);
    line[sizeof(line) - 3] = 0;
    strcat(line, "\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, (DWORD)strlen(line), &written, NULL);
}

static int send_timed(HWND w, UINT msg, WPARAM wp, LPARAM lp, MENU_REPLY *reply)
{
    if (SendMessageTimeoutA(w, msg, wp, lp, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                            2500, reply))
        return 1;
    if (!failedMessage)
        emit("E0 GUIEJ ERROR message 0x%04X timed out or failed", msg);
    failedMessage = 1;
    return 0;
}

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
        emit("E0 GUIEJ ERROR CreateProcess %lu", GetLastError());
        return 0;
    }
    CloseHandle(pi.hThread);
    treePid = pi.dwProcessId;
    child = pi.hProcess;
    return 1;
}

static int same_class(HWND w, const char *expected)
{
    char name[40];
    return GetClassNameA(w, name, sizeof(name)) && !_stricmp(name, expected);
}

typedef struct {
    DWORD pid;
    HWND skip, window;
} MAIN_SEARCH;

static BOOL CALLBACK find_main(HWND w, LPARAM param)
{
    MAIN_SEARCH *search = (MAIN_SEARCH *)param;
    char title[120];
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != search->pid || w == search->skip ||
        !same_class(w, "RdcuTrMain") ||
        !GetWindowTextA(w, title, sizeof(title)) || strncmp(title, "RDC USB Tree ", 13))
        return TRUE;
    search->window = w;
    return FALSE;
}

static HWND main_for(DWORD pid, HWND skip)
{
    MAIN_SEARCH search;
    search.pid = pid;
    search.skip = skip;
    search.window = NULL;
    if (pid)
        EnumWindows(find_main, (LPARAM)&search);
    return search.window;
}

static DWORD find_tray(void)
{
    DWORD pid = 0;
    HWND tray = FindWindowA("RdcuTrTray", "RDC USB Tree");
    if (tray)
        GetWindowThreadProcessId(tray, &pid);
    return pid;
}

static BOOL CALLBACK find_controls(HWND w, LPARAM param)
{
    (void)param;
    if (!tree && same_class(w, "SysTreeView32"))
        tree = w;
    if (!edit && same_class(w, "Edit"))
        edit = w;
    return !tree || !edit;
}

typedef enum {
    TREE_READY,
    TREE_NO_MAIN,
    TREE_MAIN_UNRESPONSIVE,
    TREE_CONTROLS_MISSING,
    TREE_CHILD_WAIT_FAILED,
    TREE_CHILD_EXIT_UNREAD,
    TREE_CHILD_EXIT_FAILED,
    TREE_TRAY_MISSING,
    TREE_TRAY_NO_NEW_MAIN,
    TREE_ONLY_PRIOR_MAIN
} TREE_STATUS;

static TREE_STATUS window_ready(HWND window)
{
    MENU_REPLY reply;
    mainWindow = window;
    tree = edit = NULL;
    if (!window)
        return TREE_NO_MAIN;
    if (!SendMessageTimeoutA(window, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 500, &reply))
        return TREE_MAIN_UNRESPONSIVE;
    EnumChildWindows(window, find_controls, 0);
    return tree && edit ? TREE_READY : TREE_CONTROLS_MISSING;
}

static TREE_STATUS ready(DWORD *exitCode, DWORD *error)
{
    DWORD start = GetTickCount(), waited;
    TREE_STATUS status;
    do {
        status = window_ready(main_for(treePid, NULL));
        waited = WaitForSingleObject(child, status == TREE_READY ? 0 : 200);
        if (waited != WAIT_TIMEOUT)
            break;
        if (status == TREE_READY)
            return TREE_READY;
    } while (GetTickCount() - start < 65000);
    if (waited == WAIT_TIMEOUT)
        return status;
    if (waited != WAIT_OBJECT_0) {
        *error = GetLastError();
        return TREE_CHILD_WAIT_FAILED;
    }
    if (!GetExitCodeProcess(child, exitCode)) {
        *error = GetLastError();
        return TREE_CHILD_EXIT_UNREAD;
    }
    if (*exitCode)
        return TREE_CHILD_EXIT_FAILED;

    /* The launcher posts RdcuTrShow before exiting. Give that message
       time to open a new window in the tray, even if its PID changed. */
    start = GetTickCount();
    do {
        trayPid = find_tray();
        status = TREE_TRAY_MISSING;
        if (trayPid && trayPid != treePid) {
            status = window_ready(main_for(trayPid, priorWindow));
            if (status == TREE_READY)
                return TREE_READY;
            if (status == TREE_NO_MAIN)
                status = priorWindow && main_for(trayPid, NULL) == priorWindow ?
                         TREE_ONLY_PRIOR_MAIN : TREE_TRAY_NO_NEW_MAIN;
        }
        Sleep(100);
    } while (GetTickCount() - start < 3000);
    return status;
}

static const char *window_reason(TREE_STATUS status)
{
    switch (status) {
    case TREE_NO_MAIN:
        return "launcher did not open a matching main window within 65 seconds";
    case TREE_MAIN_UNRESPONSIVE:
        return "matching main window did not answer WM_NULL";
    case TREE_CONTROLS_MISSING:
        return "matching main window lacks the Tree view or details control";
    case TREE_CHILD_WAIT_FAILED:
        return "waiting for the Tree launcher failed";
    case TREE_CHILD_EXIT_UNREAD:
        return "could not read the Tree launcher's exit code";
    case TREE_CHILD_EXIT_FAILED:
        return "Tree launcher exited with an error";
    case TREE_TRAY_MISSING:
        return "launcher exited successfully but no Tree tray appeared within 3 seconds";
    case TREE_TRAY_NO_NEW_MAIN:
        return "launcher exited successfully but the tray opened no matching main window within 3 seconds";
    case TREE_ONLY_PRIOR_MAIN:
        return "only the pre-launch Tree window was present after the launcher exited";
    default:
        return "unexpected Tree window state";
    }
}

static HTREEITEM relative_item(UINT relation, HTREEITEM item)
{
    MENU_REPLY reply;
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

/* Bounded ANSI WM_GETTEXT: measured length + 1, capped at 0x7FFF on Windows
 * 9x only (NT reads the whole pane). 9x's Edit control returns nothing for
 * a larger request, so a fixed
 * 128 KB request read an empty details pane on 98 SE and every selection
 * timed out as "unavailable" (the walk saw only the root). A text longer
 * than the cap fails the read. */
static int get_text(HWND w, char *out, DWORD cap)
{
    MENU_REPLY length, copied;
    DWORD requested;
    if (!cap || !send_timed(w, WM_GETTEXTLENGTH, 0, 0, &length))
        return 0;
    requested = (DWORD)length < cap ? (DWORD)length + 1 : cap;
    if (requested > 0x7FFF && (GetVersion() & 0x80000000UL))
        requested = 0x7FFF;
    out[0] = 0;
    if (!send_timed(w, WM_GETTEXT, requested, (LPARAM)out, &copied))
        return 0;
    out[requested - 1] = 0;
    return (DWORD)length < requested && (DWORD)copied < requested &&
           (DWORD)copied == (DWORD)strlen(out);
}

static int select_item(HTREEITEM item)
{
    DWORD start = GetTickCount();
    MENU_REPLY reply;
    int stable = 0, changed = 0;
    /* TVM_SELECTITEM delivers TVN_SELCHANGED synchronously on this Tree.
       Equal details on two distinct nodes are legal, so verify the caret
       and allow equal text after a longer quiet period. */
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

static int eject_state(void)
{
    HMENU menu = GetMenu(mainWindow);
    int pos, count = GetMenuItemCount(menu);
    for (pos = 0; pos < count; ++pos) {
        HMENU sub = GetSubMenu(menu, pos);
        char label[32];
        MENU_REPLY reply;
        UINT state;
        if (!sub || !GetMenuStringA(menu, (UINT)pos, label, sizeof(label), MF_BYPOSITION) ||
            (_stricmp(label, "&Action") && _stricmp(label, "Action")) || GetMenuState(sub, IDM_EJECT, MF_BYCOMMAND) == (UINT)-1)
            continue;
        if (!send_timed(mainWindow, WM_INITMENUPOPUP, (WPARAM)sub, MAKELPARAM(pos, 0), &reply))
            return -1;
        state = GetMenuState(sub, IDM_EJECT, MF_BYCOMMAND);
        if (state != (UINT)-1)
            return (int)state;
    }
    emit("E0 GUIEJ ERROR Action > Safely Remove menu item missing");
    return -1;
}


static int has_id(const char *text, const char *id)
{
    const char *tag = "Instance ID:";
    const char *p = strstr(text, tag);
    size_t n = strlen(id);
    if (!p)
        return 0;
    p += strlen(tag);
    while (*p == ' ' || *p == '\t')
        ++p;
    return !_strnicmp(p, id, n) && (!p[n] || p[n] == '\r' || p[n] == '\n' || p[n] == ' ');
}

/* The first occurrence of needle in text, ignoring case; NULL when absent. */
static const char *find_nocase(const char *text, size_t length, const char *needle)
{
    size_t n = strlen(needle), i;
    for (i = 0; i + n <= length; ++i)
        if (!_strnicmp(text + i, needle, n))
            return text + i;
    return NULL;
}

/* The Tree draws no separate row for a USB disk: the occupied port row,
 * whose details open with "USB port", is labelled with the disk and its
 * "Devices that stop with it" list names the Disk drive that stops with
 * the owner (DISK-NODE-NOTE.txt in the treefreeze rig, 0036). The owner
 * is the one live X98UAS01 node, and the caller already proved the disk
 * to be its live child, so this row is the disk's Safely Remove row. */
static int is_disk_port_row(const char *text, const char *owner)
{
    const char *stop;
    if (!owner[0] || strncmp(text, "USB port ", 9) || !has_id(text, owner))
        return 0;
    stop = strstr(text, "Devices that stop with it:");
    /* NT names the listed device by its class ("Disk drive"); Windows 9x by
     * its driver's text ("USB Attached SCSI disk (RDC)"). */
    if (stop == NULL)
        return 0;
    /* Only the list: it ends at the first blank line. */
    {
        const char *end = strstr(stop, "\n\n");
        const char *endCr = strstr(stop, "\r\n\r\n");
        size_t length;
        if (!end || (endCr && endCr < end))
            end = endCr;
        length = end ? (size_t)(end - stop) : strlen(stop);
        return find_nocase(stop, length, "disk") != NULL;
    }
}

/* Resolve the Tree target from the live devnode hierarchy. Never select by
 * a model label shared by some other disk or by a registry-only entry. */
static int target_id(const char *file, int disk, char *target)
{
    FILE *f = fopen(file, "r");
    char line[2048], *id, *end;
    int depth, usb = -1, found = 0;
    if (!f)
        return 0;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "%d |", &depth) != 1 ||
            (id = strstr(line, " | problem=")) == NULL ||
            (id = strstr(id + 3, " | ")) == NULL)
            continue;
        id += 3;
        end = strstr(id, " |");
        if (!end || end - id >= MAX_PATH)
            continue;
        *end = 0;
        if (depth <= usb)
            usb = -1;
        if (!_strnicmp(id, "USB\\VID_", 8) && end - id > 9 &&
            !_stricmp(end - 9, "\\X98UAS01")) {
            usb = depth;
            if (disk)
                continue;
        } else if (!disk || usb < 0 ||
                   (_strnicmp(id, "RDCUUAS\\IOSDISK\\", 16) &&
                    _strnicmp(id, "XHCIUAS\\DISK&", 13) &&
                    _strnicmp(id, "RDCUUAS\\DISK&", 13) &&
                    _strnicmp(id, "SCSI\\DISK&", 10)))
            continue;
        strcpy(target, id);
        ++found;
    }
    fclose(f);
    return found == 1;
}

/* Close the observed window, including one opened by tray hand-off.
 * Terminate only our child. The pre-launch window and tray process stay. */
static void close_tree(void)
{
    if (mainWindow && mainWindow != priorWindow)
        PostMessageA(mainWindow, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(child, 3000) == WAIT_TIMEOUT) {
        TerminateProcess(child, 1);
        WaitForSingleObject(child, 1000);
    }
    CloseHandle(child);
}

/* -1 means the selected window could not be made visible for capture. */
static int raise_tree(void)
{
    ShowWindow(mainWindow, SW_RESTORE);
    SetForegroundWindow(mainWindow);
    if (GetForegroundWindow() == mainWindow ||
        (GetWindowLongA(mainWindow, GWL_EXSTYLE) & WS_EX_TOPMOST))
        return 0;
    /* An existing tray can be denied foreground activation. */
    if (SetWindowPos(mainWindow, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
        return 1;
    return GetForegroundWindow() == mainWindow ? 0 : -1;
}

int main(int argc, char **argv)
{
    HTREEITEM item;
    DWORD started, count = 0, exitCode = STILL_ACTIVE, error = 0;
    MENU_REPLY reply;
    char target[MAX_PATH], owner[MAX_PATH];
    int state, raised, byPort, isDisk, attempt, ownerRows = 0, stopped = 0;
    TREE_STATUS status;
    if (argc != 4)
        return 2;
    isDisk = !_stricmp(argv[3], "disk");
    owner[0] = 0;
    if (isDisk && !target_id(argv[2], 0, owner))
        owner[0] = 0;
    if (!target_id(argv[2], isDisk, target)) {
        emit("X98 TREE %s unread: live instance unavailable or ambiguous", argv[3]);
        return 0;
    }
    trayPid = find_tray();
    priorWindow = main_for(trayPid, NULL);
    if (!launch(argv[1])) {
        emit("X98 TREE %s unread: launch failed", argv[3]);
        return 0;
    }
    status = ready(&exitCode, &error);
    if (status != TREE_READY) {
        emit("X98 TREE %s unread: %s (launch PID %lu, tray PID %lu, exit %lu, Win32 error %lu)",
             argv[3], window_reason(status), treePid, trayPid, exitCode, error);
        close_tree();
        return 0;
    }
    started = GetTickCount();
    /* The Tree can still be filling in right after it opens: walk it again
     * a few times before calling the node unavailable. */
    for (attempt = 0; attempt < 4 && !failedMessage; ++attempt) {
    if (attempt)
        Sleep(8000);
    count = 0;
    item = relative_item(TVGN_ROOT, NULL);
    while (item && !failedMessage && ++count <= MAX_NODES && GetTickCount() - started < 120000) {
        if (relative_item(TVGN_CHILD, item) &&
            !send_timed(tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)item, &reply))
            break;
        if (!select_item(item))
            break;
        if (owner[0] && has_id(details, owner))
            ++ownerRows;
        byPort = !has_id(details, target) && is_disk_port_row(details, owner);
        if (has_id(details, target) || byPort) {
            state = eject_state();
            if (state >= 0) {
                if (!send_timed(tree, TVM_ENSUREVISIBLE, 0, (LPARAM)item, &reply))
                    break;
                raised = raise_tree();
                if (raised < 0) {
                    emit("X98 TREE %s unread: Tree window could not be raised", argv[3]);
                    close_tree();
                    return 0;
                }
                /* The menu line must stay first: the worker watches for it. */
                emit("X98 TREE %s menu %04X %s", argv[3], (unsigned)state, target);
                if (byPort)
                    emit("X98 TREE disk row is its USB port node %s", owner);
                Sleep(10000);
                if (raised)
                    SetWindowPos(mainWindow, HWND_NOTOPMOST, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                close_tree();
                return 0;
            }
            stopped = 1;
            break;
        }
        item = next_item(item);
    }
    if (failedMessage || stopped)
        break;
    }
    emit("X98 TREE %s unread: node or menu unavailable (%s; %d walks, %lu nodes, owner row %d times)",
         argv[3], target, attempt, count, ownerRows);
    close_tree();
    return 0;
}
