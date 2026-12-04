/* rdcu_inst_una.h - the window's unattended mode, the script installer,
 * and the run's guard on Windows 98 SE and ME (design record 0002,
 * section 9.3; roadmap tasks 11.10, 11.12, 11.13 and 11.20: adopted for
 * the work, open to the maintainers, questions 160 to 165).
 *
 * The arrived engine already runs a whole install, update or uninstall
 * without a person: the console's /yes. The window's unattended mode and
 * the script installer are two more front ends of that run: the window
 * shows no page and writes every line to the log; the script installer
 * prints what the console prints and never reads its input. Both end with
 * the run's exit code.
 *
 * This file is the pure half: the command line's words, the refusals, the
 * options both set, the guard's answer on 98 SE and ME and the programs'
 * names. Pure C, no Windows header; tests\host\test_una.c. rdcu_inst_unaw.c
 * is the half that drives the engine. Both are this project's own, outside
 * the arrival plan. */

#ifndef RDCU_INST_UNA_H
#define RDCU_INST_UNA_H

#include <stddef.h>

#include "rdcu_inst_core.h"

/* The script installer's programs (question 162): 8.3, the prefix
 * rdcu. */
#define INST_SCRIPT_X86     "RDCUSCR.EXE"
#define INST_SCRIPT_X64     "RDCUSC64.EXE"
/* Its own name as the log's head line gives it, and the window's in its
 * unattended mode (inst_eng_tag). */
#define INST_SCRIPT_TAG     "rdcuscr"
#define INST_UNA_TAG        "rdcuwiz /unattended"

/* The window's switch (question 160). */
#define INST_UNA_SWITCH     "unattended"

/* 1 when arg is the switch name, written /name or -name, in either case. */
int inst_una_is_switch(const char *arg, const char *name);

/* How many of the words after argv[i] the switch argv[i] takes as its
 * values, as inst_parse_args takes them: /log, /to, /dir and /from the
 * next word whatever it is; /set the next (/set /show and its search text,
 * which never starts with / or -), and the one after where the first holds
 * no '=' and no ':' (Name Value, as COMMAND.COM splits Name=Value); /eject
 * a number or id=... that never starts with / or -, and the instance id
 * after a bare "id"; 0 for every other word. So a value that is spelled as
 * a switch (/log /unattended) is read as the value it is. */
int inst_una_values(int argc, char **argv, int i);

/* The window's command line with every /unattended that stands as a switch
 * (not as a value, inst_una_values) taken out, the other words kept in
 * their order (argv[argc] is set to NULL). Returns how many
 * were taken out; *argc is the count left. argv[0] is the program and is
 * never taken. */
int inst_una_strip(int *argc, char **argv);

/* 1 when the command line asks for the unattended mode in either
 * spelling, /unattended or /yes (each /name or -name, either case),
 * wherever it stands as a switch (a value is skipped, inst_una_values),
 * read before the switches are parsed,
 * so that a command line the parser refuses is still refused with no box
 * when it asked for no page. argv[0] is the program and is not read. */
int inst_una_cmd_on(int argc, char **argv);

/* 1 when the window runs unattended: /unattended was given (stripped, the
 * count inst_una_strip returned), or /yes, which the window took for the
 * console's and now takes as the same (question 160 (a)). */
int inst_una_window_on(int stripped, const INST_OPTS *opts);

/* The window's refusal of its switches, before any change: NULL when they
 * are taken. Unattended (on): /console (INSTALL.BAT's), /list (showing
 * what an install would do is the script installer's, task 11.14),
 * /devices and /eject (the USB Tree's, task 11.14) and /dir (the console's
 * when run directly) are refused; everything else of an install, update
 * or uninstall is taken. Not unattended: the arrived refusal
 * (inst_window_refusal). */
const char *inst_una_window_refusal(int on, const INST_OPTS *opts, int argc,
                                    char **argv);

/* The script installer's refusal, before any change: /devices and /eject
 * (the Tree's, task 11.14) and /console (INSTALL.BAT's word); NULL when
 * the switches are taken. */
