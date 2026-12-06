/*
 * setup.c - SETUP.EXE, at the package root: the program a person
 * double-clicks to install, update or uninstall the drivers (design record
 * 26 section 2; owner). It starts the installer's window,
 * tools\rdcuinst\RDCUWIZ.EXE, RDCUWZ64.EXE on 64-bit Windows, or
 * RDCUWZ31.EXE on NT 3.1 and 3.5 in the full scope, with its
 * own command line, and exits after the start. On NT 3.x in the full scope
 * it gives a directly started window time to appear and brings it forward.
 * INSTALL.BAT stays for the command line and scripts. On NT 3.1 and 3.5,
 * /unattended and /yes start RDCUSCR.EXE.
 *
 * WHY IT EXISTS. INSTALL.BAT, double-clicked, keeps a console window open
 * behind the installer's window for the whole run (an MS-DOS box on 98 SE
 * and ME). A windows-subsystem program opens none.
 *
 * ELEVATION. Its manifest asks for asInvoker: Vista's and 7's installer
 * detection would otherwise elevate a program named SETUP.EXE, a second
 * prompt for a program that changes nothing. The window's own manifest
 * asks for an administrator, and ShellExecuteEx raises that one prompt
 * (CreateProcess refuses such an image with ERROR_ELEVATION_REQUIRED).
 *
 * TARGETS AND BUILDS. ANSI C89, the in-repo MSVC 6.0, the C runtime
 * static. The full x86 scope links at subsystem 3.10 for NT 3.1.
 * The 98-up scope links at 4.0. ShellExecuteExA and IsWow64Process
 * are looked up at run time (see scripts/imports/setup.exe-x86.allow).
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include "rdcu_scope.h"
#include "rdcu_release.h"
#ifdef RDCU_SCOPE_GATE
#include "rdcu_inst_os.h"
#endif
#include <shellapi.h>
#include <stdio.h>
#include <string.h>

#define SETUP_PATH  (MAX_PATH + 64)
#define SETUP_CONSOLE_CMD (SETUP_PATH + 1024)
#define SETUP_WINDOW_CMD  (SETUP_PATH + 2048 + 3)
#define SETUP_TITLE "RDC USB Setup"

#ifndef SEE_MASK_FLAG_NO_UI
#define SEE_MASK_FLAG_NO_UI 0x00000400
#endif
/* SEE_MASK_NOASYNC's older name, in every shell from Windows 95 on. */
#ifndef SEE_MASK_FLAG_DDEWAIT
#define SEE_MASK_FLAG_DDEWAIT 0x00000100
#endif
#ifndef ERROR_CANCELLED
#define ERROR_CANCELLED 1223L
#endif

typedef BOOL (WINAPI *PFN_ISWOW64)(HANDLE, PBOOL);
typedef BOOL (WINAPI *PFN_SHELLEXECEX)(LPSHELLEXECUTEINFOA);

typedef struct {
    int (WINAPI *message_box)(HWND, LPCSTR, LPCSTR, UINT);
    BOOL (*create_process)(LPCSTR, LPSTR, LPCSTR, STARTUPINFOA *,
                           PROCESS_INFORMATION *, DWORD *);
    void (*bring_forward)(const PROCESS_INFORMATION *);
    BOOL (WINAPI *close_handle)(HANDLE);
    PFN_SHELLEXECEX (*find_shell)(HMODULE *);
    BOOL (*get_version)(OSVERSIONINFOA *);
    DWORD (WINAPI *get_error)(void);
    DWORD (*get_self_path)(char *, DWORD, int *);
    DWORD (WINAPI *get_attributes)(LPCSTR);
} SETUP_API;

/* The command line after the program's own name, its leading blanks
 * skipped: the arguments as typed, passed to the window unchanged. */
static const char *setup_tail(const char *cmd)
{
    if (*cmd == '"') {
        cmd = strchr(cmd + 1, '"');
        cmd = cmd != NULL ? cmd + 1 : "";
    } else {
        while (*cmd != '\0' && *cmd != ' ' && *cmd != '\t') {
            cmd++;
        }
    }
    while (*cmd == ' ' || *cmd == '\t') {
        cmd++;
    }
    return cmd;
}

/* 1 when the tail is the word /selftest alone. cmd.exe leaves a blank
 * before a redirection on the command line ("SETUP.EXE /selftest > f"
 * arrives as "/selftest "), so trailing blanks are allowed. */
static int setup_is_selftest(const char *tail)
{
    const char *w = "/selftest";

    while (*w != '\0') {
        if (*tail++ != *w++) {
            return 0;
        }
    }
    while (*tail == ' ' || *tail == '\t') {
        tail++;
    }
    return *tail == '\0';
}

/* From the program's own path: the package root (its directory) into root,
 * the selected program's path into wiz, each buffer size bytes. 0, or -1
 * when the path has no directory or the result does not fit. */
static int setup_paths(const char *self, const char *name, char *root, char *wiz,
                       size_t size)
{
    const char *slash = strrchr(self, '\\');
    size_t n;

    if (slash == NULL) {
        return -1;
    }
    n = (size_t)(slash - self);
    if (n + 2 > size ||
        n + strlen("\\tools\\rdcuinst\\") + strlen(name) + 1 > size) {
        return -1;
    }
    memcpy(root, self, n);
    root[n] = '\0';
    /* A drive's root keeps its backslash: "C:" alone names that drive's
     * current directory. */
    if (n == 2 && root[1] == ':') {
        root[2] = '\\';
        root[3] = '\0';
    }
    memcpy(wiz, self, n);
    strcpy(wiz + n, "\\tools\\rdcuinst\\");
    strcat(wiz, name);
    return 0;
}

static int is_64bit_windows(void)
{
    PFN_ISWOW64 isWow64;
    BOOL wow = FALSE;

    isWow64 = (PFN_ISWOW64)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                          "IsWow64Process");
    if (isWow64 == NULL || !isWow64(GetCurrentProcess(), &wow)) {
        return 0;
    }
    return wow ? 1 : 0;
}

/* ---- the console in the window's place on NT 3.1 and 3.5 -------------------- */

/* The next argument of the tail at s, from start with its length in len, as
 * the window's run time splits its command line: a blank outside quotes ends
 * it, and a quote opens or closes a quoted part, so "C:\usb"-unattended is one
 * argument and a switch inside quotes is part of the argument it is in (an
 * unterminated quote runs to the end). The leading blanks are skipped. 0 when
 * the tail is at its end. */
static int setup_arg(const char *s, const char **start, size_t *len)
{
    const char *p = s;
    const char *end;
    int quoted = 0;

    while (*p == ' ' || *p == '\t') {
        p++;
    }
    *start = p;
    if (*p == '\0') {
        return 0;
    }
    for (end = p; *end != '\0'; end++) {
        if (*end == '"') {
            quoted = !quoted;
        } else if (!quoted && (*end == ' ' || *end == '\t')) {
            break;
        }
    }
    *len = (size_t)(end - p);
    return 1;
}

/* 1 when the argument (start, len), read without its quotes as the window's
 * run time reads it, is word in either case: "/unattended" and
 * /"unattended" are /unattended there. */
static int setup_arg_is(const char *start, size_t len, const char *word)
{
    size_t i;
    size_t k = 0;

    for (i = 0; i < len; i++) {
        char c = start[i];

        if (c == '"') {
            continue;
        }
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if (word[k] == '\0' || c != word[k]) {
            return 0;
        }
        k++;
    }
    return word[k] == '\0';
}

/* 1 when the argument (start, len) is the switch name, written /name or
 * -name, in either case, a whole argument read without its quotes. */
