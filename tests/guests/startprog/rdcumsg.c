/*
 * rdcumsg.exe: starts a program and keeps what it says, test code only, not
 * a program of this project (tests/guests/startprog/README.md).
 *
 *   rdcumsg REPORT SECONDS[:HOLD] PROGRAM [ARGUMENTS]
 *
 * CreateProcess runs "PROGRAM ARGUMENTS" as a child that shares this one's
 * console, so what it writes to its standard output goes where this
 * program's output was sent (A:\O1.TXT, say). While it runs, every window
 * that was not on the screen before and is a dialog box (class #32770) or has
 * a title is written to REPORT with its title, its static texts and its
 * buttons, and then, after HOLD seconds (so that the host can take a screen of
 * it; none by default), answered with the default button, so that the program
 * goes on to its end: the loader's "Unable to Locate DLL" box of Windows NT,
 * "A required .DLL file ... was not found" of Windows 95, and the program's
 * own message boxes. After the program's exit it goes on watching, within
 * SECONDS, until 10 seconds pass with nothing new and no window it reported
 * is left (a program SETUP.EXE starts speaks after SETUP.EXE has ended).
 * Whatever remains after SECONDS seconds is ended.
 *
 * REPORT is ASCII, one line each (parse_report in run_prog.py reads it):
 *   RDCUMSG 1 <command line>
 *   CREATE ok | CREATE failed <error>
 *   DIALOG <class> <title>
 *     TEXT <text>
 *     BUTTON <text>
 *   EXIT <hex status>
 *   TIMEOUT                   (also after EXIT: a window of a program it
 *                              started was still up; that program is ended)
 *   TOO MANY WINDOWS          (more windows than it keeps: no reading)
 *   END
 *
 * No C run time (no default library): the NT 4.0 DDK's KERNEL32.LIB and
 * USER32.LIB name only calls Windows NT 3.1 and Windows 95 both have. The
 * image is linked as a console program of version 3.10 so that every system
 * the readings use loads it.
 */
#include <windows.h>

#define MAXWIN 1024           /* windows kept; more than this ends the run (TOO MANY WINDOWS) */
#define QUIET 10000            /* ms with no new window after the program's exit */

static HANDLE report;
static HWND seen[MAXWIN];      /* windows on the screen before the child, then the ones reported */
static DWORD seenPid[MAXWIN];  /* the process of each: Windows reuses a handle once its window is gone */
static int nseen;
static HWND found[MAXWIN];
static int nfound;
static int full;               /* seen[] could not hold a window */
static DWORD tStart, tLimit;   /* the run's start and SECONDS, in ms */
static int nbefore;            /* how many of seen[] were on the screen before the child */
static DWORD hold;             /* seconds a dialog stays up before it is answered */

static void put(const char *s)
{
    DWORD n;
    WriteFile(report, s, lstrlenA(s), &n, NULL);
    WriteFile(report, "\r\n", 2, &n, NULL);
}

static void put2(const char *a, const char *b)
{
    DWORD n;
    WriteFile(report, a, lstrlenA(a), &n, NULL);
    WriteFile(report, b, lstrlenA(b), &n, NULL);
    WriteFile(report, "\r\n", 2, &n, NULL);
}

static void clean(char *s)
{
    for (; *s; ++s) if (*s == '\r' || *s == '\n' || *s == '\t') *s = ' ';
}

/* Keeps a window with the process it belongs to. */
static void keep(HWND w)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    seen[nseen] = w;
    seenPid[nseen] = pid;
    ++nseen;
}

/* Whether kept window i is still the window kept: there, and of its process. */
static BOOL still(int i)
{
    DWORD pid = 0;
    if (!IsWindow(seen[i])) return FALSE;
    GetWindowThreadProcessId(seen[i], &pid);
    return pid == seenPid[i];
}

static BOOL CALLBACK takeSeen(HWND w, LPARAM l)
{
    if (nseen < MAXWIN) keep(w);
    else full = 1;
    return TRUE;
}