const char *inst_una_script_refusal(const INST_OPTS *opts);

/* What the unattended window and the script installer set before the run:
 * /yes, so that no question is asked, except in a /list or /set /show run,
 * which asks none and is left as the console's; and /nopause. */
void inst_una_opts(INST_OPTS *opts);

/* The run's guard on 98 SE and ME (question 165): a named event, with no
 * access list and no Global\ name space there. made: the event was made or
 * opened (1) or not (0); existed: the call found it already there.
 * INST_GUARD_TAKEN when this run made it, INST_GUARD_BUSY when another run
 * holds it, INST_GUARD_ERROR when it could not be made. */
#define INST_RUN_GUARD_9X   "RdcuSetupRun"
int inst_una_guard_how9x(int made, int existed);

/* Windows' own files on 98 SE and ME (design record 0002, section 9.3,
 * item 5): the driver's INF copies usbd.sys and usbui.dll from Windows'
 * own setup files where they are not in place, and Windows' device
 * installer asks for the Windows CD when it does not find them at
 * Windows' SourcePath. Nobody answers that in an unattended run, so the
 * run checks first, before any change. usbd, usbui: the file is in place
 * (1) or not (0, also when it cannot be read). Pass 1 for usbui on Windows
 * 98 first edition, where its INF has no dependency on it. cabs: Windows' SourcePath
 * names a folder that holds at least one CAB file. 1 when the run may go
 * on. */
int inst_una_source_ok(int usbd, int usbui, int cabs);
/* The refusal's text, src the SourcePath read ("" for none). */
void inst_una_source_text(char *out, size_t cap, int usbd, int usbui,
                          const char *src);
/* The refusal's text when the source path could not be read within
 * INST_UNA_PROBE_MS (an unreachable network path may take minutes). */
void inst_una_source_late_text(char *out, size_t cap, const char *src,
                               int firstEdition);
#define INST_UNA_PROBE_MS   30000UL

/* The bound of the wait for 98 SE's and ME's device install helper in an
 * unattended run: after it the run stops waiting, gives the helper no
 * more device and fails (a Windows dialog may be waiting that nobody can
 * answer). */
#define INST_UNA_HELPER_MS  (15UL * 60UL * 1000UL)
/* A test's knob: the environment variable RDCUTESTCAP, a number of seconds
 * from 1 to 900, makes the bound that much shorter, so that a guest test
 * can leave a helper running without waiting 15 minutes; anything else, or
 * none, is the bound. The run logs which it took. */
#define INST_UNA_CAP_ENV    "RDCUTESTCAP"
unsigned long inst_una_cap_ms(const char *env);

/* The helper's wait ended by the bound (design record 0002, section 9.3,
 * item 5): a verdict of its own beside rdcu_inst_core.h's INST_DI_V_*. The
 * helper is not stopped (it may be in the middle of Windows' own device
 * install); the run fails (exit 2), the device's state is not known, and
 * the helper keeps its job and result files. */
#define INST_DI_V_TIMEOUT   13
/* What is said of the device whose helper did not end, with what to do. */
void inst_una_timeout_text(char *out, size_t cap, const char *dev);

/* The helper's marker (98 SE and ME; design record 0002, section 9.3,
 * item 5), RDCUDI.PND in the Windows folder: written before the helper is
 * started (its process id 0) and again once it has started (its id), and
 * deleted only once the helper has ended and its result was read. A helper
 * that is not seen to end (the unattended bound, or one that does not exit)
 * leaves it. Every later run reads it right after it takes the run's guard
 * and before it changes anything.
 *
 * Whether Windows has restarted since is read from global atoms, which
 * Windows keeps for one start and no longer: each marker has a nonce of
 * its own, and its writer adds the atom INST_UNA_ATOM_PREFIX and the nonce
 * in eight hex digits, and INST_UNA_ATOM_BOOT, the start's. The marker's
 * atom missing is a restart, and a helper of an earlier start is gone; for
 * a marker not read, the start's atom missing is.
 *
 * The marker's lines, "key value", CRLF: nonce, pid, device, job, result,
 * and last "sum" with the FNV-1a hash of every byte before that line, in
 * eight hex digits; a marker without its sum line, or with another sum, is
 * not read. Written to RDCUDI.PN$ and then renamed over the old one. */