static int setup_is_switch(const char *start, size_t len, const char *name)
{
    char sw[32];
    size_t n = strlen(name);

    if (n + 2 > sizeof(sw)) {
        return 0;
    }
    memcpy(sw + 1, name, n + 1);
    sw[0] = '/';
    if (setup_arg_is(start, len, sw)) {
        return 1;
    }
    sw[0] = '-';
    return setup_arg_is(start, len, sw);
}

/* 1 when the argument (start, len) is the bare word name in either case, as
 * the window's inst_eq reads it, read without its quotes. */
static int setup_is_name(const char *start, size_t len, const char *name)
{
    return setup_arg_is(start, len, name);
}

/* The argument after the switch at (start, len): its start and length in
 * (next, nextlen), or 0 when the tail ends there. */
static int setup_next(const char *start, size_t len, const char **next,
                      size_t *nextlen)
{
    return setup_arg(start + len, next, nextlen);
}

/* How many of the arguments after the switch at (start, len) that switch
 * takes as its values, as the window's inst_una_values takes them: /log,
 * /to, /dir and /from the next argument whatever it is; /set the next, and
 * the one after where the first holds no '=' and no ':'; /eject the next
 * where it does not begin with / or -, and the instance id after a bare
 * "id"; 0 for every other argument. A value spelled as a switch (/to
 * /unattended) is read as the value it is. */
/* The first character of the argument (start, len) read without its
 * quotes, as the window's run time reads it; 0 where it has none. */
static char setup_first(const char *start, size_t len)
{
    size_t i;

    for (i = 0; i < len; i++) {
        if (start[i] != '"') {
            return start[i];
        }
    }
    return 0;
}

static int setup_values(const char *start, size_t len)
{
    const char *b;
    const char *c;
    size_t bn;
    size_t cn;

    if (!setup_next(start, len, &b, &bn)) {
        return 0;
    }
    if (setup_is_switch(start, len, "log") ||
        setup_is_switch(start, len, "to") ||
        setup_is_switch(start, len, "dir") ||
        setup_is_switch(start, len, "from")) {
        return 1;
    }
    if (setup_is_switch(start, len, "set")) {
        if (setup_is_switch(b, bn, "show")) {
            return (setup_next(b, bn, &c, &cn) &&
                    setup_first(c, cn) != '/' && setup_first(c, cn) != '-') ? 2 : 1;
        }
        if (memchr(b, '=', bn) == NULL && memchr(b, ':', bn) == NULL) {
            return setup_next(b, bn, &c, &cn) ? 2 : 1;
        }
        return 1;
    }
    if (setup_is_switch(start, len, "eject")) {
        if (setup_first(b, bn) == '/' || setup_first(b, bn) == '-') {
            return 0;
        }
        return (setup_is_name(b, bn, "id") &&
                setup_next(b, bn, &c, &cn)) ? 2 : 1;
    }
    return 0;
}

/* 1 when the tail holds the window's /unattended switch as a whole argument
 * of its own (/unattended or -unattended, either case, read without its
 * quotes, and not an option's value). The tail is SETUP.EXE's arguments as typed,
 * after its own name. */
static int setup_unattended(const char *tail)
{
    const char *p = tail != NULL ? tail : "";
    const char *a;
    size_t an;

    while (setup_arg(p, &a, &an)) {
        int v;

        /* /yes is unattended in the window as /unattended is
         * (inst_una_cmd_on); the script installer takes it as it is. */
        if (setup_is_switch(a, an, "unattended") ||
            setup_is_switch(a, an, "yes")) {
            return 1;
        }
        v = setup_values(a, an);
        p = a + an;
        while (v-- > 0) {
            const char *b;
            size_t bn;

            if (!setup_arg(p, &b, &bn)) {
                break;
            }
            p = b + bn;
        }
    }
    return 0;
}

/* The console fallback uses the script installer for the window's
 * unattended mode (design record 0057, section 5). */
static const char *setup_fallback_name(const char *tail)
{
    return setup_unattended(tail) ? "RDCUSCR.EXE" : "RDCUINST.EXE";
}

/* The installer program named name under the package root's tools\rdcuinst,
 * into out, size bytes. 0, or -1 when it does not fit. */
static int setup_tool_path(const char *root, const char *name, char *out,
                           size_t size)
{
    const char *sep = "\\tools\\rdcuinst\\";
    size_t n;

    if (root == NULL) {
        return -1;
    }
    n = strlen(root);
    /* A drive's root already ends in a backslash: "D:\tools\...", not
     * "D:\\tools\...". */
    if (n > 0 && root[n - 1] == '\\') {
        sep = "tools\\rdcuinst\\";
    }
    if (n + strlen(sep) + strlen(name) + 1 > size) {
        return -1;
    }
    strcpy(out, root);
    strcat(out, sep);
    strcat(out, name);
    return 0;
}

/* The command line for CreateProcessA: the program's path quoted, then the
 * tail with every /unattended that stands as a switch left out with the
 * blanks after it. 0 written, or -1 when it does not fit. */
static int setup_cmd(const char *prog, const char *tail, char *out,
                     size_t size)
{
    size_t n;
    int started = 0;
    const char *p = tail != NULL ? tail : "";
    const char *a;
    size_t an;

    if (strlen(prog) + 3 > size) {
        return -1;
    }
    out[0] = '"';
    memcpy(out + 1, prog, strlen(prog));
    n = strlen(prog) + 1;
    out[n++] = '"';
    while (setup_arg(p, &a, &an)) {
        int v;

        if (setup_is_switch(a, an, "unattended")) {
            p = a + an;
            continue;
        }
        if (!started) {
            /* One blank before the first kept argument's byte. */
            if (n + 1 >= size) {
                return -1;
            }
            out[n++] = ' ';
            started = 1;
        }
        if (n + an >= size) {
            return -1;
        }
        memcpy(out + n, a, an);
        n += an;
        p = a + an;
        while (*p == ' ' || *p == '\t') {
            if (n + 1 >= size) {
                return -1;
            }
            out[n++] = *p++;
        }
        v = setup_values(a, an);
        while (v-- > 0) {
            const char *b;
            size_t bn;

            if (!setup_arg(p, &b, &bn)) {
                break;
            }
            if (n + bn >= size) {
                return -1;
            }
            memcpy(out + n, b, bn);
            n += bn;
            p = b + bn;
            while (*p == ' ' || *p == '\t') {
                if (n + 1 >= size) {
                    return -1;
                }
                out[n++] = *p++;
            }
        }
    }
    out[n] = '\0';
    return 0;
}

typedef enum {
    SETUP_LAUNCH_SHELL,
    SETUP_LAUNCH_CONSOLE,
    SETUP_LAUNCH_WINDOW,
    SETUP_LAUNCH_EARLY_WINDOW
} SETUP_LAUNCH;

/* The window reads its own switches, so give it the same tail as the shell. */
static int setup_create_cmd(SETUP_LAUNCH launch, const char *prog,
                            const char *tail, char *out, size_t size)
{
    size_t n;
    size_t tailLen;

    if (launch == SETUP_LAUNCH_CONSOLE) {
        if (size > SETUP_CONSOLE_CMD) {
            size = SETUP_CONSOLE_CMD;
        }
        return setup_cmd(prog, tail, out, size);
    }

    n = strlen(prog);
    tailLen = tail != NULL ? strlen(tail) : 0;
    if (n + 3 + (tailLen != 0 ? tailLen + 1 : 0) > size) {
        return -1;
    }

    out[0] = '"';
    memcpy(out + 1, prog, n);
    out[n + 1] = '"';
    n += 2;
    if (tailLen != 0) {
        out[n++] = ' ';
        memcpy(out + n, tail, tailLen);
        n += tailLen;
    }
    out[n] = '\0';
    return 0;
}