static BOOL isSeen(HWND w)
{
    int i;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    for (i = 0; i < nseen; ++i) if (seen[i] == w && seenPid[i] == pid) return TRUE;
    return FALSE;
}

static BOOL CALLBACK takeNew(HWND w, LPARAM l)
{
    char cls[64], title[128];
    if (isSeen(w) || nfound >= MAXWIN) return TRUE;
    cls[0] = title[0] = 0;
    GetClassNameA(w, cls, sizeof(cls));
    GetWindowTextA(w, title, sizeof(title));
    if (IsWindowVisible(w) && (lstrcmpA(cls, "#32770") == 0 || title[0])) found[nfound++] = w;
    return TRUE;
}

/* What is left of SECONDS, in ms. */
static DWORD remaining(void)
{
    DWORD used = GetTickCount() - tStart;
    return used < tLimit ? tLimit - used : 0;
}

static HWND defButton;
static HWND firstButton;

static BOOL CALLBACK child(HWND c, LPARAM l)
{
    char cls[32], text[512], line[600];
    cls[0] = text[0] = 0;
    GetClassNameA(c, cls, sizeof(cls));
    GetWindowTextA(c, text, sizeof(text));
    clean(text);
    if (lstrcmpiA(cls, "Static") == 0 && text[0]) {
        lstrcpyA(line, "  TEXT ");
        lstrcatA(line, text);
        put(line);
    } else if (lstrcmpiA(cls, "Button") == 0) {
        lstrcpyA(line, "  BUTTON ");
        lstrcatA(line, text);
        put(line);
        if (!firstButton) firstButton = c;
        if ((GetWindowLongA(c, GWL_STYLE) & 0xF) == BS_DEFPUSHBUTTON) defButton = c;
    }
    return TRUE;
}

/* Reports and answers the windows that are new; returns how many. */
static int dialogs(void)
{
    int i, n = 0;
    nfound = 0;
    EnumWindows(takeNew, 0);
    if (nfound >= MAXWIN) full = 1;
    for (i = 0; i < nfound; ++i) {
        char cls[64], title[128], line[256];
        HWND w = found[i], b;
        /* A window that cannot be kept as reported is not answered: it would
         * be reported and answered again on the next pass. */
        if (nseen >= MAXWIN) { full = 1; break; }
        /* No window is held past SECONDS: one found then is kept unreported
         * and unanswered, so that the run ends as a timeout and its program
         * is ended (anyLeft, endLeft). */
        if (!remaining()) { keep(w); continue; }
        cls[0] = title[0] = 0;
        GetClassNameA(w, cls, sizeof(cls));
        GetWindowTextA(w, title, sizeof(title));
        clean(title);
        lstrcpyA(line, "DIALOG ");
        lstrcatA(line, cls);
        lstrcatA(line, " ");
        lstrcatA(line, title);
        put(line);
        defButton = firstButton = NULL;
        EnumChildWindows(w, child, 0);
        if (hold) Sleep(hold * 1000 < remaining() ? hold * 1000 : remaining());
        b = defButton ? defButton : firstButton;
        if (b) PostMessageA(w, WM_COMMAND, (WPARAM)GetDlgCtrlID(b), (LPARAM)b);
        else PostMessageA(w, WM_CLOSE, 0, 0);
        keep(w);
        ++n;
    }
    return n;
}

/* Whether a window this run reported is still on the screen. */
static BOOL anyLeft(void)
{
    int i;
    for (i = nbefore; i < nseen; ++i) if (still(i) && IsWindowVisible(seen[i])) return TRUE;
    return FALSE;
}

/* Ends the program of each window this run reported that is still there:
 * one SETUP.EXE started and left running, so that it says nothing during
 * the next program's run. */
