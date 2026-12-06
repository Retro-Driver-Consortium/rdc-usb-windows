/*
 * xhciinst.c - XHCIINST.EXE (32-bit) and XHCIIN64.EXE (x64): the console
 * front end of the install, update and uninstall tool (design record 23;
 * record 26 section 3, roadmap-usb4.md tasks 40.4 to 40.6 and 42-A.2).
 *
 * WHY IT EXISTS. The window (xhciwiz.c) is what INSTALL.BAT starts; this
 * console program stays for scripts, the F6 floppy's companion steps, the
 * legs and unattended installs (INSTALL /console /yes /set ...). Both run
 * the one engine, inst_eng.c, which reports through the table this file
 * fills: every line through the console's 79-column word wrap (record 23
 * section 7.6), every question asked at the keyboard with its "Enter for
 * [x]", the log fed the same lines.
 *
 * TARGETS AND BUILDS. ANSI C89, built with the in-repo MSVC 6.0 as
 * XHCIINST.EXE and with WDK 7.1's amd64 compiler as XHCIIN64.EXE
 * (build.cmd). The import table names KERNEL32 and ADVAPI32 alone
 * (selftest.cmd holds it there): every SetupAPI, newdev and configuration
 * manager routine is the engine's, looked up at run time. The 32-bit
 * build under WOW64 refuses and names XHCIIN64.EXE.
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_eng.h"
#ifdef RDCU_SCOPE_GATE
#ifndef _WIN64
#include <tlhelp32.h>
#endif
#include "rdcu_inst_una.h"
#endif

#ifdef _WIN64
#define INST_MY_ARCH        INST_ARCH_AMD64
#else
#define INST_MY_ARCH        INST_ARCH_X86
#endif

/* The console's word wrap (owner: no line wider than 79
 * columns; inst_core.h, "the console"). Everything printed goes through
 * it, and the log gets what was printed. */
static INST_WRAP outWrap;
static int outMirror;       /* the text to standard error too (out_mirror) */

/* 1 when the standard handle is the console (a console's mode can be
 * read; a file's, a pipe's or NUL's cannot). */
static int std_is_console(DWORD which)
{
    HANDLE h = GetStdHandle(which);
    DWORD mode;

    return h != NULL && h != INVALID_HANDLE_VALUE &&
           GetConsoleMode(h, &mode) != 0;
}

static void emit(const char *text)
{
    if (text[0] == '\0') {
        return;
    }
    fputs(text, stdout);
    fflush(stdout);
    if (outMirror) {
        fputs(text, stderr);
        fflush(stderr);
    }
    inst_eng_log_text(text);
}

/* Line: the text wrapped and printed; an empty text flushes what the wrap
 * holds back (a prompt's last word and its space). */
static void con_line(void *ctx, const char *text)
{
    char wrapped[16384];

    (void)ctx;
    if (text[0] == '\0') {
        inst_wrap_flush(&outWrap, wrapped, sizeof(wrapped));
    } else {
        inst_wrap_feed(&outWrap, text, wrapped, sizeof(wrapped));
    }
    emit(wrapped);
}

/* Ask: the question printed as the engine worded it, one line read. End
 * of input is no answer. A line longer than the answer can be is read to
 * its end and given as an answer no question takes (asked again), so no
 * leftover is ever taken for the next answer. */
static int con_ask(void *ctx, const INST_ASK *q, char *answer, size_t cap)
{
    size_t n;

    if (q->Text != NULL && q->Text[0] != '\0') {
        con_line(ctx, q->Text);
    }
    con_line(ctx, "");
    inst_wrap_input(&outWrap);
    if (fgets(answer, (int)cap, stdin) == NULL) {
        answer[0] = '\0';
        return 0;
    }
    n = strlen(answer);
    if (n == 0 || answer[n - 1] != '\n') {
        int c;
        int more = 0;
        while ((c = getchar()) != EOF && c != '\n') {
            more = 1;
        }
        if (more) {
            inst_copy(answer, "(too long)", cap);
            return 1;
        }
    }
    while (n > 0 && (answer[n - 1] == '\n' || answer[n - 1] == '\r')) {
        answer[--n] = '\0';
    }
    return 1;
}