static SETUP_LAUNCH setup_launch(DWORD platform, DWORD major, DWORD minor,
                                 const char *tail)
{
#ifdef RDCU_SCOPE_98UP
    (void)tail;
#endif
    /* Use CreateProcess on NT 3.x. ShellExecuteExA failed on NT 3.51,
     * and the early window's unattended mode has yet to be read. */
    if (platform == VER_PLATFORM_WIN32_NT && major == 3) {
#ifndef RDCU_SCOPE_98UP
        if (minor < 51) {
            return setup_unattended(tail) ? SETUP_LAUNCH_CONSOLE
                                         : SETUP_LAUNCH_EARLY_WINDOW;
        }
        return SETUP_LAUNCH_WINDOW;
#else
        return minor < 51 ? SETUP_LAUNCH_CONSOLE : SETUP_LAUNCH_WINDOW;
#endif
    }
    return SETUP_LAUNCH_SHELL;
}

/* NT 3.1 rejects MB_TOPMOST with ERROR_INVALID_FLAGS. */
static const UINT setup_fail_flags[] = {
    MB_OK | MB_ICONSTOP | MB_SETFOREGROUND | MB_TOPMOST,
    MB_OK | MB_ICONSTOP | MB_SETFOREGROUND,
    MB_OK | MB_ICONSTOP
};

/* ---- the self-test ---------------------------------------------------------- */

static int stChecks;
static int stFailures;

static void st(int ok, const char *what)
{
    stChecks++;
    if (!ok) {
        stFailures++;
        printf("FAIL: %s\n", what);
    }
}

static void st_launch(void);
#ifndef RDCU_SCOPE_98UP
static void st_handoff(void);
#endif

