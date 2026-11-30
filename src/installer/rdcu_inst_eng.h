/*
 * inst_eng.h - the engine of the install, update and uninstall tool: the
 * system half of design record 23 behind one table of callbacks, so that
 * the console tool (XHCIINST.EXE, XHCIIN64.EXE; xhciinst.c) and the window
 * (XHCIWIZ.EXE, XHCIWZ64.EXE; xhciwiz.c) drive the same code (design
 * record 26 section 3; roadmap-usb4.md task 42-A.2).
 *
 * The engine never writes to a console, never reads one, never calls exit
 * and shows no dialog of its own: everything goes through INST_FRONT. It
 * is single threaded: a front end makes one call into it at a time (the
 * window from its one worker thread). Include <windows.h> first. C89.
 */

#ifndef RDCU_INST_ENG_H
#define RDCU_INST_ENG_H

#include "rdcu_inst_core.h"

/* ---- the front end (record 26 section 3.2) -------------------------------- */

/* A question of record 23 as data. Text is the question as the console
 * prints it, already worded; Retry is set when the same question is asked
 * again after an answer that was not one, Text then being the short
 * reminder. The window answers from its pages and shows nothing but the
 * gate. */
#define INST_Q_TB           1   /* Install Thunderbolt 3 / USB4 support?   */
#define INST_Q_VALUE        2   /* a registry value (Value: the row)       */
#define INST_Q_DIR          3   /* the install directory                   */
#define INST_Q_CONFIRM      4   /* go on: Y or Enter                       */
#define INST_Q_REMOVE       5   /* the uninstall's word REMOVE             */
#define INST_Q_DEVMGR       6   /* open Device Manager now?                */
#define INST_Q_GATE         7   /* 98 SE and ME: no wizard open; go on?    */
#define INST_Q_EJECT_PICK   8   /* /eject: which device                    */
#define INST_Q_EJECT_OK     9   /* /eject: eject it now?                   */
/* 10, 11, 12 and 14 were Stor98's and S98VSD.VXD's questions (design
 * record 0002, section 4.1); the others keep their numbers. */
#define INST_Q_STOR         13  /* 98 SE: the USB storage drivers?         */
#define INST_Q_OTHER        15  /* a free or non-free set: copy it, stage it? */
#define INST_Q_PFW          16  /* XHCIPFW.VXD or XHCIPFW.SYS?             */
#define INST_Q_TBNET        17  /* Thunderbolt networking?                 */
#define INST_Q_LEFT         18  /* remove what an earlier xHCI98 left?     */
#define INST_Q_BOOT_MEDIA   20
#define INST_Q_NTAUDIO      19  /* Hosted USB audio and MIDI?               */

#define INST_Q_UNSTEADY     21  /* continue after an unsteady first settle? */
typedef struct _INST_ASK {
    int Kind;               /* INST_Q_*                                   */
    int Retry;
    const char *Text;
    int Value;              /* INST_Q_VALUE: the row of instValues        */
    int DefaultYes;         /* the yes-or-no questions                    */
    const char *Default;    /* INST_Q_DIR: what Enter gives, "" when the
                               default cannot be used; neither front end
                               reads it (the engine maps an empty answer
                               itself)                                     */
} INST_ASK;

/* A step of record 23's order as it begins, ends or is skipped. */
#define INST_STEP_BEGIN     0
#define INST_STEP_DONE      1
#define INST_STEP_FAILED    2
#define INST_STEP_SKIPPED   3
#define INST_STEP_LEFT      4   /* left for the user (steps)              */

typedef struct _INST_STEP {
    int State;              /* INST_STEP_*                                */
    const char *Text;       /* one line                                   */
} INST_STEP;

/* A bounded wait under way, or a step boundary (INST_WAIT_POINT: no wait,
 * only the chance to stop). */