static void endLeft(void)
{
    int i;
    DWORD pid;
    HANDLE h;
    for (i = nbefore; i < nseen; ++i) {
        if (!still(i)) continue;
        pid = seenPid[i];
        h = pid ? OpenProcess(PROCESS_TERMINATE, FALSE, pid) : NULL;
        if (h) { TerminateProcess(h, 1); CloseHandle(h); }
    }
}

static char *skip(char *p)
{
    while (*p == ' ' || *p == '\t') ++p;
    return p;
}

static char *word(char *p, char *out, int cap)
{
    int n = 0;
    while (*p && *p != ' ' && *p != '\t') { if (n + 1 < cap) out[n++] = *p; ++p; }
    out[n] = 0;
    return skip(p);
}

void mainStart(void)
{
    char *p, name[260], secs[16], line[600];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD limit = 0, start, code, status;
    int i, timedOut = 0;

    p = GetCommandLineA();
    if (*p == '"') { ++p; while (*p && *p != '"') ++p; if (*p) ++p; }
    else while (*p && *p != ' ') ++p;
    p = skip(p);
    p = word(p, name, sizeof(name));
    p = word(p, secs, sizeof(secs));
    for (i = 0; secs[i] >= '0' && secs[i] <= '9'; ++i) limit = limit * 10 + (secs[i] - '0');
    if (secs[i] == ':') for (++i; secs[i] >= '0' && secs[i] <= '9'; ++i) hold = hold * 10 + (secs[i] - '0');
    if (!name[0] || !*p) ExitProcess(2);
    report = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (report == INVALID_HANDLE_VALUE) ExitProcess(3);
    put2("RDCUMSG 1 ", p);
    EnumWindows(takeSeen, 0);
    nbefore = nseen;
    if (full) { put("TOO MANY WINDOWS"); put("END"); CloseHandle(report); ExitProcess(4); }
    for (i = 0; i < (int)sizeof(si); ++i) ((char *)&si)[i] = 0;   /* no run time: no memset */
    si.cb = sizeof(si);
    tStart = GetTickCount();
    tLimit = limit * 1000;
    if (!CreateProcessA(NULL, p, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        wsprintfA(line, "CREATE failed %lu", GetLastError());
        put(line);
        /* The system may have said why in a box of its own. */
        start = GetTickCount();
        while (GetTickCount() - start < 4000) { dialogs(); Sleep(250); }
    } else {
        put("CREATE ok");
        start = GetTickCount();
        for (;;) {
            status = WaitForSingleObject(pi.hProcess, 400);
            dialogs();
            if (full) { timedOut = 1; break; }
            if (status == WAIT_OBJECT_0) break;
            if (GetTickCount() - start > limit * 1000) { timedOut = 1; break; }
        }
        if (!timedOut) {
            /* A box the system raises as the process ends, and what a program
             * it started says: SETUP.EXE starts the window and returns at once
             * (src/installer/rdcu_setup.c), so the window's message comes after
             * this exit. Watching goes on, within SECONDS, until QUIET ms have
             * passed with nothing new and no window this run reported is left,
             * so that it is neither lost nor seen by the next program's run. */
            DWORD last = GetTickCount();
            while (GetTickCount() - start <= limit * 1000) {
                Sleep(250);
                if (dialogs()) last = GetTickCount();
                if (full || (!anyLeft() && GetTickCount() - last >= QUIET)) break;
            }
            GetExitCodeProcess(pi.hProcess, &code);
            wsprintfA(line, "EXIT %08lX", code);
            put(line);
            if (full) put("TOO MANY WINDOWS");
            /* SECONDS reached with a window of a program it started still up */
            if (anyLeft()) { put("TIMEOUT"); endLeft(); }
        } else {
            put(full ? "TOO MANY WINDOWS" : "TIMEOUT");
            TerminateProcess(pi.hProcess, 1);
            /* and what it started: Windows does not end a child with its parent */
            endLeft();
        }
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    put("END");
    CloseHandle(report);
    ExitProcess(0);
}