static int selftest(void)
{
    char root[SETUP_PATH];
    char wiz[SETUP_PATH];
    char longp[SETUP_PATH * 2];

    {
        const char *refusal = rdcu_release_refusal(0, 4, 10, 1998);
        st(refusal == NULL, "98 First Edition is eligible");
        st(!rdcu_release_refusal(0, 4, 10, 2222), "98 SE is eligible");
        st(!rdcu_release_refusal(0, 4, 90, 3000), "ME is eligible");
        st(!rdcu_release_refusal(1, 5, 0, 2195), "2000 is eligible");
        st(!rdcu_release_refusal(1, 5, 2, 3790), "Server 2003 is eligible");
#ifdef RDCU_SCOPE_98UP
        st(rdcu_release_refusal(0, 4, 0, 950) != NULL, "95 is outside release 1");
        st(rdcu_release_refusal(1, 3, 51, 1057) != NULL, "NT 3.51 is outside release 1");
        st(rdcu_release_refusal(1, 4, 0, 1381) != NULL, "NT 4.0 is outside release 1");
#else
        st(!rdcu_release_refusal(0, 4, 0, 950), "full scope keeps 95");
        st(!rdcu_release_refusal(1, 4, 0, 1381), "full scope keeps NT 4.0");
#endif
    }

    st(strcmp(setup_tail("\"C:\\a b\\SETUP.EXE\" /uninstall"), "/uninstall") == 0,
       "quoted name, one argument");
    st(strcmp(setup_tail("C:\\PKG\\SETUP.EXE /debug /to C:\\X"),
              "/debug /to C:\\X") == 0,
       "bare name, three arguments");
    st(strcmp(setup_tail("SETUP"), "") == 0, "no argument");
    st(strcmp(setup_tail("\"SETUP.EXE\""), "") == 0, "quoted name, no argument");
    st(strcmp(setup_tail("\"SETUP.EXE"), "") == 0, "unterminated quote");
    st(strcmp(setup_tail("SETUP.EXE  \t /set A=1"), "/set A=1") == 0,
       "blanks before the arguments");
    st(setup_is_selftest("/selftest") && setup_is_selftest("/selftest  "),
       "/selftest, with and without trailing blanks");
    st(!setup_is_selftest("/selftest /uninstall") &&
       !setup_is_selftest("/selftes") && !setup_is_selftest("/selftestx") &&
       !setup_is_selftest(""),
       "/selftest with company, cut short or run on is the window's");

    st(setup_paths("C:\\PKG\\X 1\\SETUP.EXE", "RDCUWIZ.EXE", root, wiz, sizeof(root)) == 0 &&
       strcmp(root, "C:\\PKG\\X 1") == 0 &&
       strcmp(wiz, "C:\\PKG\\X 1\\tools\\rdcuinst\\RDCUWIZ.EXE") == 0,
       "the 32-bit window");
    st(setup_paths("D:\\SETUP.EXE", "RDCUWZ64.EXE", root, wiz, sizeof(root)) == 0 &&
       strcmp(root, "D:\\") == 0 &&
       strcmp(wiz, "D:\\tools\\rdcuinst\\RDCUWZ64.EXE") == 0,
       "the x64 window, a drive's root");
    st(setup_paths("\\\\srv\\share\\pkg\\SETUP.EXE", "RDCUWIZ.EXE", root, wiz,
                   sizeof(root)) == 0 &&
       strcmp(root, "\\\\srv\\share\\pkg") == 0 &&
       strcmp(wiz, "\\\\srv\\share\\pkg\\tools\\rdcuinst\\RDCUWIZ.EXE") == 0,
       "a package on a share");
    st(setup_paths("SETUP.EXE", "RDCUWIZ.EXE", root, wiz, sizeof(root)) == -1,
       "no directory refused");
    memset(longp, 'a', sizeof(longp) - 1);
    longp[sizeof(longp) - 1] = '\0';
    longp[2] = '\\';
    longp[sizeof(longp) - 12] = '\\';
    st(setup_paths(longp, "RDCUWIZ.EXE", root, wiz, sizeof(root)) == -1,
       "a path too long refused");

    st(!setup_unattended("/uninstall") && !setup_unattended("/yess") &&
       !setup_unattended("/unattendedx") && !setup_unattended("/unatten") &&
       !setup_unattended("\"/to /unattended\"") && !setup_unattended("") &&
       !setup_unattended(NULL),
       "none of these is the window's switch");
    st(!setup_unattended("/to /unattended") &&
       !setup_unattended("/to C:\\usb-unattended") &&
       !setup_unattended("C:\\usb-unattended") &&
       !setup_unattended("/to \"/unattended\""),
       "a value that looks like the switch, quoted or not, is none");
    st(setup_unattended("\"/unattended\"") &&
       setup_unattended("/uninstall \"-UNATTENDED\""),
       "the switch quoted whole is the switch, as the window reads it");
    st(!setup_unattended("/to \"C:\\usb\"-unattended") &&
       !setup_unattended("\"C:\\a b\"-unattended") &&
       setup_unattended("/\"unattended\"") &&
       strcmp(setup_fallback_name("/to \"C:\\usb\"-unattended"), "RDCUINST.EXE") == 0,
       "a quoted part joined to the rest is one argument, as the window reads it");
    st(setup_unattended("/set /show \"/unattended\"") &&
       setup_unattended("/set /show \"-unattended\"") &&
       setup_unattended("/eject \"/unattended\"") &&
       !setup_unattended("/set /show \"x\" /list") &&
       strcmp(setup_fallback_name("/set /show \"/unattended\""), "RDCUSCR.EXE") == 0,
       "a quoted switch after /set /show or /eject is a switch, not their value");
    st(setup_unattended("/unattended") && setup_unattended("-unattended") &&
       setup_unattended("/UNATTENDED") &&
       setup_unattended("/uninstall /unattended") &&
       setup_unattended("/unattended /uninstall") &&
       setup_unattended("/uninstall /unattended /list"),
       "the window's /unattended switch, each spelling and place");
    st(strcmp(setup_fallback_name("/uninstall"), "RDCUINST.EXE") == 0 &&
       strcmp(setup_fallback_name("/to /yes"), "RDCUINST.EXE") == 0 &&
       strcmp(setup_fallback_name(NULL), "RDCUINST.EXE") == 0,
       "the console, where the window would be started");
    st(strcmp(setup_fallback_name("/unattended"), "RDCUSCR.EXE") == 0 &&
       strcmp(setup_fallback_name("/yes"), "RDCUSCR.EXE") == 0 &&
       strcmp(setup_fallback_name("/uninstall -YES"), "RDCUSCR.EXE") == 0,
       "the script installer when the tail is unattended");
    st(setup_tool_path("C:\\PKG", "RDCUINST.EXE", wiz, sizeof(wiz)) == 0 &&
       strcmp(wiz, "C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE") == 0 &&
       setup_tool_path("D:\\", "RDCUSCR.EXE", wiz, sizeof(wiz)) == 0 &&
       strcmp(wiz, "D:\\tools\\rdcuinst\\RDCUSCR.EXE") == 0,
       "the console's and the script installer's paths");
    st(setup_tool_path("C:\\PKG", "RDCUINST.EXE", wiz, 8) == -1 &&
       setup_tool_path(NULL, "RDCUINST.EXE", wiz, sizeof(wiz)) == -1,
       "a path that does not fit, or no root, refused");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", "/uninstall", root,
                 sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /uninstall") == 0,
       "the console's command line");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", NULL, root,
                 sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\"") == 0,
       "the command line with no parameters");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE",
                 "/unattended /uninstall", root, sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\" /uninstall") == 0,
       "the script installer's line drops /unattended");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE", "/unattended", root,
                 sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\"") == 0,
       "a lone /unattended leaves just the program");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", "\"/to /unattended\"",
                 root, sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" \"/to /unattended\"") == 0,
       "a quoted /unattended is a value, not the switch");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", "/to /unattended",
                 root, sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /to /unattended") == 0,
       "a value spelled as the switch is kept as the value");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", "/to C:\\usb-unattended",
                 root, sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /to C:\\usb-unattended") == 0,
       "a value that holds -unattended is kept whole");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE", "/unattended",
                 wiz, sizeof(wiz)) == 0 &&
       setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE", "\"/unattended\"",
                 root, sizeof(root)) == 0 &&
       strcmp(root, wiz) == 0,
       "a switch quoted whole is dropped as the bare one is");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE",
                 "/uninstall /unattended /list", root, sizeof(root)) == 0 &&
       strcmp(root, "\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\" /uninstall /list") == 0,
       "the switch in the middle is left out");
    st(setup_cmd("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", "/uninstall",
                 root, 8) == -1 &&
       setup_cmd("P.EXE", "/uninstall /list", root, 10) == -1,
       "a command line that does not fit is refused");

    {
        const char *prog = "C:\\a b\\RDCUWIZ.EXE";
        const char *tail = "/yes  /to \"C:\\a b\"\t";
        static char cmd[SETUP_WINDOW_CMD];
        static char longTail[SETUP_WINDOW_CMD + 1];

        st(setup_create_cmd(SETUP_LAUNCH_WINDOW, prog, "/unattended /uninstall",
                            cmd, sizeof(cmd)) == 0 &&
           strcmp(cmd, "\"C:\\a b\\RDCUWIZ.EXE\" /unattended /uninstall") == 0,
           "the window keeps /unattended");
        st(setup_create_cmd(SETUP_LAUNCH_CONSOLE, "RDCUSCR.EXE",
                            "/unattended /uninstall", cmd, sizeof(cmd)) == 0 &&
           strcmp(cmd, "\"RDCUSCR.EXE\" /uninstall") == 0,
           "the console drops /unattended");
        st(setup_create_cmd(SETUP_LAUNCH_WINDOW, prog, tail, cmd, sizeof(cmd)) == 0 &&
           strcmp(cmd, "\"C:\\a b\\RDCUWIZ.EXE\" /yes  /to \"C:\\a b\"\t") == 0,
           "the window keeps /yes, quotes and spaces");
        st(setup_create_cmd(SETUP_LAUNCH_CONSOLE, "RDCUSCR.EXE", tail,
                            cmd, sizeof(cmd)) == 0 &&
           strcmp(cmd, "\"RDCUSCR.EXE\" /yes  /to \"C:\\a b\"\t") == 0,
           "the console keeps /yes, quotes and spaces");
        st(setup_create_cmd(SETUP_LAUNCH_WINDOW, prog, NULL, cmd, sizeof(cmd)) == 0 &&
           strcmp(cmd, "\"C:\\a b\\RDCUWIZ.EXE\"") == 0,
           "the window command with no parameters");

        memset(longTail, 'x', sizeof(longTail) - 1);
        longTail[sizeof(longTail) - 1] = '\0';
        st(setup_create_cmd(SETUP_LAUNCH_WINDOW, prog, longTail,
                            cmd, sizeof(cmd)) == -1,
           "an overlong window command is refused");
        longTail[2048] = '\0';
        st(setup_create_cmd(SETUP_LAUNCH_WINDOW, prog, longTail,
                            cmd, sizeof(cmd)) == 0 &&
           strcmp(cmd + strlen(prog) + 3, longTail) == 0,
           "the window takes a 2048-byte tail whole");
        st(setup_create_cmd(SETUP_LAUNCH_CONSOLE, "RDCUSCR.EXE", longTail,
                            cmd, sizeof(cmd)) == -1,
           "an overlong console command is refused");
    }

#ifndef RDCU_SCOPE_98UP
    st(setup_launch(VER_PLATFORM_WIN32_NT, 3, 10, "") == SETUP_LAUNCH_EARLY_WINDOW &&
       setup_launch(VER_PLATFORM_WIN32_NT, 3, 50, "/uninstall") == SETUP_LAUNCH_EARLY_WINDOW,
       "NT 3.1 and NT 3.5 start the early window");
    st(setup_launch(VER_PLATFORM_WIN32_NT, 3, 10, "/yes") == SETUP_LAUNCH_CONSOLE &&
       setup_launch(VER_PLATFORM_WIN32_NT, 3, 50, "/unattended") == SETUP_LAUNCH_CONSOLE,
       "NT 3.1 and NT 3.5 use the script installer for unattended runs");
#else
    st(setup_launch(VER_PLATFORM_WIN32_NT, 3, 10, "") == SETUP_LAUNCH_CONSOLE &&
       setup_launch(VER_PLATFORM_WIN32_NT, 3, 50, "") == SETUP_LAUNCH_CONSOLE,
       "the 98-up launch table keeps the console fallback");
