/*
 * setup.c - SETUP.EXE, at the package root: the program a person
 * double-clicks to install, update or uninstall the drivers (design record
 * 26 section 2; owner). It starts the installer's window,
 * tools\rdcuinst\RDCUWIZ.EXE or, on 64-bit Windows, RDCUWZ64.EXE, with its
 * own command line, and ends at once. INSTALL.BAT stays for the command
 * line and scripts.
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
 * static, /SUBSYSTEM:WINDOWS,4.0, so one 32-bit image starts on 98 SE, ME,
 * 2000, XP and Vista and 7 of both architectures. Imports: KERNEL32,
 * USER32 and SHELL32 (check-imports.ps1, profile setup); IsWow64Process,
 * absent before XP SP2, is looked up at run time.
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include "rdcu_release.h"
#ifdef RDCU_SCOPE_98UP
#include "rdcu_inst_os.h"
#endif
#include <shellapi.h>
#include <stdio.h>
#include <string.h>

#define SETUP_PATH  (MAX_PATH + 64)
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
 * the window's path into wiz, each buffer size bytes. 0, or -1 when the
 * path has no directory or the result does not fit. */
static int setup_paths(const char *self, int is64, char *root, char *wiz,
                       size_t size)
{
    const char *slash = strrchr(self, '\\');
    const char *name = is64 ? "RDCUWZ64.EXE" : "RDCUWIZ.EXE";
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

/* The installer program SETUP.EXE starts in the window's place on NT 3.1 and
 * 3.5 (design record 0057, section 5): the console, or the script installer
 * when the tail asks for the window's unattended mode. */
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

/* The command line for the console or the script installer: the program's
 * path quoted, then the tail, every /unattended that stands as a switch
 * (which the script installer does not take) left out with the blanks after
 * it. 0 written, or -1 when it does not fit. */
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

static int selftest(void)
{
    char root[SETUP_PATH];
    char wiz[SETUP_PATH];
    char longp[SETUP_PATH * 2];

    {
        const char *refusal = rdcu_release_refusal(0, 4, 10, 1998);
        st(refusal && strstr(refusal, "release 2"), "98 First Edition goes to release 2");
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

    st(setup_paths("C:\\PKG\\X 1\\SETUP.EXE", 0, root, wiz, sizeof(root)) == 0 &&
       strcmp(root, "C:\\PKG\\X 1") == 0 &&
       strcmp(wiz, "C:\\PKG\\X 1\\tools\\rdcuinst\\RDCUWIZ.EXE") == 0,
       "the 32-bit window");
    st(setup_paths("D:\\SETUP.EXE", 1, root, wiz, sizeof(root)) == 0 &&
       strcmp(root, "D:\\") == 0 &&
       strcmp(wiz, "D:\\tools\\rdcuinst\\RDCUWZ64.EXE") == 0,
       "the x64 window, a drive's root");
    st(setup_paths("\\\\srv\\share\\pkg\\SETUP.EXE", 0, root, wiz,
                   sizeof(root)) == 0 &&
       strcmp(root, "\\\\srv\\share\\pkg") == 0 &&
       strcmp(wiz, "\\\\srv\\share\\pkg\\tools\\rdcuinst\\RDCUWIZ.EXE") == 0,
       "a package on a share");
    st(setup_paths("SETUP.EXE", 0, root, wiz, sizeof(root)) == -1,
       "no directory refused");
    memset(longp, 'a', sizeof(longp) - 1);
    longp[sizeof(longp) - 1] = '\0';
    longp[2] = '\\';
    longp[sizeof(longp) - 12] = '\\';
    st(setup_paths(longp, 0, root, wiz, sizeof(root)) == -1,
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

static int fail(const char *text)
{
    MessageBoxA(gOwner, text, SETUP_TITLE,
                MB_OK | MB_ICONSTOP | MB_SETFOREGROUND | MB_TOPMOST);
    return 1;
}

/* ShellExecuteExA in its place where SHELL32.DLL does not export it, which
 * is NT 3.1 and 3.5 alone (design record 0057, sections 3 and 5): there is
 * no elevation to ask for, so the console (RDCUINST.EXE), or the script
 * installer (RDCUSCR.EXE) when the tail asks for the window's unattended
 * mode, is started with CreateProcessA. The command line is the program's
 * path quoted, then the parameters, the /unattended switch left out. */
static int setup_create(const SHELLEXECUTEINFOA *sei)
{
    char prog[SETUP_PATH];
    char cmd[SETUP_PATH + 1024];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;

    if (setup_tool_path(sei->lpDirectory,
                        setup_fallback_name(sei->lpParameters),
                        prog, sizeof(prog)) != 0 ||
        setup_cmd(prog, sei->lpParameters, cmd, sizeof(cmd)) != 0) {
        return 0;
    }
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = (WORD)sei->nShow;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL,
                        sei->lpDirectory, &si, &pi)) {
        return 0;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}

static int setup_exec(SHELLEXECUTEINFOA *sei)
{
    HMODULE sh = LoadLibraryA("shell32.dll");
    PFN_SHELLEXECEX exec;
    int r;

    if (sh == NULL) {
        return setup_create(sei);
    }
    exec = (PFN_SHELLEXECEX)GetProcAddress(sh, "ShellExecuteExA");
    if (exec == NULL) {
        FreeLibrary(sh);
        return setup_create(sei);
    }
    r = exec(sei);
    FreeLibrary(sh);
    return r;
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR cmdLine, int show)
{
    char self[SETUP_PATH];
    char root[SETUP_PATH];
    char wiz[SETUP_PATH];
    char text[SETUP_PATH + 256];
    const char *tail;
    SHELLEXECUTEINFOA sei;
    DWORD err;
    DWORD len;

    (void)prev;
    (void)cmdLine;
    (void)show;
#ifndef RDCU_SCOPE_98UP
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
    {
        OSVERSIONINFOA version;
        int versionRead;

#ifdef RDCU_SCOPE_98UP
        versionRead = rdcu_inst_os_read(&version);
#else
        version.dwOSVersionInfoSize = sizeof(version);
        versionRead = GetVersionExA(&version);
#endif
        if (versionRead) {
#ifdef RDCU_SCOPE_98UP
            const char *refusal = rdcu_inst_os_refusal(&version);
#else
            const char *refusal = rdcu_release_refusal(
                version.dwPlatformId == VER_PLATFORM_WIN32_NT,
                version.dwMajorVersion, version.dwMinorVersion,
                version.dwBuildNumber & 0xFFFFUL);
#endif
            if (refusal != NULL) return fail(refusal);
        }
    }
#ifdef RDCU_SCOPE_98UP
    tail = setup_tail(GetCommandLineA());
    if (setup_is_selftest(tail)) {
        return selftest();
    }
#endif
    len = GetModuleFileNameA(NULL, self, sizeof(self));
    if (len == 0 || len >= sizeof(self) ||
        setup_paths(self, is_64bit_windows(), root, wiz, sizeof(wiz)) != 0) {
        return fail("SETUP.EXE cannot read its own location. Unzip the whole "
                    "package to a folder with a shorter path and run "
                    "SETUP.EXE from its top directory.");
    }
    if (GetFileAttributesA(wiz) == 0xFFFFFFFFUL) {
        _snprintf(text, sizeof(text) - 1,
                  "The installer's window, %s, is missing.\n\nUnzip the "
                  "whole package and run SETUP.EXE from its top directory.",
                  wiz);
        text[sizeof(text) - 1] = '\0';
        return fail(text);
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
    if (!setup_exec(&sei)) {
        err = GetLastError();
        if (err == ERROR_CANCELLED) {
            return fail("The installer was not started: it needs an "
                        "administrator's approval, which was not given.\n\n"
                        "Run SETUP.EXE again and answer Yes, or sign in as "
                        "an administrator.");
        }
        _snprintf(text, sizeof(text) - 1,
                  "The installer's window, %s, could not be started "
                  "(error %lu).", wiz, (unsigned long)err);
        text[sizeof(text) - 1] = '\0';
        return fail(text);
    }
    return 0;
}