#define INST_WAIT_POINT     0
#define INST_WAIT_SETTLE    1   /* Windows' own installs, the tree        */
#define INST_WAIT_HELPER    2   /* the 98 SE and ME helper's job          */
#define INST_WAIT_RECONNECT 3   /* NT: a tunnelled Stor98 drive unplugged
                                   and plugged in again; 0 from Waiting
                                   skips this wait, it does not stop the run */

typedef struct _INST_WAIT {
    int Kind;               /* INST_WAIT_*                                */
    unsigned long ElapsedMs;
    unsigned long BoundMs;  /* 0: unbounded (a Windows dialog may wait)   */
    const char *What;
} INST_WAIT;

typedef struct _INST_FRONT {
    void *Ctx;
    /* Report text: the console wraps it to 79 columns, the window lists
     * it. The front end passes it to inst_eng_log_text for the log. */
    void (*Line)(void *ctx, const char *text);
    /* Log-only text, for a front end that shows a detail view; may be
     * NULL. The engine writes it to the log itself. */
    void (*Log)(void *ctx, const char *text);
    /* 1 with the answer, 0 for no answer (the console's end of input, the
     * window's cancel): the run stops where record 23 says it stops. */
    int (*Ask)(void *ctx, const INST_ASK *q, char *answer, size_t cap);
    void (*Progress)(void *ctx, const INST_STEP *step);
    /* 0 asks the run to stop at this point (a cancel). */
    int (*Waiting)(void *ctx, const INST_WAIT *w);
    HWND Owner;             /* the window's dialogs' owner; NULL: console */
} INST_FRONT;

/* ---- the run (record 26 section 3.3) ---------------------------------------- */

/* The front end and the program's own file name (XHCIINST.EXE,
 * XHCIWIZ.EXE ...); other is the x64 counterpart a 32-bit run under WOW64
 * names. Call first. */
void inst_eng_init(const INST_FRONT *front, const char *selfName,
                   const char *otherName, int window);

/* The unattended window and the script installer (design record 0002,
 * section 9.3, item 5): the wait for 98 SE's and ME's device install
 * helper is bounded (INST_UNA_HELPER_MS). */
void inst_eng_unattended(int on);
/* Before any change of an unattended run on 98 SE and ME that installs the
 * USB drivers: Windows' own usbd.sys and usbui.dll in place, or Windows'
 * setup files at its SourcePath. -1 to go on; INST_EXIT_REFUSED, said,
 * nothing changed. */
int inst_eng_una_check(void);

/* The program's name in the log's head line and the run's first line, in
 * place of the window's or the console's (design record 0002, section 9.3:
 * the unattended window, the script installer). Kept, not copied. */
void inst_eng_tag(const char *tag);

/* The window that owns Windows' own dialogs from now on (the wizard's
 * sheet, once it exists); NULL on the console. */
void inst_eng_owner(HWND owner);

/* The switches, parsed into the engine's options. 0, or 1 refused (err). */
int inst_eng_parse(int argc, char **argv, char *err, size_t cap);
INST_OPTS *inst_eng_opts(void);

/* The usage text, through Line. */
void inst_eng_usage(void);

/* A Line's text, as the front end showed it, into the log. */
void inst_eng_log_text(const char *text);
/* The log's path, the one taken (record 23 section 7.5.1): empty before
 * inst_eng_begin chose it and when no log could be started;
 * inst_eng_log_tried says which. */
const char *inst_eng_log_path(void);
int inst_eng_log_tried(void);

/* The log, the header, the system and the /set values checked. Every
 * phase returns -1 to go on, or the exit code the run ends with (handed
 * to inst_eng_end). */
int inst_eng_begin(int argc, char **argv);

/* /devices and /eject (record 24). */
int inst_eng_devices(void);

/* INST_PH_READ: the package (an install), the routines, the rights, the
 * first reading of the devices and the store trap. */
int inst_eng_read(void);
/* The run's guard given back now (record 21 section 7.8.4): for a front
 * end whose own state ended the run after the read. Idempotent. */
void inst_eng_guard_release(void);

/* The Thunderbolt question (record 23 section 8.5): the console asks it;
 * the window reads the default and gives the Components page's choice. */