#endif
    st(setup_launch(VER_PLATFORM_WIN32_NT, 3, 51, "") == SETUP_LAUNCH_WINDOW,
       "NT 3.51 starts the window directly");
    st(setup_launch(VER_PLATFORM_WIN32_NT, 4, 0, "") == SETUP_LAUNCH_SHELL &&
       setup_launch(VER_PLATFORM_WIN32_WINDOWS, 4, 0, "") == SETUP_LAUNCH_SHELL &&
       setup_launch(VER_PLATFORM_WIN32_NT, 10, 0, "") == SETUP_LAUNCH_SHELL,
       "NT 4.0, Windows 95 and later use the shell");
    st(setup_launch(VER_PLATFORM_WIN32s, 3, 10, "") == SETUP_LAUNCH_SHELL,
       "the NT 3.x choice applies only to NT");
    st(sizeof(setup_fail_flags) / sizeof(setup_fail_flags[0]) == 3 &&
       setup_fail_flags[0] == (MB_OK | MB_ICONSTOP | MB_SETFOREGROUND | MB_TOPMOST) &&
       setup_fail_flags[1] == (MB_OK | MB_ICONSTOP | MB_SETFOREGROUND) &&
       setup_fail_flags[2] == (MB_OK | MB_ICONSTOP),
       "the refusal box drops topmost first, then set foreground");

    st_launch();
#ifndef RDCU_SCOPE_98UP
    st_handoff();
#endif
    printf("%d checks, %d failures\n", stChecks, stFailures);
    return stFailures == 0 ? 0 : 1;
}

/* ---- WinMain ------------------------------------------------------------------- */

/* The owner of the elevation prompt and of the message box: an empty
 * popup of no size, made the foreground window while SETUP.EXE still has
 * the right Explorer's start gave it. A declined prompt hands the
 * foreground back to its owner; with no owner it went to Explorer, and the
 * message box, even topmost, opened behind Explorer's window (read on
 * Windows 7). It sits at the screen's centre, where the prompt, placed by
 * its owner, then opens. */
static HWND gOwner;

static int fail(const SETUP_API *api, const char *text)
{
    size_t i;

    for (i = 0; i < sizeof(setup_fail_flags) / sizeof(setup_fail_flags[0]); i++) {
        if (api->message_box(gOwner, text, SETUP_TITLE, setup_fail_flags[i]) != 0) {
            break;
        }
    }
    return 1;
}

static int setup_start_failed(const SETUP_API *api, const char *prog,
                              int window, DWORD err)
{
    char text[SETUP_PATH + 256];

    if (err == ERROR_CANCELLED) {
        return fail(api, "The installer was not started: it needs an "
                    "administrator's approval, which was not given.\n\n"
                    "Run SETUP.EXE again and answer Yes, or sign in as "
                    "an administrator.");
    }
    _snprintf(text, sizeof(text) - 1,
              "The installer%s, %s, could not be started (error %lu).",
              window ? "'s window" : "", prog, (unsigned long)err);
    text[sizeof(text) - 1] = '\0';
    return fail(api, text);
}

static int setup_create(const SETUP_API *api, const SHELLEXECUTEINFOA *sei,
                        SETUP_LAUNCH launch, const char *prog)
{
    char cmd[SETUP_WINDOW_CMD];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD err;

    if (setup_create_cmd(launch, prog, sei->lpParameters, cmd, sizeof(cmd)) != 0) {
        return fail(api, "SETUP.EXE could not build the installer's command line.");
    }
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = (WORD)sei->nShow;
    /* NT 3.1 needs the explicit application path. Keep the quoted path in
     * cmd for the child's argv[0]. */
    if (!api->create_process(prog, cmd, sei->lpDirectory, &si, &pi, &err)) {
        return setup_start_failed(api, prog, launch != SETUP_LAUNCH_CONSOLE, err);
    }
    if (api->bring_forward != NULL &&
        (launch == SETUP_LAUNCH_WINDOW || launch == SETUP_LAUNCH_EARLY_WINDOW)) {
        api->bring_forward(&pi);
    }
    api->close_handle(pi.hThread);
    api->close_handle(pi.hProcess);
    return 0;
}

static int setup_shell_fallback(const SETUP_API *api, const SHELLEXECUTEINFOA *sei)
{
    char fallback[SETUP_PATH];

    if (setup_tool_path(sei->lpDirectory, setup_fallback_name(sei->lpParameters),
                        fallback, sizeof(fallback)) != 0) {
        return fail(api, "SETUP.EXE could not build the installer program's path.");
    }
    return setup_create(api, sei, SETUP_LAUNCH_CONSOLE, fallback);
}

static int setup_exec(const SETUP_API *api, SHELLEXECUTEINFOA *sei,
                      SETUP_LAUNCH launch)
{
    HMODULE sh = NULL;
    PFN_SHELLEXECEX exec;
    BOOL started;
    DWORD err = 0;

#ifdef RDCU_SCOPE_98UP
    if (launch == SETUP_LAUNCH_CONSOLE) {
        return setup_shell_fallback(api, sei);
    }
#endif
    if (launch != SETUP_LAUNCH_SHELL) {
        return setup_create(api, sei, launch, sei->lpFile);
    }
    exec = api->find_shell(&sh);
    if (exec == NULL) {
        return setup_shell_fallback(api, sei);
    }
    started = exec(sei);
    if (!started) {
        err = api->get_error();
    }
    if (sh != NULL) {
        FreeLibrary(sh);
    }
    return started ? 0 : setup_start_failed(api, sei->lpFile, 1, err);
}

static BOOL setup_create_process(LPCSTR prog, LPSTR cmd, LPCSTR dir,
                                 STARTUPINFOA *si, PROCESS_INFORMATION *pi,
                                 DWORD *err)
{
    if (!CreateProcessA(prog, cmd, NULL, NULL, FALSE, 0, NULL, dir, si, pi)) {
        *err = GetLastError();
        return FALSE;
    }
    return TRUE;
}

#ifndef RDCU_SCOPE_98UP
#define SETUP_HANDOFF_LIMIT 4000
#define SETUP_HANDOFF_INTERVAL 200

typedef DWORD (WINAPI *PFN_WAIT_INPUT_IDLE)(HANDLE, DWORD);

typedef struct {
    BOOL visible;
    BOOL caption;
    ULONGLONG area;
} SETUP_WINDOW_CANDIDATE;

typedef struct {
    DWORD pid;
    HWND window;
    SETUP_WINDOW_CANDIDATE best;
} SETUP_WINDOW_SEARCH;

/* Rank the candidates as EnumWindows supplies them. A caption distinguishes
 * the wizard from transient popups. Keep enumeration order for ties. */
static BOOL setup_prefer_window(const SETUP_WINDOW_CANDIDATE *candidate,
                                const SETUP_WINDOW_CANDIDATE *best)
{
    if (!candidate->visible) {
        return FALSE;
    }
    if (!best->visible || candidate->caption != best->caption) {
        return !best->visible || candidate->caption;
    }
    return candidate->area > best->area;
}

static BOOL setup_handoff_done(unsigned int *consecutive, BOOL foreground,
                               DWORD elapsed)
{
    *consecutive = foreground ? *consecutive + 1 : 0;
    return *consecutive >= 2 || elapsed >= SETUP_HANDOFF_LIMIT;
}

static BOOL setup_window_in_process(HWND window, DWORD pid)
{
    DWORD owner;

    return window != NULL && GetWindowThreadProcessId(window, &owner) != 0 &&
           owner == pid;
}