#define INST_UNA_PEND_NAME  "RDCUDI.PND"
#define INST_UNA_PEND_TEMP  "RDCUDI.PN$"
#define INST_UNA_PEND_PATH  520
#define INST_UNA_ATOM_PREFIX "RdcuSetupHelper."
#define INST_UNA_ATOM_BOOT  "RdcuSetupHelper.Start"

typedef struct _INST_PEND {
    unsigned long Nonce;
    unsigned long Pid;      /* 0: written before the start              */
    char Device[INST_ID_CHARS];
    char Job[INST_UNA_PEND_PATH];
    char Result[INST_UNA_PEND_PATH];
} INST_PEND;

/* The marker's text; 1 written, 0 it does not fit or a field holds a line
 * break. */
int inst_una_pend_text(char *out, size_t cap, const INST_PEND *p);
/* 1 read whole: every line, each number a decimal that fits 32 bits, the
 * nonce not 0, the sum line last and right; 0 not. */
int inst_una_pend_parse(const char *text, INST_PEND *p);
/* The same for a file's bytes: n bytes, at most INST_UNA_PEND_BYTES, none
 * of them NUL, and buf[n] the NUL read_file puts after them; 0 else. */
#define INST_UNA_PEND_BYTES 2048
int inst_una_pend_parse_bytes(const char *buf, size_t n, INST_PEND *p);
/* 1 when the job and result paths are exactly the helper's: the result
 * file RDCUDI.RES in a folder, and the job file the one inst_di_jobpath
 * gives for that folder (DIJOB.TXT beside it, or the drive's root). */
int inst_una_pend_paths_ok(const char *job, const char *res);
/* 32-bit decimal, checked: 1 read (no sign, no space, at most 4294967295),
 * 0 not. */
int inst_una_ulong(const char *s, unsigned long *v);

/* What a later run does with each of RDCUDI.PND and RDCUDI.PN$ (a rename
 * that never came leaves the second as the marker). marker: 0 none, 1 read
 * whole, -1 there and not read (partial or damaged); paths: the marker's paths are the helper's
 * (inst_una_pend_paths_ok); nonce: 1 the same start (the marker's atom,
 * or for a marker not read the start's atom, is there), 0 Windows has
 * restarted since, -1 not known; alive: 1 the process still runs, 0 it has ended
 * (or no process has that id), -1 not known; pid0: the marker was written
 * before its helper's start (its pid 0). A live process is refused
 * whatever the atoms say (another program can delete an atom); a missing
 * atom clears a marker only where its process is not live: ended, or no
 * process ever named (pid 0). */
#define INST_PEND_GO        0   /* no marker: go on                       */
#define INST_PEND_CLEAR     1   /* the helper is gone: the marker and its
                                   two files go, the run goes on          */
#define INST_PEND_CLEAR_MARKER 4 /* a marker not read, and Windows has
                                   restarted: the marker alone goes        */
#define INST_PEND_BUSY      2   /* it still runs: refused, nothing changed */
#define INST_PEND_UNKNOWN   3   /* not known: refused, the marker left     */
#define INST_PEND_FOREIGN   5   /* paths not the helper's: refused, left   */
int inst_una_pend_how(int marker, int paths, int nonce, int alive,
                      int pid0);
/* The refusal's text for BUSY, UNKNOWN and FOREIGN. */
void inst_una_pend_refuse_text(char *out, size_t cap, int how,
                               const char *dev, unsigned long pid,
                               const char *path);
/* A marker's nonce from values of the moment, never 0. */
unsigned long inst_una_nonce(unsigned long tick, unsigned long pid,
                             unsigned long t);

/* The script installer's program for an architecture (INST_ARCH_X86 or
 * INST_ARCH_AMD64). */
const char *inst_una_script_file(int arch);

#endif