void inst_eng_tb_question(void);
/* inst_eng_tb_state leaves the Thunderbolt component applied; the
 * caller then gives its choice with inst_eng_tb_choose. */
int inst_eng_tb_state(int *haveCm, int *present, int *defaultYes,
                      int *installed);
void inst_eng_tb_choose(int include);
/* 1 when an upgrade from xHCI98 replaces its Thunderbolt part (design
 * record 0056, section 8): the support is in the run, its box ticked and
 * not to be unticked, and inst_eng_tb_choose takes it in whatever it is
 * given. */
int inst_eng_tb_forced(void);
/* Thunderbolt networking's box (design record 35 section 9.5): *shown the
 * gate (INST_TBNET_WIRED), *enabled the package carries the network driver
 * for this system, *first the box's first state (a switch, else the
 * XhciCmNet in force); the box as left, planned again; the Summary's line
 * (NULL: none). */
void inst_eng_net_state(int *shown, int *enabled, int *first);
void inst_eng_net_choose(int ticked);
const char *inst_eng_net_plan(void);
/* 1 when Intel's Thunderbolt driver runs a controller (record 23 section
 * 8.5.1): the Thunderbolt box is then the user's, unticked until ticked. */
int inst_eng_tb_intel(void);
/* 1 when a Thunderbolt or USB4 host is found: an NHI xhcicm.inf matches,
 * 98 SE's and ME's unlisted router's switch port, or a known host's switch
 * or tunnel port on any system (record 26 section 5.3.9). */
int inst_eng_tb_found(void);
/* 1 when no NHI is listed but a known host's switch or tunnel port is
 * (record 26 section 5.3.9): the line under the box says a controller was
 * found. */
int inst_eng_tb_port_known(void);
/* 1 on 98 SE and ME when no device xhcicm.inf matches is present but a USB4
 * host's own switch port is: its router not listed (record 26 section
 * 5.3.6, task 46.5). */
int inst_eng_tb_ports(void);
/* Record 32 section 12.8.15.12: the ASM4242 board under the NHIs the last
 * plan found, INST_BOARD_* (inst_board.h), as the tables stand now
 * (INST_BOARD_LATER before the read, INST_BOARD_PENDING while WMI's
 * runs); INST_BOARD_NONE when no line is shown: on 98 SE and ME, with
 * no such NHI, or the Thunderbolt support not in the run. Asking never
 * reads anything. */
int inst_eng_cm_board(void);
/* The window's Thunderbolt and USB4 page's Next (the owner's decision): the
 * board's tables read where it applies, the quick read
 * at once, WMI's started; 1 when its answer is to be waited for (WMI's,
 * at most 10 s, with Skip), 0 when there is none to wait for (not asked,
 * the quick read, already answered: Back and Next reuse it). */
int inst_eng_board_begin(void);
/* 1 while WMI's answer is awaited. */
int inst_eng_board_pending(void);
/* The wait ended before the answer: Skip (skipped 1) or the countdown's
 * end; the board is then not checked, the log says why. */
void inst_eng_board_give_up(int skipped);
/* Record 32 section 12.8.15.12: the Summary's lines for the ASM4242
 * xHCI's filter entry, with the Thunderbolt support in the run (tbIn) or
 * not, the tools alone (toolsOnly), or the uninstall: a head line and the
 * instance ids that change, each line ended by "\n"; "" when none does. */
void inst_eng_cm_xhci_plan(int tbIn, int toolsOnly, int uninstall,
                           char *text, size_t cap);
/* The Progress page's bar (record 26 section 5.8.1, task 46.8): the
 * position in thousandths now, the open item's creep included; -1 when
 * no run is under way. Any thread. */
int inst_eng_progress(void);
/* Record 26 section 5.3.3: the Components page's refusal for the boxes as
 * ticked (Secure Boot read as on), shown with OK alone; NULL to go on. */
const char *inst_eng_comp_refusal(int usb, int tb);
/* The text of the refusal the last plan made (a gate of record 23 section
 * 5.10 or record 26 section 5.3.3); NULL when it refused for no such
 * reason or did not refuse. */