static void wait_for_enter(void)
{
    char line[8];

    printf("Press Enter to close this window.");
    fflush(stdout);
    if (outMirror) {
        fputs("Press Enter to close this window.", stderr);
        fflush(stderr);
    }
    if (fgets(line, sizeof(line), stdin) == NULL) {
        printf("\n");
    }
}

static int finish(int code)
{
    INST_OPTS *o = inst_eng_opts();

    code = inst_eng_end(code, NULL);
    if (!o->NoPause && !o->List && !o->Devices && !inst_eng_relaunched()) {
        wait_for_enter();
    }
    return code;
}

#ifdef RDCU_SCOPE_GATE
#ifndef _WIN64
/* Where there is no console process list, a direct Explorer launch
 * gives us evidence of a new console; a shell or batch parent does not. */
static int launched_by_explorer(HMODULE kernel)
{
    HANDLE (WINAPI *snapshot)(DWORD, DWORD);
    BOOL (WINAPI *first)(HANDLE, LPPROCESSENTRY32);
    BOOL (WINAPI *next)(HANDLE, LPPROCESSENTRY32);
    HANDLE processes;
    PROCESSENTRY32 entry;
    DWORD self = GetCurrentProcessId(), parent = 0;
    BOOL more;
    int explorer = 0;

    snapshot = (HANDLE (WINAPI *)(DWORD, DWORD))
        GetProcAddress(kernel, "CreateToolhelp32Snapshot");
    first = (BOOL (WINAPI *)(HANDLE, LPPROCESSENTRY32))
        GetProcAddress(kernel, "Process32First");
    next = (BOOL (WINAPI *)(HANDLE, LPPROCESSENTRY32))
        GetProcAddress(kernel, "Process32Next");
    if (snapshot == NULL || first == NULL || next == NULL) {
        return 0;
    }
    processes = snapshot(TH32CS_SNAPPROCESS, 0);
    if (processes == INVALID_HANDLE_VALUE) {
        return 0;
    }
    entry.dwSize = sizeof(entry);
    for (more = first(processes, &entry); more; more = next(processes, &entry)) {
        if (entry.th32ProcessID == self) {
            parent = entry.th32ParentProcessID;
            break;
        }
    }
    if (parent != 0) {
        entry.dwSize = sizeof(entry);
        for (more = first(processes, &entry); more; more = next(processes, &entry)) {
            if (entry.th32ProcessID == parent) {
                const char *leaf = strrchr(entry.szExeFile, '\\');

                explorer = inst_eq(leaf ? leaf + 1 : entry.szExeFile, "explorer.exe");
                break;
            }
        }
    }
    CloseHandle(processes);
    return explorer;
}
#endif

static int pause_on_refusal(int argc, char **argv)
{
    DWORD (WINAPI *list)(LPDWORD, DWORD);
    HMODULE kernel;
    DWORD pid;
    int i;

    for (i = 1; i < argc; i++) {
        if (inst_una_is_switch(argv[i], "unattended") ||
            inst_una_is_switch(argv[i], "quiet") ||
            inst_una_is_switch(argv[i], "nopause") ||
            inst_una_is_switch(argv[i], "yes") ||
            inst_una_is_switch(argv[i], "list") ||
            inst_una_is_switch(argv[i], "devices") ||
            inst_una_is_switch(argv[i], "selftest") ||
            (inst_una_is_switch(argv[i], "set") && i + 1 < argc &&
             inst_una_is_switch(argv[i + 1], "show"))) {
            return 0;
        }
        i += inst_una_values(argc, argv, i);
    }
    kernel = GetModuleHandleA("KERNEL32.DLL");
    if (kernel == NULL) {
        return 0;
    }
    list = (DWORD (WINAPI *)(LPDWORD, DWORD))
        GetProcAddress(kernel, "GetConsoleProcessList");
    if (list != NULL) {
        return list(&pid, 1) == 1;
    }
#ifndef _WIN64
    return launched_by_explorer(kernel);
#else
    return 0;
#endif
}
#endif

