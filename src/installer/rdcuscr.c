/*
 * rdcuscr.c - RDCUSCR.EXE (32-bit) and RDCUSC64.EXE (x64), the script
 * installer (design record 0002, section 9.3; roadmap tasks 11.13 and
 * 11.14; question 162). This project's own, outside
 * the arrival plan.
 *
 * WHY IT EXISTS. The maintainers asked for a separate script installer
 * beside the graphical one, "a small command-line program on the same
 * backend". It runs the engine the window and the console run, in the
 * console's order, as the console's /yes runs it: it never reads its
 * input and never waits for Enter. It takes every switch of an install,
 * an update and an uninstall, /list (what an install would do) and /set
 * (a value), and leaves the device modes to the console and the USB Tree.
 * It prints what the console prints, wrapped to 79 columns, to standard
 * output; the log gets the same lines; the exit code is the run's.
 *
 * Under WOW64 the 32-bit program starts RDCUSC64.EXE from its own folder
 * and ends with its exit code, so that a script names one program on
 * every Windows.
 *
 * TARGETS AND BUILDS. ANSI C89, as the console: the in-repo MSVC 6.0 for
 * RDCUSCR.EXE and WDK 7.1's amd64 compiler for RDCUSC64.EXE, the console's
 * units and its manifest (rdcuinst.rc: an administrator), so its imports
 * are the console's (scripts\imports).
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_eng.h"
#include "rdcu_inst_una.h"
#include "rdcu_inst_unaw.h"

#ifdef _WIN64
#define SCR_MY_ARCH         INST_ARCH_AMD64
#else
#define SCR_MY_ARCH         INST_ARCH_X86
#endif

static INST_WRAP outWrap;

static void emit(const char *text)
{
    if (text[0] == '\0') {
        return;
    }
    fputs(text, stdout);
    fflush(stdout);
    inst_eng_log_text(text);
}

static void scr_line(void *ctx, const char *text)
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

/* No question is asked under /yes; one that still is gets no answer, and
 * the engine ends the run there with nothing changed. */
static int scr_ask(void *ctx, const INST_ASK *q, char *answer, size_t cap)
{
    if (q->Text != NULL && q->Text[0] != '\0') {
        scr_line(ctx, q->Text);
    }
    scr_line(ctx, "\n");
    if (cap > 0) {
        answer[0] = '\0';
    }
    return 0;
}

static void scr_usage(void)
{
    printf("Usage: %s [switches]\n"
           "The script installer: the console installer's switches below, "
           "never a question,\nnever a wait for Enter (/yes and /nopause are "
           "always on); not /devices or\n/eject.\n\n",
           inst_una_script_file(SCR_MY_ARCH));
    fflush(stdout);
    inst_eng_usage();
}

int main(int argc, char **argv)
{
    INST_FRONT f;
    INST_OPTS *o;
    const char *why;
    char err[256];
    int r;

#ifdef RDCU_SCOPE_GATE
    {
        const char *message = inst_eng_scope_refusal();

        if (message != NULL) {
            puts(message);
            return INST_EXIT_REFUSED;
        }
    }
#endif

    r = inst_una_wow64_start(INST_SCRIPT_X64);
    if (r >= 0) {
        return r;
    }
    if (r == -2) {
        printf("rdcuscr: this is 64-bit Windows, and %s, beside this "
               "program, is missing or\ncould not be started. Unzip the "
               "whole package.\n", INST_SCRIPT_X64);
        return INST_EXIT_REFUSED;
    }
    memset(&f, 0, sizeof(f));
    f.Line = scr_line;
    f.Ask = scr_ask;
    inst_wrap_init(&outWrap);
    inst_eng_init(&f, inst_una_script_file(SCR_MY_ARCH),
                  inst_una_script_file(INST_ARCH_AMD64), 0);
    inst_eng_tag(INST_SCRIPT_TAG);
    if (inst_eng_parse(argc, argv, err, sizeof(err)) != 0) {
        scr_line(NULL, "rdcuscr: ");
        scr_line(NULL, err);
        scr_line(NULL, "\n\n");
        scr_usage();
        return INST_EXIT_REFUSED;
    }
    o = inst_eng_opts();
    why = inst_una_script_refusal(o);
    if (why != NULL) {
        printf("rdcuscr: %s\n", why);
        return INST_EXIT_REFUSED;
    }
    if (o->SelfTest) {
        return inst_eng_selftest();
    }
    if (o->SetShow) {
        return inst_eng_set_show();
    }
    inst_una_opts(o);
    return inst_una_run(argc, argv);
}