const char *inst_eng_plan_refusal(void);

/* The connection manager alone (record 23 section 4.5; record 26 section
 * 5.3, draft 8): the USB drivers' box, offered (can be unticked) or not,
 * and whether this is Windows 8 or 8.1, where they are never offered;
 * the choice, planned again; whether the machine has the connection
 * manager alone registered (the uninstall's warning); and the version as
 * record 23 section 4.3 reads it (1 read; 0 not). */
int inst_eng_usb_state(int *offered, int *notOnThisSystem);
int inst_eng_stor_installs(void);
/* 1 on Windows 98 SE and ME. */
int inst_eng_sys9x(void);
void inst_eng_usb_choose(int include);

/* The UAS disk driver's box, a child of the USB drivers' (owner): whether
 * rdcuas.inf is in the run, and the choice,
 * planned again. inst_eng_uas_offered: 0 on 8, 8.1 and 10, where the
 * box stays unticked and greyed (owner). */
int inst_eng_uas_state(void);
int inst_eng_uas_follows_xhci(void);
int inst_eng_uas_offered(void);
void inst_eng_uas_choose(int include);
int inst_eng_cm_only_machine(void);
int inst_eng_os_read(OSVERSIONINFOA *v);
#ifdef RDCU_SCOPE_98UP
const char *inst_eng_scope_refusal(void);
#endif

/* INST_PH_PLAN: the plan for the choices as they stand, its text through
 * Line; run again when they change. Nothing written. -1, or a refusal's
 * code (an unfinished /restage of another package). */
int inst_eng_plan(void);
int inst_eng_boot_offers(void);
unsigned inst_eng_boot_targets(int medium);
int inst_eng_boot_nt4_offers(void);
int inst_eng_boot_default(void);
int inst_eng_boot_run(void);
void inst_eng_boot_selftest(void (*check)(int, const char *));

/* INST_PH_ASK: the values, the install directory, the confirmation. */
int inst_eng_ask(void);

/* INST_PH_RUN. */
int inst_eng_run(void);

/* The uninstall (record 26 section 9): the route first - a run from the
 * install directory relaunches a temporary copy and ends (0) - then the
 * whole uninstall. */
int inst_eng_un_route(void);

/* 1 when the uninstall went on in a temporary copy: this run ends at
 * once, with no pause, so its image can be removed. */
int inst_eng_relaunched(void);
int inst_eng_uninstall(void);

/* INST_PH_END: the last line and the exit code (record 23 section 7.4),
 * through Line; the log closed. *line is the final line's kind
 * (INST_FINAL_*). Returns the final code. */
int inst_eng_end(int code, int *line);

/* The console tool's /selftest: the engine's checks and every screen. */
int inst_eng_selftest(void);

/* ---- what the window shows (record 26 section 5) ---------------------------- */

/* One device of the plan, the i-th that a package INF matches. */
typedef struct _INST_FOUND {
    const char *Desc;
    const char *Id;
    const char *Inf;        /* the INF's file name                        */
    char Now[96];           /* what runs it now                           */
    const char *Action;     /* what will be done                          */
    int Runs;
    int Refused;
    int Present;
} INST_FOUND;
int inst_eng_found(int i, INST_FOUND *f);

/* 98 SE and ME: 1 when more stale bus entries were found than one run
 * lists and removes; the window then shows INST_STALE_MORE_TEXT. */
int inst_eng_stale_more(void);
#define INST_STALE_MORE_TEXT \
    "More old entries like these are left for the next run of Setup."

/* One settings row (record 26 sections 5.4 and 5.5): a value of the table
 * that concerns this machine, asked or advanced. */