static BOOL CALLBACK setup_find_window(HWND window, LPARAM param)
{
    SETUP_WINDOW_SEARCH *search = (SETUP_WINDOW_SEARCH *)param;
    SETUP_WINDOW_CANDIDATE candidate;
    RECT rect;

    candidate.visible = IsWindowVisible(window);
    if (!candidate.visible || !setup_window_in_process(window, search->pid)) {
        return TRUE;
    }
    candidate.caption = (GetWindowLongA(window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION;
    candidate.area = 0;
    if (GetWindowRect(window, &rect) && rect.right > rect.left && rect.bottom > rect.top) {
        candidate.area = (ULONGLONG)((LONGLONG)rect.right - rect.left) *
                         (ULONGLONG)((LONGLONG)rect.bottom - rect.top);
    }
    if (setup_prefer_window(&candidate, &search->best)) {
        search->window = window;
        search->best = candidate;
    }
    return TRUE;
}

static void setup_bring_forward(const PROCESS_INFORMATION *pi)
{
    PFN_WAIT_INPUT_IDLE waitIdle;
    SETUP_WINDOW_SEARCH search;
    DWORD start, elapsed, remaining;
    unsigned int consecutive = 0;

    waitIdle = (PFN_WAIT_INPUT_IDLE)GetProcAddress(GetModuleHandleA("user32.dll"),
                                                  "WaitForInputIdle");
    if (waitIdle == NULL) {
        waitIdle = (PFN_WAIT_INPUT_IDLE)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                                      "WaitForInputIdle");
    }
    if (waitIdle != NULL) {
        waitIdle(pi->hProcess, 10000);
    }

    /* An idle GUI thread can still have no visible window. Share the wait
     * budget between finding it and confirming that the handoff sticks. */
    start = GetTickCount();
    do {
        memset(&search, 0, sizeof(search));
        search.pid = pi->dwProcessId;
        EnumWindows(setup_find_window, (LPARAM)&search);

        /* Reacquiring focus this round must not hide a loss between rounds. */
        if (consecutive != 0 &&
            !setup_window_in_process(GetForegroundWindow(), search.pid)) {
            consecutive = 0;
        }
        if (search.window != NULL) {
            if (IsIconic(search.window)) {
                ShowWindow(search.window, SW_SHOWNORMAL);
            }
            SetWindowPos(search.window, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE);
            SetWindowPos(search.window, HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE);
            BringWindowToTop(search.window);
            SetForegroundWindow(search.window);
        }
        elapsed = GetTickCount() - start;
        if (setup_handoff_done(&consecutive, search.window != NULL &&
                               setup_window_in_process(GetForegroundWindow(), search.pid),
                               elapsed)) {
            return;
        }
        remaining = SETUP_HANDOFF_LIMIT - elapsed;
        Sleep(remaining < SETUP_HANDOFF_INTERVAL ? remaining : SETUP_HANDOFF_INTERVAL);
    } while (GetTickCount() - start < SETUP_HANDOFF_LIMIT);
}

static void st_handoff(void)
{
    static const SETUP_WINDOW_CANDIDATE none = { FALSE, FALSE, 0 };
    static const SETUP_WINDOW_CANDIDATE windows[] = {
        { FALSE, TRUE, 900 },
        { TRUE, FALSE, 400 },
        { TRUE, FALSE, 500 },
        { TRUE, TRUE, 100 },
        { TRUE, TRUE, 100 },
        { TRUE, TRUE, 200 }
    };
    const SETUP_WINDOW_CANDIDATE *best = &none;
    unsigned int consecutive = 0;
    unsigned int i;

    st(!setup_prefer_window(&windows[0], &none), "a hidden window is skipped");
    st(setup_prefer_window(&windows[2], &windows[1]),
       "the largest window wins when neither has a caption");
    st(setup_prefer_window(&windows[3], &windows[2]),
       "a captioned window ranks ahead of a larger popup");
    st(!setup_prefer_window(&windows[4], &windows[3]),
       "equally ranked windows keep enumeration order");
    for (i = 0; i < sizeof(windows) / sizeof(windows[0]); i++) {
        if (setup_prefer_window(&windows[i], best)) {
            best = &windows[i];
        }
    }
    st(best == &windows[5], "the largest visible captioned window wins");

    st(!setup_handoff_done(&consecutive, TRUE, 0) && consecutive == 1,
       "one foreground round keeps polling");
    st(!setup_handoff_done(&consecutive, FALSE, 200) && consecutive == 0,
       "losing the foreground resets the round count");
    st(!setup_handoff_done(&consecutive, TRUE, 400) && consecutive == 1,
       "regaining the foreground starts a fresh round count");
    st(setup_handoff_done(&consecutive, TRUE, 600) && consecutive == 2,
       "two consecutive foreground rounds finish the handoff");
    st(!setup_handoff_done(&consecutive, FALSE, SETUP_HANDOFF_LIMIT - 1) &&
       consecutive == 0, "polling can continue before its deadline");
    st(setup_handoff_done(&consecutive, FALSE, SETUP_HANDOFF_LIMIT),
       "the deadline ends polling even without the foreground");
}
#endif

static PFN_SHELLEXECEX setup_find_shell(HMODULE *sh)
{
    PFN_SHELLEXECEX exec;

    *sh = LoadLibraryA("shell32.dll");
    if (*sh == NULL) {
        return NULL;
    }
    exec = (PFN_SHELLEXECEX)GetProcAddress(*sh, "ShellExecuteExA");
    if (exec == NULL) {
        FreeLibrary(*sh);
        *sh = NULL;
    }
    return exec;
}

static BOOL setup_get_version(OSVERSIONINFOA *version)
{
#ifdef RDCU_SCOPE_GATE
    return rdcu_inst_os_read(version);
#else
    version->dwOSVersionInfoSize = sizeof(*version);
    return GetVersionExA(version);
#endif
}

static DWORD setup_get_self_path(char *self, DWORD size, int *is64)
{
    DWORD len = GetModuleFileNameA(NULL, self, size);

    if (len != 0 && len < size) {
        *is64 = is_64bit_windows();
    }
    return len;
}

static int setup_run(const SETUP_API *api, const char *tail)
{
    char self[SETUP_PATH];
    char root[SETUP_PATH];
    char wiz[SETUP_PATH];
    char text[SETUP_PATH + 256];
    SHELLEXECUTEINFOA sei;
    SETUP_LAUNCH launch = SETUP_LAUNCH_SHELL;
    const char *name;
    DWORD len;
    DWORD osPlatform = 0, osMajor = 0, osMinor = 0;
    int osRead = 0;
    int is64 = 0;

    {
        OSVERSIONINFOA version;

        if (api->get_version(&version)) {
#ifdef RDCU_SCOPE_GATE
            const char *refusal = rdcu_inst_os_refusal(&version);
#else
            const char *refusal = rdcu_release_refusal(
                version.dwPlatformId == VER_PLATFORM_WIN32_NT,
                version.dwMajorVersion, version.dwMinorVersion,
                version.dwBuildNumber & 0xFFFFUL);
#endif
            if (refusal != NULL) return fail(api, refusal);
            osPlatform = version.dwPlatformId;
            osMajor = version.dwMajorVersion;
            osMinor = version.dwMinorVersion;
            osRead = 1;
        }
    }
#ifdef RDCU_SCOPE_GATE
    /* The system gate comes before /selftest and before the command tail
     * picks the front end (a scoped Setup reads the tail here). */
    if (tail == NULL) {
        tail = setup_tail(GetCommandLineA());
        if (setup_is_selftest(tail)) {
            return selftest();
        }
    }
#endif
    if (osRead) {
        launch = setup_launch(osPlatform, osMajor, osMinor, tail);
    }
    len = api->get_self_path(self, sizeof(self), &is64);
    name = is64 ? "RDCUWZ64.EXE" : "RDCUWIZ.EXE";
#ifndef RDCU_SCOPE_98UP
    if (launch == SETUP_LAUNCH_EARLY_WINDOW) {
        name = "RDCUWZ31.EXE";
    } else if (launch == SETUP_LAUNCH_CONSOLE) {
        name = setup_fallback_name(tail);
    }
#endif
    if (len == 0 || len >= sizeof(self) ||
        setup_paths(self, name, root, wiz, sizeof(wiz)) != 0) {
        return fail(api, "SETUP.EXE cannot read its own location. Unzip the whole "
                    "package to a folder with a shorter path and run "
                    "SETUP.EXE from its top directory.");
    }
    if (api->get_attributes(wiz) == 0xFFFFFFFFUL) {
        _snprintf(text, sizeof(text) - 1,
                  "The installer%s, %s, is missing.\n\nUnzip the "
                  "whole package and run SETUP.EXE from its top directory.",
#ifndef RDCU_SCOPE_98UP
                  launch == SETUP_LAUNCH_CONSOLE ? "" : "'s window",
#else
                  "'s window",
#endif
                  wiz);
        text[sizeof(text) - 1] = '\0';
        return fail(api, text);
    }
    memset(&sei, 0, sizeof(sei));
    sei.cbSize = sizeof(sei);
    /* The process ends straight after the call, with no message loop, so
     * the shell is asked to finish the start before it returns (it does
     * not wait for the window to end). */
    sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_FLAG_DDEWAIT;
    sei.hwnd = gOwner;
    sei.lpVerb = "open";
    sei.lpFile = wiz;
    sei.lpParameters = *tail != '\0' ? tail : NULL;
    sei.lpDirectory = root;
    sei.nShow = SW_SHOWNORMAL;
    return setup_exec(api, &sei, launch);
}

#define ST_ROOT "C:\\test package"
#define ST_TOOL ST_ROOT "\\tools\\rdcuinst\\"
#define ST_PROCESS_HANDLE ((HANDLE)1)
#define ST_THREAD_HANDLE ((HANDLE)2)
#define ST_PROCESS_ID 1234

static OSVERSIONINFOA stVersion;
static const char *stProgram;
static const char *stArguments;
static DWORD stCreateError;
static DWORD stAttributes;
static unsigned int stVersionReads;
static unsigned int stLookups;
static unsigned int stShellStarts;
static unsigned int stCreates;
static unsigned int stForwards;
static unsigned int stCloses;
static unsigned int stDialogs;
static int stShellMissing;
static UINT stRejectFlags;
static UINT stDialogFlags[3];
static char stDialogText[SETUP_PATH + 256];

static void st_reset_launch(DWORD platform, DWORD major, DWORD minor,
                            DWORD build)
{
    stVersion.dwPlatformId = platform;
    stVersion.dwMajorVersion = major;
    stVersion.dwMinorVersion = minor;
    stVersion.dwBuildNumber = build;
    stVersionReads = stLookups = stShellStarts = stCreates = stDialogs = 0;
    stForwards = stCloses = 0;
    stShellMissing = 0;
    stProgram = stArguments = NULL;
    stCreateError = 0;
    stAttributes = FILE_ATTRIBUTE_NORMAL;
    stRejectFlags = 0;
    stDialogText[0] = '\0';
}

static int WINAPI st_message_box(HWND owner, LPCSTR text, LPCSTR title,
                                 UINT flags)
{
    (void)owner;
    st(strcmp(title, SETUP_TITLE) == 0, "Setup owns the dialog title");
    if (stDialogs < sizeof(stDialogFlags) / sizeof(stDialogFlags[0])) {
        stDialogFlags[stDialogs] = flags;
    }
    stDialogs++;
    _snprintf(stDialogText, sizeof(stDialogText) - 1, "%s", text);
    stDialogText[sizeof(stDialogText) - 1] = '\0';
    return (flags & stRejectFlags) != 0 ? 0 : IDOK;
}

static BOOL st_create_process(LPCSTR app, LPSTR cmd, LPCSTR dir,
                              STARTUPINFOA *si, PROCESS_INFORMATION *pi,
                              DWORD *err)
{
    stCreates++;
    st(app != NULL && stProgram != NULL && strcmp(app, stProgram) == 0,
       "CreateProcess gets the explicit application path");
    st(stArguments != NULL && strcmp(cmd, stArguments) == 0,
       "CreateProcess gets the expected command line");
    st(strcmp(dir, ST_ROOT) == 0 && si->wShowWindow == SW_SHOWNORMAL,
       "CreateProcess gets the package directory and normal window");
    *err = stCreateError;
    if (stCreateError != 0) {
        return FALSE;
    }
    memset(pi, 0, sizeof(*pi));
    pi->hProcess = ST_PROCESS_HANDLE;
    pi->hThread = ST_THREAD_HANDLE;
    pi->dwProcessId = ST_PROCESS_ID;
    return TRUE;
}

static void st_bring_forward(const PROCESS_INFORMATION *pi)
{
    stForwards++;
    st(stCreates == 1 && stCreateError == 0 && stCloses == 0 &&
       pi->dwProcessId == ST_PROCESS_ID && pi->hProcess == ST_PROCESS_HANDLE &&
       pi->hThread == ST_THREAD_HANDLE,
       "foreground handoff gets the new process ID and both open handles");
}

static BOOL WINAPI st_close_handle(HANDLE handle)
{
    stCloses++;
    st((stCloses == 1 && handle == ST_THREAD_HANDLE) ||
       (stCloses == 2 && handle == ST_PROCESS_HANDLE),
       "Setup closes the new thread and process handles");
    return TRUE;
}

static BOOL WINAPI st_shell_execute(LPSHELLEXECUTEINFOA sei)
{
    stShellStarts++;
    st(sei->lpFile != NULL && strcmp(sei->lpFile, ST_TOOL "RDCUWIZ.EXE") == 0 &&
       sei->lpParameters != NULL && stArguments != NULL &&
       strcmp(sei->lpParameters, stArguments) == 0,
       "ShellExecuteEx gets the window and the original tail");
    return TRUE;
}

static PFN_SHELLEXECEX st_find_shell(HMODULE *sh)
{
    stLookups++;
    *sh = NULL;
    return stShellMissing ? NULL : &st_shell_execute;
}

static BOOL st_get_version(OSVERSIONINFOA *version)
{
    stVersionReads++;
    *version = stVersion;
    return TRUE;
}

static DWORD WINAPI st_get_error(void)
{
    return ERROR_FILE_NOT_FOUND;
}

static DWORD st_get_self_path(char *self, DWORD size, int *is64)
{
    static const char path[] = ST_ROOT "\\SETUP.EXE";

    if (size < sizeof(path)) {
        return 0;
    }
    memcpy(self, path, sizeof(path));
    *is64 = 0;
    return sizeof(path) - 1;
}

static DWORD WINAPI st_get_attributes(LPCSTR path)
{
    const char *expected = stProgram != NULL && !stShellMissing
                           ? stProgram : ST_TOOL "RDCUWIZ.EXE";

    st(strcmp(path, expected) == 0,
       "Setup checks for the selected program in the package");
    return stAttributes;
}

static void st_launch(void)
{
    static const SETUP_API fake = {
        st_message_box, st_create_process, st_bring_forward, st_close_handle,
        st_find_shell, st_get_version,
        st_get_error, st_get_self_path, st_get_attributes
    };
#ifndef RDCU_SCOPE_98UP
    static const DWORD earlyNt[] = { 50, 10 };
    static const struct {
        const char *tail, *program, *command;
        unsigned int forwards;
    } earlyCases[] = {
        { "", ST_TOOL "RDCUWZ31.EXE", "\"" ST_TOOL "RDCUWZ31.EXE\"", 1 },
        { "/to \"C:\\a b\"\t", ST_TOOL "RDCUWZ31.EXE",
          "\"" ST_TOOL "RDCUWZ31.EXE\" /to \"C:\\a b\"\t", 1 },
        { "/uninstall", ST_TOOL "RDCUWZ31.EXE",
          "\"" ST_TOOL "RDCUWZ31.EXE\" /uninstall", 1 },
        { "/unattended  /to \"C:\\a b\"\t", ST_TOOL "RDCUSCR.EXE",
          "\"" ST_TOOL "RDCUSCR.EXE\" /to \"C:\\a b\"\t", 0 },
        { "/uninstall /yes", ST_TOOL "RDCUSCR.EXE",
          "\"" ST_TOOL "RDCUSCR.EXE\" /uninstall /yes", 0 }
    };
    unsigned int i, j;
    const char *tail = "/unattended  /to \"C:\\a b\"\t";

    st_reset_launch(VER_PLATFORM_WIN32_NT, 4, 0, 1381);
    stArguments = tail;
    st(setup_run(&fake, tail) == 0 &&
       stVersionReads == 1 && stLookups == 1 && stShellStarts == 1 &&
       stCreates == 0 && stForwards == 0 && stCloses == 0 && stDialogs == 0,
       "NT 4.0 starts through the shell");

    st_reset_launch(VER_PLATFORM_WIN32_NT, 4, 0, 1381);
    stShellMissing = 1;
    stProgram = ST_TOOL "RDCUINST.EXE";
    stArguments = "\"" ST_TOOL "RDCUINST.EXE\"";
    st(setup_run(&fake, "") == 0 &&
       stVersionReads == 1 && stLookups == 1 && stShellStarts == 0 &&
       stCreates == 1 && stForwards == 0 && stCloses == 2 && stDialogs == 0,
       "a missing shell entry starts the console without foreground handoff");

    st_reset_launch(VER_PLATFORM_WIN32_NT, 4, 0, 1381);
    stShellMissing = 1;
    stProgram = ST_TOOL "RDCUSCR.EXE";
    stArguments = "\"" ST_TOOL "RDCUSCR.EXE\" /to \"C:\\a b\"\t";
    st(setup_run(&fake, tail) == 0 &&
       stVersionReads == 1 && stLookups == 1 && stShellStarts == 0 &&
       stCreates == 1 && stForwards == 0 && stCloses == 2 && stDialogs == 0,
       "a missing shell entry starts the script without foreground handoff");

    st_reset_launch(VER_PLATFORM_WIN32_NT, 3, 51, 1057);
    stProgram = ST_TOOL "RDCUWIZ.EXE";
    stArguments = "\"" ST_TOOL "RDCUWIZ.EXE\" /unattended  /to \"C:\\a b\"\t";
    st(setup_run(&fake, tail) == 0 &&
       stVersionReads == 1 && stCreates == 1 && stLookups == 0 &&
       stForwards == 1 && stCloses == 2 && stDialogs == 0,
       "NT 3.51 starts the wizard with /unattended and brings it forward");

    for (i = 0; i < sizeof(earlyNt) / sizeof(earlyNt[0]); i++) {
        for (j = 0; j < sizeof(earlyCases) / sizeof(earlyCases[0]); j++) {
            st_reset_launch(VER_PLATFORM_WIN32_NT, 3, earlyNt[i], 0);
            stProgram = earlyCases[j].program;
            stArguments = earlyCases[j].command;
            st(setup_run(&fake, earlyCases[j].tail) == 0 &&
               stVersionReads == 1 && stCreates == 1 && stLookups == 0 &&
               stForwards == earlyCases[j].forwards && stCloses == 2 && stDialogs == 0,
               "early NT starts the selected program and brings windows forward");
        }

        st_reset_launch(VER_PLATFORM_WIN32_NT, 3, earlyNt[i], 0);
        stProgram = ST_TOOL "RDCUWZ31.EXE";
        stAttributes = 0xFFFFFFFFUL;
        st(setup_run(&fake, "") == 1 && stLookups == 0 && stCreates == 0 &&
           stDialogs == 1 && strstr(stDialogText, stProgram) != NULL &&
           strstr(stDialogText, "is missing") != NULL,
           "a missing early window refuses and names its path");
    }

    st_reset_launch(VER_PLATFORM_WIN32_NT, 3, 51, 1057);
    stProgram = ST_TOOL "RDCUWIZ.EXE";
    stArguments = "\"" ST_TOOL "RDCUWIZ.EXE\" /unattended  /to \"C:\\a b\"\t";
    stCreateError = ERROR_ACCESS_DENIED;
    st(setup_run(&fake, tail) == 1 && stCreates == 1 &&
       stForwards == 0 && stCloses == 0 && stDialogs == 1 &&
       strstr(stDialogText, ST_TOOL "RDCUWIZ.EXE") != NULL &&
       strstr(stDialogText, "(error 5)") != NULL,
       "a failed CreateProcess names the program and error and exits 1");

    /* No version is refused in the full scope (98 first edition is served since 4.10.1998 is accepted), so
     * the refusal box that retries without topmost and without foreground is reached through a missing
     * early window, which refuses on every early NT. */
    st_reset_launch(VER_PLATFORM_WIN32_NT, 3, 10, 0);
    stProgram = ST_TOOL "RDCUWZ31.EXE";
    stAttributes = 0xFFFFFFFFUL;
#else
    st_reset_launch(VER_PLATFORM_WIN32_NT, 4, 0, 1381);
#endif
    stRejectFlags = MB_TOPMOST | MB_SETFOREGROUND;
    st(setup_run(&fake, "") == 1 && stVersionReads == 1 &&
       stLookups == 0 && stCreates == 0 && stDialogs == 3 &&
       stDialogFlags[0] == (MB_OK | MB_ICONSTOP | MB_SETFOREGROUND | MB_TOPMOST) &&
       stDialogFlags[1] == (MB_OK | MB_ICONSTOP | MB_SETFOREGROUND) &&
       stDialogFlags[2] == (MB_OK | MB_ICONSTOP),
       "a refused OS retries its dialog without topmost, then without foreground");
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR cmdLine, int show)
{
    const char *tail = NULL;
    SETUP_API api;

    (void)prev;
    (void)cmdLine;
    (void)show;
#ifndef RDCU_SCOPE_GATE
    tail = setup_tail(GetCommandLineA());
    if (setup_is_selftest(tail)) {
        return selftest();
    }
#endif
    gOwner = CreateWindowExA(WS_EX_TOOLWINDOW, "STATIC", SETUP_TITLE,
                             WS_POPUP, GetSystemMetrics(SM_CXSCREEN) / 2,
                             GetSystemMetrics(SM_CYSCREEN) / 2, 0, 0, NULL,
                             NULL, hi, NULL);
    if (gOwner != NULL) {
        ShowWindow(gOwner, SW_SHOWNORMAL);
        SetForegroundWindow(gOwner);
    }
    api.message_box = MessageBoxA;
    api.create_process = setup_create_process;
#ifdef RDCU_SCOPE_98UP
    api.bring_forward = NULL;
#else
    api.bring_forward = setup_bring_forward;
#endif
    api.close_handle = CloseHandle;
    api.find_shell = setup_find_shell;
    api.get_version = setup_get_version;
    api.get_error = GetLastError;
    api.get_self_path = setup_get_self_path;
    api.get_attributes = GetFileAttributesA;
    return setup_run(&api, tail);
}

#ifdef XHCI_HOST_TEST
#pragma comment(lib, "user32.lib")
/* The host build defines both WinMain and main, so tell the linker to use main. */
#pragma comment(linker, "/SUBSYSTEM:CONSOLE")
int main(void)
{
    return selftest();
}
#endif