int main(int argc, char **argv)
{
    INST_FRONT f;
    INST_OPTS *o;
    char err[256];
    int r;

#ifdef RDCU_SCOPE_GATE
    {
        const char *message = inst_eng_scope_refusal();

        if (message != NULL) {
            int inputIsConsole = std_is_console(STD_INPUT_HANDLE);

            int outputIsConsole = std_is_console(STD_OUTPUT_HANDLE);
            int errorIsConsole = std_is_console(STD_ERROR_HANDLE);

            outMirror = inst_out_mirror(outputIsConsole, errorIsConsole, inputIsConsole);
            puts(message);
            fflush(stdout);
            if (outMirror) {
                fprintf(stderr, "%s\n", message);
                fflush(stderr);
            }
            if (inputIsConsole && outputIsConsole && errorIsConsole &&
                pause_on_refusal(argc, argv)) {
                wait_for_enter();
            }
            return INST_EXIT_REFUSED;
        }
    }
#endif
    /* INSTALL.BAT's refusal of a command line longer than COMMAND.COM
     * passes on 98 SE and ME (record 23 section 2), said here so that the
     * batch file ends with this program's exit code: a program is the one
     * thing that sets COMMAND.COM's errorlevel (task 44.4). */
    if (argc == 2 && (argv[1][0] == '/' || argv[1][0] == '-') &&
        inst_eq(argv[1] + 1, "toomany")) {
        fputs(INST_TOOMANY_TEXT, stdout);
        fflush(stdout);
        return INST_EXIT_REFUSED;
    }
    memset(&f, 0, sizeof(f));
    f.Line = con_line;
    f.Ask = con_ask;
    inst_wrap_init(&outWrap);
    inst_eng_init(&f, inst_self_file(INST_MY_ARCH, INST_OWN_CONSOLE),
                  inst_self_file(INST_ARCH_AMD64, INST_OWN_CONSOLE), 0);
    if (inst_eng_parse(argc, argv, err, sizeof(err)) != 0) {
        con_line(NULL, "rdcuinst: ");
        con_line(NULL, err);
        con_line(NULL, "\n\n");
        inst_eng_usage();
        return INST_EXIT_REFUSED;
    }
    o = inst_eng_opts();
    if (o->SelfTest) {
        return inst_eng_selftest();
    }
    if (o->SetShow) {
        /* Task 49.38: the listing alone, nothing else run. */
        return inst_eng_set_show();
    }
    outMirror = inst_out_mirror(std_is_console(STD_OUTPUT_HANDLE),
                                std_is_console(STD_ERROR_HANDLE),
                                std_is_console(STD_INPUT_HANDLE));
    if (o->Boot.Operation >= INST_BOOT_CONVERT)
        return finish(inst_eng_boot_run());
    r = inst_eng_begin(argc, argv);
    if (r >= 0) {
        return finish(r);
    }
    if (o->Devices || o->Eject) {
        return finish(inst_eng_devices());
    }
    r = inst_eng_read();
    if (r >= 0) {
        return finish(r);
    }
    if (o->Uninstall) {
        r = inst_eng_un_route();
        if (r >= 0) {
            return finish(r);
        }
        return finish(inst_eng_uninstall());
    }
    /* Record 26 section 3.3: the console's order of questions is record
     * 23's - the Thunderbolt question, the plan, the values, the install
     * directory, the confirmation - then the run. */
    inst_eng_tb_question();
    r = inst_eng_plan();
    if (r >= 0) {
        return finish(r);
    }
    r = inst_eng_ask();
    if (r >= 0) {
        return finish(r);
    }
    return finish(inst_eng_run());
}