#define INST_ROW_NOW_MAX    8
typedef struct _INST_ROW {
    int Value;              /* the row of instValues                      */
    int Asked;              /* on the page (1) or behind Advanced (0)     */
    INST_U32 Mask;          /* the values offered (a list)                */
    INST_U32 Def;
    int MwState;            /* the machine-wide value: 1 set, 0 not, -1 unreadable */
    INST_U32 MwValue;
    int NowCount;
    INST_VNOW Now[INST_ROW_NOW_MAX];
    int Same;               /* every device runs one value: InForce      */
    INST_U32 InForce;
    int CmNew;              /* a new install of the Thunderbolt driver    */
    int Greyed;             /* inst_value_greyed: shown, never written    */
    /* A text row (INST_VK_TEXT, task 49.38): the value in force (the
     * machine-wide string when MwState is 1, else the INF's) and the
     * INF's default. */
    char Text[INST_TEXT_CHARS];
    char DefText[INST_TEXT_CHARS];
} INST_ROW;
int inst_eng_rows(INST_ROW *rows, int cap);
/* A stored value the drivers read as their default on this system
 * (inst_value_nine_text, 98 SE and ME): 1 and its reading in out. */
int inst_eng_nine_text(int value, INST_U32 now, char *out, size_t cap);

/* A value the window's page set (as /set does: written when it differs
 * from the value in force), or forgotten (keep). */
void inst_eng_choose_value(int value, int set, INST_U32 v);
/* A value the window may give value `value` on this system (task 49.38:
 * inst_value_allowed against the run's own system), and its range's text
 * for this system. */
int inst_eng_value_allowed(int value, INST_U32 v);

/* XHCIINST /set /show [text] (task 49.38): the listing, said; exit 0. */
int inst_eng_set_show(void);
void inst_eng_range_text(int value, char *out, size_t cap);

/* The same for a text row (task 49.38): the text, checked by the page. */
void inst_eng_choose_text(int value, int set, const char *text);

/* The install directory: the default (and where the tools are now), and
 * a path checked as a typed answer is - NULL when it can be used, else
 * why not. */
void inst_eng_dir_default(char *def, size_t cap, char *now, size_t nowCap,
                          int *toolHere);
const char *inst_eng_dir_check(const char *path, char *checked, size_t cap);

/* The flags as they stand (record 23 section 7.4). */
void inst_eng_flags(int *changed, int *failed, int *restart, int *steps);

/* 98 SE and ME: the steps for the devices the helper could not install
 * (record 26 section 7's page), as text; "" when none. */
const char *inst_eng_steps_text(void);

/* The install directory this run used, "" when none. */
const char *inst_eng_tool_dir(void);

/* 1 when a controller changes (the input warning applies). */
int inst_eng_controller_changes(void);

/* The confirmation's wording for the plan as it stands. */
const char *inst_eng_confirm_text(void);

/* The window's Summary headline: inst_summary_head with this run's
 * device plan and the page's own writes and other changes. */
const char *inst_eng_summary_head(int writes, int other);
/* 98 SE and ME: the run replaces rdcuas.sys (0) or xhcicm.sys (1), a
 * resident image, in SYSTEM32\DRIVERS: loaded at the next start. */
int inst_eng_resident_plan(int cm);

/* XHCIPFW.VXD and XHCIPFW.SYS (design record 32 sections 8 and 11): the
 * window's box (its default, the one decision; *shown whether the page
 * shows it), the choice made, and the Summary's line (NULL: none). */
int inst_eng_pfw_default(int *shown, int *nt);
void inst_eng_pfw_choose(int ticked);
const char *inst_eng_pfw_plan(void);

/* The WPA supplicant's one plan-and-summary line (design record 0069):
 * whether rdc-winwdm's supplicant is installed, read from its service or
 * its RunServices value; NULL where this system is not offered it. */
const char *inst_eng_wpa_plan(void);

/* 1 when the xHCI98 USB Tree is started at login now (its Run value is
 * there). */
int inst_eng_tray_started(void);

/* The computer's choice of XHCITR's "can run faster" notice in force (task
 * 43.27): TrayFasterNotice when it is a DWORD 0 or 1, else this system's
 * default (inst_fast_default). 1 on, 0 off. */
int inst_eng_fast_state(void);

/* The USB storage row on Windows 98 SE (record 26 section 6.5; design
 * record 0002, section 4.2 and question 2036): return the row's form,
 * with the box's availability and first state, and the detection's note. */
enum {
    INST_STOR_HIDDEN, INST_STOR_BOX, INST_STOR_INFO
};
int inst_eng_stor_state(int *offered, int *def, char *note, size_t cap);
/* The row's note (what was found and what this run does), made again when
 * the window's choices change; the same text inst_eng_stor_state writes. */
void inst_eng_stor_note(char *out, size_t cap);
/* The Components page's one line under the row's sentence, the most
 * pressing state alone (task 44.36; inst_stor_short_text). */
void inst_eng_stor_short(char *out, size_t cap);
/* The USB drivers' box's label where the machine has an xHCI controller:
 * what the stack detection found for them (design record 0002, section
 * 8.7; rdcu_inst_stk.h). "" where it has none. */
void inst_eng_stk_label(char *out, size_t cap);
/* The EHCI line (which 0) and the line under it where its box only
 * reports (which 1); "" where there is none (design record 0002, section
 * 8.12). */
void inst_eng_stk_ehci_line(int which, char *out, size_t cap);
/* The window's EHCI box (design record 0002, section 8.13): 1 when it is
 * shown as one that acts, its first state and whether it is fixed; and
 * the user's choice, handed over at Install. */
int inst_eng_ehci_box(int *first, int *fixed);
void inst_eng_ehci_choice(int ticked);
/* The install directory the window has chosen, for the 98 SE and ME
 * projection of DevicePath that bars a package box (record 26 section
 * 6.7.12); the boxes' bars made again. */
void inst_eng_other_dir(const char *dir);
void inst_eng_stor_choose(int include);
/* Record 26 section 5.3.1 (task 43.43): the Components page's warnings for
 * the boxes as ticked (stor: the storage row; tb: the Thunderbolt box),
 * their text for dir; 0 none. */
INST_U32 inst_eng_comp_warn(int usb, int stor, int s98, int tb,
                            const char *dir, char *text, size_t cap);
/* The Summary's line for it, "" when it is not shown. */
void inst_eng_stor_summary(char *out, size_t cap);
/* 1 when the Summary's storage line already says what this run did with
 * the seven files, so the Components page's note (the state found before
 * the run) is not shown under it (owner). */
int inst_eng_stor_summary_final(void);

/* The other USB drivers (record 26 section 6.7): a set's state in the
 * download (INST_OTHER_*), its STAGE lines for this system, and the boxes;
 * 0 before the read. Its sentence for dir and the line under its row; the
 * choice; the page's warnings on Next ("" for none); the Summary's lines;
 * the Finish page's paragraph. */
/* A set's page's line when it offers no package: on 98 SE and ME the
 * copy-only note (inst_other_none_text). */
const char *inst_eng_other_none_text(int set);

int inst_eng_other_state(int set, int *state, int *forThis, int *include,
                         int *stage);
void inst_eng_other_texts(int set, const char *dir, char *sentence,
                          size_t sCap, char *line, size_t lCap);
void inst_eng_other_choose(int set, int include);
/* Record 26 section 6.7.11: the i-th package of a set (0 past the last),
 * its box ticked (0 when it cannot be: not eligible, barred, or the set
 * not copied), and the set's earlier staging in words ("" for none). */
typedef struct _INST_OTHPKG_VIEW {
    char Id[INST_PKG_ID_CHARS];
    char Desc[INST_PKG_DESC_MAX + 1];
    char Why[200];
    int Heading;
    int Eligible;
    int Infs;
    int Tick;
    int Blocked;
    int Earlier;
    int Wanted;  /* External selection, including a retained barred choice */
} INST_OTHPKG_VIEW;
int inst_eng_other_pkg(int set, int i, INST_OTHPKG_VIEW *v);
int inst_eng_other_pkg_tick(int set, int i, int tick);
const char *inst_eng_other_earlier(int set);
/* The package's scope on this system in words, for its details. */
void inst_eng_other_pkg_scope(int set, int i, const char *dir, char *out,
                              size_t cap);
/* Record 26 section 6.7.15 (task 46.22), every system: 1 with its greyed
 * row's text when the i-th package of a set is copied only on this system
 * (no STAGE line, a COPY line of a driver's INF), its folders under dir
 * (the install folder; Setup's own when empty). Section 6.7.13: the
 * sentence for the rest of the set's packages ("" on NT). */
int inst_eng_other_copy_only(int set, int i, const char *dir, char *out,
                             size_t cap);
void inst_eng_other_rest(int set, const char *dir, int part, char *out,
                         size_t cap);
/* The free set's certificate (section 6.7.11): ticked, and *offered the
 * box shown; and its choice. */
int inst_eng_other_trust(int *offered);
int inst_eng_other_trust_possible(void);
void inst_eng_other_trust_choose(int on);
void inst_eng_other_warnings(char *text, size_t cap);
/* The same for one set's page alone (record 26 section 6.7.12). */
void inst_eng_other_warnings_set(int set, char *text, size_t cap);
/* Row zero describes the set. An omitted package gives an empty line. */
int inst_eng_other_summary(int usb, int row, const char *dir,
                           char *text, size_t cap);
/* The i-th class driver's line of the Summary ("" for one that is for
 * another system; design record 0012, section 11.11): 1, 0 past the last. */
int inst_eng_cls_line(int i, char *line, size_t cap);
/* Manufacturer plan row, including an exclusion reason when choices
 * have been read: 1, or 0 past the last row. */
int inst_eng_mfr_line(int i, char *line, size_t cap);
/* 1 when the download carries the external set: EXTDRV\ beside the running
 * program is a folder (design record 0002, section 9.6; roadmap task 11.9). */
int inst_eng_ext_carried(void);
void inst_eng_other_finish(char *text, size_t cap);
/* The store trap found (record 23 section 5.7): the Components page's
 * "Replace the stored build" box shown; its choice is /restage's. */
int inst_eng_restage_state(void);
void inst_eng_restage_choose(int on);
/* What an uninstalled xHCI98 left (design record 0051): 1 where the
 * Components page shows its box, with the items found in *count and the
 * box's first state in *first; the box's choice. */
int inst_eng_left_state(unsigned long *count, int *first);
void inst_eng_left_choose(int on);
/* The takeover box (record 26 section 5.3.10, task 49.44): the candidates
 * the last plan found (0 none, none the box can replace, or 98 SE and ME:
 * the row not shown; inst_take_said), the one
 * service they all run ("" when they differ), the box's first state
 * (/takeover given), and the choice, used by the next plan. */
int inst_eng_take_state(char *service, size_t cap, int *first);
void inst_eng_take_choose(int on);

/* Function-page choices (record 0002 section 9.7). State returns 0 for a
 * row not offered on this system; way is INST_CLS_*. Reads never reseed. */
const char *inst_eng_ext_note(void);
int inst_eng_fn_basic_line(int row, char *line, size_t cap);
int inst_eng_ext_line(int row, char *line, size_t cap);
void inst_eng_choice_test(int on);
int inst_eng_fn_changes(void);
int inst_eng_fn_count(void);
int inst_eng_fn_line(int row, const char *dir, char *line, size_t cap);
const char *inst_eng_fn_id(int row);
const char *inst_eng_fn_label(int row);
void inst_eng_fn_devices(int row, char *line, size_t cap);
int inst_eng_fn_state(int row, int *tier, int *ticked, int *way);
void inst_eng_fn_tick(int row, int tick);
int inst_eng_fn_all_state(void);
int inst_eng_fn_can_all(void);
int inst_eng_fn_can_choose(int row);
int inst_eng_fn_can_group(int tier);
void inst_eng_fn_all(int tick);
int inst_eng_fn_group_state(int tier);
void inst_eng_fn_group(int tier, int tick);

#endif /* INST_ENG_H */
