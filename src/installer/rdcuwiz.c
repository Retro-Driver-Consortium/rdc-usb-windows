/*
 * xhciwiz.c - XHCIWIZ.EXE (32-bit) and XHCIWZ64.EXE (x64): the installer's
 * window (design record 26; roadmap-usb4.md tasks 42-A.2 and 42-A.3).
 *
 * WHY IT EXISTS. The owner's instruction: the installer has
 * to be a window that walks the user through the key options and then
 * asks for the restart. This is that window, a wizard over the same
 * engine the console tool runs (inst_eng.c): welcome, what was found,
 * the components, the USB settings, the Thunderbolt settings, the
 * summary, the progress, on 98 SE and ME the steps for a device the
 * helper could not install, and the finish with the restart. Under
 * /uninstall it is the uninstall the Add/Remove Programs entry runs.
 *
 * THE ENGINE. Every rule of record 23 is the engine's: the window shows
 * its plan as a list, keeps the answers on its pages and hands them back
 * as the engine asks (the components as the Thunderbolt choice and /to
 * and /notray, the settings as chosen values), and shows nothing until
 * Install but what the engine read. The engine runs on one worker thread
 * at a time (W3), so the window's own thread keeps the pages drawn and
 * owns Windows' dialogs.
 *
 * TARGETS AND BUILDS. ANSI C89, the in-repo MSVC 6.0, the C runtime static
 * and multithreaded (/MT), /SUBSYSTEM:WINDOWS,4.0, so one 32-bit image
 * starts on 98 SE, ME, 2000, XP and 32-bit Vista and 7; under WOW64 it
 * starts XHCIWZ64.EXE from its own directory and returns that one's exit
 * code (W4). Imports: KERNEL32, USER32, GDI32, ADVAPI32, COMCTL32,
 * COMDLG32 and SHELL32 (check-imports.ps1); every SetupAPI and
 * configuration-manager routine is the engine's, looked up at run time.
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../include/rdcu_version.h"
#include "rdcu_inst_core.h"
#include "rdcu_inst_eng.h"
#include "rdcu_inst_stk.h"
#ifndef RDCU_SCOPE_98UP
#include "rdcu_inst_w95w.h"
#include "rdcu_inst_ntw.h"
#endif
#include "rdcu_inst_btm.h"
#include "rdcu_inst_cls.h"
#include "rdcu_inst_board.h"
#include "rdcu_wiz_lay.h"
#include "rdcu_inst_una.h"
#include "rdcu_inst_unaw.h"
#include "rdcu_inst_safew.h"
#include "rdcuwiz_res.h"
#ifdef RDCU_EARLY_WIZ
#include "rdcu_wiz31.h"
#endif

/* MSVC 6.0's headers predate the pointer-sized window longs and declare a
 * dialog procedure returning BOOL; WDK 7.1's take the _PTR forms. */
#ifdef _WIN64
#define INST_MY_ARCH        INST_ARCH_AMD64
#define SET_RESULT(h, v)    SetWindowLongPtrA((h), DWLP_MSGRESULT, (LONG_PTR)(v))
#define GET_USER(h)         GetWindowLongPtrA((h), GWLP_USERDATA)
#define GET_PAGE(h)         ((int)GET_USER(h))
#define SET_PAGE(h, v)      SetWindowLongPtrA((h), GWLP_USERDATA, (LONG_PTR)(v))
#define GET_PROC(h)         ((WNDPROC)GetWindowLongPtrA((h), GWLP_WNDPROC))
#define SET_PROC(h, p)      SetWindowLongPtrA((h), GWLP_WNDPROC, (LONG_PTR)(p))
#define WIZ_DLGRET          INT_PTR
#else
#define INST_MY_ARCH        INST_ARCH_X86
#define SET_RESULT(h, v)    SetWindowLongA((h), DWL_MSGRESULT, (LONG)(v))
#define GET_USER(h)         GetWindowLongA((h), GWL_USERDATA)
#define GET_PAGE(h)         ((int)GET_USER(h))
#define SET_PAGE(h, v)      SetWindowLongA((h), GWL_USERDATA, (LONG)(v))
#define GET_PROC(h)         ((WNDPROC)GetWindowLongA((h), GWL_WNDPROC))
#define SET_PROC(h, p)      SetWindowLongA((h), GWL_WNDPROC, (LONG)(size_t)(p))
#define WIZ_DLGRET          BOOL
#endif

/* The sheet's own buttons (prsht.h's dialog ids). */
#define ID_SHEET_BACK       0x3023
#define ID_SHEET_NEXT       0x3024
#define ID_SHEET_FINISH     0x3025

#define WM_APP_DONE         (WM_APP + 1)    /* a job ended: wParam the job */
#define WM_APP_STEP         (WM_APP + 2)    /* a step: wParam state, lParam text */
#define WM_APP_WAIT         (WM_APP + 3)    /* a wait: lParam text           */
#define WM_APP_LINE         (WM_APP + 4)    /* report text: lParam text      */
#define WM_APP_GATE         (WM_APP + 5)    /* sent: 1 go on, 0 stop         */
#define WM_APP_UNSTEADY     (WM_APP + 9)    /* sent: lParam is prompt text  */
#define WM_APP_FOCUS        (WM_APP + 6)    /* the focus to Next or Finish   */
#define WM_APP_FIT          (WM_APP + 7)    /* the sheet moved into the work area */
#define WM_APP_TABFOCUS     (WM_APP + 8)    /* a Settings tab's first focus  */

/* The wheel, which MSVC 6.0's headers give only for a later WINVER. */
#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL       0x020A
#endif
#ifndef WHEEL_DELTA
#define WHEEL_DELTA         120
#endif
#ifndef SPI_GETWHEELSCROLLLINES
#define SPI_GETWHEELSCROLLLINES 104
#endif

#define JOB_DONE_TIMER      47

#define JOB_READ            1
#define JOB_RUN             2
#define JOB_UNINSTALL       3

/* The pages (record 26 section 5; section 9 for the uninstall's). */
#define P_WELCOME           0
#define P_FOUND             1
#define P_COMP              2
#define P_USB               3
#define P_TBS               4
/* Stor98's settings page (5) is not carried (design record 0002, section
 * 4.1): the indexes after it, internal, follow, with every array of
 * P_COUNT (helpKind, run_wizard's tmpl and title). */
#define P_SUMMARY           5
#define P_PROGRESS          6
#define P_STEPS             7
#define P_FINISH            8
#define P_TBT               9  /* the Thunderbolt and USB4 page, after
                                   P_COMP (record 26 section 5.3.5)       */
#define P_UPGRADE           10  /* the upgrade from xHCI98's confirmation
                                   page, after Welcome, before the install's
                                   pages (design record 0002, section 6.8;
                                   roadmap task 11.33)                    */
#define P_CLASS             11
#define P_BOOT              12
#define P_BASIC             13
#define P_MFR               14
#define P_COUNT             15
static int bootOffers;
static int bootLegacy;
static int bootCommand;
static int bootOnComp;
static int bootGate;
static int bootCleared;

#define WIZ_PATH            520
#define WIZ_ROWS            12

/* ---- state ---------------------------------------------------------------- */

static HINSTANCE hInst;
static HWND sheet;
static HWND pageWnd[P_COUNT];
static int gArgc;
static char **gArgv;
static INST_OPTS *opts;
static int uninstallMode;
static const char *refusal;     /* the window refuses to start */

static LONG busy;               /* a job runs on the worker thread */
static LONG cancelAsked;
static int readPending;         /* the read worker still owes completion */
static int fallbackJob;         /* completion saved for the sheet's timer */
static int fallbackHosted;      /* the saved apply disabled Cancel */
static int readHookFailed;
static LONG closeWanted;        /* Cancel during the reading: close after it */
static int cancelledBeforeInstall;
#ifndef RDCU_SCOPE_98UP
static int jobNow;              /* the job busy is set for (JOB_*) */
static LONG ntwApplying;        /* ignore close until the apply job's end */
static int w95AudioChoice;       /* selected in the held plan */
static LONG w95Applying;         /* ignore close until the apply job's end */
#endif
static int readCode = -1;       /* begin and read: -1 went on */
static int planCode = -1;
static int planFirst = -1;      /* the reading's own plan, before any page */
static int runCode = INST_EXIT_REFUSED;
static int ran;                 /* Install or Remove was pressed */
static int ended;               /* inst_eng_end was called */
static int exitCode = INST_EXIT_REFUSED;
static int finalLine = INST_FINAL_NO_CHANGES;

static int tbHave;
static int tbPresent;
static int tbDefault;
static int tbInstalled;
static int tbChoice;
/* The USB drivers' box (record 26 section 5.3, draft 8): the choice, and
 * whether it can be unticked; the Thunderbolt box's own choice while the
 * USB drivers are out and it is locked on. */
static int usbChoice = 1;
/* Design record 0002, section 8.13: the EHCI box, shown where it acts
 * (inst_eng_ehci_box); fixed ticked over this project's driver. */
static int ehciHere;
static int ehciChoice;
static int ehciFixed;
static int usbOffered;
static int usbNotHere;
static int xhciKeeps;
static int tbOwn;
/* The takeover box (record 26 section 5.3.10, task 49.44): shown when the
 * reading found a controller another manufacturer's driver runs; unticked
 * unless /takeover; a child of the USB drivers' box. */
static int takeHere;
static int takeCountW;
static char takeSvcW[64];
static int takeChoiceW;
static int takeOwn;
static int trayChoice = 1;
static int trayHere;
/* Task 43.27 (record 26 section 5.3, draft 33): the "can run faster" box,
 * the computer's choice in force, and whether /faster or /nofaster made it
 * changed. */
static int fastChoice = 1;
static int fastNow = 1;
static int fastForced;
/* The USB storage drivers' box, Windows 98 SE alone (record 26 section
 * 6.5): shown, offered (the download's seven verified), ticked, the
 * detection's line. */
static int storShown;
static int storOffered;
static int storChoice;
static char storNote[1800];
static char storShort[200];     /* the page's one line (task 44.36)        */

/* Record 26 section 5.0 (draft 35): the "Replace the stored build" box. */
/* The Components page's warnings shown at its Next (inst_eng_comp_warn's
 * bits): the Thunderbolt and USB4 page shows only new ones (record 26
 * section 5.3.5). */
static INST_U32 compWarned;
static int restageSys;          /* Vista and later: the row is on the page */
/* The box of XHCIPFW.VXD (98 SE, ME) or XHCIPFW.SYS (2000, XP and the
 * 32-bit Vista and 7, pfwNt), design record 32 sections 8 and 11.3, where
 * the package carries the file: under the Thunderbolt box, above
 * Stor98's, its child (the owner); pfwOwn its own state, the
 * engine's default or the user's, kept while the Thunderbolt box is
 * unticked. */
static int pfwShown;
static int pfwNt;
static int pfwChoice;
/* Thunderbolt networking's box (record 35 section 9.5). */
static int netShown;            /* the gate                                */
static int netOpen;             /* the package carries the network driver  */
static int netChoice;           /* ticked                                  */
static int netChanged;          /* changed on the page, the plan owed       */
static int tbtNoteEmpty = 1;    /* the approval's note says nothing         */
static int pfwOwn;
static int restageHere;         /* the store trap found: the row open      */
static int restageChoice;
/* Design record 0051: the box that removes what an uninstalled xHCI98
 * left, shown only where the engine found any. */
static int leftHere;
static int leftChoice;
static unsigned long leftCount;
static int readDone;            /* the reading's job has ended */
static char dirChoice[WIZ_PATH];
static char dirNow[WIZ_PATH];

/* The settings chosen on the pages and in Advanced (record 26 section
 * 5.4): set, and the value; handed to the engine at Install. */
static int choiceSet[INST_MAX_VALUES];

/* A choice whose driver is in the run as the components stand: a value of
 * the USB drivers' INFs only with them ticked, the connection manager's
 * only with it. A choice of a component left out is kept, not shown and
 * not handed to the engine, so ticking the box again brings it back. */
static int choice_live(int v)
{
    int inf = instValues[v].Inf;

    if (inf == INST_INF_XHCI || inf == INST_INF_UAS) {
        return usbChoice;
    }
    if (inf == INST_INF_CM) {
        return tbChoice;
    }
    return 1;
}
static INST_U32 choiceVal[INST_MAX_VALUES];

/* A text row's choice (task 49.38, XhciCmTunnelBridge), beside
 * choiceSet and choiceVal. */
static char choiceText[INST_MAX_VALUES][INST_TEXT_CHARS];
static INST_ROW rows[INST_MAX_VALUES];
static int rowCount;

/* What the engine reported, per phase. */
typedef struct _TEXTBUF {
    char *Buf;
    size_t Len;
    size_t Cap;
} TEXTBUF;

static CRITICAL_SECTION textLock;
static TEXTBUF readText;
static TEXTBUF planText;
static TEXTBUF runText;
static TEXTBUF *sink = &readText;

/* ---- text ------------------------------------------------------------------ */

static void tb_add(TEXTBUF *t, const char *s)
{
    size_t n = strlen(s);
    char *nb;

    if (t->Len + n + 1 > t->Cap) {
        size_t cap = t->Cap * 2 + n + 4096;
        nb = (char *)realloc(t->Buf, cap);
        if (nb == NULL) {
            return;
        }
        t->Buf = nb;
        t->Cap = cap;
    }
    memcpy(t->Buf + t->Len, s, n + 1);
    t->Len += n;
}

static void tb_clear(TEXTBUF *t)
{
    t->Len = 0;
    if (t->Buf != NULL) {
        t->Buf[0] = '\0';
    }
}

/* LF to CRLF, for an edit control; the caller frees. */
static char *crlf(const char *s)
{
    size_t n = 0;
    const char *p;
    char *out;
    char *q;

    for (p = s; *p != '\0'; p++) {
        n += (*p == '\n') ? 2 : 1;
    }
    out = (char *)malloc(n + 1);
    if (out == NULL) {
        return NULL;
    }
    for (p = s, q = out; *p != '\0'; p++) {
        if (*p == '\n' && (p == s || p[-1] != '\r')) {
            *q++ = '\r';
        }
        *q++ = *p;
    }
    *q = '\0';
    return out;
}

static void set_edit(HWND dlg, int id, const char *s)
{
    char *c = crlf(s != NULL ? s : "");

    if (c != NULL) {
        SetDlgItemTextA(dlg, id, c);
        free(c);
    }
}

static char *dup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = (char *)malloc(n);

    if (d != NULL) {
        memcpy(d, s, n);
    }
    return d;
}

/* ---- the front end (record 26 section 3.2) -------------------------------- */

static void wiz_line(void *ctx, const char *text)
{
    (void)ctx;
    if (text[0] == '\0') {
        return;
    }
    inst_eng_log_text(text);
    EnterCriticalSection(&textLock);
    tb_add(sink, text);
    LeaveCriticalSection(&textLock);
    if (sink == &runText && pageWnd[P_PROGRESS] != NULL) {
        char *d = dup(text);
        if (d != NULL &&
            !PostMessageA(pageWnd[P_PROGRESS], WM_APP_LINE, 0, (LPARAM)d)) {
            free(d);
        }
    }
}

#ifndef RDCU_SCOPE_98UP
static int w95_wiz_ask(const INST_ASK *q, char *answer, size_t cap)
{
    const char *choice = NULL;

    if (!q->Retry) {
        switch (q->Kind) {
        case INST_Q_TB:      choice = tbChoice ? "Y" : "N"; break;
        case INST_Q_TBNET:   choice = netChoice ? "Y" : "N"; break;
        case INST_Q_NTAUDIO: choice = w95AudioChoice ? "Y" : "N"; break;
        case INST_Q_REMOVE:  choice = "REMOVE"; break;
        case INST_Q_CONFIRM: choice = "Y"; break;
        }
    }
    if (choice == NULL || strlen(choice) >= cap) {
        wiz_line(NULL, "Setup has no answer for this question. The run stopped.\n");
        return 0;
    }
    inst_copy(answer, choice, cap);
    return 1;
}
#endif

/* The window answers from its pages or asks a separate run-time
 * question. A question asked again is never answered twice. */
static int wiz_ask(void *ctx, const INST_ASK *q, char *answer, size_t cap)
{
    (void)ctx;
#ifndef RDCU_SCOPE_98UP
    if (inst_eng_w95_window()) {
        return w95_wiz_ask(q, answer, cap);
    }
#endif
    if (q->Retry) {
        return 0;
    }
    switch (q->Kind) {
    case INST_Q_TB:
        inst_copy(answer, tbChoice ? "Y" : "N", cap);
        return 1;
    case INST_Q_VALUE:
        answer[0] = '\0';
        return 1;
    case INST_Q_DIR:
        inst_copy(answer, dirChoice, cap);
        return 1;
    case INST_Q_CONFIRM:
        inst_copy(answer, "Y", cap);
        return 1;
    case INST_Q_REMOVE:
        inst_copy(answer, "REMOVE", cap);
        return 1;
    case INST_Q_DEVMGR:
        inst_copy(answer, "N", cap);
        return 1;
    case INST_Q_STALE_USB:
        inst_copy(answer, MessageBoxA(sheet, q->Text, "RDC USB Setup",
                  MB_YESNO | MB_ICONQUESTION) == IDYES ? "Y" : "N", cap);
        return 1;
    case INST_Q_BOOT_MEDIA:
        inst_copy(answer, MessageBoxA(sheet, q->Text, "Boot from USB",
                  MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES ?
                  "Y" : "N", cap);
        return 1;
    case INST_Q_GATE:
        if (SendMessageA(sheet, WM_APP_GATE, 0, 0) == 1) {
            inst_copy(answer, "Y", cap);
        } else {
            inst_copy(answer, "N", cap);
        }
        return 1;
    case INST_Q_UNSTEADY:
        inst_copy(answer, SendMessageA(sheet, WM_APP_UNSTEADY, 0,
                  (LPARAM)q->Text) == IDYES ? "Y" : "N", cap);
        return 1;
    default:
        return 0;
    }
}

static void wiz_progress(void *ctx, const INST_STEP *s)
{
    char *d;

    (void)ctx;
    if (pageWnd[P_PROGRESS] == NULL) {
        return;
    }
    d = dup(s->Text);
    if (d != NULL && !PostMessageA(pageWnd[P_PROGRESS], WM_APP_STEP,
                                   (WPARAM)s->State, (LPARAM)d)) {
        free(d);
    }
}

static int wiz_waiting(void *ctx, const INST_WAIT *w)
{
    char text[512];
    char *d;

    (void)ctx;
    if (w->Kind != INST_WAIT_POINT && pageWnd[P_PROGRESS] != NULL) {
        /* What Setup waits for alone, whatever the wait's bound (owner, task
         * 47.3). */
        _snprintf(text, sizeof(text) - 1, "%s.",
                  w->What != NULL ? w->What : "Waiting");
        text[sizeof(text) - 1] = '\0';
        d = dup(text);
        if (d != NULL &&
            !PostMessageA(pageWnd[P_PROGRESS], WM_APP_WAIT, 0, (LPARAM)d)) {
            free(d);
        }
    }
    if (w->Kind == INST_WAIT_RECONNECT && cancelAsked) {
        /* Cancel skips the reconnection's wait (record 26 section 6.3);
         * the run goes on. */
        InterlockedExchange(&cancelAsked, 0);
        return 0;
    }
#ifndef RDCU_SCOPE_98UP
    if (jobNow == JOB_READ && inst_eng_w95_window() && closeWanted) {
        return 0;
    }
    if (jobNow == JOB_READ && inst_eng_ntw_window() && closeWanted) {
        return 0;
    }
#endif
    return cancelAsked ? 0 : 1;
}

/* ---- the worker thread (record 26 section 3.3, W3) ------------------------- */

static void end_run(int code)
{
    if (!ended) {
        exitCode = inst_eng_end(code, &finalLine);
        ended = 1;
    }
}

static void os_version(OSVERSIONINFOA *v);

/* The Thunderbolt box's first state (record 26 sections 5.3 and 5.3.8):
 * inst_tb_box_default, an installed part counting where Secure Boot does
 * not refuse the connection manager (sbRefused). */
static int tb_first_box(int have, int nhi, int optTb, int intel,
                        int installed, int sbRefused)
{
    return inst_tb_box_default(have, nhi, optTb, intel,
                               installed && !sbRefused);
}

/* The caller leaves Intel's driver alone. */
static int tb_alone_box(int have, int own, int found, int cmRequested)
{
    return have && (own || found || cmRequested);
}

static int first_plan_code(int code, const char *why, int tbForced)
{
    /* Keep the refused plan, but let Welcome reach the box that can
     * clear this refusal (design record 0239). */
    return code == INST_EXIT_REFUSED && why == inst_cm_boot_refuse_text() &&
           !tbForced ? -1 : code;
}

/* Called under textLock. Controls and closeWanted belong to the sheet. */
static int job_complete_state(int job)
{
    int hosted = 0;

    if (job == JOB_READ) {
        readPending = 0;
    }
#ifndef RDCU_SCOPE_98UP
    else if (w95Applying) {
        InterlockedExchange(&w95Applying, 0);
        hosted = 1;
    }
    else if (ntwApplying) {
        inst_eng_guard_release();
        InterlockedExchange(&ntwApplying, 0);
        hosted = 1;
    }
#endif
    InterlockedExchange(&busy, 0);
    return hosted;
}

static void job_save_completion(int job)
{
    EnterCriticalSection(&textLock);
    fallbackHosted = job_complete_state(job);
    fallbackJob = job;
    LeaveCriticalSection(&textLock);
}

static int read_in_progress(void)
{
    int pending;

    EnterCriticalSection(&textLock);
    pending = readPending || fallbackJob == JOB_READ;
    LeaveCriticalSection(&textLock);
    return pending;
}

static void job_post_completion(int job)
{
    int retry;

    for (retry = 0; ; retry++) {
        if (PostMessageA(sheet, WM_APP_DONE, (WPARAM)job, 0)) {
            return;
        }
        if (retry == 3) {
            break;
        }
        Sleep(10);
    }
    job_save_completion(job);
}

static unsigned __stdcall job_main(void *arg)
{
    int job = (int)(size_t)arg;
    int r;
    int i;

    if (job == JOB_READ) {
        EnterCriticalSection(&textLock);
        sink = &readText;
        LeaveCriticalSection(&textLock);
#ifndef RDCU_SCOPE_98UP
        if (!uninstallMode && opts->Boot.Operation != INST_BOOT_NONE) {
            bootOffers = inst_eng_boot_nt4_offers();
            if (bootOffers) {
                bootLegacy = 1;
                goto done;
            }
        }
#endif
        if (!uninstallMode) {
            readCode = inst_eng_begin(gArgc, gArgv);
        }
        if (readHookFailed) {
            inst_eng_log_text("Welcome: SetWindowsHookExA failed; Cancel is "
                              "disabled during the device scan.\n");
        }
#ifndef RDCU_SCOPE_98UP
        if (readCode < 0 && inst_eng_w95_window()) {
            readCode = inst_eng_read();
            if (readCode < 0 && uninstallMode && !closeWanted) {
                readCode = inst_eng_un_route();
            }
            if (readCode < 0 && !closeWanted) {
                EnterCriticalSection(&textLock);
                sink = &planText;
                LeaveCriticalSection(&textLock);
                planCode = inst_eng_plan();
                planFirst = planCode;
                if (planCode < 0 && !uninstallMode) {
                    inst_w95_plan_choices(&tbChoice, &w95AudioChoice, &netChoice);
                }
            }
            goto done;
        }
        if (readCode < 0 && inst_eng_ntw_window()) {
            EnterCriticalSection(&textLock);
            sink = &planText;
            LeaveCriticalSection(&textLock);
            readCode = inst_eng_read();
            if (readCode < 0 && uninstallMode) {
                readCode = inst_eng_un_route();
            }
            planCode = readCode < 0 ? inst_eng_plan() : readCode;
            planFirst = planCode;
            goto done;
        }
#endif
        if (readCode < 0 && !uninstallMode) {
            readCode = inst_eng_read();
        }
#ifndef RDCU_SCOPE_98UP
        if (!uninstallMode && opts->Boot.Operation != INST_BOOT_NONE)
            bootOffers = inst_eng_boot_offers();
#endif
        if (readCode < 0 && !uninstallMode) {
            usbChoice = inst_eng_usb_state(&usbOffered, &usbNotHere);
            xhciKeeps = inst_eng_stk_keeps();
            ehciHere = inst_eng_ehci_box(&ehciChoice, &ehciFixed);
            inst_eng_tb_state(&tbHave, &tbPresent, &tbDefault, &tbInstalled);
            /* Owner: unticked unless asked for, a
             * controller found or not (record 26 section 5.3, draft
             * 16). The box's own state is the console's with the USB
             * drivers in the run, not tbDefault: with them out the
             * engine's yes is the connection manager alone's, which the
             * box took back when they were ticked (task 44.79). Over an
             * installed Thunderbolt part it starts ticked (record 26
             * section 5.3.8), but where Secure Boot refuses it. */
            tbOwn = tb_first_box(tbHave, tbPresent ? 1 :
                                 inst_eng_tb_ports() ?
                                 INST_TB_ROUTER_UNLISTED : 0,
                                 opts->Thunderbolt, inst_eng_tb_intel(),
                                 tbInstalled,
                                 inst_eng_comp_refusal(0, 1) ==
                                 inst_cm_sb_refuse_text());
            tbChoice = tbOwn;
            if (!usbChoice && !inst_eng_tb_intel()) {
                tbChoice = tb_alone_box(tbHave, tbOwn, inst_eng_tb_found(),
                                        opts->CmOnly && !usbNotHere);
            }
            if (inst_eng_tb_forced()) {
                /* Design record 0056, section 8: an upgrade that replaces
                 * xHCI98's Thunderbolt part keeps it in, the box ticked
                 * and greyed. */
                tbChoice = 1;
            }
            inst_eng_tb_choose(tbChoice);
            /* The default is the engine's one decision (record 32
             * section 9 Q9), with its parent ticked (section 11.3). */
            pfwOwn = inst_eng_pfw_default(&pfwShown, &pfwNt);
            pfwChoice = pfwShown && tbChoice && pfwOwn;
            inst_eng_pfw_choose(pfwChoice);
            {
                /* Thunderbolt networking (record 35 section 9.5): its
                 * first state the engine's (/tbnet, /notbnet, else the
                 * XhciCmNet in force), unticked on a new install. */
                int first;
                inst_eng_net_state(&netShown, &netOpen, &first);
                netChoice = netOpen && first;
            }
            storShown = inst_eng_stor_state(&storOffered, &storChoice,
                                            storNote, sizeof(storNote));
            inst_eng_stor_comp_note(storShort, sizeof(storShort));
            /* The other USB drivers' boxes: unticked, but by /free,
             * /nonfree and the /wdm...: switches (record 26 sections 6.7.4
             * and 6.7.11), which the read applied to the engine's choices. */
            EnterCriticalSection(&textLock);
            sink = &planText;
            LeaveCriticalSection(&textLock);
            planCode = inst_eng_plan();
            planFirst = first_plan_code(planCode, inst_eng_plan_refusal(),
                                        inst_eng_tb_forced());
            /* A refusal that greys Welcome means the run can change
             * nothing more, so no other Setup waits on this window. */
            if (!inst_run_guard_keep(readCode, planFirst, 0)) {
                inst_eng_guard_release();
            }
            {
                OSVERSIONINFOA v;
                os_version(&v);
                restageSys = v.dwPlatformId == VER_PLATFORM_WIN32_NT &&
                             v.dwMajorVersion >= 6;
            }
            restageHere = inst_eng_restage_state();
            restageChoice = opts->Restage;
            {
                int first;
                leftHere = inst_eng_left_state(&leftCount, &first);
                leftChoice = leftHere && first;
            }
            {
                int first;
                takeCountW = inst_eng_take_state(takeSvcW, sizeof(takeSvcW),
                                                 &first);
                takeHere = takeCountW > 0;
                takeChoiceW = takeHere && first;
                takeOwn = takeChoiceW;
                inst_eng_take_choose(takeChoiceW);
            }
            inst_eng_dir_default(dirChoice, sizeof(dirChoice), dirNow,
                                 sizeof(dirNow), &trayHere);
            fastNow = inst_eng_fast_state();
            fastForced = opts->Faster || opts->NoFaster;
            fastChoice = opts->Faster ? 1 : opts->NoFaster ? 0 : fastNow;
            if (opts->To[0] != '\0') {
                inst_copy(dirChoice, opts->To, sizeof(dirChoice));
            }
            rowCount = inst_eng_rows(rows, INST_MAX_VALUES);
            /* /set preselects a value on its page (record 26 section 10);
             * from here on the pages say what is written. A greyed row's
             * is not taken: the Summary never lists what is not written. */
            for (i = 0; i < opts->SetCount; i++) {
                int k;
                int grey = 0;
                for (k = 0; k < rowCount; k++) {
                    if (rows[k].Value == opts->SetIndex[i] && rows[k].Greyed) {
                        grey = 1;
                    }
                }
                if (!grey && opts->SetIndex[i] >= 0 &&
                    opts->SetIndex[i] < INST_MAX_VALUES) {
                    choiceSet[opts->SetIndex[i]] = 1;
                    choiceVal[opts->SetIndex[i]] = opts->SetValue[i];
                    inst_copy(choiceText[opts->SetIndex[i]], opts->SetText[i],
                              sizeof(choiceText[0]));
                }
            }
        }
    } else if (job == JOB_RUN) {
        EnterCriticalSection(&textLock);
        sink = &runText;
        LeaveCriticalSection(&textLock);
        if (opts->Boot.Operation >= INST_BOOT_CONVERT) {
            ran = 1;
            runCode = inst_eng_boot_run();
            end_run(runCode);
            goto done;
        }
        if (bootLegacy) {
            ran = 1;
            runCode = inst_eng_begin(gArgc, gArgv);
            end_run(runCode);
            goto done;
        }
#ifndef RDCU_SCOPE_98UP
        if (inst_eng_w95_window()) {
            runCode = inst_eng_ask();
            if (runCode < 0) {
                ran = 1;
                runCode = inst_eng_run();
            }
            end_run(runCode);
            goto done;
        }
        if (inst_eng_ntw_window()) {
            runCode = inst_eng_ask();
            if (runCode < 0) {
                ran = 1;
                runCode = inst_eng_run();
            }
            end_run(runCode);
            goto done;
        }
#endif
        inst_copy(opts->To, dirChoice, sizeof(opts->To));
        opts->NoTray = !trayChoice;
        /* Written only when changed from the choice in force (record 23
         * section 9.5 item 7), or when a switch asked for it. */
        opts->Faster = trayHere && (fastForced || fastChoice != fastNow) &&
                       fastChoice;
        opts->NoFaster = trayHere && (fastForced || fastChoice != fastNow) &&
                         !fastChoice;
        opts->SetCount = 0;
        for (i = 0; i < INST_MAX_VALUES; i++) {
            if (i < instValueCount && instValues[i].Kind == INST_VK_TEXT) {
                inst_eng_choose_text(i, choiceSet[i] && choice_live(i),
                                     choiceText[i]);
                continue;
            }
            inst_eng_choose_value(i, choiceSet[i] && choice_live(i),
                                  choiceVal[i]);
        }
        r = inst_eng_ask();
        if (r < 0) {
            ran = 1;
            r = inst_eng_run();
        }
        runCode = r;
        end_run(r);
    } else if (job == JOB_UNINSTALL) {
        EnterCriticalSection(&textLock);
        sink = &runText;
        LeaveCriticalSection(&textLock);
        ran = 1;
        runCode = inst_eng_uninstall();
        end_run(runCode);
    }
done:
    job_post_completion(job);
    return 0;
}

static int start_job(int job)
{
    HANDLE h;
    unsigned id;

    if (InterlockedExchange(&busy, 1) != 0) {
        return 0;
    }
#ifndef RDCU_SCOPE_98UP
    jobNow = job;
#endif
    if (job != JOB_READ) {
        /* A Cancel heard before this run is not this run's. */
        InterlockedExchange(&cancelAsked, 0);
    }
    h = (HANDLE)_beginthreadex(NULL, 0, job_main, (void *)(size_t)job, 0, &id);
    if (h == NULL) {
        InterlockedExchange(&busy, 0);
        return 0;
    }
    CloseHandle(h);
    return 1;
}

/* ---- small helpers ------------------------------------------------------- */

static void buttons(DWORD flags)
{
    PropSheet_SetWizButtons(sheet, flags);
    /* The keyboard may be all there is (a USB mouse on the controller this
     * updates): Enter presses Next or Finish, not a read-only text box's
     * newline. Posted, so it lands after the sheet's own focus. */
    if (sheet != NULL && (flags & (PSWIZB_NEXT | PSWIZB_FINISH)) != 0) {
        PostMessageA(sheet, WM_APP_FOCUS, 0, 0);
    }
}

static void next_text(const char *text)
{
    HWND b = GetDlgItem(sheet, ID_SHEET_NEXT);

    if (b != NULL) {
        SetWindowTextA(b, text);
    }
}

/* The version as record 23 section 4.3 reads it (RtlGetVersion on NT). */
static void os_version(OSVERSIONINFOA *v)
{
    if (!inst_eng_os_read(v) && v->dwOSVersionInfoSize == 0) {
        memset(v, 0, sizeof(*v));
    }
}

/* Windows 8 or 8.1: the connection manager alone (record 23 section 4.5). */
static int is_cm_only_system(void)
{
    OSVERSIONINFOA v;

    os_version(&v);
    return inst_os_kind(v.dwPlatformId == VER_PLATFORM_WIN32_NT,
                        v.dwMajorVersion, v.dwMinorVersion,
                        v.dwBuildNumber & 0xFFFFUL) == INST_OS_CMONLY;
}

static const char *system_name(char *out, size_t cap)
{
    OSVERSIONINFOA v;
    const char *name;

    os_version(&v);
    name = inst_os_name(v.dwPlatformId == VER_PLATFORM_WIN32_NT,
                        v.dwMajorVersion, v.dwMinorVersion,
                        v.dwBuildNumber & 0xFFFFUL);
    inst_os_line(out, cap, name, v.dwMajorVersion, v.dwMinorVersion,
                 v.dwBuildNumber & 0xFFFFUL, v.szCSDVersion,
                 INST_MY_ARCH == INST_ARCH_AMD64 ? "x64" : "32-bit");
    return out;
}

static int is_9x(void)
{
    return (GetVersion() & 0x80000000UL) != 0;
}

/* Windows ME: 9x, version 4.90. */
static int is_me(void)
{
    return is_9x() && ((GetVersion() >> 8) & 0xFFUL) == 90UL;
}

/* The readme beside this program: tools\rdcuinst\readme.txt in the
 * package (record 26 section 5's Help). */
static void open_help(HWND owner)
{
    char path[WIZ_PATH];
    char pad[WIZ_PATH];
    char *slash;

    if (GetModuleFileNameA(NULL, path, sizeof(path)) == 0) {
        return;
    }
    slash = strrchr(path, '\\');
    if (slash == NULL) {
        return;
    }
    strcpy(slash + 1, "readme.txt");
    if (GetFileAttributesA(path) == 0xFFFFFFFFUL) {
        MessageBoxA(owner, "Readme.txt was not found. It should be in the "
                    "package's tools\\rdcuinst\\ folder.", "RDC USB Setup",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    /* Notepad by its full path: a bare name is looked for in the current
     * folder first (design record 0002, section 9.2). */
    if (!inst_win_path(pad, sizeof(pad), "notepad.exe") ||
        (size_t)ShellExecuteA(owner, "open", pad, path, NULL,
                              SW_SHOWNORMAL) <= 32) {
        MessageBoxA(owner, path, "RDC USB Setup: the readme",
                    MB_OK | MB_ICONINFORMATION);
    }
}

/* ---- Help on every page (record 26 section 5.10, task 45.66) --------------- */

static void wiz_fit(HWND h);

/* Each page number's kind of help; the Settings sheet's tabs too. */
static const int helpKind[P_COUNT] = {
    INST_HK_WELCOME,    /* P_WELCOME                                    */
    INST_HK_WELCOME,    /* P_FOUND: the Welcome page's list (draft 28)  */
    INST_HK_COMP,       /* P_COMP                                       */
    INST_HK_SET_USB,    /* P_USB                                        */
    INST_HK_SET_TB,     /* P_TBS                                        */
    INST_HK_SUMMARY,    /* P_SUMMARY                                    */
    INST_HK_PROGRESS,   /* P_PROGRESS                                   */
    INST_HK_STEPS,      /* P_STEPS                                      */
    INST_HK_FINISH,     /* P_FINISH                                     */
    INST_HK_TBT,        /* P_TBT                                        */
    INST_HK_SUMMARY,    /* P_UPGRADE: the confirmation, as the Summary's */
    INST_HK_CLASS,      /* P_CLASS                                      */
    INST_HK_BOOT,       /* P_BOOT                                       */
    INST_HK_CLASS,      /* P_BASIC                                      */
    INST_HK_CLASS       /* P_MFR                                        */
};

/* The Advanced dialog's kind, as it was opened for a tab. */
static int adv_help_kind(int page)
{
    (void)page;
    return INST_HK_ADV;
}

/* The Finish page's variant, from its two buttons as they are shown. */
static int finish_variant(HWND dlg)
{
    HWND now = GetDlgItem(dlg, IDC_F_NOW);

    if (now == NULL ||
        (GetWindowLongA(now, GWL_STYLE) & WS_VISIBLE) == 0) {
        return INST_FV_NONE;
    }
    return INST_FV_RESTART;
}

static HWND helpWnd;            /* the help window, while it is open    */
static int helpDone;            /* the run's end, held while it is open */
static int helpNested;          /* the readme's message box over it     */
static WPARAM helpDoneWp;

static int job_saved(void)
{
    int job;

    EnterCriticalSection(&textLock);
    job = fallbackJob;
    LeaveCriticalSection(&textLock);
    return job;
}

/* A saved completion is delivered by the sheet thread even if its queue
 * could not accept a post from the worker. */
static void job_poll(void)
{
    int job = job_saved();

    if (job != 0 && !helpDone) {
        SendMessageA(sheet, WM_APP_DONE, (WPARAM)job, 0);
    }
}

/* The topic's text into the help window, its lines as the edit control
 * wants them (CR LF) and its caption "Help: <title>". */
static void help_set(HWND dlg, int topic)
{
    const char *t = inst_help_text(topic);
    char cap[96];
    char *buf = (char *)malloc(strlen(t) * 2 + 1);
    char *o = buf;

    _snprintf(cap, sizeof(cap) - 1, "Help: %s", inst_help_title(topic));
    cap[sizeof(cap) - 1] = '\0';
    SetWindowTextA(dlg, cap);
    if (buf == NULL) {
        SetDlgItemTextA(dlg, IDC_H_TEXT, t);
        return;
    }
    for (; *t != '\0'; t++) {
        if (*t == '\n') {
            *o++ = '\r';
        }
        *o++ = *t;
    }
    *o = '\0';
    SetDlgItemTextA(dlg, IDC_H_TEXT, buf);
    free(buf);
}

static WIZ_DLGRET CALLBACK help_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        helpWnd = dlg;
        help_set(dlg, (int)lp);
        wiz_fit(dlg);
        SetFocus(GetDlgItem(dlg, IDCANCEL));
        return FALSE;
    case WM_HELP:
        /* F1 in the help window: it is the help, and nothing goes on to
         * its owner (record 26 section 5.10). */
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_H_README) {
            /* A message box of open_help's is a modal loop over this
             * one: the run's end that comes then is only held, and this
             * window closes once that box is closed (section 5.10). */
            helpNested = 1;
            open_help(dlg);
            helpNested = 0;
            if (helpDone) {
                EndDialog(dlg, IDCANCEL);
            }
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL || LOWORD(wp) == IDOK) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    default:
        break;
    }
    return FALSE;
}

/* Help pressed: the topic's window, owned by the window it was pressed
 * in; the readme where no topic is known. The run's end that came while
 * it was open is posted once now (section 5.10's lifecycle). */
static void help_show(HWND owner, int topic)
{
    if (topic < 0) {
        open_help(owner);
        return;
    }
    DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_HELP), owner, help_proc,
                    (LPARAM)topic);
    helpWnd = NULL;
    if (helpDone) {
        helpDone = 0;
        /* The timer still owns a completion saved by the worker. */
        if (job_saved() == 0 &&
            !PostMessageA(sheet, WM_APP_DONE, helpDoneWp, 0)) {
            job_save_completion((int)helpDoneWp);
        }
    }
}

/* A wizard page's variant of its topic: the Finish page's buttons, the
 * Progress page's system (its hardware wizard's name). */
static int page_help_variant(HWND dlg, int page)
{
    if (page == P_FINISH) {
        return finish_variant(dlg);
    }
    if (page == P_PROGRESS) {
        return is_9x() ? INST_PV_9X : INST_PV_NT;
    }
#ifndef RDCU_SCOPE_98UP
    if (page == P_COMP && inst_eng_w95_window()) {
        return INST_CV_95;
    }
    if (page == P_COMP && inst_eng_ntw_window()) {
        return INST_CV_NT;
    }
#endif
    return INST_FV_RESTART;
}

/* A wizard page's help: its Help button (PSN_HELP) and F1 (WM_HELP). */
static void page_help(HWND dlg, int page)
{
    help_show(GetParent(dlg), inst_help_topic(helpKind[page], uninstallMode,
                                              page_help_variant(dlg, page)));
}

/* F1 (WM_HELP) at a sheet: from its own controls (its buttons, its tabs),
 * or passed up by a page. Left to the sheet, it goes to WinHelp ("No Help
 * topic is associated with this item"); here the current page is told as
 * its Help button tells it. Nothing while the sheet is disabled under a
 * window of its own (a help window, a message box, a dialog), whose F1
 * comes to the sheet as their owner. */
static void sheet_help(HWND h)
{
    HWND pg = PropSheet_GetCurrentPageHwnd(h);
    PSHNOTIFY n;

    if (pg == NULL || !IsWindowEnabled(h)) {
        return;
    }
    memset(&n, 0, sizeof(n));
    n.hdr.hwndFrom = h;
    n.hdr.code = PSN_HELP;
    SendMessageA(pg, WM_NOTIFY, 0, (LPARAM)&n);
}

/* The Settings sheet's own messages: F1 on its buttons and tabs. */
static WNDPROC setSheetProc;

static LRESULT CALLBACK set_sheet_sub(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_HELP) {
        sheet_help(h);
        return TRUE;
    }
    return CallWindowProcA(setSheetProc, h, msg, wp, lp);
}

static int CALLBACK set_sheet_cb(HWND h, UINT msg, LPARAM lp)
{
    (void)lp;
    if (msg == PSCB_INITIALIZED) {
        setSheetProc = GET_PROC(h);
        SET_PROC(h, set_sheet_sub);
    }
    return 0;
}

static void open_devmgr(HWND owner)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    char cmd[64];

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    inst_copy(cmd, "control.exe sysdm.cpl,,1", sizeof(cmd));
    if (inst_sys_start("control.exe", "sysdm.cpl,,1", &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        MessageBoxA(owner, "Device Manager could not be opened. Open it "
                    "from Control Panel, System, Device Manager.",
                    "RDC USB Setup",
                    MB_OK | MB_ICONWARNING);
    }
}

/* ---- the welcome pages ----------------------------------------------------- */

static void found_fill(HWND dlg);
static void found_columns(HWND lv);
static int dlu_y(HWND dlg, int y);
static int text_h(HDC dc, const char *text, int w, int *wide);

/* A page whose controls were moved while it shows, drawn again whole.
 * SetWindowPos carries a control's old pixels to its new place, with a
 * sibling's where the two overlapped on the way, and leaves the moved
 * control valid, so those pixels stay until something else repaints it
 * (the Components page on 7 at 120 DPI, task 46.18). */
static void page_redraw(HWND dlg)
{
    if (IsWindowVisible(dlg)) {
        RedrawWindow(dlg, NULL, NULL, RDW_ERASE | RDW_INVALIDATE |
                     RDW_ALLCHILDREN);
    }
}

/* The install's Welcome page laid out from its texts (owner;
 * task 44.7): the paragraph, the system's line and the log's line each at
 * the height it takes, one under another, and the device table given the
 * room that leaves above the status box, so that it shows four rows at
 * least (the template's places are the longest paragraph's). The
 * uninstall's page has its own template and is left as it is. */
static void welcome_flow(HWND dlg)
{
    static const int ids[] = { IDC_TEXT, IDC_SYSTEM, IDC_LOG };
    HWND list = GetDlgItem(dlg, IDC_LIST);
    HWND status = GetDlgItem(dlg, IDC_STATUS);
    HFONT font = (HFONT)SendMessageA(dlg, WM_GETFONT, 0, 0);
    HFONT old;
    HDC dc;
    RECT r;
    POINT pt;
    char text[1200];
    int y;
    size_t i;

    if (list == NULL || status == NULL || GetDlgItem(dlg, IDC_U_AGREE) != NULL) {
        return;
    }
    dc = GetDC(dlg);
    if (dc == NULL) {
        return;
    }
    old = font != NULL ? (HFONT)SelectObject(dc, font) : NULL;
    GetWindowRect(GetDlgItem(dlg, IDC_TEXT), &r);
    pt.x = r.left;
    pt.y = r.top;
    ScreenToClient(dlg, &pt);
    y = pt.y;
    for (i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
        HWND c = GetDlgItem(dlg, ids[i]);
        int h;
        GetWindowRect(c, &r);
        GetWindowTextA(c, text, sizeof(text));
        h = text_h(dc, text, r.right - r.left, NULL);
        if (h < dlu_y(dlg, 8)) {
            h = dlu_y(dlg, 8);
        }
        SetWindowPos(c, NULL, pt.x, y, r.right - r.left, h, SWP_NOZORDER |
                     SWP_NOACTIVATE);
        y += h + dlu_y(dlg, i == 0 ? 4 : 2);
    }
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(dlg, dc);
    GetWindowRect(status, &r);
    {
        POINT st;
        st.x = r.left;
        st.y = r.top;
        ScreenToClient(dlg, &st);
        GetWindowRect(list, &r);
        SetWindowPos(list, NULL, pt.x, y, r.right - r.left,
                     st.y - dlu_y(dlg, 3) - y, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    page_redraw(dlg);
}

/* The log's line for its control (record 23 section 7.5.1): a static
 * text one line high cuts the end of a path too wide for it, the part
 * that says which file it is, so such a path is shown shortened in the
 * middle, by as many folders as it takes. 1 when the line fits. The
 * control is SS_NOPREFIX, so it draws an '&' as this measures it. */
static int log_line_fit(HWND c, const char *path, char *line, size_t cap)
{
    char mid[WIZ_PATH];
    HFONT font = (HFONT)SendMessageA(c, WM_GETFONT, 0, 0);
    HFONT old;
    HDC dc = GetDC(c);
    RECT r;
    int wide = 0;
    int drop;

    _snprintf(line, cap - 1, "Log file: %s", path);
    line[cap - 1] = '\0';
    if (dc == NULL) {
        return 0;
    }
    old = font != NULL ? (HFONT)SelectObject(dc, font) : NULL;
    GetClientRect(c, &r);
    for (drop = 1; ; drop++) {
        text_h(dc, line, 0, &wide);
        if (wide <= r.right ||
            !wiz_lay_path_mid(path, drop, mid, (int)sizeof(mid))) {
            break;
        }
        _snprintf(line, cap - 1, "Log file: %s", mid);
        line[cap - 1] = '\0';
    }
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(c, dc);
    return wide <= r.right;
}

static void welcome_texts(HWND dlg)
{
    char title[128];
    char sys[256];
    char logLine[WIZ_PATH + 16];
    /* The connection manager alone: on 8 and 8.1 the install's texts; on a
     * machine with it alone registered the uninstall's (record 26 draft
     * 8). */
    int cm =
#ifndef RDCU_SCOPE_98UP
             inst_eng_w95_window() ? 0 :
#endif
             uninstallMode ? inst_eng_cm_only_machine() :
             (is_cm_only_system() && tbHave);

    _snprintf(title, sizeof(title) - 1, "%s %s",
              uninstallMode ? inst_page_text(cm ? INST_PT_UN_TITLE_CM :
                                             INST_PT_UN_TITLE)
                            : cm ? "RDC USB Thunderbolt / USB4 connection "
                                   "manager"
                                 : "RDC USB 3 drivers",
              uninstallMode ? "" : XHCI_VER_STR);
    title[sizeof(title) - 1] = '\0';
    SetDlgItemTextA(dlg, IDC_TITLE, title);
    SetDlgItemTextA(dlg, IDC_TEXT, inst_page_text(uninstallMode ?
                                                  (cm ? INST_PT_UN_WARN_CM :
                                                   INST_PT_UN_WARN) :
                                                  cm ? INST_PT_WELCOME_CM :
                                                  is_cm_only_system() ?
                                                  INST_PT_WELCOME_TOOLS :
                                                  INST_PT_WELCOME));
    if (uninstallMode) {
        SetDlgItemTextA(dlg, IDC_U_AGREE, inst_page_text(cm ?
                                                         INST_PT_UN_AGREE_CM :
                                                         INST_PT_UN_AGREE));
    }
    SetDlgItemTextA(dlg, IDC_SYSTEM, system_name(sys, sizeof(sys)));
    if (inst_eng_log_path()[0] != '\0') {
        log_line_fit(GetDlgItem(dlg, IDC_LOG), inst_eng_log_path(), logLine,
                     sizeof(logLine));
    } else {
        inst_copy(logLine, inst_eng_log_tried() ? "Log file: none" :
                  "Log file: (not opened yet)", sizeof(logLine));
    }
    SetDlgItemTextA(dlg, IDC_LOG, logLine);
    welcome_flow(dlg);
}

/* Welcome's Next greyed: the reading, or the plan it made before any
 * page, refused the run. A plan the Components page's boxes made and that
 * was refused for them leaves Next: that page says so again at its Next,
 * where the box is changed (record 26 section 5). */
static int welcome_refused(void)
{
    return !bootOffers && !inst_boot_pending_allowed(readCode, planFirst);
}

static const char *welcome_reason(const char *why, const char *primary,
                                  const char *secondary)
{
    if (why != NULL && why[0] != '\0') {
        return why;
    }
    if (primary != NULL && primary[0] != '\0') {
        return primary;
    }
    if (secondary != NULL && secondary[0] != '\0') {
        return secondary;
    }
    return "Setup cannot continue with this choice; see the log for details.";
}

static void welcome_state(HWND dlg)
{
    welcome_texts(dlg);
    if (refusal != NULL) {
        set_edit(dlg, IDC_STATUS, refusal);
        buttons(0);
        return;
    }
    if (read_in_progress()) {
        SetDlgItemTextA(dlg, IDC_STATUS, inst_page_text(INST_PT_WAIT));
        buttons(0);
        return;
    }
    if (welcome_refused()) {
        const char *why = readCode >= 0 ? NULL : inst_eng_plan_refusal();
        const TEXTBUF *primary = readCode >= 0 ? &readText : &planText;
        const TEXTBUF *secondary = readCode >= 0 ? &planText : &readText;

        ShowWindow(GetDlgItem(dlg, IDC_LIST), SW_HIDE);
        EnterCriticalSection(&textLock);
        set_edit(dlg, IDC_STATUS,
                 welcome_reason(why != NULL ? why : inst_eng_refusal_text(),
                                primary->Buf, secondary->Buf));
        LeaveCriticalSection(&textLock);
        buttons(0);
        return;
    }
    EnterCriticalSection(&textLock);
    set_edit(dlg, IDC_STATUS, readText.Buf != NULL ? readText.Buf : "");
    LeaveCriticalSection(&textLock);
    if (!uninstallMode) {
        /* A refusal the user can clear belongs on Components. */
        int list = readDone && readCode < 0 && planFirst < 0;
#ifndef RDCU_SCOPE_98UP
        if (inst_eng_w95_window()) {
            list = 0;
        }
        if (inst_eng_ntw_window()) {
            list = 0;
        }
#endif
        ShowWindow(GetDlgItem(dlg, IDC_LIST), list ? SW_SHOW : SW_HIDE);
        if (list) {
            found_fill(dlg);
            EnterCriticalSection(&textLock);
            if ((planCode < 0 ||
                 (planCode == INST_EXIT_REFUSED &&
                  inst_eng_plan_refusal() == inst_cm_boot_refuse_text())) &&
                planText.Buf != NULL && planText.Buf[0] != '\0') {
                set_edit(dlg, IDC_STATUS, planText.Buf);
            }
            LeaveCriticalSection(&textLock);
        }
    }
    if (planFirst >= 0) {
        EnterCriticalSection(&textLock);
        set_edit(dlg, IDC_STATUS, planText.Buf != NULL ? planText.Buf : "");
        LeaveCriticalSection(&textLock);
    }
    if (uninstallMode) {
        buttons(IsDlgButtonChecked(dlg, IDC_U_AGREE) == BST_CHECKED ?
                PSWIZB_NEXT : 0);
    } else {
        buttons(PSWIZB_NEXT);
    }
}

/* ---- what was found, on the Welcome page --------------------------------- */

static void found_fill(HWND dlg)
{
    HWND lv = GetDlgItem(dlg, IDC_LIST);
    LVITEMA it;
    INST_FOUND f;
    int i;
    int n = 0;

    if (lv == NULL) {
        return;
    }
    if (ListView_GetItemCount(lv) == 0 &&
        Header_GetItemCount(ListView_GetHeader(lv)) == 0) {
        found_columns(lv);
    }
    ListView_DeleteAllItems(lv);
    for (i = 0; inst_eng_found(i, &f); i++) {
        memset(&it, 0, sizeof(it));
        it.mask = LVIF_TEXT;
        it.iItem = n;
        it.pszText = (char *)f.Desc;
        ListView_InsertItem(lv, &it);
        ListView_SetItemText(lv, n, 1, f.Now);
        ListView_SetItemText(lv, n, 2, (char *)f.Action);
        n++;
    }
    if (n == 0) {
        memset(&it, 0, sizeof(it));
        it.mask = LVIF_TEXT;
        it.pszText = (char *)inst_stk_found_none_text(xhciKeeps);
        ListView_InsertItem(lv, &it);
        ListView_SetItemText(lv, 0, 2, "drivers stored for later");
    }
}

/* The device table's three columns across the table's own width, so no
 * horizontal bar takes a row's room (task 44.7): the device's name the
 * widest, the action the rest. */
static void found_columns(HWND lv)
{
    LVCOLUMNA c;
    RECT r;
    int w;

    GetClientRect(lv, &r);
    w = r.right - GetSystemMetrics(SM_CXVSCROLL);
    if (w < 300) {
        w = 300;
    }
    memset(&c, 0, sizeof(c));
    c.mask = LVCF_TEXT | LVCF_WIDTH;
    c.cx = w * 44 / 100;
    c.pszText = "Device";
    ListView_InsertColumn(lv, 0, &c);
    c.cx = w * 24 / 100;
    c.pszText = "Current driver";
    ListView_InsertColumn(lv, 1, &c);
    c.cx = w - w * 44 / 100 - w * 24 / 100;
    c.pszText = "Action";
    ListView_InsertColumn(lv, 2, &c);
}

/* The plan made again for the choices as they stand (record 26 section
 * 3.3): on the window's own thread, no job running. */
static void replan(void)
{
    if (busy) {
        return;
    }
    inst_eng_usb_choose(usbChoice);
    if (ehciHere) {
        inst_eng_ehci_choice(ehciChoice);
    }
    inst_eng_take_choose(takeChoiceW);
    inst_eng_tb_choose(tbChoice);
    if (netOpen) {
        inst_eng_net_choose(netChoice);
    }
    inst_eng_pfw_choose(pfwChoice);
    storShown = inst_eng_stor_state(&storOffered, &storChoice, storNote,
                                    sizeof(storNote));
    inst_eng_stor_comp_note(storShort, sizeof(storShort));
    inst_eng_left_choose(leftChoice);
    EnterCriticalSection(&textLock);
    tb_clear(&planText);
    sink = &planText;
    LeaveCriticalSection(&textLock);
    planCode = inst_eng_plan();
    rowCount = inst_eng_rows(rows, INST_MAX_VALUES);
    /* The store trap read again with the components as they stand: the
     * Thunderbolt box ticked may find one (record 23 section 5.7). */
    restageHere = inst_eng_restage_state();
    if (pageWnd[P_COMP] != NULL) {
        EnableWindow(GetDlgItem(pageWnd[P_COMP], IDC_C_RESTAGE), restageHere);
        if (!restageHere) {
            CheckDlgButton(pageWnd[P_COMP], IDC_C_RESTAGE, BST_UNCHECKED);
        }
    }
}

/* ---- the Components page (record 26 section 5.3) ------------------------- */

/* ---- the Thunderbolt and USB4 page's boxes (record 26 section 5.3.5) --- */

/* XHCIPFW on the page that exists only while the Thunderbolt choice is on
 * (task 45.60): open by its system and the package alone. */
static void tbt_sync(HWND dlg)
{
    if (!pfwShown) {
        CheckDlgButton(dlg, IDC_C_PFW, BST_UNCHECKED);
    }
    EnableWindow(GetDlgItem(dlg, IDC_C_PFW), pfwShown);
}

static void comp_layout(HWND dlg);
static int set_usb_rows(void);
static int comp_owed(void);

/* The USB drivers' box (record 26 section 5.3). Since draft 70 (task 46.22;
 * the owner) it locks nothing: the Thunderbolt
 * box is the user's on every system whatever this box does, and with both
 * unticked the run installs the xHCI98 tools alone (until then, unticked,
 * it ticked and disabled the Thunderbolt box but over Intel's Thunderbolt
 * driver, draft 8). A package without the Thunderbolt support keeps that
 * box greyed, and Stor98's, its child, follows it (owner). */
static void comp_usb_state(HWND dlg)
{
    int usb = IsDlgButtonChecked(dlg, IDC_C_DRIVERS) == BST_CHECKED;

    /* The takeover box, the same child (record 26 section 5.3.10). */
    CheckDlgButton(dlg, IDC_C_TAKE, (takeHere && usb && takeOwn) ?
                   BST_CHECKED : BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg, IDC_C_TAKE), takeHere && usb);
    EnableWindow(GetDlgItem(dlg, IDC_C_TAKE_T), takeHere && usb);

    EnableWindow(GetDlgItem(dlg, IDC_C_TB), tbHave && !inst_eng_tb_forced());
    /* The sentence by both boxes: with both unticked, the tools alone. */
    SetDlgItemTextA(dlg, IDC_C_DRIVERS_T, inst_page_text(inst_drivers_line(
                    usbNotHere, usb, tbHave && IsDlgButtonChecked(dlg,
                    IDC_C_TB) == BST_CHECKED,
                    xhciKeeps && !(takeHere && IsDlgButtonChecked(dlg,
                    IDC_C_TAKE) == BST_CHECKED))));
    /* Settings... opens the USB tab alone (record 26 section 5.4.2):
     * greyed where it has nothing to show. The rows are the last plan's;
     * one made with the USB drivers out of the run has none, so where
     * that plan left them out, or a change of the boxes is still owed to
     * the plan (Back keeps it, comp_keep), the box ticked leaves the
     * button open and the press, which makes the plan again, says so if
     * the tab is still empty. */
    EnableWindow(GetDlgItem(dlg, IDC_C_SETTINGS),
                 usb && (set_usb_rows() || !usbChoice || comp_owed()));
    /* Its sentence's words changed with the box: the page stacked
     * again (record 26 section 5.3.4). */
    comp_layout(dlg);
}

static int dlu_y(HWND dlg, int y);
static int text_h(HDC dc, const char *text, int w, int *wide);

/* A read-only edit box's height for a number of lines of its font: the
 * lines, its frame (the control's window less its client height) and
 * 2 dialog units for the edit control's own margins (record 26 section
 * 5.4: the Settings note). */
static int box_lines_h(HWND dlg, int id, int lines)
{
    HWND box = GetDlgItem(dlg, id);
    HFONT f = (HFONT)SendMessageA(box, WM_GETFONT, 0, 0);
    HDC dc = GetDC(box);
    HFONT old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    TEXTMETRICA tm;
    RECT win;
    RECT cli;

    GetTextMetricsA(dc, &tm);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(box, dc);
    GetWindowRect(box, &win);
    GetClientRect(box, &cli);
    return lines * tm.tmHeight + (win.bottom - win.top) - cli.bottom +
           dlu_y(dlg, 2);
}

/* Their height in pixels at the storage control's width and font. */
static int comp_stor_h(HWND dlg)
{
    HWND box = GetDlgItem(dlg, IDC_C_STOR_T);
    HFONT f = (HFONT)SendMessageA(box, WM_GETFONT, 0, 0);
    HDC dc = GetDC(box);
    HFONT old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    RECT cli;
    int h;

    GetClientRect(box, &cli);
    h = text_h(dc, storShort, cli.right, NULL);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(box, dc);
    return h;
}

/* The page's rows in order (record 26 section 5.3.4, task 45.28): each a
 * box and its sentence (0 for none). */
static const int compRows[][2] = {
    { IDC_C_DRIVERS, IDC_C_DRIVERS_T },
    { IDC_C_TAKE, IDC_C_TAKE_T }, { IDC_C_EHCI, IDC_C_EHCI_T },
    { IDC_C_STOR, IDC_C_STOR_T }, { IDC_C_TB, IDC_C_TB_T },
    { IDC_C_TRAY, 0 }, { IDC_C_FAST, 0 }, { IDC_C_RESTAGE, 0 },
    { IDC_C_LEFT, 0 }, { IDC_BOOT_CONVERT, 0 }, { IDC_BOOT_DISK, 0 }
};

/* The Thunderbolt and USB4 page's rows (record 26 section 5.3.5), stacked
 * by the same routine. */
static const int tbtRows[][2] = {
    { IDC_C_PFW, 0 },
    { IDC_T_APPR_H, 0 }, { IDC_T_APPR1, IDC_T_APPR1_T },
    { IDC_T_APPR0, IDC_T_APPR0_T }, { IDC_T_APPR_NOTE, 0 },
    { IDC_T_NET, IDC_T_NET_T }
};

/* The approval's row in rows[] (XhciCmApprove, record 26 section 5.3.5),
 * -1 when the plan has none. */
static int tbt_approve_row(void)
{
    int v = inst_value_find("RdcUsbCmApprove");
    int i;

    for (i = 0; v >= 0 && i < rowCount; i++) {
        if (rows[i].Value == v) {
            return i;
        }
    }
    return -1;
}

/* 1 when the Thunderbolt and USB4 page shows control id. */
static int tbt_shown(int id)
{
    switch (id) {
    case IDC_C_PFW:
        return pfwShown;
    case IDC_T_APPR_H:
    case IDC_T_APPR1:
    case IDC_T_APPR1_T:
    case IDC_T_APPR0:
    case IDC_T_APPR0_T:
        return tbt_approve_row() >= 0;
    case IDC_T_APPR_NOTE:
        /* No room taken when it says nothing (the networking row below
         * needs it). */
        return tbt_approve_row() >= 0 && !tbtNoteEmpty;
    case IDC_T_NET:
    case IDC_T_NET_T:
        return INST_TBNET_WIRED && netShown;
    default:
        return 1;
    }
}
static int compGap;             /* the gap of the last layout, dialog units */

/* Dialog units to pixels, vertically. */
static int comp_du(HWND dlg, int du)
{
    RECT r;

    r.left = 0;
    r.top = 0;
    r.right = 0;
    r.bottom = du;
    MapDialogRect(dlg, &r);
    return r.bottom;
}

/* 1 when the page shows control id, by the page's state (comp_fill sets it
 * before the layout). */
static int comp_shown(int id)
{
    switch (id) {
    case IDC_BOOT_CONVERT:
    case IDC_BOOT_DISK:
        return bootOnComp;
    case IDC_C_DRIVERS_T:
        return !storShown;
    case IDC_C_STOR:
        return storShown == INST_STOR_BOX;
    case IDC_C_STOR_T:
        return storShown;
    case IDC_C_EHCI:
    case IDC_C_EHCI_T:
        return ehciHere;
    case IDC_C_PFW:
        return pfwShown;
    case IDC_C_TRAY:
    case IDC_C_FAST:
        return trayHere;
    case IDC_C_RESTAGE:
        return restageSys;
    case IDC_C_LEFT:
        return leftHere;
    case IDC_C_TAKE:
    case IDC_C_TAKE_T:
        return takeHere;
    default:
        return 1;
    }
}

/* A sentence's height in pixels: its words at its control's width and
 * font, one line at least. */
static int comp_text_h(HWND dlg, int id)
{
    HWND c = GetDlgItem(dlg, id);
    HFONT f = (HFONT)SendMessageA(c, WM_GETFONT, 0, 0);
    HDC dc = GetDC(c);
    HFONT old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    char text[1200];
    RECT cli;
    int h;
    int one;

    GetClientRect(c, &cli);
    GetWindowTextA(c, text, sizeof(text));
    h = text[0] != '\0' ? text_h(dc, text, cli.right, NULL) : 0;
    one = text_h(dc, "Xg", cli.right, NULL);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(c, dc);
    return h < one ? one : h;
}

/* Rows stacked from y0 with gap dialog units between them; placed when
 * place. The pixel row under the last. */
static int boot_row_height(HWND dlg, int id)
{
    HWND control = GetDlgItem(dlg, id);
    RECT r;
    HDC dc;
    HFONT font, old;
    char text[128];
    int height;

    GetClientRect(control, &r);
    dc = GetDC(control);
    font = (HFONT)SendMessageA(control, WM_GETFONT, 0, 0);
    old = font ? (HFONT)SelectObject(dc, font) : NULL;
    GetWindowTextA(control, text, sizeof(text));
    height = text_h(dc, text, r.right - GetSystemMetrics(SM_CXMENUCHECK) - 4, NULL);
    if (old) SelectObject(dc, old);
    ReleaseDC(control, dc);
    return height > comp_du(dlg, 10) ? height : comp_du(dlg, 10);
}

static int rows_stack(HWND dlg, const int (*tab)[2], size_t n,
                      int (*shown)(int), int y0, int gap, int place)
{
    int y = y0;
    int under = comp_du(dlg, 1);
    int g = comp_du(dlg, gap);
    int first = 1;
    size_t i;

    for (i = 0; i < n; i++) {
        RECT r;
        POINT pt;
        int boxShown = shown(tab[i][0]);
        int textShown = tab[i][1] != 0 && shown(tab[i][1]);
        if (!boxShown && !textShown) {
            continue;
        }
        if (!first) {
            y += g;
        }
        first = 0;
        if (boxShown) {
            HWND box = GetDlgItem(dlg, tab[i][0]);
            GetWindowRect(box, &r);
            pt.x = r.left;
            pt.y = r.top;
            ScreenToClient(dlg, &pt);
            if (place) {
                SetWindowPos(box, NULL, pt.x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
            }
            if (tab[i][0] == IDC_BOOT_CONVERT || tab[i][0] == IDC_BOOT_DISK) {
                int h = boot_row_height(dlg, tab[i][0]);
                if (place) SetWindowPos(box, NULL, pt.x, y, r.right - r.left, h, SWP_NOZORDER);
                y += h;
            } else {
                y += r.bottom - r.top;
            }
        }
        if (textShown) {
            HWND t = GetDlgItem(dlg, tab[i][1]);
            int th = comp_text_h(dlg, tab[i][1]);
            if (boxShown) {
                y += under;
            }
            GetWindowRect(t, &r);
            pt.x = r.left;
            pt.y = r.top;
            ScreenToClient(dlg, &pt);
            if (place) {
                SetWindowPos(t, NULL, pt.x, y, r.right - r.left, th,
                             SWP_NOZORDER);
            }
            y += th;
        }
    }
    return y;
}

/* The Components page's rows from its top (record 26 section 5.3.4). */
static void boot_keep(HWND dlg)
{
    CheckDlgButton(dlg, IDC_BOOT_CONVERT, opts->Boot.Operation == INST_BOOT_CONVERT ?
                  BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_BOOT_DISK, opts->Boot.Operation == INST_BOOT_DISK ?
                  BST_CHECKED : BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg, IDC_BOOT_CONVERT), (bootOffers & 1) != 0);
    EnableWindow(GetDlgItem(dlg, IDC_BOOT_DISK), (bootOffers & 2) != 0);
}

static void boot_clear(void)
{
    if (opts->Boot.Operation >= INST_BOOT_CONVERT) {
        memset(&opts->Boot, 0, sizeof(opts->Boot));
        bootCleared = 1;
    }
}

static int comp_stack(HWND dlg, int gap, int place)
{
    return rows_stack(dlg, compRows, sizeof(compRows) / sizeof(compRows[0]),
                      comp_shown, comp_du(dlg, 2), gap, place);
}

/* Record 26 section 5.3.4 (task 45.28): the page evenly spaced - each
 * shown row's sentence at the height its words take, the rows stacked
 * from the top with one gap (4 dialog units, else 3, 2 or 1, the largest
 * the page holds above its buttons), a hidden row taking no room; the
 * buttons and the folder's line at the page's foot, 2 units from its
 * bottom as the first row is from its top. Run once every row's words and
 * state are set, and again whenever they change: it places every control
 * from the page's edges, so it is the same however often. */
static void comp_layout(HWND dlg)
{
    static const int gaps[] = { 4, 3, 2, 1 };
    static const int feet[] = { IDC_C_SETTINGS, IDC_C_FOLDER, IDC_C_DIRLINE };
    RECT b;
    RECT cli;
    POINT pt;
    size_t i;
    int foot;
    int gap = 1;
    int wasBootOnComp = bootOnComp;

    GetClientRect(dlg, &cli);
    GetWindowRect(GetDlgItem(dlg, IDC_C_SETTINGS), &b);
    foot = cli.bottom - comp_du(dlg, 2) - (b.bottom - b.top);
    for (i = 0; i < sizeof(feet) / sizeof(feet[0]); i++) {
        HWND f = GetDlgItem(dlg, feet[i]);
        GetWindowRect(f, &b);
        pt.x = b.left;
        pt.y = b.top;
        ScreenToClient(dlg, &pt);
        /* The folder's line 2 units under the buttons' top, centred on
         * them as the template has it. */
        SetWindowPos(f, NULL, pt.x, foot + (feet[i] == IDC_C_DIRLINE ?
                                            comp_du(dlg, 2) : 0), 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER);
    }
    bootOnComp = bootOffers != 0;
    if (bootOnComp && !wiz_lay_boot_fits(comp_stack(dlg, 4, 0), comp_du(dlg, 4), foot))
        bootOnComp = 0;
    if (!bootOffers || (!bootOnComp && wasBootOnComp && !bootGate)) boot_clear();
    boot_keep(dlg);
    for (i = 0; i < sizeof(gaps) / sizeof(gaps[0]); i++) {
        if (wiz_lay_boot_fits(comp_stack(dlg, gaps[i], 0), comp_du(dlg, gaps[i]), foot)) {
            gap = gaps[i];
            break;
        }
    }
    for (i = 0; i < sizeof(compRows) / sizeof(compRows[0]); i++) {
        ShowWindow(GetDlgItem(dlg, compRows[i][0]),
                   comp_shown(compRows[i][0]) ? SW_SHOW : SW_HIDE);
        if (compRows[i][1] != 0) {
            ShowWindow(GetDlgItem(dlg, compRows[i][1]),
                       comp_shown(compRows[i][1]) ? SW_SHOW : SW_HIDE);
        }
    }
    (void)comp_stack(dlg, gap, 1);
    compGap = gap;
    page_redraw(dlg);
}

static int boot_shown(int id)
{
    return id == IDC_BOOT_GATE || bootGate;
}

static void boot_fill(HWND dlg)
{
    static const int bootRows[][2] = {
        { IDC_BOOT_GATE, 0 }, { IDC_BOOT_CONVERT, 0 }, { IDC_BOOT_DISK, 0 }
    };
    HWND note = GetDlgItem(dlg, IDC_BOOT_NOTE);
    RECT r;
    int y;

    CheckDlgButton(dlg, IDC_BOOT_GATE, bootGate ? BST_CHECKED : BST_UNCHECKED);
    if (!bootGate && (GetFocus() == GetDlgItem(dlg, IDC_BOOT_CONVERT) ||
                      GetFocus() == GetDlgItem(dlg, IDC_BOOT_DISK)))
        SetFocus(GetDlgItem(dlg, IDC_BOOT_GATE));
    boot_keep(dlg);
    ShowWindow(GetDlgItem(dlg, IDC_BOOT_CONVERT), bootGate ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(dlg, IDC_BOOT_DISK), bootGate ? SW_SHOW : SW_HIDE);
    SetWindowTextA(note, bootCleared ?
        "The boot choice and its target were cleared when the choices were hidden." :
        "Choose one operation, or continue with ordinary Setup.");
    ShowWindow(note, (bootGate || bootCleared) ? SW_SHOW : SW_HIDE);
    y = rows_stack(dlg, bootRows, 3, boot_shown, comp_du(dlg, 2), 4, 1);
    GetWindowRect(note, &r);
    SetWindowPos(note, NULL, 0, 0, r.right - r.left,
                 comp_text_h(dlg, IDC_BOOT_NOTE), SWP_NOMOVE | SWP_NOZORDER);
    {
        POINT pt;
        pt.x = r.left;
        pt.y = r.top;
        ScreenToClient(dlg, &pt);
        SetWindowPos(note, NULL, pt.x, y + comp_du(dlg, 4), 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER);
    }
}

typedef struct {
    unsigned Folders;
    unsigned Floppies;
    int Full;
} BOOT_DETAILS;

static int boot_combo_value(HWND dlg, int id)
{
    LRESULT row = SendDlgItemMessageA(dlg, id, CB_GETCURSEL, 0, 0);
    return row == CB_ERR ? 0 : (int)SendDlgItemMessageA(dlg, id, CB_GETITEMDATA, row, 0);
}

static void boot_combo_add(HWND dlg, int id, const char *label, int value, int selected)
{
    LRESULT row = SendDlgItemMessageA(dlg, id, CB_ADDSTRING, 0, (LPARAM)label);
    if (row < 0) return;
    SendDlgItemMessageA(dlg, id, CB_SETITEMDATA, row, value);
    if (value == selected) SendDlgItemMessageA(dlg, id, CB_SETCURSEL, row, 0);
}

static void boot_detail_media(HWND dlg, const BOOT_DETAILS *options, int selected)
{
    int target = boot_combo_value(dlg, IDC_BOOT_SYSTEM);
    unsigned bit = target ? 1u << (target - 1) : 0;
    int cd = options->Full && target >= 5 && target <= 7;

    SendDlgItemMessageA(dlg, IDC_BOOT_MEDIUM, CB_RESETCONTENT, 0, 0);
    if (options->Floppies & bit)
        boot_combo_add(dlg, IDC_BOOT_MEDIUM, "1.44 MB floppy", INST_BOOT_FLOPPY, selected);
    if (options->Folders & bit)
        boot_combo_add(dlg, IDC_BOOT_MEDIUM, "Empty folder on a stick", INST_BOOT_FOLDER, selected);
    ShowWindow(GetDlgItem(dlg, IDC_BOOT_CD_LABEL), cd ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(dlg, IDC_BOOT_CD_NOTE), cd ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(dlg, IDC_BOOT_CD), cd ? SW_SHOW : SW_HIDE);
    if (!cd) SetDlgItemTextA(dlg, IDC_BOOT_CD, "");
}

static WIZ_DLGRET CALLBACK boot_details(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    static const char *const systems[INST_BOOT_SYSTEMS] = {
        "Windows NT 3.1 (EHCI)", "Windows NT 3.5 (EHCI)",
        "Windows NT 3.51 (EHCI)", "Windows NT 4.0 (EHCI)",
        "Windows 2000", "Windows XP (x86)", "Windows Server 2003 (x86)",
        "Windows XP x64", "Windows Server 2003 x64",
        "Windows NT 3.1 (xHCI)", "Windows NT 3.5 (xHCI)",
        "Windows NT 3.51 (xHCI)", "Windows NT 4.0 (xHCI)"
    };
    INST_BOOT *b = &opts->Boot;
    int disk = b->Operation == INST_BOOT_DISK;
    const BOOT_DETAILS *options;
    int i;

    if (msg == WM_INITDIALOG) {
        int current = b->System ? b->System : inst_eng_boot_default();
        options = (const BOOT_DETAILS *)lp;
        SET_PAGE(dlg, (size_t)options);
        for (i = IDC_BOOT_SYSTEM_LABEL; i <= IDC_BOOT_CD_NOTE; i++)
            ShowWindow(GetDlgItem(dlg, i), disk ? SW_SHOW : SW_HIDE);
        for (i = IDC_BOOT_SYSTEM; i <= IDC_BOOT_CD; i++)
            ShowWindow(GetDlgItem(dlg, i), disk ? SW_SHOW : SW_HIDE);
        ShowWindow(GetDlgItem(dlg, IDC_BOOT_CTL_LABEL), disk ? SW_HIDE : SW_SHOW);
        ShowWindow(GetDlgItem(dlg, IDC_BOOT_CONTROLLER), disk ? SW_HIDE : SW_SHOW);
        SendDlgItemMessageA(dlg, IDC_BOOT_CONTROLLER, EM_LIMITTEXT, sizeof(b->Controller) - 1, 0);
        SendDlgItemMessageA(dlg, IDC_BOOT_DEST, EM_LIMITTEXT, sizeof(b->Destination) - 1, 0);
        SendDlgItemMessageA(dlg, IDC_BOOT_CD, EM_LIMITTEXT, sizeof(b->Cd) - 1, 0);
        SetDlgItemTextA(dlg, IDC_BOOT_CONTROLLER, b->Controller);
        SetDlgItemTextA(dlg, IDC_BOOT_DEST, b->Destination);
        SetDlgItemTextA(dlg, IDC_BOOT_CD, b->Cd);
        if (disk) {
            for (i = 0; i < INST_BOOT_SYSTEMS; i++) {
                if (inst_boot_system_allowed(i + 1) &&
                    ((options->Folders | options->Floppies) & (1u << i)))
                    boot_combo_add(dlg, IDC_BOOT_SYSTEM, systems[i], i + 1, current);
            }
            boot_detail_media(dlg, options, b->Medium);
        }
        return TRUE;
    }
    if (msg != WM_COMMAND) return FALSE;
    if (disk && LOWORD(wp) == IDC_BOOT_SYSTEM && HIWORD(wp) == CBN_SELCHANGE) {
        options = (const BOOT_DETAILS *)GET_USER(dlg);
        boot_detail_media(dlg, options, boot_combo_value(dlg, IDC_BOOT_MEDIUM));
        return TRUE;
    }
    if (LOWORD(wp) == IDCANCEL) {
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    if (LOWORD(wp) == IDOK) {
        INST_BOOT next = *b;
        const char *why = NULL;

        if (disk) {
            next.System = boot_combo_value(dlg, IDC_BOOT_SYSTEM);
            next.Medium = boot_combo_value(dlg, IDC_BOOT_MEDIUM);
            GetDlgItemTextA(dlg, IDC_BOOT_DEST, next.Destination, sizeof(next.Destination));
            GetDlgItemTextA(dlg, IDC_BOOT_CD, next.Cd, sizeof(next.Cd));
            why = inst_boot_inputs(&next);
            if (next.Cd[0] && (next.System < 5 || next.System > 7))
                why = "Full x86 media require Windows 2000, XP or Server 2003 x86.";
        } else {
            GetDlgItemTextA(dlg, IDC_BOOT_CONTROLLER, next.Controller, sizeof(next.Controller));
            if (next.Controller[0] && !inst_boot_controller(next.Controller))
                why = "Enter the PCI controller as bb:dd.f or dddd:bb:dd.f, or leave it blank.";
        }
        if (why) MessageBoxA(dlg, why, "Boot from USB", MB_OK | MB_ICONWARNING);
        else {
            *b = next;
            EndDialog(dlg, IDOK);
        }
        return TRUE;
    }
    return FALSE;
}

static int boot_open_details(HWND dlg, const BOOT_DETAILS *options)
{
    return DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_BOOT_DETAILS), dlg,
                           boot_details, (LPARAM)options) == IDOK;
}

static void boot_select_with(HWND dlg, int id,
                             int (*details)(HWND, const BOOT_DETAILS *),
                             const BOOT_DETAILS *options)
{
    INST_BOOT previous = opts->Boot;
    memset(&opts->Boot, 0, sizeof(opts->Boot));
    if (IsDlgButtonChecked(dlg, id) == BST_CHECKED) {
        opts->Boot.Operation = id == IDC_BOOT_CONVERT ? INST_BOOT_CONVERT : INST_BOOT_DISK;
        if (!details(dlg, options)) opts->Boot = previous;
        else bootCleared = 0;
    }
    boot_keep(dlg);
    if (GET_PAGE(dlg) == P_BOOT) boot_fill(dlg);
}

static void boot_select(HWND dlg, int id)
{
    BOOT_DETAILS options = {0};

    if (id == IDC_BOOT_DISK && IsDlgButtonChecked(dlg, id) == BST_CHECKED) {
        options.Folders = inst_eng_boot_targets(INST_BOOT_FOLDER);
        options.Floppies = inst_eng_boot_targets(INST_BOOT_FLOPPY);
        options.Full = inst_btm_full_available();
    }
    boot_select_with(dlg, id, boot_open_details, &options);
}

/* The folder chosen, as the page's one line. */
static void comp_dirline(HWND dlg)
{
    char text[WIZ_PATH + 32];

    _snprintf(text, sizeof(text) - 1, "Install folder: %s", dirChoice);
    text[sizeof(text) - 1] = '\0';
    SetDlgItemTextA(dlg, IDC_C_DIRLINE, text);
}

#ifndef RDCU_SCOPE_98UP
/* The boxes one under the other, without a gap for one not offered. */
static int ntwSlot[NTW_CHOICES];

static void ntw_comp_fill(HWND dlg)
{
    int slot = 0;
    NTW_CHOICES_STATE c;
    HWND child;
    int i;

    inst_eng_ntw_choices(&c);
    for (child = GetWindow(dlg, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        ShowWindow(child, SW_HIDE);
    }
    for (i = 0; i < NTW_CHOICES; i++) {
        int id = IDC_NTW_FIRST + slot;
        const char *label = i < NTI_TYPES ? inst_nt_type_name(i) :
                            i == NTW_C_TB ? inst_page_text(INST_PT_TB) :
                            i == NTW_C_NET ? "Thunderbolt networking" :
                            i >= NTW_C_SETS ? inst_set_box(i - NTW_C_SETS) :
                            "USB audio and MIDI";

        ntwSlot[i] = c.Offered[i] ? id : 0;
        if (c.Offered[i]) {
            SetDlgItemTextA(dlg, id, label);
            CheckDlgButton(dlg, id, c.On[i] ? BST_CHECKED : BST_UNCHECKED);
            ShowWindow(GetDlgItem(dlg, id), SW_SHOW);
            slot++;
        }
    }
}

static void ntw_comp_take(HWND dlg)
{
    NTW_CHOICES_STATE c;
    int selected[NTW_CHOICES];
    int edit = 0;
    int i;

    inst_eng_ntw_choices(&c);
    for (i = 0; i < NTW_CHOICES; i++) {
        selected[i] = ntwSlot[i] != 0 ?
                      IsDlgButtonChecked(dlg, ntwSlot[i]) == BST_CHECKED :
                      c.On[i];
    }
    for (i = 0; i < NTW_CHOICES; i++) {
        edit |= c.Offered[i] && selected[i] != c.On[i];
    }
    if (edit || planCode >= 0) {
        TEXTBUF *prev = sink;

        tb_clear(&planText);
        sink = &planText;
        planCode = inst_eng_ntw_choose(selected);
        sink = prev;
    }
}

/* Windows 95's boxes, in the same controls, one under the other without a
 * gap for one that is not offered. */
static int w95Slot[W95_CHOICES];

static void w95_comp_fill(HWND dlg)
{
    int offered[W95_CHOICES];
    int on[W95_CHOICES];
    HWND child;
    int slot = 0;
    int i;

    inst_w95_boxes(offered, on);
    for (child = GetWindow(dlg, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        ShowWindow(child, SW_HIDE);
    }
    for (i = 0; i < W95_CHOICES; i++) {
        const char *label = i == W95_C_OLD ?
                            "USB 1.1 and 2.0 controllers (UHCI, OHCI, EHCI)" :
                            i == W95_C_XHCI ? "USB 3 controllers (xHCI)" :
                            i == W95_C_TB ? inst_page_text(INST_PT_TB) :
                            i >= W95_C_SETS ? inst_set_box(i - W95_C_SETS) :
                            "USB audio and MIDI";
        int id = IDC_NTW_FIRST + slot;

        w95Slot[i] = offered[i] ? id : 0;
        if (offered[i]) {
            SetDlgItemTextA(dlg, id, label);
            CheckDlgButton(dlg, id, on[i] ? BST_CHECKED : BST_UNCHECKED);
            ShowWindow(GetDlgItem(dlg, id), SW_SHOW);
            slot++;
        }
    }
}

static void w95_comp_take(HWND dlg)
{
    int offered[W95_CHOICES];
    int on[W95_CHOICES];
    int edit = 0;
    int none = 1;               /* the plan then says that there is no work */
    int i;

    inst_w95_boxes(offered, on);
    for (i = 0; i < W95_CHOICES; i++) {
        int now = w95Slot[i] != 0 &&
                  IsDlgButtonChecked(dlg, w95Slot[i]) == BST_CHECKED;

        edit |= w95Slot[i] != 0 && now != on[i];
        none &= !now || i >= W95_C_SETS;    /* no work without the others */
        on[i] = now;
    }
    /* The first plan leaves /rdcupfw's need of the Thunderbolt box to the page. */
    if (edit || none || planCode >= 0 || opts->Pfw) {
        TEXTBUF *prev = sink;

        tb_clear(&planText);
        sink = &planText;
        planCode = inst_eng_w95_choose(on);
        if (planCode == INST_EXIT_DONE) {
            /* No list of files that are not going to be put anywhere. */
            tb_clear(&planText);
            tb_add(&planText, W95_NO_WORK "\n");
        }
        sink = prev;
        inst_w95_plan_choices(&tbChoice, &w95AudioChoice, &netChoice);
    }
}
#endif

static void comp_fill(HWND dlg)
{
    char text[1200];

    if (storShown) {
        SetDlgItemTextA(dlg, IDC_C_STOR_T, storShort);
    }
    if (storShown == INST_STOR_BOX) {
        SetDlgItemTextA(dlg, IDC_C_STOR, inst_page_text(INST_PT_STOR));
        CheckDlgButton(dlg, IDC_C_STOR, storOffered && storChoice ?
                       BST_CHECKED : BST_UNCHECKED);
        EnableWindow(GetDlgItem(dlg, IDC_C_STOR), storOffered);
    }
    if (ehciHere) {
        /* Design record 0002, section 8.13: the EHCI line as the box's
         * label and the line under it. */
        inst_eng_stk_ehci_line(0, text, sizeof(text));
        SetDlgItemTextA(dlg, IDC_C_EHCI, text);
        SetDlgItemTextA(dlg, IDC_C_EHCI_T, ehciFixed ?
                        "The RDC EHCI driver is updated on them; the "
                        "uninstall gives them back." :
                        "Installs the RDC EHCI driver on the controllers "
                        "that have none.");
        CheckDlgButton(dlg, IDC_C_EHCI, ehciChoice ? BST_CHECKED :
                                                     BST_UNCHECKED);
        EnableWindow(GetDlgItem(dlg, IDC_C_EHCI), !ehciFixed);
    }
    /* Design record 0002, section 8.7: the box is the xHCI controllers'
     * box, labelled with what was found for them. */
    inst_eng_stk_label(text, sizeof(text));
    SetDlgItemTextA(dlg, IDC_C_DRIVERS, text[0] != '\0' ? text :
                    inst_page_text(INST_PT_DRIVERS));
    CheckDlgButton(dlg, IDC_C_DRIVERS, usbChoice ? BST_CHECKED : BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg, IDC_C_DRIVERS), usbOffered);
    if (takeHere) {
        inst_take_box_text(takeCountW, text, sizeof(text));
        SetDlgItemTextA(dlg, IDC_C_TAKE, text);
        inst_take_line_text(takeCountW, takeSvcW[0] ? takeSvcW : NULL, text,
                            sizeof(text));
        SetDlgItemTextA(dlg, IDC_C_TAKE_T, text);
    }
    SetDlgItemTextA(dlg, IDC_C_TB, inst_page_text(INST_PT_TB));
    if (tbPresent && inst_eng_tb_intel()) {
        SetDlgItemTextA(dlg, IDC_C_TB_T, inst_page_text(INST_PT_TB_INTEL));
    } else if (tbPresent) {
        /* That one was found, without its name (owner;
         * record 26 section 5.3.5, draft 54): a name cut to fit the row
         * told the user nothing the box needs. */
        SetDlgItemTextA(dlg, IDC_C_TB_T, inst_page_text(INST_PT_TB_T));
    } else if (inst_eng_tb_ports() || inst_eng_tb_port_known()) {
        /* Record 26 sections 5.3.6 and 5.3.9: found by its switch or
         * tunnel ports. */
        SetDlgItemTextA(dlg, IDC_C_TB_T, inst_page_text(INST_PT_TB_PORTS));
    } else {
        SetDlgItemTextA(dlg, IDC_C_TB_T, inst_page_text(INST_PT_TB_ABSENT));
    }
    CheckDlgButton(dlg, IDC_C_TB, tbChoice ? BST_CHECKED : BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg, IDC_C_TB_T), tbHave);
    /* XHCIPFW, Stor98 and S98VSD are the Thunderbolt and USB4 page's since
     * task 45.60 (record 26 section 5.3.5): tbt_fill. */
    comp_usb_state(dlg);
    SetDlgItemTextA(dlg, IDC_C_TRAY, inst_page_text(INST_PT_TRAY));
    SetDlgItemTextA(dlg, IDC_C_FAST, inst_page_text(INST_PT_FAST));
    CheckDlgButton(dlg, IDC_C_TRAY, trayChoice ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_C_FAST, fastChoice ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_C_RESTAGE, restageHere && restageChoice ?
                   BST_CHECKED : BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg, IDC_C_RESTAGE), restageHere);
    CheckDlgButton(dlg, IDC_C_LEFT, leftHere && leftChoice ? BST_CHECKED :
                                                            BST_UNCHECKED);
    comp_dirline(dlg);
    /* Every row's words and shown state set: the page stacked (record
     * 26 section 5.3.4). */
    comp_layout(dlg);
}

#ifndef RDCU_EARLY_WIZ
static int CALLBACK browse_cb(HWND h, UINT msg, LPARAM lp, LPARAM data)
{
    (void)lp;
    if (msg == BFFM_INITIALIZED) {
        SendMessageA(h, BFFM_SETSELECTIONA, TRUE, data);
    }
    return 0;
}

static void comp_browse(HWND dlg)
{
    BROWSEINFOA bi;
    char path[MAX_PATH];
    LPITEMIDLIST pidl;
    LPMALLOC m;

    GetDlgItemTextA(dlg, IDC_C_DIR, path, sizeof(path));
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = dlg;
    bi.lpszTitle = "Folder for the RDC USB tools:";
    bi.ulFlags = BIF_RETURNONLYFSDIRS;
    bi.lpfn = browse_cb;
    bi.lParam = (LPARAM)path;
    pidl = SHBrowseForFolderA(&bi);
    if (pidl == NULL) {
        return;
    }
    if (SHGetPathFromIDListA(pidl, path)) {
        SetDlgItemTextA(dlg, IDC_C_DIR, path);
    }
    if (SHGetMalloc(&m) == NOERROR) {
        m->lpVtbl->Free(m, pidl);
        m->lpVtbl->Release(m);
    }
}
#endif

/* The Change folder dialog (record 26 section 5.0): the folder's edit
 * box, Browse, the 98 SE and ME line; OK stays until the folder passes
 * the checks of section 5.3. */
static WIZ_DLGRET CALLBACK folder_proc(HWND dlg, UINT msg, WPARAM wp,
                                       LPARAM lp)
{
    char typed[WIZ_PATH];
    char checked[WIZ_PATH];
    char text[WIZ_PATH];
    const char *why;

    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
#ifdef RDCU_EARLY_WIZ
        ShowWindow(GetDlgItem(dlg, IDC_C_BROWSE), SW_HIDE);
#endif
        SetDlgItemTextA(dlg, IDC_C_DIR_L, inst_page_text(INST_PT_DIR));
        SetDlgItemTextA(dlg, IDC_C_DIR, dirChoice);
        SetDlgItemTextA(dlg, IDC_C_DIR_T, is_9x() ?
                        inst_page_text(INST_PT_DIR_9X) : "");
        ShowWindow(GetDlgItem(dlg, IDC_C_DIR_WHY), SW_HIDE);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
#ifndef RDCU_EARLY_WIZ
        case IDC_C_BROWSE:
            comp_browse(dlg);
            return TRUE;
#endif
        case IDOK:
            GetDlgItemTextA(dlg, IDC_C_DIR, typed, sizeof(typed));
            why = inst_eng_dir_check(typed, checked, sizeof(checked));
            if (why != NULL) {
                _snprintf(text, sizeof(text) - 1, "This folder cannot be used: %s.", why);
                text[sizeof(text) - 1] = '\0';
                SetDlgItemTextA(dlg, IDC_C_DIR_WHY, text);
                ShowWindow(GetDlgItem(dlg, IDC_C_DIR_T), SW_HIDE);
                ShowWindow(GetDlgItem(dlg, IDC_C_DIR_WHY), SW_SHOW);
                return TRUE;
            }
            inst_copy(dirChoice, checked, sizeof(dirChoice));
            EndDialog(dlg, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        default:
            break;
        }
        break;
    default:
        break;
    }
    return FALSE;
}

/* The page's boxes kept in the window's state (Back, record 26 section
 * 5): what changed is owed to the engine, handed over by comp_take. No
 * plan is made here: one refused for the boxes (the x64 signing gate, say)
 * would leave Welcome with Next greyed, and the page could not be reached
 * again to change the box. */
static int compOwed;            /* 1: XHCIPFW's choice, 2: the others' */

static int comp_owed(void)
{
    return compOwed != 0;
}

static void comp_keep(HWND dlg)
{
    int tb;
    int usb;
    int stor;
    int rs;
    int lf;
    int pfw;
    int take;

    trayChoice = IsDlgButtonChecked(dlg, IDC_C_TRAY) == BST_CHECKED;
    fastChoice = IsDlgButtonChecked(dlg, IDC_C_FAST) == BST_CHECKED;
    usb = usbOffered ? IsDlgButtonChecked(dlg, IDC_C_DRIVERS) == BST_CHECKED
                     : usbChoice;
    tb = tbHave && IsDlgButtonChecked(dlg, IDC_C_TB) == BST_CHECKED;
    tbOwn = tb;
    /* The Function page can offer storage when this box cannot. */
    stor = storShown && storOffered ?
           IsDlgButtonChecked(dlg, IDC_C_STOR) == BST_CHECKED : storChoice;
    rs = restageHere && IsDlgButtonChecked(dlg, IDC_C_RESTAGE) == BST_CHECKED;
    lf = leftHere && IsDlgButtonChecked(dlg, IDC_C_LEFT) == BST_CHECKED;
    take = takeHere && usb && IsDlgButtonChecked(dlg, IDC_C_TAKE) ==
                              BST_CHECKED;
    if (usb && takeHere) {
        takeOwn = take;
    }
    if (ehciHere && !ehciFixed) {
        int ehci = IsDlgButtonChecked(dlg, IDC_C_EHCI) == BST_CHECKED;
        if (ehci != ehciChoice) {
            ehciChoice = ehci;
            compOwed |= 2;
        }
    }
    if (take != takeChoiceW) {
        takeChoiceW = take;
        compOwed |= 2;
    }
    pfw = pfwShown && tb && pfwOwn;
    if (pfw != pfwChoice) {
        pfwChoice = pfw;
        compOwed |= 1;
    }
    if (usb != usbChoice || tb != tbChoice ||
        stor != storChoice ||
        rs != restageChoice || lf != leftChoice) {
        usbChoice = usb;
        tbChoice = tb;
        if (stor != storChoice) {
            inst_eng_stor_choose(stor);
            storChoice = stor;
        }
        restageChoice = rs;
        leftChoice = lf;
        compOwed |= 2;
    }
}

/* The page's boxes handed to the engine, the plan made again when they
 * changed, here or at a Back before (Next, and the Settings dialog's
 * opening). */
static void comp_take(HWND dlg)
{
    comp_keep(dlg);
    if (compOwed & 1) {
        inst_eng_pfw_choose(pfwChoice);
    }
    if (compOwed & 2) {
        inst_eng_restage_choose(restageChoice);
        inst_eng_left_choose(leftChoice);
        replan();
    }
    compOwed = 0;
}

/* Next on the Components page: the folder checked again, the warnings of
 * record 26 section 5.3.1 (task 43.43) once, Cancel staying on the page,
 * then the choices taken. 1 go on. */
static int comp_leave(HWND dlg, int beforeBootPage)
{
    char checked[WIZ_PATH];
    char warn[4096];
    char box[4300];
    const char *why;
    int usb;
    int tb;
    int stor;

    if (opts->Boot.Operation >= INST_BOOT_CONVERT) return 1;
    if (beforeBootPage && bootOffers && !bootOnComp) {
        comp_keep(dlg);
        return 1;
    }
    if (!inst_boot_pending_allowed(readCode, planFirst)) {
        MessageBoxA(sheet, "Ordinary Setup cannot continue. See the Welcome page for details.",
                    "RDC USB Setup", MB_OK | MB_ICONWARNING);
        return 0;
    }
    if (bootLegacy) return 1;
    why = inst_eng_dir_check(dirChoice, checked, sizeof(checked));
    if (why != NULL) {
        _snprintf(box, sizeof(box) - 1, "This folder cannot be used: %s. "
                  "Click Change folder... to choose another.", why);
        box[sizeof(box) - 1] = '\0';
        MessageBoxA(GetParent(dlg), box, "RDC USB Setup", MB_OK |
                    MB_ICONWARNING);
        return 0;
    }
    inst_copy(dirChoice, checked, sizeof(dirChoice));
    usb = usbOffered ? IsDlgButtonChecked(dlg, IDC_C_DRIVERS) == BST_CHECKED
                     : usbChoice;
    tb = tbHave && IsDlgButtonChecked(dlg, IDC_C_TB) == BST_CHECKED;
    stor = storShown && storOffered &&
           IsDlgButtonChecked(dlg, IDC_C_STOR) == BST_CHECKED;
    /* The takeover's warning reads the box as it stands (record 26 section
     * 5.3.10). */
    inst_eng_take_choose(takeHere && usb &&
                         IsDlgButtonChecked(dlg, IDC_C_TAKE) == BST_CHECKED);
    why = inst_eng_comp_refusal(usb, tb);
    if (why != NULL) {
        /* Keep the page open so the user can change the boxes. */
        MessageBoxA(GetParent(dlg), why, "RDC USB Setup", MB_OK |
                    MB_ICONSTOP);
        return 0;
    }
    {
        INST_U32 w = inst_eng_comp_warn(usb, stor, 0, tb, checked, warn,
                                        sizeof(warn));
        if (w != 0) {
            _snprintf(box, sizeof(box) - 1, "%s\n\nClick OK to continue, "
                      "or Cancel to change your choice.", warn);
            box[sizeof(box) - 1] = '\0';
            if (MessageBoxA(GetParent(dlg), box, "RDC USB Setup",
                            MB_OKCANCEL | MB_ICONWARNING) != IDOK) {
                return 0;
            }
        }
        compWarned = w;
    }
    comp_take(dlg);
    if (planCode >= 0) {
        /* The plan made for these boxes refuses the run (record 26 section
         * 5.3.3: the x64 gate with the Thunderbolt box ticked over Intel's
         * driver, say): said here, the page kept to change the choice. */
        why = inst_eng_plan_refusal();
        MessageBoxA(GetParent(dlg), why != NULL ? why : "Setup cannot "
                    "continue with this choice; see the log for details.",
                    "RDC USB Setup", MB_OK | MB_ICONSTOP);
        return 0;
    }
    return 1;
}

/* ---- the other USB drivers' page (record 26 sections 6.7.4, 6.7.11) ------ */

static int dlu_x(HWND dlg, int x);
static int dlu_y(HWND dlg, int y);
static HWND make_px(HWND dlg, const char *cls, const char *text, DWORD style,
                    int x, int y, int w, int h, int id, HFONT font);
static int text_h(HDC dc, const char *text, int w, int *wide);

static const char *const fnHeads[] = { "", "Basic drivers", "Class drivers",
                                       "Manufacturer drivers" };
static const char fnRest[] = "Other manufacturer drivers";
static const char fnRestDetail[] =
    "Stage the manufacturer drivers for this version of Windows whose "
    "devices Setup did not find. Tick the drivers you want below, or this "
    "box for all of them.";
static int othTier = INST_TIER_CLASS;
static int choicePos[INST_TIER_MFR + 1];
static int choiceFocus[INST_TIER_MFR + 1];

static int choice_tier(int page)
{
    return page == P_BASIC ? INST_TIER_BASIC :
           page == P_MFR ? INST_TIER_MFR :
           page == P_CLASS ? INST_TIER_CLASS : 0;
}

/* The function driver list is a scrollable child dialog. */
static HWND othList;
static int othListH;            /* the contents' height, pixels             */
static int othListPos;          /* the scroll position, pixels              */
static int othBoxH;             /* one line's height                        */

static int othlist_id(int row)
{
    return IDC_OL_BASE + row;
}

static void othlist_detail(int i)
{
    char text[1100];
    HWND page = othList != NULL ? GetParent(othList) : NULL;

    if (page == NULL) {
        return;
    }
    if (i == FN_REST_BOX) {
        inst_copy(text, fnRestDetail, sizeof(text));
    } else if (i >= 90) {
        inst_copy(text, inst_fn_group_description(i - 90), sizeof(text));
    } else {
        size_t used;
        inst_copy(text, inst_fn_description(i), sizeof(text));
        used = strlen(text);
        if (inst_eng_fn_line(i, NULL, text + used + 4,
                             sizeof(text) - used - 4)) {
            memcpy(text + used, "\r\n\r\n", 4);
        }
    }
    SetDlgItemTextA(page, IDC_O_DETAIL, text);
}

static void othlist_fn_sync(void)
{
    int i;
    int tier;
    int tick;
    int way;
    int rest = 0, restTick = 0, restCan = 0;
    for (i = 0; i < inst_eng_fn_count(); i++) {
        if (!inst_eng_fn_state(i, &tier, &tick, &way) || tier != othTier) {
            continue;
        }
        if (tier == INST_TIER_MFR && !inst_eng_fn_present(i)) {
            rest++;
            restTick += tick;
            restCan |= inst_eng_fn_can_choose(i);
        }
        CheckDlgButton(othList, othlist_id(i), tick ? BST_CHECKED : BST_UNCHECKED);
        EnableWindow(GetDlgItem(othList, othlist_id(i)), inst_eng_fn_can_choose(i));
    }
    CheckDlgButton(othList, othlist_id(90 + othTier), inst_eng_fn_group_state(othTier));
    EnableWindow(GetDlgItem(othList, othlist_id(90 + othTier)),
                 inst_eng_fn_can_group(othTier));
    CheckDlgButton(othList, othlist_id(FN_REST_BOX),
                   restTick == 0 ? BST_UNCHECKED :
                   restTick == rest ? BST_CHECKED : BST_INDETERMINATE);
    EnableWindow(GetDlgItem(othList, othlist_id(FN_REST_BOX)), restCan);
}

/* Each box's tick, label and enabled state from the engine. */
static void othlist_sync(void)
{
    int first = 1;

    if (othList == NULL) {
        return;
    }
    othlist_fn_sync();
    {
        /* Only the first enabled checkbox starts a tab group. */
        HWND c = GetWindow(othList, GW_CHILD);
        for (; c != NULL; c = GetWindow(c, GW_HWNDNEXT)) {
            int id = GetDlgCtrlID(c);
            LONG st = GetWindowLongA(c, GWL_STYLE) &
                      ~(LONG)(WS_TABSTOP | WS_GROUP);
            if (first && IsWindowEnabled(c) && id >= IDC_OL_BASE &&
                id < IDC_OL_BASE + 100) {
                st |= WS_TABSTOP | WS_GROUP;
                first = 0;
            }
            SetWindowLongA(c, GWL_STYLE, st);
        }
    }
}

static WNDPROC othBoxProc;

/* The next (dir 1) or previous (-1) open box of the list after box, in
 * the list's own order; NULL at either end. */
static HWND othlist_step(HWND box, int dir)
{
    HWND c = box;

    for (;;) {
        int id;
        c = GetWindow(c, dir > 0 ? GW_HWNDNEXT : GW_HWNDPREV);
        if (c == NULL) {
            return NULL;
        }
        id = GetDlgCtrlID(c);
        if (id >= IDC_OL_BASE && id < IDC_OL_BASE + 100 &&
            IsWindowEnabled(c)) {
            return c;
        }
    }
}

static void othlist_scroll(int to);
static int othlist_page(void);
static LRESULT CALLBACK othbox_sub(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_MOUSEWHEEL && othList != NULL) {
        return SendMessageA(othList, msg, wp, lp);
    }
    if (msg == WM_GETDLGCODE) {
        return CallWindowProcA(othBoxProc, h, msg, wp, lp) | DLGC_WANTARROWS;
    }
    if (msg == WM_KEYDOWN && (wp == VK_DOWN || wp == VK_UP)) {
        HWND n = othlist_step(h, wp == VK_DOWN ? 1 : -1);
        if (n != NULL) {
            SetFocus(n);
        } else {
            /* Past the last box (or before the first): the lines under
             * the boxes, the copied-only packages and the words for the
             * rest (record 26 section 6.7.13), a line at a time. */
            othlist_scroll(othListPos + (wp == VK_DOWN ? othBoxH : -othBoxH));
        }
        return 0;
    }
    if (msg == WM_KEYDOWN && (wp == VK_NEXT || wp == VK_PRIOR)) {
        othlist_scroll(othListPos + (wp == VK_NEXT ? othlist_page() :
                                     -othlist_page()));
        return 0;
    }
    if (msg == WM_KEYDOWN && (wp == VK_END || wp == VK_HOME)) {
        othlist_scroll(wp == VK_END ? othListH : 0);
        return 0;
    }
    return CallWindowProcA(othBoxProc, h, msg, wp, lp);
}

static void othlist_scroll(int to)
{
    SCROLLINFO si;
    RECT r;
    int page;
    int max;

    GetClientRect(othList, &r);
    page = r.bottom;
    max = othListH > page ? othListH - page : 0;
    if (to < 0) {
        to = 0;
    }
    if (to > max) {
        to = max;
    }
    if (to != othListPos) {
        ScrollWindowEx(othList, 0, othListPos - to, NULL, NULL, NULL, NULL,
                       SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
        othListPos = to;
    }
    memset(&si, 0, sizeof(si));
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = othListH > 0 ? othListH - 1 : 0;
    si.nPage = (UINT)page;
    si.nPos = othListPos;
    SetScrollInfo(othList, SB_VERT, &si, TRUE);
}

/* The focused box kept in view. */
static void othlist_show(HWND box)
{
    RECT r;
    RECT c;
    POINT pt;

    GetWindowRect(box, &r);
    pt.x = r.left;
    pt.y = r.top;
    ScreenToClient(othList, &pt);
    GetClientRect(othList, &c);
    if (pt.y < 0) {
        othlist_scroll(othListPos + pt.y);
    } else if (pt.y + (r.bottom - r.top) > c.bottom) {
        othlist_scroll(othListPos + pt.y + (r.bottom - r.top) - c.bottom);
    }
}

/* One screen of the list less a line, as a list box pages; a line at least. */
static int othlist_page(void)
{
    RECT c;
    int p;

    GetClientRect(othList, &c);
    p = c.bottom - othBoxH;
    return p < othBoxH ? othBoxH : p;
}

/* The wheel by whole lines, Windows' lines per notch but never more than a
 * screen holds, so no row is jumped over unseen. */
static int othWheel;

static void othlist_wheel(int delta)
{
    UINT lines = 3;
    UINT most;
    int n;

    if (othBoxH <= 0) {
        return;
    }
    if (!SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0)) {
        lines = 3;
    }
    if (lines == 0) {
        return;
    }
    most = (UINT)(othlist_page() / othBoxH);
    if (most < 1) {
        most = 1;
    }
    if (lines > most) {
        lines = most;
    }
    if ((othWheel > 0 && delta < 0) || (othWheel < 0 && delta > 0)) {
        othWheel = 0;
    }
    othWheel += delta;
    n = othWheel / WHEEL_DELTA;
    if (n == 0) {
        return;
    }
    othWheel -= n * WHEEL_DELTA;
    othlist_scroll(othListPos - n * (int)lines * othBoxH);
}

/* A click in the list's empty space takes the focus into the list, to its
 * first open box wholly in view, so the arrows and the wheel then act on it
 * and nothing scrolls under the pointer. */
static void othlist_take_focus(void)
{
    HWND f = GetFocus();
    HWND c;
    RECT cr;

    if (f != NULL && GetParent(f) == othList) {
        return;
    }
    GetClientRect(othList, &cr);
    for (c = GetWindow(othList, GW_CHILD); c != NULL;
         c = GetWindow(c, GW_HWNDNEXT)) {
        int id = GetDlgCtrlID(c);
        RECT r;
        POINT a;
        POINT b;
        if (id < IDC_OL_BASE || id >= IDC_OL_BASE + 100 ||
            !IsWindowEnabled(c)) {
            continue;
        }
        GetWindowRect(c, &r);
        a.x = r.left;
        a.y = r.top;
        b.x = r.right;
        b.y = r.bottom;
        ScreenToClient(othList, &a);
        ScreenToClient(othList, &b);
        if (a.y >= 0 && b.y <= cr.bottom) {
            SetFocus(c);
            return;
        }
    }
}

/* The wheel over the list, wherever the focus is: the sheet passes it on. */
static int othlist_wheel_over(WPARAM wp, LPARAM lp)
{
    RECT r;
    POINT pt;

    if (othList == NULL || !IsWindowVisible(othList)) {
        return 0;
    }
    pt.x = (short)LOWORD(lp);
    pt.y = (short)HIWORD(lp);
    GetWindowRect(othList, &r);
    if (!PtInRect(&r, pt)) {
        return 0;
    }
    SendMessageA(othList, WM_MOUSEWHEEL, wp, lp);
    return 1;
}

static void othlist_fn_click(HWND dlg, int id, int i)
{
    if (i == FN_REST_BOX) {
        inst_eng_fn_rest(IsDlgButtonChecked(dlg, id) != BST_CHECKED);
    } else if (i >= 90) {
        inst_eng_fn_group(i - 90,
            inst_eng_fn_group_state(i - 90) != 1);
    } else {
        inst_eng_fn_tick(i, IsDlgButtonChecked(dlg, id) ==
                         BST_CHECKED);
    }
    storShown = inst_eng_stor_state(&storOffered, &storChoice,
                                    storNote, sizeof(storNote));
    inst_eng_stor_comp_note(storShort, sizeof(storShort));
}

static WIZ_DLGRET CALLBACK othlist_proc(HWND dlg, UINT msg, WPARAM wp,
                                        LPARAM lp)
{
    int id;
    int i;

    switch (msg) {
    case WM_INITDIALOG:
        return FALSE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        /* A list's white, and its text on it; a closed box's in grey. */
        SetBkColor((HDC)wp, GetSysColor(COLOR_WINDOW));
        SetTextColor((HDC)wp, GetSysColor(msg != WM_CTLCOLORDLG &&
                                          !IsWindowEnabled((HWND)lp) ?
                                          COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
        return (WIZ_DLGRET)(size_t)GetSysColorBrush(COLOR_WINDOW);
    case WM_MOUSEWHEEL:
        othlist_wheel((int)(short)HIWORD(wp));
        SET_RESULT(dlg, 0);
        return TRUE;
    case WM_LBUTTONDOWN:
        othlist_take_focus();
        return TRUE;
    case WM_VSCROLL:
        switch (LOWORD(wp)) {
        case SB_LINEUP:
            othlist_scroll(othListPos - othBoxH);
            break;
        case SB_LINEDOWN:
            othlist_scroll(othListPos + othBoxH);
            break;
        case SB_PAGEUP:
            othlist_scroll(othListPos - othlist_page());
            break;
        case SB_PAGEDOWN:
            othlist_scroll(othListPos + othlist_page());
            break;
        case SB_TOP:
            othlist_scroll(0);
            break;
        case SB_BOTTOM:
            othlist_scroll(othListH);
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION:
            othlist_scroll((int)(short)HIWORD(wp));
            break;
        default:
            break;
        }
        return TRUE;
    case WM_COMMAND:
        id = LOWORD(wp);
        if (id < IDC_OL_BASE || id >= IDC_OL_BASE + 100) {
            break;
        }
        i = id - IDC_OL_BASE;
        if (HIWORD(wp) == BN_SETFOCUS) {
            choiceFocus[othTier] = id;
        }
        if (HIWORD(wp) == BN_CLICKED) {
            othlist_fn_click(dlg, id, i);
            othlist_sync();
        }
        if (HIWORD(wp) == BN_SETFOCUS || HIWORD(wp) == BN_CLICKED) {
            othlist_show((HWND)lp);
            othlist_detail(i);
        }
        return TRUE;
    default:
        break;
    }
    return FALSE;
}

/* A line of text in the list at y, w wide: the y below it. */
static int othlist_choice_box(HWND page, HDC dc, HFONT font, int w, int y,
                              int row, const char *label, DWORD style, int inset)
{
    int x = dlu_x(page, inset);
    int h = text_h(dc, label, w - x - dlu_x(page, 8), NULL) + 4;
    HWND b;

    if (h < othBoxH) h = othBoxH;
    b = make_px(othList, "BUTTON", label,
                     style | BS_MULTILINE | BS_TOP | BS_NOTIFY,
                     x, y, w - x, h, othlist_id(row), font);
    if (b != NULL) {
        othBoxProc = GET_PROC(b);
        SET_PROC(b, othbox_sub);
    }
    return y + h + 3;
}

static int othlist_choice_rows(HWND page, HDC dc, HFONT font, int w)
{
    int y = 0;
    int i;
    int rest = 0;

    /* 0.1.3.0: no Select all. Every page holds one group, whose tri-state
     * header does it; /allclass stays on the command line. */
    if (othTier != INST_TIER_MFR) {
        y = othlist_choice_box(page, dc, font, w, y, 90 + othTier,
                              fnHeads[othTier], BS_3STATE, 2);
    }
    for (i = 0; i < inst_eng_fn_count(); i++) {
        int tier, tick, way;
        char label[1200];

        if (!inst_eng_fn_state(i, &tier, &tick, &way) || tier != othTier) {
            continue;
        }
        inst_copy(label, inst_eng_fn_label(i), sizeof(label));
        if (tier == INST_TIER_MFR) {
            size_t n = strlen(label);
            if (!inst_eng_fn_present(i)) {
                rest++;
                continue;
            }
            if (n + 2 < sizeof(label)) {
                inst_eng_fn_devices(i, label + n + 2, sizeof(label) - n - 2);
                if (label[n + 2]) {
                    label[n] = ':';
                    label[n + 1] = ' ';
                }
            }
        }
        y = othlist_choice_box(page, dc, font, w, y, i, label, BS_AUTOCHECKBOX,
                              tier == INST_TIER_MFR ? 2 : 12);
    }
    if (rest) {
        /* The drivers with no device present, each its own box under the
         * tri-state header, labelled by the INF's device description. */
        y = othlist_choice_box(page, dc, font, w, y, FN_REST_BOX,
                              fnRest, BS_3STATE, 2);
        for (i = 0; i < inst_eng_fn_count(); i++) {
            int tier, tick, way;

            if (!inst_eng_fn_state(i, &tier, &tick, &way) ||
                tier != INST_TIER_MFR || inst_eng_fn_present(i)) {
                continue;
            }
            y = othlist_choice_box(page, dc, font, w, y, i,
                                   inst_eng_fn_label(i), BS_AUTOCHECKBOX, 12);
        }
    }
    return y;
}

/* Rebuild the function-driver list when the page is shown. */
static void othlist_build(HWND page, int tier)
{
    HFONT font = (HFONT)SendMessageA(page, WM_GETFONT, 0, 0);
    RECT area;
    RECT c;
    POINT pt;
    HDC dc;
    HFONT old;
    int y = 0;
    int w;

    if (othList != NULL) {
        {
            HWND f = GetFocus();
            choicePos[othTier] = othListPos;
            if (f != NULL && GetParent(f) == othList) {
                choiceFocus[othTier] = GetDlgCtrlID(f);
            }
        }
        DestroyWindow(othList);
        othList = NULL;
    }
    othTier = tier;
    GetWindowRect(GetDlgItem(page, IDC_O_AREA), &area);
    pt.x = area.left;
    pt.y = area.top;
    ScreenToClient(page, &pt);
    othList = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_OTHERLIST), page,
                                 othlist_proc, 0);
    if (othList == NULL) {
        return;
    }
    SetWindowPos(othList, GetDlgItem(page, IDC_O_HEAD), pt.x, pt.y,
                 area.right - area.left, area.bottom - area.top,
                 SWP_NOACTIVATE);
    GetClientRect(othList, &c);
    w = c.right - dlu_x(page, 4);
    dc = GetDC(othList);
    old = font != NULL ? (HFONT)SelectObject(dc, font) : NULL;
    othBoxH = text_h(dc, "Xg", w, NULL) + 2;
    y = othlist_choice_rows(page, dc, font, w);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(othList, dc);
    othListH = y;
    othListPos = 0;
    othWheel = 0;
    othlist_scroll(choicePos[tier]);
    othlist_sync();
    if (choiceFocus[tier]) {
        HWND f = GetDlgItem(othList, choiceFocus[tier]);
        if (f != NULL && IsWindowEnabled(f)) { SetFocus(f); }
    }
}

/* ---- the settings pages (record 26 sections 5.4 and 5.5) ------------------- */

/* The rows a settings page or the Advanced dialog shows. */
static int rows_for(int page, int advanced, int *idx, int cap);

/* The USB tab has a row to show, main or behind Advanced (record 26
 * section 5.4.2). */
static int set_usb_rows(void)
{
    int idx[WIZ_ROWS];

    return rows_for(P_USB, 0, idx, WIZ_ROWS) > 0 ||
           rows_for(P_USB, 1, idx, WIZ_ROWS) > 0;
}

static int rows_for(int page, int advanced, int *idx, int cap)
{
    int i;
    int n = 0;
    int inf = page == P_USB ? INST_INF_XHCI : INST_INF_CM;

    for (i = 0; i < rowCount && n < cap; i++) {
        if (page == P_TBS && i == tbt_approve_row()) {
            continue;   /* the Thunderbolt and USB4 page's (5.3.5) */
        }
        if (instValues[rows[i].Value].Inf == inf &&
            (advanced ? !rows[i].Asked : rows[i].Asked)) {
            idx[n++] = i;
        }
    }
    return n;
}

/* The row's "now", short (the detail goes to the page's note). */
static void row_now(const INST_ROW *r, char *out, size_t cap)
{
    const INST_VALUE *v = &instValues[r->Value];
    char nine[128];

    if (v->Kind == INST_VK_TEXT) {
        _snprintf(out, cap - 1, "Current: %s%s", r->Text,
                  r->MwState == 1 ? " (all controllers)" : "");
        out[cap - 1] = '\0';
        return;
    }
    if (r->MwState == 1 &&
        inst_eng_nine_text(r->Value, r->MwValue, nine, sizeof(nine))) {
        /* 98 SE and ME: a value the drivers read as their default there,
         * shown as the USB Tree shows it; the stored value is left. */
        _snprintf(out, cap - 1, "Current: %s (all controllers)", nine);
    } else if (r->MwState == 1) {
        _snprintf(out, cap - 1, "Current: %lu (all controllers)",
                  (unsigned long)r->MwValue);
    } else if (r->MwState == -1) {
        _snprintf(out, cap - 1, "Current: unknown");
    } else if (!r->Same) {
        _snprintf(out, cap - 1, "Current: differs per controller");
    } else if (r->NowCount == 0) {
        _snprintf(out, cap - 1, "Current: not set (default %lu)",
                  (unsigned long)r->Def);
    } else if (inst_eng_nine_text(r->Value, r->InForce, nine, sizeof(nine))) {
        _snprintf(out, cap - 1, "Current: %s", nine);
    } else {
        _snprintf(out, cap - 1, "Current: %lu%s", (unsigned long)r->InForce,
                  r->InForce == r->Def ? " (default)" : "");
    }
    out[cap - 1] = '\0';
    if (v->Hi != 0) {
        char range[64];
        inst_value_range_text(r->Value, range, sizeof(range));
        if (strlen(out) + strlen(range) + 3 < cap) {
            strcat(out, "; ");
            strcat(out, range);
        }
    }
}

/* The ASM4242 board's class the reads row's note says (record 32 section
 * 12.8.15.12): the engine's, or the self-test's when it sets one. */
static int stBoard = -1;

static int row_board(void)
{
    return stBoard >= 0 ? stBoard : inst_eng_cm_board();
}

/* What a row is about, whole: its meaning, what each location holds, the
 * choices, the default and the caution (record 26 sections 5.4 and 5.5),
 * for a scrolling note. */
static void row_note(const INST_ROW *r, char *out, size_t cap)
{
    const INST_VALUE *v = &instValues[r->Value];
    char line[512];
    INST_U32 b;
    int i;

    _snprintf(out, cap - 1, "%s - %s.", v->Name, v->Meaning);
    out[cap - 1] = '\0';
    if (v->Kind == INST_VK_TEXT) {
        /* Task 49.38: XhciCmTunnelBridge. */
        if (r->MwState == 1) {
            _snprintf(line, sizeof(line) - 1, " Set for all controllers: "
                      "%s.", r->Text);
        } else if (r->MwState == -1) {
            _snprintf(line, sizeof(line) - 1, " The value saved for all "
                      "controllers is not text.");
        } else {
            _snprintf(line, sizeof(line) - 1, " Not set for all "
                      "controllers (each uses its own, %s as installed).",
                      r->DefText);
        }
        line[sizeof(line) - 1] = '\0';
        strncat(out, line, cap - strlen(out) - 1);
        _snprintf(line, sizeof(line) - 1, " Default: %s. Note: %s",
                  r->DefText, v->Caution != NULL ? v->Caution : "");
        line[sizeof(line) - 1] = '\0';
        strncat(out, line, cap - strlen(out) - 1);
        return;
    }
    if (r->Greyed) {
        _snprintf(line, sizeof(line) - 1, " Used on %s; nothing is saved "
                  "here.", inst_value_only(r->Value));
        line[sizeof(line) - 1] = '\0';
        strncat(out, line, cap - strlen(out) - 1);
    }
    if (r->MwState == 1) {
        char nine[128];
        if (inst_eng_nine_text(r->Value, r->MwValue, nine, sizeof(nine))) {
            _snprintf(line, sizeof(line) - 1, " Set for all controllers: %s.",
                      nine);
        } else {
            _snprintf(line, sizeof(line) - 1, " Set for all controllers: "
                      "%lu.", (unsigned long)r->MwValue);
        }
        line[sizeof(line) - 1] = '\0';
        strncat(out, line, cap - strlen(out) - 1);
        for (i = 0; i < r->NowCount; i++) {
            if (r->Now[i].State > 0 && r->Now[i].Value != r->MwValue) {
                char own[128];
                if (!inst_eng_nine_text(r->Value, r->Now[i].Value, own,
                                        sizeof(own))) {
                    _snprintf(own, sizeof(own) - 1, "%lu",
                              (unsigned long)r->Now[i].Value);
                    own[sizeof(own) - 1] = '\0';
                }
                _snprintf(line, sizeof(line) - 1, " %s's own value: %s "
                          "(ignored).", r->Now[i].Desc, own);
                line[sizeof(line) - 1] = '\0';
                strncat(out, line, cap - strlen(out) - 1);
            }
        }
    } else if (r->MwState == -1) {
        strncat(out, " The value saved for all controllers is not a "
                "number, so the current setting is unknown. Leave it, or "
                "choose a value to replace it.", cap - strlen(out) - 1);
    } else if (!r->Same) {
        strncat(out, " Each controller keeps its own value unless you "
                "choose one:", cap - strlen(out) - 1);
        for (i = 0; i < r->NowCount; i++) {
            char nine[128];
            INST_U32 each = r->Now[i].State > 0 ? r->Now[i].Value : r->Def;
            if (inst_eng_nine_text(r->Value, each, nine, sizeof(nine))) {
                _snprintf(line, sizeof(line) - 1, " %s: %s.", r->Now[i].Desc,
                          nine);
            } else {
                _snprintf(line, sizeof(line) - 1, " %s: %lu.",
                          r->Now[i].Desc, (unsigned long)each);
            }
            line[sizeof(line) - 1] = '\0';
            strncat(out, line, cap - strlen(out) - 1);
        }
    }
    if (v->Hi != 0) {
        char range[64];
        inst_eng_range_text(r->Value, range, sizeof(range));
        _snprintf(line, sizeof(line) - 1, " Allowed: %s.", range);
        line[sizeof(line) - 1] = '\0';
        strncat(out, line, cap - strlen(out) - 1);
    } else {
        for (b = 0; b < 32UL; b++) {
            if ((r->Mask & (1UL << b)) == 0) {
                continue;
            }
            _snprintf(line, sizeof(line) - 1, " %lu: %s.", (unsigned long)b,
                      (b < INST_CHOICES && v->Choice[b] != NULL) ? v->Choice[b] :
                      "allowed");
            line[sizeof(line) - 1] = '\0';
            strncat(out, line, cap - strlen(out) - 1);
        }
    }
    _snprintf(line, sizeof(line) - 1, " Default: %lu.", (unsigned long)r->Def);
    line[sizeof(line) - 1] = '\0';
    strncat(out, line, cap - strlen(out) - 1);
    if (v->Caution != NULL) {
        char c[1024];
        inst_caution_text(r->Value, v->Hi != 0 ? 0xFFFFFFFFUL : r->Mask, c,
                          sizeof(c));
        strncat(out, " Note: ", cap - strlen(out) - 1);
        strncat(out, c, cap - strlen(out) - 1);
    }
    if (r->CmNew && (inst_eq(v->Name, "RdcUsbCmMode") ||
                     inst_eq(v->Name, "RdcUsbCmApprove"))) {
        strncat(out, " Change only takes effect after restart.",
                cap - strlen(out) - 1);
    }
    /* Record 32 section 12.8.15.12: the row's state against this board. */
    if (!r->Greyed && inst_eq(v->Name, "RdcUsbCmAsm4242Reads") &&
        row_board() != INST_BOARD_NONE) {
        strncat(out, " ", cap - strlen(out) - 1);
        strncat(out, inst_board_note(row_board()), cap - strlen(out) - 1);
    }
}

/* The choice a row starts with: the page's own (a /set preselection
 * included), else the value in force; -1 the mixed state. */
static INST_U32 row_start(const INST_ROW *r, int *mixed)
{
    *mixed = 0;
    if (choiceSet[r->Value]) {
        return choiceVal[r->Value];
    }
    if (!r->Same && r->MwState != 1) {
        *mixed = 1;
        return 0;
    }
    return r->InForce;
}

/* ---- the Thunderbolt and USB4 page (record 26 section 5.3.5) -------------- */

static int choice_writes(const INST_ROW *r, int mixedPicked, INST_U32 v);

/* The rows stacked under the heading, the largest gap the page holds. */
static void tbt_layout(HWND dlg)
{
    static const int gaps[] = { 4, 3, 2, 1 };
    size_t n = sizeof(tbtRows) / sizeof(tbtRows[0]);
    RECT cli;
    RECT h;
    POINT pt;
    size_t i;
    int top;
    int foot;
    int gap = 1;

    GetClientRect(dlg, &cli);
    /* Settings... at the foot, 2 units from the bottom as the Components
     * page's is (record 26 section 5.4.2); the rows stacked above it. */
    GetWindowRect(GetDlgItem(dlg, IDC_T_SETTINGS), &h);
    pt.x = h.left;
    pt.y = h.top;
    ScreenToClient(dlg, &pt);
    foot = cli.bottom - comp_du(dlg, 2) - (h.bottom - h.top);
    SetWindowPos(GetDlgItem(dlg, IDC_T_SETTINGS), NULL, pt.x, foot, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER);
    GetWindowRect(GetDlgItem(dlg, IDC_T_HEAD), &h);
    pt.x = h.left;
    pt.y = h.bottom;
    ScreenToClient(dlg, &pt);
    top = pt.y + comp_du(dlg, 4);
    for (i = 0; i < sizeof(gaps) / sizeof(gaps[0]); i++) {
        if (rows_stack(dlg, tbtRows, n, tbt_shown, top, gaps[i], 0) +
            comp_du(dlg, gaps[i]) <= foot) {
            gap = gaps[i];
            break;
        }
    }
    for (i = 0; i < n; i++) {
        ShowWindow(GetDlgItem(dlg, tbtRows[i][0]),
                   tbt_shown(tbtRows[i][0]) ? SW_SHOW : SW_HIDE);
        if (tbtRows[i][1] != 0) {
            ShowWindow(GetDlgItem(dlg, tbtRows[i][1]),
                       tbt_shown(tbtRows[i][1]) ? SW_SHOW : SW_HIDE);
        }
    }
    (void)rows_stack(dlg, tbtRows, n, tbt_shown, top, gap, 1);
    page_redraw(dlg);
}

/* The approval's buttons from the row: the value it starts with, neither
 * where the controllers differ; greyed where the row is. */
static void tbt_approve_fill(HWND dlg)
{
    int ri = tbt_approve_row();
    const INST_ROW *r;
    INST_U32 v;
    int mixed;

    CheckDlgButton(dlg, IDC_T_APPR1, BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_T_APPR0, BST_UNCHECKED);
    SetDlgItemTextA(dlg, IDC_T_APPR_NOTE, "");
    if (ri < 0) {
        return;
    }
    r = &rows[ri];
    v = row_start(r, &mixed);
    if (!mixed) {
        CheckDlgButton(dlg, v ? IDC_T_APPR1 : IDC_T_APPR0, BST_CHECKED);
    }
    /* Both notes where both hold: a controller of another value and a
     * new install (its default until the restart), as the tab's row said
     * both. */
    {
        char note[400];
        note[0] = '\0';
        if (mixed) {
            inst_copy(note, inst_page_text(INST_PT_APPR_MIXED), sizeof(note));
        }
        if (r->CmNew) {
            if (note[0] != '\0') {
                strncat(note, " ", sizeof(note) - strlen(note) - 1);
            }
            strncat(note, inst_page_text(INST_PT_APPR_NEW),
                    sizeof(note) - strlen(note) - 1);
        }
        SetDlgItemTextA(dlg, IDC_T_APPR_NOTE, note);
        tbtNoteEmpty = note[0] == '\0';
    }
    EnableWindow(GetDlgItem(dlg, IDC_T_APPR1), !r->Greyed);
    EnableWindow(GetDlgItem(dlg, IDC_T_APPR0), !r->Greyed);
}

static void tbt_fill(HWND dlg)
{
    SetDlgItemTextA(dlg, IDC_T_HEAD, inst_page_text(INST_PT_TBT_HEAD));
    /* Named by its file, per system (the owner). */
    SetDlgItemTextA(dlg, IDC_C_PFW, inst_page_text(pfwNt ? INST_PT_PFW_SYS :
                                                   INST_PT_PFW));
    CheckDlgButton(dlg, IDC_C_PFW, pfwChoice ? BST_CHECKED : BST_UNCHECKED);
    tbt_sync(dlg);
    SetDlgItemTextA(dlg, IDC_T_APPR_H, inst_page_text(INST_PT_APPR_HEAD));
    SetDlgItemTextA(dlg, IDC_T_APPR1, inst_page_text(INST_PT_APPR_1));
    SetDlgItemTextA(dlg, IDC_T_APPR1_T, inst_page_text(INST_PT_APPR_1_T));
    SetDlgItemTextA(dlg, IDC_T_APPR0, inst_page_text(INST_PT_APPR_0));
    SetDlgItemTextA(dlg, IDC_T_APPR0_T, inst_page_text(INST_PT_APPR_0_T));
    tbt_approve_fill(dlg);
    /* Task 45.59's networking box (record 35 section 9.5): greyed and
     * unticked where the package carries no network driver for the
     * system; else the window's choice, first the engine's. */
    SetDlgItemTextA(dlg, IDC_T_NET, inst_page_text(INST_PT_TBNET));
    SetDlgItemTextA(dlg, IDC_T_NET_T, inst_page_text(INST_PT_TBNET_T));
    CheckDlgButton(dlg, IDC_T_NET, netOpen && netChoice ? BST_CHECKED :
                   BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg, IDC_T_NET), netOpen);
    EnableWindow(GetDlgItem(dlg, IDC_T_NET_T), netOpen);
    tbt_layout(dlg);
}

/* Next (forward) or Back on the page: its choices taken into the window's
 * state, the plan made again when they changed; on Next a warning the
 * change brings that the Components page did not show is shown, Cancel
 * staying here. 1 go on. */
static int tbt_leave(HWND dlg, int forward)
{
    int ri = tbt_approve_row();
    int pfw = pfwShown && IsDlgButtonChecked(dlg, IDC_C_PFW) == BST_CHECKED;

    if (pfwShown) {
        pfwOwn = pfw;
    }
    if (ri >= 0 && !rows[ri].Greyed) {
        /* Taken as the tab's row was (choice_writes): a value left as
         * the one in force is not a choice, so nothing is written for
         * it. */
        int v = rows[ri].Value;
        int on = IsDlgButtonChecked(dlg, IDC_T_APPR1) == BST_CHECKED;
        int off = IsDlgButtonChecked(dlg, IDC_T_APPR0) == BST_CHECKED;
        if ((on || off) && choice_writes(&rows[ri], 0, on ? 1UL : 0UL)) {
            choiceSet[v] = 1;
            choiceVal[v] = on ? 1UL : 0UL;
        } else {
            choiceSet[v] = 0;
        }
    }
    if (forward) {
        char warn[2048];
        char box[2200];
        INST_U32 w = inst_eng_comp_warn(usbChoice, storShown && storChoice,
                                        0, tbChoice, dirChoice, warn,
                                        sizeof(warn));
        if ((w & ~compWarned) != 0) {
            _snprintf(box, sizeof(box) - 1, "%s\n\nClick OK to continue, "
                      "or Cancel to change your choice.", warn);
            box[sizeof(box) - 1] = '\0';
            if (MessageBoxA(GetParent(dlg), box, "RDC USB Setup",
                            MB_OKCANCEL | MB_ICONWARNING) != IDOK) {
                return 0;
            }
        }
        compWarned |= w;
    }
    if (pfw != pfwChoice) {
        pfwChoice = pfw;
        inst_eng_pfw_choose(pfw);
    }
    if (netOpen) {
        int net = IsDlgButtonChecked(dlg, IDC_T_NET) == BST_CHECKED;
        if (net != netChoice) {
            /* The whole plan made again, the store's checks with it: the
             * network INF enters the run or leaves it. */
            netChoice = net;
            netChanged = 1;
        }
    }
    if (netChanged) {
        netChanged = 0;
        replan();
    }
    return 1;
}

/* A combo box filled with a row's choices: the mixed state its own item
 * where the controllers differ, every allowed value with its meaning, the
 * default marked; the start selected. */
static void row_fill_combo(HWND combo, const INST_ROW *r)
{
    const INST_VALUE *v = &instValues[r->Value];
    char text[256];
    INST_U32 b;
    INST_U32 cur;
    int mixed;
    int sel = -1;
    int item;

    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    cur = row_start(r, &mixed);
    if (!r->Same && r->MwState != 1) {
        item = (int)SendMessageA(combo, CB_ADDSTRING, 0,
                                 (LPARAM)(r->MwState == -1
                                              ? "Leave unchanged"
                                              : "Keep each controller's own"));
        SendMessageA(combo, CB_SETITEMDATA, item, (LPARAM)0xFFFFFFFFUL);
        if (mixed) {
            sel = item;
        }
    }
    for (b = 0; b < 32UL; b++) {
        if ((r->Mask & (1UL << b)) == 0) {
            continue;
        }
        _snprintf(text, sizeof(text) - 1, "%lu  %s%s", (unsigned long)b,
                  (b < INST_CHOICES && v->Choice[b] != NULL) ? v->Choice[b] : "",
                  b == r->Def ? " (default)" : "");
        text[sizeof(text) - 1] = '\0';
        item = (int)SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)text);
        SendMessageA(combo, CB_SETITEMDATA, item, (LPARAM)b);
        if (sel < 0 && !mixed && b == cur) {
            sel = item;
        }
    }
    if (sel < 0 && !mixed) {
        /* A value in force the list does not offer stays what it is. */
        char nine[128];
        if (inst_eng_nine_text(r->Value, cur, nine, sizeof(nine))) {
            _snprintf(text, sizeof(text) - 1, "%s", nine);
        } else {
            _snprintf(text, sizeof(text) - 1, "%lu  (current)",
                      (unsigned long)cur);
        }
        text[sizeof(text) - 1] = '\0';
        sel = (int)SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)text);
        SendMessageA(combo, CB_SETITEMDATA, sel, (LPARAM)cur);
    }
    SendMessageA(combo, CB_SETCURSEL, sel < 0 ? 0 : sel, 0);
}

/* What a choice writes (record 26 section 5.4): 1 with *v when it differs
 * from the value in force, or replaces the controllers' mixed values; 0
 * when it leaves things as they are. Stateless: a page made again reads
 * the same. */
static int choice_writes(const INST_ROW *r, int mixedPicked, INST_U32 v)
{
    if (mixedPicked) {
        return 0;
    }
    if (!r->Same && r->MwState != 1) {
        return 1;
    }
    return v != r->InForce;
}

static int combo_read(HWND combo, const INST_ROW *r, INST_U32 *v)
{
    int sel = (int)SendMessageA(combo, CB_GETCURSEL, 0, 0);
    INST_U32 data;

    if (sel < 0) {
        *v = r->InForce;
        return 0;
    }
    data = (INST_U32)(size_t)SendMessageA(combo, CB_GETITEMDATA, sel, 0);
    *v = data;
    if (r->Value == inst_value_find("RdcUsbSilentInstall") && data == 1UL &&
        choiceSet[r->Value] && choiceVal[r->Value] == 1UL) {
        return 1;   /* asked for before: Setup's own 1 leaves the list as it
                     * is, the user's puts the package's in place too */
    }
    return choice_writes(r, data == 0xFFFFFFFFUL, data);
}

typedef struct _ROWCTL {
    int Row;                /* index into rows[]                         */
    HWND Label;
    HWND Choice;
    HWND Now;
    HWND Sep;               /* the line above the row; NULL on the first  */
} ROWCTL;

/* A settings page's rows as shown: the part made now, of how many
 * (record 26 section 5.4, "The layout"). */
typedef struct _ROWPAGE {
    int Count;
    int Part;
    int Parts;
    ROWCTL R[WIZ_ROWS];
} ROWPAGE;

static ROWPAGE pageRows[2];     /* P_USB, P_TBS */
static int navBack;             /* the last move between pages was Back */

static ROWPAGE *page_rows(int page)
{
    return &pageRows[page == P_USB ? 0 : 1];
}

/* DLU to pixels for a dialog. */
static int dlu_x(HWND dlg, int x)
{
    RECT r;

    r.left = 0;
    r.top = 0;
    r.right = x;
    r.bottom = 0;
    MapDialogRect(dlg, &r);
    return r.right;
}

static int dlu_y(HWND dlg, int y)
{
    RECT r;

    r.left = 0;
    r.top = 0;
    r.right = 0;
    r.bottom = y;
    MapDialogRect(dlg, &r);
    return r.bottom;
}

/* A control at a place in pixels. */
static HWND make_px(HWND dlg, const char *cls, const char *text, DWORD style,
                    int x, int y, int w, int h, int id, HFONT font)
{
    HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             x, y, w, h, dlg, (HMENU)(size_t)id, hInst, NULL);

    if (c != NULL && font != NULL) {
        SendMessageA(c, WM_SETFONT, (WPARAM)font, FALSE);
    }
    return c;
}

/* ... and at a place in dialog units. */
static HWND make_ctl(HWND dlg, const char *cls, const char *text, DWORD style,
                     int x, int y, int w, int h, int id, HFONT font)
{
    return make_px(dlg, cls, text, style, dlu_x(dlg, x), dlu_y(dlg, y),
                   dlu_x(dlg, w), dlu_y(dlg, h), id, font);
}

/* The label of a row: the name and the one sentence of meaning. */
static void row_label(const INST_ROW *r, char *out, size_t cap)
{
    _snprintf(out, cap - 1, "%s - %s", instValues[r->Value].Name,
              instValues[r->Value].Meaning);
    out[cap - 1] = '\0';
}

/* ---- the settings pages' layout (record 26 section 5.4, "The layout") ---- */

/* A row as the layout sees it: its two texts and its kind of choice. */
typedef struct _LAYROW {
    char Label[256];
    char Now[160];
    int Range;              /* a number box, not a drop-down              */
} LAYROW;

/* A page's geometry in pixels, from its own size and font. */
typedef struct _LAYGEO {
    int X;                  /* the column                                 */
    int W;
    int HeadH;
    int RowsTop;
    int NowW;               /* the "now" column, 0 none                   */
    int LabelW;
    int Gap;                /* a label to its choice                      */
    int Sep;                /* one row to the next, the line in it        */
    int ComboH;             /* a drop-down's closed box                   */
    int EditH;
    int EditW;
    int TopH[WIZ_ROWS];     /* the label's or the "now" text's, the taller */
    int LabelH[WIZ_ROWS];
    int NowH[WIZ_ROWS];
    int RowH[WIZ_ROWS];
    int Start[WIZ_ROWS + 1];
    int Parts;
    int NoteTop;
    int NoteBottom;
} LAYGEO;

/* Text in the font selected into dc: its height wrapped at w, or (w 0) on
 * one line with its width in *wide. */
static int text_h(HDC dc, const char *text, int w, int *wide)
{
    RECT r;

    if (wide != NULL) {
        *wide = 0;
    }
    if (text[0] == '\0') {
        return 0;
    }
    r.left = 0;
    r.top = 0;
    r.right = w > 0 ? w : 32767;
    r.bottom = 0;
    DrawTextA(dc, text, -1, &r, DT_CALCRECT | DT_NOPREFIX |
              (w > 0 ? DT_WORDBREAK : DT_SINGLELINE));
    if (wide != NULL) {
        *wide = r.right - r.left;
    }
    return r.bottom - r.top;
}

/* A drop-down's closed height in a font: one made, read and destroyed. */
static int combo_closed_h(HWND dlg, HFONT font)
{
    RECT r;
    HWND c = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | CBS_DROPDOWNLIST |
                             WS_VSCROLL, 0, 0, 100, 200, dlg, (HMENU)0, hInst,
                             NULL);
    int h = dlu_y(dlg, 12);

    if (c != NULL) {
        if (font != NULL) {
            SendMessageA(c, WM_SETFONT, (WPARAM)font, FALSE);
        }
        GetWindowRect(c, &r);
        h = r.bottom - r.top;
        DestroyWindow(c);
    }
    return h;
}

/* The page's head, with the part words where it has parts. */
static void head_text(const char *head, int part, int parts, char *out,
                      size_t cap)
{
    if (parts > 1) {
        _snprintf(out, cap - 1, "%s (page %d of %d)", head, part + 1, parts);
    } else {
        _snprintf(out, cap - 1, "%s", head);
    }
    out[cap - 1] = '\0';
}

static void lay_measure(HWND dlg, HFONT font, const LAYROW *lr, int n,
                        const char *head, LAYGEO *g)
{
    RECT page;
    HDC dc;
    HFONT old;
    char text[600];
    int widest = 0;
    int tallest = 0;
    int least;
    int i;
    int w;

    memset(g, 0, sizeof(*g));
    GetClientRect(dlg, &page);
    g->X = dlu_x(dlg, 8);
    g->W = page.right - 2 * g->X;
    g->Gap = dlu_y(dlg, 2);
    g->Sep = dlu_y(dlg, 9);
    g->EditH = dlu_y(dlg, 12);
    g->EditW = dlu_x(dlg, 60);
    g->ComboH = combo_closed_h(dlg, font);
    dc = GetDC(dlg);
    old = font != NULL ? (HFONT)SelectObject(dc, font) : NULL;
    /* The widest part words a page of n rows can have, so the head does
     * not grow once the split is decided. */
    head_text(head, n - 1, n, text, sizeof(text));
    g->HeadH = text_h(dc, text, g->W, NULL);
    g->RowsTop = dlu_y(dlg, 2) + g->HeadH + dlu_y(dlg, 4);
    for (i = 0; i < n; i++) {
        text_h(dc, lr[i].Now, 0, &w);
        if (w > widest) {
            widest = w;
        }
    }
    g->NowW = wiz_lay_now_col(widest, g->W);
    g->LabelW = g->NowW > 0 ? g->W - g->NowW - dlu_x(dlg, 6) : g->W;
    for (i = 0; i < n; i++) {
        g->LabelH[i] = text_h(dc, lr[i].Label, g->LabelW, NULL);
        g->NowH[i] = g->NowW > 0 ? text_h(dc, lr[i].Now, g->NowW, NULL) : 0;
        g->TopH[i] = g->LabelH[i] > g->NowH[i] ? g->LabelH[i] : g->NowH[i];
        g->RowH[i] = g->TopH[i] + g->Gap + (lr[i].Range ? g->EditH
                                                         : g->ComboH);
    }
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(dlg, dc);
    g->NoteBottom = page.bottom - dlu_y(dlg, 4);
    /* Six lines at least where the rows allow (a part of two or more
     * rows always does); a lone tall row takes from it down to three
     * (owner: no scrolling box of two lines). */
    least = box_lines_h(dlg, IDC_S_NOTE, 6);
    g->Parts = wiz_lay_split(g->RowH, n, g->Sep, g->NoteBottom - least -
                             dlu_y(dlg, 6) - g->RowsTop, WIZ_LAY_PER_PART,
                             g->Start, WIZ_ROWS + 1);
    for (i = 0; i < g->Parts; i++) {
        w = wiz_lay_part_h(g->RowH, g->Start[i], g->Start[i + 1], g->Sep);
        if (w > tallest) {
            tallest = w;
        }
    }
    g->NoteTop = wiz_lay_note_top(g->RowsTop, tallest, dlu_y(dlg, 6),
                                  g->NoteBottom,
                                  box_lines_h(dlg, IDC_S_NOTE, 3));
}

/* One row made at y: the line above it (not on a part's first), the
 * label, the choice under the taller of the label and the "now" text, the
 * "now" text at the right of the label's line. */
static void lay_row(HWND dlg, const LAYGEO *g, const LAYROW *lr, int i,
                    int y, int first, HFONT font, int id, ROWCTL *rc)
{
    int cy = y + g->TopH[i] + g->Gap;

    /* The line between rows, with a gap above and below it: a label is
     * not read as the title of the choice above it (owner). */
    rc->Sep = first ? NULL : make_px(dlg, "STATIC", "", SS_ETCHEDHORZ, g->X,
                                     y - (g->Sep + 2) / 2, g->W, 2, id + 3,
                                     NULL);
    rc->Label = make_px(dlg, "STATIC", lr->Label, SS_LEFT | SS_NOPREFIX, g->X,
                        y, g->LabelW, g->LabelH[i], id, font);
    if (lr->Range) {
        rc->Choice = make_px(dlg, "EDIT", "", WS_BORDER | WS_TABSTOP |
                             ES_AUTOHSCROLL | ES_NUMBER, g->X, cy, g->EditW,
                             g->EditH, id + 1, font);
    } else {
        /* The height given is the closed box and the open list. */
        rc->Choice = make_px(dlg, "COMBOBOX", "", CBS_DROPDOWNLIST |
                             WS_VSCROLL | WS_TABSTOP, g->X, cy, g->W,
                             g->ComboH + dlu_y(dlg, 80), id + 1, font);
    }
    rc->Now = make_px(dlg, "STATIC", lr->Now, SS_RIGHT | SS_NOPREFIX,
                      g->X + g->W - g->NowW, y, g->NowW, g->NowH[i], id + 2,
                      font);
}

static void rows_clear(ROWPAGE *rp)
{
    int i;

    for (i = 0; i < rp->Count; i++) {
        DestroyWindow(rp->R[i].Label);
        DestroyWindow(rp->R[i].Choice);
        DestroyWindow(rp->R[i].Now);
        if (rp->R[i].Sep != NULL) {
            DestroyWindow(rp->R[i].Sep);
        }
    }
    rp->Count = 0;
}

/* A settings page laid out: the head, the rows of the part shown made
 * (row k's Row is ids[k]), the note and "Advanced..." placed; the caller
 * fills the choices. part: 0 the first, -1 the last. */
static void lay_page(HWND dlg, ROWPAGE *rp, const LAYROW *lr, const int *ids,
                     int n, const char *head, int part)
{
    HFONT font = (HFONT)SendMessageA(dlg, WM_GETFONT, 0, 0);
    LAYGEO g;
    char text[600];
    int btnW = dlu_x(dlg, 60);
    int btnH = dlu_y(dlg, 14);
    int y;
    int i;

    rows_clear(rp);
    lay_measure(dlg, font, lr, n, head, &g);
    rp->Parts = g.Parts > 0 ? g.Parts : 1;
    rp->Part = wiz_lay_part(part, rp->Parts);
    head_text(head, rp->Part, rp->Parts, text, sizeof(text));
    SetDlgItemTextA(dlg, IDC_S_HEAD, text);
    SetWindowPos(GetDlgItem(dlg, IDC_S_HEAD), NULL, g.X, dlu_y(dlg, 2), g.W,
                 g.HeadH, SWP_NOZORDER | SWP_NOACTIVATE);
    y = g.RowsTop;
    for (i = g.Parts > 0 ? g.Start[rp->Part] : 0;
         g.Parts > 0 && i < g.Start[rp->Part + 1]; i++) {
        ROWCTL *rc = &rp->R[rp->Count];
        lay_row(dlg, &g, &lr[i], i, y, rp->Count == 0, font,
                IDC_ROW_BASE + IDC_ROW_STRIDE * rp->Count, rc);
        rc->Row = ids[i];
        rp->Count++;
        y += g.RowH[i] + g.Sep;
    }
    SetWindowPos(GetDlgItem(dlg, IDC_S_NOTE), NULL, g.X, g.NoteTop,
                 g.W - btnW - dlu_x(dlg, 6), g.NoteBottom - g.NoteTop,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(GetDlgItem(dlg, IDC_S_ADVANCED), NULL, g.X + g.W - btnW,
                 g.NoteBottom - btnH, btnW, btnH, SWP_NOZORDER |
                 SWP_NOACTIVATE);
}

/* What an open list adds to its longest entry: its frame, its scroll bar
 * and 4 dialog units. */
static int combo_extra(HWND combo)
{
    return 2 * GetSystemMetrics(SM_CXEDGE) + GetSystemMetrics(SM_CXVSCROLL) +
           dlu_x(GetParent(combo), 4);
}

/* A drop-down's open list as wide as its longest entry, measured in the
 * box's own font, with the list's frame and scroll bar. */
static void combo_fit(HWND combo)
{
    char text[320];
    HFONT f = (HFONT)SendMessageA(combo, WM_GETFONT, 0, 0);
    HDC dc = GetDC(combo);
    HFONT old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    RECT r;
    RECT work;
    SIZE sz;
    int longest = 0;
    int n = (int)SendMessageA(combo, CB_GETCOUNT, 0, 0);
    int len;
    int i;

    for (i = 0; i < n; i++) {
        len = (int)SendMessageA(combo, CB_GETLBTEXTLEN, (WPARAM)i, 0);
        if (len <= 0 || len >= (int)sizeof(text)) {
            continue;
        }
        SendMessageA(combo, CB_GETLBTEXT, (WPARAM)i, (LPARAM)text);
        if (GetTextExtentPoint32A(dc, text, len, &sz) && sz.cx > longest) {
            longest = sz.cx;
        }
    }
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(combo, dc);
    GetWindowRect(combo, &r);
    if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0)) {
        work.left = 0;
        work.right = GetSystemMetrics(SM_CXSCREEN);
    }
    SendMessageA(combo, CB_SETDROPPEDWIDTH,
                 (WPARAM)wiz_lay_drop_w(longest, combo_extra(combo),
                                        r.right - r.left,
                                        work.right - work.left), 0);
}

/* A row of the drivers' values as the layout sees it. */
static void row_texts(const INST_ROW *r, LAYROW *lr)
{
    row_label(r, lr->Label, sizeof(lr->Label));
    if (r->Greyed) {
        /* Shown, not hidden, so the page reads the same on every system
         * (owner); row_read never takes it. */
        _snprintf(lr->Now, sizeof(lr->Now) - 1, "(%s)",
                  inst_value_only(r->Value));
        lr->Now[sizeof(lr->Now) - 1] = '\0';
    } else {
        row_now(r, lr->Now, sizeof(lr->Now));
    }
    lr->Range = instValues[r->Value].Hi != 0;
}

/* A made row's choice filled: the number, or the list (its open width
 * fitted); greyed with its label where the row is another system's. */
static void row_choice(const ROWCTL *rc)
{
    const INST_ROW *r = &rows[rc->Row];
    char text[32];

    if (instValues[r->Value].Hi != 0) {
        int mixed;
        INST_U32 start = row_start(r, &mixed);
        /* Empty: each controller keeps its own (the mixed state). */
        if (mixed) {
            text[0] = '\0';
        } else {
            _snprintf(text, sizeof(text) - 1, "%lu", (unsigned long)start);
            text[sizeof(text) - 1] = '\0';
        }
        SetWindowTextA(rc->Choice, text);
    } else {
        row_fill_combo(rc->Choice, r);
        combo_fit(rc->Choice);
    }
    if (r->Greyed) {
        EnableWindow(rc->Label, FALSE);
        EnableWindow(rc->Choice, FALSE);
    }
}

/* What a row's choice says now: 1 written (value in *v), 0 left as it is.
 * A range's text that does not parse, or lies outside it, is 0 with *v
 * the text's number (the page says so). */
/* 1 the row's value written (*v), 0 not written, -1 a range row's text
 * that is not a number in its range (ES_NUMBER filters typing, not a
 * paste). */
static int row_read(const ROWCTL *rc, INST_U32 *v)
{
    const INST_ROW *r = &rows[rc->Row];
    char text[32];

    if (r->Greyed) {
        *v = r->InForce;
        return 0;
    }
    if (instValues[r->Value].Hi != 0) {
        *v = r->InForce;
        if (GetWindowTextLengthA(rc->Choice) >= (int)sizeof(text)) {
            return -1;
        }
        GetWindowTextA(rc->Choice, text, sizeof(text));
        if (text[0] == '\0') {
            return 0;
        }
        if (!inst_parse_dec(text, v) ||
            !inst_value_in_range(r->Value, *v)) {
            *v = r->InForce;
            return -1;
        }
        return choice_writes(r, 0, *v);
    }
    return combo_read(rc->Choice, r, v);
}

static void settings_note(HWND dlg, int page, int i)
{
    ROWPAGE *rp = page_rows(page);
    char note[4096];
    int later = inst_eng_tb_ports() ? INST_PT_TB_LATER_ROUTER :
                                      INST_PT_TB_LATER;

    if (page == P_TBS && !tbPresent && i < 0) {
        SetDlgItemTextA(dlg, IDC_S_NOTE, inst_page_text(later));
    } else if (i >= 0 && i < rp->Count) {
        row_note(&rows[rp->R[i].Row], note, sizeof(note));
        if (page == P_TBS && !tbPresent) {
            strncat(note, " ", sizeof(note) - strlen(note) - 1);
            strncat(note, inst_page_text(later),
                    sizeof(note) - strlen(note) - 1);
        }
        SetDlgItemTextA(dlg, IDC_S_NOTE, note);
    } else {
        SetDlgItemTextA(dlg, IDC_S_NOTE, "");
    }
}

/* A settings page shown at a part (0 the first, -1 the last). */
static void settings_fill(HWND dlg, int page, int part)
{
    ROWPAGE *rp = page_rows(page);
    LAYROW lr[WIZ_ROWS];
    int idx[WIZ_ROWS];
    int n;
    int i;
    int adv;

    n = rows_for(page, 0, idx, WIZ_ROWS);
    for (i = 0; i < n; i++) {
        row_texts(&rows[idx[i]], &lr[i]);
    }
    lay_page(dlg, rp, lr, idx, n, inst_page_text(page == P_USB ? INST_PT_USB
                                                               : INST_PT_TBSET),
             part);
    for (i = 0; i < rp->Count; i++) {
        row_choice(&rp->R[i]);
    }
    adv = rows_for(page, 1, idx, WIZ_ROWS);
    ShowWindow(GetDlgItem(dlg, IDC_S_ADVANCED), adv > 0 ? SW_SHOW : SW_HIDE);
    settings_note(dlg, page, rp->Count > 0 ? 0 : -1);
}

/* Leaving a page: each row's choice taken. 0 when a range's text is not
 * in its range (said; the page stays). */
static int settings_leave(HWND dlg, int page)
{
    ROWPAGE *rp = page_rows(page);
    int i;
    INST_U32 v;

    for (i = 0; i < rp->Count; i++) {
        const INST_ROW *r = &rows[rp->R[i].Row];
        int got;
        if (r->Greyed) {
            choiceSet[r->Value] = 0;
            continue;
        }
        got = row_read(&rp->R[i], &v);
        if (got > 0) {
            choiceSet[r->Value] = 1;
            choiceVal[r->Value] = v;
        } else if (got < 0) {
            char text[256];
            char range[64];
            inst_value_range_text(r->Value, range, sizeof(range));
            _snprintf(text, sizeof(text) - 1, "%s must be %s.",
                      instValues[r->Value].Name, range);
            text[sizeof(text) - 1] = '\0';
            MessageBoxA(dlg, text, "RDC USB Setup", MB_OK | MB_ICONWARNING);
            return 0;
        } else {
            choiceSet[r->Value] = 0;
        }
    }
    return 1;
}

/* ---- the Advanced dialog (record 26 section 5.4) --------------------------- */

/* A list of the page's never-asked values; the one selected shown whole
 * below it with its choice. The choices are kept apart and taken at OK. */
static int advPage;
static int advIdx[INST_MAX_VALUES];
static int advCount;
static int advCur = -1;
static int advSet[INST_MAX_VALUES];
static INST_U32 advVal[INST_MAX_VALUES];
static HWND advWnd;             /* the dialog while it is open */
/* Task 49.38: a header item above each group (instValues[]'s Group), so
 * the list's items are the rows and the headers: row i's item, and an
 * item's row (-1 a header). */
static int advItem[INST_MAX_VALUES];
static char advText[INST_MAX_VALUES][INST_TEXT_CHARS];
static char advShown[INST_TEXT_CHARS];  /* the text row's box as shown */
static int advRowOf[2 * INST_MAX_VALUES];
static int advItems;

static void adv_cell(HWND lv, int i)
{
    const INST_ROW *r = &rows[advIdx[i]];
    char text[160];

    if (r->Greyed) {
        _snprintf(text, sizeof(text) - 1, "(%s)", inst_value_only(r->Value));
    } else if (advSet[i] && instValues[r->Value].Kind == INST_VK_TEXT) {
        _snprintf(text, sizeof(text) - 1, "%s (will be saved)", advText[i]);
    } else if (advSet[i]) {
        _snprintf(text, sizeof(text) - 1, "%lu (will be saved)",
                  (unsigned long)advVal[i]);
    } else {
        row_now(r, text, sizeof(text));
    }
    text[sizeof(text) - 1] = '\0';
    ListView_SetItemText(lv, advItem[i], 1, text);
}

/* The selected row's choice read into advSet/advVal. 0 when a range's
 * text is out of its range (said). */
static int adv_take(HWND dlg)
{
    const INST_ROW *r;
    char text[80];
    INST_U32 v;

    if (advCur < 0) {
        return 1;
    }
    r = &rows[advIdx[advCur]];
    if (r->Greyed) {
        advSet[advCur] = 0;
        return 1;
    }
    if (instValues[r->Value].Kind == INST_VK_TEXT) {
        char t[INST_TEXT_CHARS + 2];
        GetDlgItemTextA(dlg, IDC_A_EDIT, t, sizeof(t));
        if (GetWindowTextLengthA(GetDlgItem(dlg, IDC_A_EDIT)) >=
                INST_TEXT_CHARS ||
            !inst_bdf_list_ok(t)) {
            MessageBoxA(dlg, "RdcUsbCmTunnelBridge takes auto, or up to 4 "
                        "bb:dd.f separated by commas (bb and dd hex, dd up "
                        "to 1F, f 0 to 7).", instValues[r->Value].Name,
                        MB_OK | MB_ICONWARNING);
            return 0;
        }
        if (t[0] == '\0') {
            inst_copy(t, "auto", sizeof(t));
        }
        /* Staged only when the text is changed from the one shown: a
         * controller's own list is never replaced by a row merely viewed
         * (the value in force is read machine-wide alone). */
        if (inst_eq(t, advShown) ||
            (inst_bdf_auto(t) && inst_bdf_auto(advShown))) {
            return 1;   /* as shown: a pending text stays pending */
        }
        advSet[advCur] = !(inst_eq(t, r->Text) && r->MwState == 1);
        inst_copy(advText[advCur], t, sizeof(advText[0]));
        adv_cell(GetDlgItem(dlg, IDC_LIST), advCur);
        return 1;
    }
    if (instValues[r->Value].Hi != 0) {
        GetDlgItemTextA(dlg, IDC_A_EDIT, text, sizeof(text));
        if (text[0] == '\0') {
            /* The mixed state, or nothing typed: left as it is. */
            advSet[advCur] = 0;
            advVal[advCur] = r->InForce;
            adv_cell(GetDlgItem(dlg, IDC_LIST), advCur);
            return 1;
        }
        if (GetWindowTextLengthA(GetDlgItem(dlg, IDC_A_EDIT)) >=
                (int)sizeof(text) ||
            !inst_parse_dec(text, &v) ||
            !inst_value_in_range(r->Value, v) ||
            !inst_eng_value_allowed(r->Value, v)) {
            char range[64];
            inst_eng_range_text(r->Value, range, sizeof(range));
            _snprintf(text, sizeof(text) - 1, "%s.", range);
            text[sizeof(text) - 1] = '\0';
            MessageBoxA(dlg, text, instValues[r->Value].Name, MB_OK |
                        MB_ICONWARNING);
            return 0;
        }
        advSet[advCur] = choice_writes(r, 0, v);
    } else {
        advSet[advCur] = combo_read(GetDlgItem(dlg, IDC_A_CHOICE), r, &v);
    }
    advVal[advCur] = v;
    adv_cell(GetDlgItem(dlg, IDC_LIST), advCur);
    return 1;
}

static void adv_show(HWND dlg, int i)
{
    const INST_ROW *r = &rows[advIdx[i]];
    char note[4096];
    char text[32];
    int hadSet = choiceSet[r->Value];
    INST_U32 hadVal = choiceVal[r->Value];
    int mixed;

    advCur = i;
    row_note(r, note, sizeof(note));
    set_edit(dlg, IDC_A_TEXT, note);
    /* The choice shown starts at what is pending for the row; the pages'
     * own record is put back at once (Cancel keeps nothing). */
    choiceSet[r->Value] = advSet[i];
    choiceVal[r->Value] = advVal[i];
    {
        /* A text row takes any character (task 49.38); a number box digits
         * only, as the template says. */
        HWND e = GetDlgItem(dlg, IDC_A_EDIT);
        LONG st = GetWindowLongA(e, GWL_STYLE);
        if (instValues[r->Value].Kind == INST_VK_TEXT) {
            SetWindowLongA(e, GWL_STYLE, st & ~(LONG)ES_NUMBER);
        } else {
            SetWindowLongA(e, GWL_STYLE, st | (LONG)ES_NUMBER);
        }
    }
    if (instValues[r->Value].Kind == INST_VK_TEXT) {
        inst_copy(advShown, advSet[i] ? advText[i] : r->Text,
                  sizeof(advShown));
        SetDlgItemTextA(dlg, IDC_A_EDIT, advShown);
        ShowWindow(GetDlgItem(dlg, IDC_A_EDIT), SW_SHOW);
        ShowWindow(GetDlgItem(dlg, IDC_A_CHOICE), SW_HIDE);
    } else if (instValues[r->Value].Hi != 0) {
        INST_U32 start = row_start(r, &mixed);
        if (mixed) {
            text[0] = '\0';
        } else {
            _snprintf(text, sizeof(text) - 1, "%lu", (unsigned long)start);
            text[sizeof(text) - 1] = '\0';
        }
        SetDlgItemTextA(dlg, IDC_A_EDIT, text);
        ShowWindow(GetDlgItem(dlg, IDC_A_EDIT), SW_SHOW);
        ShowWindow(GetDlgItem(dlg, IDC_A_CHOICE), SW_HIDE);
    } else {
        row_fill_combo(GetDlgItem(dlg, IDC_A_CHOICE), r);
        combo_fit(GetDlgItem(dlg, IDC_A_CHOICE));
        ShowWindow(GetDlgItem(dlg, IDC_A_CHOICE), SW_SHOW);
        ShowWindow(GetDlgItem(dlg, IDC_A_EDIT), SW_HIDE);
    }
    EnableWindow(GetDlgItem(dlg, IDC_A_LABEL), !r->Greyed);
    EnableWindow(GetDlgItem(dlg, IDC_A_CHOICE), !r->Greyed);
    EnableWindow(GetDlgItem(dlg, IDC_A_EDIT), !r->Greyed);
    choiceSet[r->Value] = hadSet;
    choiceVal[r->Value] = hadVal;
}

static WIZ_DLGRET CALLBACK adv_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    HWND lv;
    LVCOLUMNA c;
    LVITEMA it;
#ifndef RDCU_EARLY_WIZ
    NMHDR *nm;
#endif
    int i;

    switch (msg) {
    case WM_DESTROY:
        if (advWnd == dlg) {
            advWnd = NULL;
        }
        break;
    case WM_INITDIALOG:
        advWnd = dlg;
        SetDlgItemTextA(dlg, IDC_A_HEAD, inst_page_text(INST_PT_ADVANCED));
        lv = GetDlgItem(dlg, IDC_LIST);
        memset(&c, 0, sizeof(c));
        c.mask = LVCF_TEXT | LVCF_WIDTH;
        c.cx = dlu_x(dlg, 140);
        c.pszText = "Value";
        ListView_InsertColumn(lv, 0, &c);
        c.cx = dlu_x(dlg, 150);
        c.pszText = "Setting";
        ListView_InsertColumn(lv, 1, &c);
        advCount = rows_for(advPage, 1, advIdx, INST_MAX_VALUES);
        advItems = 0;
        for (i = 0; i < advCount; i++) {
            const INST_ROW *r = &rows[advIdx[i]];
            const char *g = instValues[r->Value].Group;
            int mixed;
            advSet[i] = choiceSet[r->Value];
            advVal[i] = advSet[i] ? choiceVal[r->Value]
                                  : row_start(r, &mixed);
            inst_copy(advText[i], advSet[i] ? choiceText[r->Value] : r->Text,
                      sizeof(advText[0]));
            if (g != NULL &&
                (i == 0 || instValues[rows[advIdx[i - 1]].Value].Group ==
                               NULL ||
                 strcmp(g, instValues[rows[advIdx[i - 1]].Value].Group) !=
                     0)) {
                memset(&it, 0, sizeof(it));
                it.mask = LVIF_TEXT;
                it.iItem = advItems;
                it.pszText = (char *)g;
                ListView_InsertItem(lv, &it);
                advRowOf[advItems++] = -1;
            }
            memset(&it, 0, sizeof(it));
            it.mask = LVIF_TEXT;
            it.iItem = advItems;
            it.pszText = (char *)instValues[r->Value].Name;
            ListView_InsertItem(lv, &it);
            advItem[i] = advItems;
            advRowOf[advItems++] = i;
            adv_cell(lv, i);
        }
        advCur = -1;
        if (advCount > 0) {
            ListView_SetItemState(lv, advItem[0], LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
            adv_show(dlg, 0);
        }
        return TRUE;
#ifndef RDCU_EARLY_WIZ
    case WM_NOTIFY:
        nm = (NMHDR *)lp;
        if (nm->idFrom == IDC_LIST && nm->code == LVN_ITEMCHANGING) {
            /* A value refused keeps its row selected, as in Stor98's
             * dialog: the change is vetoed before the selection moves, so
             * the highlight never leaves the row the pane edits. */
            NMLISTVIEW *nl = (NMLISTVIEW *)lp;
            if ((nl->uNewState & LVIS_SELECTED) &&
                !(nl->uOldState & LVIS_SELECTED) &&
                (advCur < 0 || nl->iItem != advItem[advCur]) &&
                !adv_take(dlg)) {
                SET_RESULT(dlg, TRUE);
                return TRUE;
            }
        }
        if (nm->idFrom == IDC_LIST && nm->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *nl = (NMLISTVIEW *)lp;
            if ((nl->uNewState & LVIS_SELECTED) && nl->iItem >= 0 &&
                nl->iItem < advItems) {
                int row = advRowOf[nl->iItem];
                if (row >= 0 && row != advCur) {
                    adv_show(dlg, row);     /* taken at the change */
                } else if (row < 0) {
                    /* A group's header: no setting until one is chosen. */
                    advCur = -1;
                    set_edit(dlg, IDC_A_TEXT, "Select a setting.");
                    EnableWindow(GetDlgItem(dlg, IDC_A_CHOICE), FALSE);
                    EnableWindow(GetDlgItem(dlg, IDC_A_EDIT), FALSE);
                }
            }
        }
        break;
#endif
    case WM_HELP:
        /* F1: as the Help button (record 26 section 5.10); nothing under
         * a message box of this dialog's, which leaves it disabled. */
        if (IsWindowEnabled(dlg)) {
            SendMessageA(dlg, WM_COMMAND, IDHELP, 0);
        }
        return TRUE;
    case WM_COMMAND:
#ifdef RDCU_EARLY_WIZ
        if (LOWORD(wp) == IDC_LIST && HIWORD(wp) == LBN_SELCHANGE) {
            lv = (HWND)lp;
            i = (int)SendMessageA(lv, LB_GETCURSEL, 0, 0);
            if (i >= 0 && i < advItems) {
                int row = advRowOf[i];

                if (advCur >= 0 && row != advCur && !adv_take(dlg)) {
                    SendMessageA(lv, LB_SETCURSEL, advItem[advCur], 0);
                } else if (row >= 0 && row != advCur) {
                    adv_show(dlg, row);
                } else if (row < 0) {
                    advCur = -1;
                    set_edit(dlg, IDC_A_TEXT, "Select a setting.");
                    EnableWindow(GetDlgItem(dlg, IDC_A_CHOICE), FALSE);
                    EnableWindow(GetDlgItem(dlg, IDC_A_EDIT), FALSE);
                }
            }
            return TRUE;
        }
#endif
        if (LOWORD(wp) == IDC_A_CHOICE && HIWORD(wp) == CBN_SELCHANGE) {
            adv_take(dlg);
            return TRUE;
        }
        if (LOWORD(wp) == IDHELP) {
            help_show(dlg, inst_help_topic(adv_help_kind(advPage), 0,
                                           INST_FV_RESTART));
            return TRUE;
        }
        if (LOWORD(wp) == IDOK) {
            if (!adv_take(dlg)) {
                return TRUE;
            }
            for (i = 0; i < advCount; i++) {
                int value = rows[advIdx[i]].Value;
                choiceSet[value] = advSet[i];
                choiceVal[value] = advVal[i];
                inst_copy(choiceText[value], advText[i],
                          sizeof(choiceText[0]));
            }
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            /* Nothing of the dialog is kept. */
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    default:
        break;
    }
    return FALSE;
}

/* ---- the Settings dialog (record 26 section 5.0, draft 35) ----------------- */

/* A property sheet of its own, a tab per component in the run, each tab one
 * part of its main rows at a time and its Advanced button. */
static int setApplied;

/* A tab's "More >" button, left of Advanced, only when its rows take more
 * than one part; the note narrowed to make room. */
static void tab_part_btn(HWND dlg, int page)
{
    ROWPAGE *rp = page_rows(page);
    HWND b = GetDlgItem(dlg, IDC_S_PART);
    HWND a = GetDlgItem(dlg, IDC_S_ADVANCED);
    HWND n = GetDlgItem(dlg, IDC_S_NOTE);
    RECT ra;
    RECT rn;
    POINT pa;
    POINT pn;
    int gap = dlu_x(dlg, 6);
    int w;

    if (rp->Parts <= 1) {
        ShowWindow(b, SW_HIDE);
        return;
    }
    GetWindowRect(a, &ra);
    GetWindowRect(n, &rn);
    pa.x = ra.left;
    pa.y = ra.top;
    pn.x = rn.left;
    pn.y = rn.top;
    ScreenToClient(dlg, &pa);
    ScreenToClient(dlg, &pn);
    w = ra.right - ra.left;
    SetWindowPos(b, NULL, pa.x - w - gap, pa.y, w, ra.bottom - ra.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(n, NULL, pn.x, pn.y, pa.x - w - 2 * gap - pn.x,
                 rn.bottom - rn.top, SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(b, SW_SHOW);
}

static void tab_fill(HWND dlg, int page, int part)
{
    settings_fill(dlg, page, part);
    tab_part_btn(dlg, page);
}

/* The tab's choices taken: 0 when a range's text is out of its range. */
static int tab_leave(HWND dlg, int page)
{
    return settings_leave(dlg, page);
}

/* The sheet's OK the default button of a tab (record 26 section 5.4.2,
 * draft 67): neither "Advanced..." nor "More >" keeps the default style
 * its first focus gave it. */
static void tab_ok_default(HWND dlg)
{
    HWND b;
    int k;

    SendMessageA(GetParent(dlg), DM_SETDEFID, (WPARAM)IDOK, 0);
    for (k = 0; k < 2; k++) {
        b = GetDlgItem(dlg, k == 0 ? IDC_S_ADVANCED : IDC_S_PART);
        if (b != NULL) {
            SendMessageA(b, BM_SETSTYLE, (WPARAM)BS_PUSHBUTTON, TRUE);
        }
    }
}

/* A Settings tab's first focus (draft 67): where the sheet left it on the
 * tab's "Advanced..." or "More >", its first row that can be changed,
 * else the sheet's OK, so Enter at once presses OK. A focus put anywhere
 * else (the tab strip, a row) is kept, and a tab no longer the current
 * one is left alone. */
static void tab_first_focus(HWND dlg, int page)
{
    HWND f = NULL;
    HWND now = GetFocus();
    ROWPAGE *rp = page_rows(page);
    int i;

    if (PropSheet_GetCurrentPageHwnd(GetParent(dlg)) != dlg ||
        (now != GetDlgItem(dlg, IDC_S_ADVANCED) &&
         now != GetDlgItem(dlg, IDC_S_PART))) {
        return;
    }
    for (i = 0; i < rp->Count && f == NULL; i++) {
        if (rp->R[i].Choice != NULL && IsWindowVisible(rp->R[i].Choice) &&
            IsWindowEnabled(rp->R[i].Choice)) {
            f = rp->R[i].Choice;
        }
    }
    if (f == NULL) {
        f = GetDlgItem(GetParent(dlg), IDOK);
    }
    if (f != NULL) {
        SetFocus(f);
    }
    tab_ok_default(dlg);
}

/* A tab button's press that is Enter while the button does not have the
 * focus, the dialog manager's default press: taken as the sheet's OK. */
static int tab_enter_is_ok(HWND dlg, int id)
{
    if (GetKeyState(VK_RETURN) < 0 && GetFocus() != GetDlgItem(dlg, id)) {
        tab_ok_default(dlg);
        PropSheet_PressButton(GetParent(dlg), PSBTN_OK);
        return 1;
    }
    return 0;
}

static WIZ_DLGRET CALLBACK tab_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    int page = GET_PAGE(dlg);
    NMHDR *nm;

    switch (msg) {
    case WM_INITDIALOG:
        page = (int)((PROPSHEETPAGEA *)lp)->lParam;
        SET_PAGE(dlg, page);
        tab_fill(dlg, page, 0);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_S_PART:
            if (tab_enter_is_ok(dlg, IDC_S_PART)) {
                return TRUE;
            }
            if (tab_leave(dlg, page)) {
                ROWPAGE *rp = page_rows(page);
                tab_fill(dlg, page, (rp->Part + 1) % rp->Parts);
            }
            return TRUE;
        case IDC_S_ADVANCED:
            if (tab_enter_is_ok(dlg, IDC_S_ADVANCED)) {
                return TRUE;
            }
            if (!settings_leave(dlg, page)) {
                return TRUE;
            }
            advPage = page;
            DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_ADVANCED), dlg,
                            adv_proc, 0);
            return TRUE;
        default:
            if (HIWORD(wp) == CBN_SETFOCUS ||
                HIWORD(wp) == CBN_SELCHANGE ||
                HIWORD(wp) == EN_SETFOCUS) {
                ROWPAGE *rp = page_rows(page);
                int i;
                for (i = 0; i < rp->Count; i++) {
                    if ((HWND)lp == rp->R[i].Choice) {
                        settings_note(dlg, page, i);
                    }
                }
            }
            break;
        }
        break;
    case WM_NOTIFY:
        nm = (NMHDR *)lp;
        switch (nm->code) {
        case PSN_SETACTIVE:
            tab_ok_default(dlg);
            /* After the sheet's own focus for the tab. */
            PostMessageA(dlg, WM_APP_TABFOCUS, 0, 0);
            SET_RESULT(dlg, 0);
            return TRUE;
        case PSN_KILLACTIVE:
            SET_RESULT(dlg, tab_leave(dlg, page) ? FALSE : TRUE);
            return TRUE;
        case PSN_APPLY:
            if (!tab_leave(dlg, page)) {
                SET_RESULT(dlg, PSNRET_INVALID_NOCHANGEPAGE);
                return TRUE;
            }
            setApplied = 1;
            SET_RESULT(dlg, PSNRET_NOERROR);
            return TRUE;
        case PSN_HELP:
            /* The tab's help, owned by the Settings sheet (section 5.10). */
            help_show(GetParent(dlg),
                      inst_help_topic(helpKind[page], 0, INST_FV_RESTART));
            return TRUE;
        default:
            break;
        }
        break;
    case WM_HELP:
        /* F1 on the tab's controls: the sheet's, as on its buttons. */
        sheet_help(GetParent(dlg));
        return TRUE;
    case WM_APP_TABFOCUS:
        tab_first_focus(dlg, page);
        return TRUE;
    default:
        break;
    }
    return FALSE;
}

/* Settings... on a page (record 26 section 5.4.2): the Components page's
 * opens the USB tab (SET_USB), the Thunderbolt and USB4 page's the
 * Thunderbolt and Stor98 tabs (SET_TB). The page's boxes handed to the
 * engine first, so the tabs are those of the components ticked now; OK
 * keeps the choices, Cancel restores them as they stood when this opening
 * began. */
#define SET_USB 1
#define SET_TB  2

/* The tabs a caller's sheet holds, as bits 1 USB, 2 Thunderbolt / USB4:
 * the Components page's the USB tab where the USB drivers are ticked and
 * it has a row; the Thunderbolt and USB4 page's the Thunderbolt tab. */
static int set_tabs(int set, int usb, int usbRows, int tb)
{
    if (set == SET_USB) {
        return usb && usbRows ? 1 : 0;
    }
    if (set == SET_TB) {
        return tb ? 2 : 0;
    }
    return 0;
}

static void settings_open(HWND comp, int set)
{
    static const char *const title[2] = { "USB", "Thunderbolt / USB4" };
    static const int pg[2] = { P_USB, P_TBS };
    static int keepSet[INST_MAX_VALUES];
    static INST_U32 keepVal[INST_MAX_VALUES];
    static char keepText[INST_MAX_VALUES][INST_TEXT_CHARS];
    PROPSHEETPAGEA p[2];
    HPROPSHEETPAGE hp[2];
    PROPSHEETHEADERA h;
    int tabs;
    int n = 0;
    int i;

    if (set == SET_USB) {
        comp_take(comp);
    } else if (!tbt_leave(comp, 0)) {
        return;
    }
    tabs = set_tabs(set, usbChoice, set_usb_rows(), tbChoice);
    for (i = 0; i < 2; i++) {
        int in = (tabs >> i) & 1;
        if (!in) {
            continue;
        }
        memset(&p[n], 0, sizeof(p[n]));
        p[n].dwSize = PROPSHEETPAGEA_V1_SIZE;
        p[n].dwFlags = PSP_USETITLE | PSP_HASHELP;
        p[n].hInstance = hInst;
        p[n].pszTemplate = MAKEINTRESOURCEA(IDD_SETTINGS);
        p[n].pszTitle = title[i];
        p[n].pfnDlgProc = tab_proc;
        p[n].lParam = pg[i];
        hp[n] = CreatePropertySheetPageA(&p[n]);
        if (hp[n] == NULL) {
            while (n > 0) {
                DestroyPropertySheetPage(hp[--n]);
            }
            return;
        }
        n++;
    }
    if (n == 0) {
        MessageBoxA(GetParent(comp), "The selected components have no "
                    "settings on this computer.", "RDC USB Setup",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    memcpy(keepSet, choiceSet, sizeof(keepSet));
    memcpy(keepVal, choiceVal, sizeof(keepVal));
    memcpy(keepText, choiceText, sizeof(keepText));
    memset(&h, 0, sizeof(h));
    /* Older COMCTL32 requires the version 1 header size. */
    h.dwSize = PROPSHEETHEADERA_V1_SIZE;
    h.dwFlags = PSH_NOAPPLYNOW | PSH_HASHELP | PSH_USECALLBACK;
    h.pfnCallback = set_sheet_cb;
    h.hwndParent = GetParent(comp);
    h.hInstance = hInst;
    h.pszCaption = "RDC USB Settings";
    h.nPages = (UINT)n;
    h.phpage = hp;
    setApplied = 0;
    PropertySheetA(&h);
    if (!setApplied) {
        memcpy(choiceSet, keepSet, sizeof(keepSet));
        memcpy(choiceVal, keepVal, sizeof(keepVal));
        memcpy(choiceText, keepText, sizeof(keepText));
    }
    /* The tabs' controls went with the sheet. */
    memset(pageRows, 0, sizeof(pageRows));
}

/* Each paragraph's first sentence, one line each, for the Summary. */
static void first_sentences(TEXTBUF *t, const char *text)
{
    const char *p = text;
    char line[600];

    while (*p != '\0') {
        const char *end = strstr(p, ". ");
        const char *para = strstr(p, "\n\n");
        size_t n;
        if (end == NULL || (para != NULL && para < end)) {
            end = para != NULL ? para : p + strlen(p);
        } else {
            end++;
        }
        n = (size_t)(end - p);
        if (n > sizeof(line) - 8) {
            n = sizeof(line) - 8;
        }
        memcpy(line, "! ", 2);
        memcpy(line + 2, p, n);
        line[2 + n] = '\0';
        strcat(line, "\n");
        tb_add(t, line);
        p = para != NULL ? para + 2 : p + strlen(p);
    }
}

/* ---- the summary (record 26 section 5.7) ----------------------------------- */

/* Record 32 section 12.8.15.12: the ASM4242 xHCI's devnodes whose
 * filters the run changes, listed before Install (Remove). */
static void summary_cm_xhci(TEXTBUF *t, int tbIn, int toolsOnly,
                            int uninstall)
{
    char text[3000];

    inst_eng_cm_xhci_plan(tbIn, toolsOnly, uninstall, text, sizeof(text));
    if (text[0] != '\0') {
        tb_add(t, uninstall ? "\n" : "- ");
        tb_add(t, text);
    }
}

static void summary_driver_choices(TEXTBUF *t)
{
    if (storShown) {
        char sl[400];
        inst_eng_stor_summary(sl, sizeof(sl));
        if (sl[0] != '\0') {
            /* Each part added whole: the note may carry the lone
             * USBSTOR.INF's sentence (record 26 section 6.5.5). */
            if (storShown == INST_STOR_BOX) {
                tb_add(t, "- ");
            }
            tb_add(t, sl);
            tb_add(t, "\n");
            /* The Components page's note is the state found before
             * the run ("Not installed, ..."): under a line that says
             * what the run did it read as a contradiction (owner, the
             * pre-RC 98 SE leg). */
            if (storShown == INST_STOR_BOX && !inst_eng_stor_summary_final()) {
                tb_add(t, "  ");
                tb_add(t, storNote);
                tb_add(t, "\n");
            }
        }
    }
}

static void summary_fn_choices(TEXTBUF *t)
{
    char line[400];
    int i;

    for (i = 0; i < inst_eng_fn_count(); i++) {
        if (i == INST_FN_STORAGE && storShown && inst_eng_stor_summary_final()) {
            continue;
        }
        if (inst_eng_fn_line(i, dirChoice, line, sizeof(line)) && line[0] != '\0') {
            tb_add(t, "- ");
            tb_add(t, line);
            tb_add(t, "\n");
        }
    }
    for (i = 0; inst_eng_fn_basic_line(i, line, sizeof(line)); i++) {
        tb_add(t, "- ");
        tb_add(t, line);
        tb_add(t, "\n");
    }
}

/* The upgrade's confirmation page (design record 0002, section 6.8; roadmap
 * task 11.33): the engine's confirmation text, which begins with the
 * upgrade's paragraph (the release found, the parts, what is kept, the
 * pause, the restart). Next takes the run on to the install's pages. */
static void upg_fill(HWND dlg)
{
    SetDlgItemTextA(dlg, IDC_TEXT, "xHCI98 is installed");
    set_edit(dlg, IDC_DETAIL, inst_eng_confirm_text());
}

/* The retained choices belong to the engine, not to the page controls. */
static void class_fill(HWND dlg, int tier)
{
    SetDlgItemTextA(dlg, IDC_O_HEAD, inst_page_text(INST_PT_CLASS));
    SetDlgItemTextA(dlg, IDC_O_DETAIL, inst_fn_group_description(tier));
    othlist_build(dlg, tier);
}

static void summary_fill(HWND dlg)
{
    TEXTBUF t;
    char line[512];
    INST_FOUND f;
    int i;
    int any = 0;

    memset(&t, 0, sizeof(t));
#ifndef RDCU_SCOPE_98UP
    if (inst_eng_w95_window()) {
        SetDlgItemTextA(dlg, IDC_TEXT, inst_page_text(uninstallMode ?
                        INST_PT_UN_SUMMARY : INST_PT_SUMMARY));
        set_edit(dlg, IDC_DETAIL, planText.Buf != NULL ? planText.Buf : "");
        return;
    }
    if (inst_eng_ntw_window()) {
        SetDlgItemTextA(dlg, IDC_TEXT, inst_page_text(uninstallMode ?
                        INST_PT_UN_SUMMARY : INST_PT_SUMMARY));
        set_edit(dlg, IDC_DETAIL, planText.Buf != NULL ? planText.Buf : "");
        return;
    }
#endif
    if (opts->Boot.Operation >= INST_BOOT_CONVERT) {
        SetDlgItemTextA(dlg, IDC_TEXT, "Boot from USB");
        if (opts->Boot.Operation == INST_BOOT_CONVERT) {
            set_edit(dlg, IDC_DETAIL, "The converter opens the full plan and asks for your "
                "consent. Windows may stop before logon if the USB boot path fails. "
                "Keep a separate way to start Windows and the restore files.");
        } else {
            _snprintf(line, sizeof(line), "Create a Setup driver disk for %s at %s. "
                "Setup will verify the files and destination before asking you to continue.",
                inst_boot_systems[opts->Boot.System - 1], opts->Boot.Destination);
            line[sizeof(line) - 1] = '\0';
            set_edit(dlg, IDC_DETAIL, line);
        }
        return;
    }
    if (bootLegacy) {
        SetDlgItemTextA(dlg, IDC_TEXT, "RDC USB Setup");
        set_edit(dlg, IDC_DETAIL, "Continue with ordinary Setup for Windows NT 4.0.");
        return;
    }
    if (uninstallMode) {
        SetDlgItemTextA(dlg, IDC_TEXT, inst_page_text(INST_PT_UN_SUMMARY));
        tb_add(&t, "Removed in this order, each step after the previous "
               "one finishes:\n");
        tb_add(&t, "- every device of this package, present or not, child "
               "devices first and\n  controllers last;\n");
        tb_add(&t, "- on 2000 and later the tunnel-port filter, then the INFs, "
               "services and driver\n  files; on 98 SE and ME the INF copies "
               "and driver files;\n");
        tb_add(&t, "- the RDC USB tools, Setup, and their start at login;\n"
               "- the settings this package saved, its records, its "
               "Add/Remove Programs\n  entry, and the install folder.\n\n");
        tb_add(&t, "Windows usbd.sys and usbui.dll are kept together with "
               "other drivers.\nWindows will look for a driver for the "
               "controller on next boot.\n");
        summary_cm_xhci(&t, 0, 0, 1);
    } else {
        int writes = 0;
        int other;
        int toolsOnly;
        SetDlgItemTextA(dlg, IDC_TEXT, inst_page_text(INST_PT_SUMMARY));
        /* The headline from what the page lists below it, not from the
         * engine's answers, which the pages hand over only at Install
         * (matrix N1). */
        for (i = 0; i < INST_MAX_VALUES && i < instValueCount; i++) {
            writes |= choiceSet[i] && choice_live(i);
        }
        /* The tools installed for the first time or moved, and the
         * USB Tree's start at login turned on or off, count too. */
        other = (tbChoice && !tbInstalled) ||
                (storShown && storOffered && storChoice) ||
                dirNow[0] == '\0' || !inst_eq(dirNow, dirChoice) ||
                (trayHere && trayChoice != inst_eng_tray_started()) ||
                (trayHere && (fastForced || fastChoice != fastNow));
        other |= usbChoice && inst_eng_fn_changes();
        /* No driver in the run (task 46.22): the tools alone. /notbnet
         * writes even then (record 35 section 9.5); 98 SE's storage
         * drivers are drivers. */
        toolsOnly = !writes && !opts->NoTbNet &&
                    inst_tools_only(usbChoice, tbHave && tbChoice,
                                    storShown && storOffered && storChoice &&
                                    inst_eng_stor_installs());
        _snprintf(line, sizeof(line) - 1, "%s.\n\n", toolsOnly ?
                  inst_tools_only_text() :
                  inst_eng_summary_head(writes, other));
        line[sizeof(line) - 1] = '\0';
        tb_add(&t, line);
        {
            /* The Components page's warnings repeated (record 26 section
             * 5.0): each one's first sentence. */
            char warn[4096];
            if (inst_eng_comp_warn(usbChoice, storShown && storChoice,
                                   0, tbChoice, dirChoice, warn,
                                   sizeof(warn)) != 0) {
                first_sentences(&t, warn);
                tb_add(&t, "\n");
            }
        }
        for (i = 0; i < INST_MAX_VALUES && i < instValueCount; i++) {
            if (choiceSet[i] && choice_live(i) &&
                inst_cm_mode_off(instValues[i].Name, choiceVal[i])) {
                _snprintf(line, sizeof(line) - 1, "*** %s. ***\n\n",
                          instCmOffText);
                line[sizeof(line) - 1] = '\0';
                tb_add(&t, line);
            }
        }
        tb_add(&t, "Devices:\n");
        for (i = 0; inst_eng_found(i, &f); i++) {
            if (!f.Present) {
                continue;
            }
            _snprintf(line, sizeof(line) - 1, "- %s: %s\n", f.Desc, f.Action);
            line[sizeof(line) - 1] = '\0';
            tb_add(&t, line);
            any = 1;
        }
        if (any && inst_eng_stale_more()) {
            /* Record 23 revision 67: said before the confirmation, as the
             * console's plan says it. */
            tb_add(&t, "- " INST_STALE_MORE_TEXT "\n");
        }
        if (!any) {
            if (toolsOnly) {
                tb_add(&t, "- none changed (no driver in this run).\n");
            } else {
                tb_add(&t, "- ");
                tb_add(&t, inst_stk_found_none_plan(xhciKeeps));
                tb_add(&t, "\n");
            }
        }
        tb_add(&t, usbChoice ? "\nComponents:\n- rdcuxhci.sys (USB 3 driver)\n" :
               tbHave && tbChoice ? "\nComponents:\n- rdcuxhci.sys and rdcuas.sys: "
               "not installed (connection manager only)\n" :
               "\nComponents:\n- rdcuxhci.sys and rdcuas.sys: not installed "
               "(RDC USB tools only)\n");
        {
            /* Design record 0002, section 8.12: the EHCI line, and where
             * its box only reports, the line under it. */
            char el[120];

            inst_eng_stk_ehci_line(0, el, sizeof(el));
            if (el[0] != '\0') {
                _snprintf(line, sizeof(line) - 1, "- %s\n", el);
                line[sizeof(line) - 1] = '\0';
                tb_add(&t, line);
                inst_eng_stk_ehci_line(1, el, sizeof(el));
                if (el[0] != '\0') {
                    _snprintf(line, sizeof(line) - 1, "  %s\n", el);
                    line[sizeof(line) - 1] = '\0';
                    tb_add(&t, line);
                }
            }
        }
        summary_fn_choices(&t);
        if (tbHave) {
            tb_add(&t, !tbChoice && tbInstalled ? "- Thunderbolt / USB4 "
                   "support (experimental): not changed; the installed one "
                   "is kept\n" :
                   !tbChoice ? "- Thunderbolt / USB4 support "
                   "(experimental): not installed\n" :
                   inst_eng_resident_plan(1) ? "- Thunderbolt / USB4 support "
                   "(experimental): rdcucm.sys replaced, loaded at next "
                   "start\n" : "- Thunderbolt / USB4 support "
                   "(experimental)\n");
        }
        if (tbHave && tbChoice && inst_board_line(row_board())[0] != '\0') {
            /* Record 32 section 12.8.15.12: read at the Thunderbolt and
             * USB4 page's Next, before this page. */
            _snprintf(line, sizeof(line) - 1, "- %s\n",
                      inst_board_line(row_board()));
            line[sizeof(line) - 1] = '\0';
            tb_add(&t, line);
        }
        {
            /* Also where the box is not shown: on 8, 8.1 and 10 x86 an
             * earlier XHCIPFW.SYS of this installer's is removed. */
            const char *pl = inst_eng_pfw_plan();
            if (pl != NULL) {
                _snprintf(line, sizeof(line) - 1, "- %s\n", pl);
                line[sizeof(line) - 1] = '\0';
                tb_add(&t, line);
            }
        }
        if (!toolsOnly && inst_eng_vmd_plan() != NULL) {
            _snprintf(line, sizeof(line) - 1, "- %s\n", inst_eng_vmd_plan());
            line[sizeof(line) - 1] = '\0';
            tb_add(&t, line);
        }
        if (tbChoice && netShown) {
            const char *nl = inst_eng_net_plan();
            if (nl != NULL) {
                _snprintf(line, sizeof(line) - 1, "- %s\n", nl);
                line[sizeof(line) - 1] = '\0';
                tb_add(&t, line);
            }
        }
        summary_cm_xhci(&t, tbHave && tbChoice, toolsOnly, 0);
        summary_driver_choices(&t);
        if (trayHere) {
            /* The tool is copied either way; the box decides its start
             * at login alone (owner; record 26 draft 54). */
            tb_add(&t, trayChoice ? "- RDC USB Tree: installed, starts "
                                    "at login\n"
                                  : "- RDC USB Tree: installed, does not "
                                    "start at login\n");
            if (fastForced || fastChoice != fastNow) {
                tb_add(&t, fastChoice ? "- \"can run faster\" notification: "
                                        "on\n"
                                      : "- \"can run faster\" notification: "
                                        "off\n");
            }
        }
        tb_add(&t, "\nSettings saved for all controllers:\n");
        any = 0;
        for (i = 0; i < INST_MAX_VALUES && i < instValueCount; i++) {
            if (choiceSet[i] && choice_live(i) &&
                instValues[i].Kind == INST_VK_TEXT) {
                _snprintf(line, sizeof(line) - 1, "- %s = %s\n",
                          instValues[i].Name, choiceText[i]);
                line[sizeof(line) - 1] = '\0';
                tb_add(&t, line);
                any = 1;
            } else if (choiceSet[i] && choice_live(i)) {
                _snprintf(line, sizeof(line) - 1, "- %s = %lu\n",
                          instValues[i].Name, (unsigned long)choiceVal[i]);
                line[sizeof(line) - 1] = '\0';
                tb_add(&t, line);
                any = 1;
            }
        }
        i = inst_value_find("RdcUsbSilentInstall");
        if (!toolsOnly && i >= 0 && !choiceSet[i] && inst_eng_silent_auto()) {
            tb_add(&t, "- RdcUsbSilentInstall = 1: this Windows already "
                       "installs USB disks without the wizard.\n");
            any = 1;
        }
        if (!any) {
            tb_add(&t, "- none changed.\n");
        }
        _snprintf(line, sizeof(line) - 1, "\nInstall folder: %s\n",
                  dirChoice);
        line[sizeof(line) - 1] = '\0';
        tb_add(&t, line);
        if (inst_eng_controller_changes()) {
            tb_add(&t, "\nBEFORE YOU CONTINUE: USB keyboards and mice on this "
                   "controller stop working\nfor a moment while it restarts. "
                   "Have a keyboard/mouse that uses alternative\nconnections "
                   "like PS/2.\n");
        }
        if (is_9x() && !toolsOnly) {
            tb_add(&t, "\nWindows may open its Add New Hardware wizard for "
                   "devices on the controller\nafter it restarts. Click Next, "
                   "Next, Finish. Finish every wizard, even if it finds no "
                   "driver; do not cancel (a cancelled wizard "
                   "hides\nits device until Windows restarts). If asked "
                   "for the Windows CD, insert it and\ntype its WIN98 "
                   "folder (WIN9X on ME), or the folder with Windows' "
                   "setup files.\n");
        }
    }
    set_edit(dlg, IDC_DETAIL, t.Buf != NULL ? t.Buf : "");
    free(t.Buf);
}

/* ---- the board's identity (record 32 section 12.8.15.12) ------------------- */

/* On 2000 and 32-bit XP the ASM4242 board's SMBIOS identity comes from
 * WMI, asked at the Thunderbolt and USB4 page's Next (the owner's decision):
 * a small modal box counts down from 10 s with Skip, the
 * wizard going on at the answer, at 0 or at Skip; Back and Next again
 * reuse the answer. The engine's thread asks; this box only reads. */
#define BOARD_TIMER         47
#define BOARD_WAIT_MS       10000UL
#define BOARD_ANSWERED      1
#define BOARD_TIMED_OUT     2
#define BOARD_SKIPPED       3

static DWORD boardT0;
static int boardResult;
static int boardModal;
static int boardWaited;         /* the box shown once this run        */
/* The self-test's stand-ins for the engine and the clock. */
static int stBoardFake;
static int stBoardPend;
static DWORD stBoardTick;
static int stBoardGaveUp;       /* 1 the countdown's end, 2 Skip      */
static int stBoardOpened;

static int board_pend(void)
{
    return stBoardFake ? stBoardPend : inst_eng_board_pending();
}

static DWORD board_tick(void)
{
    return stBoardFake ? stBoardTick : GetTickCount();
}

static void board_give_up(int skipped)
{
    if (stBoardFake) {
        stBoardGaveUp = skipped ? 2 : 1;
    } else {
        inst_eng_board_give_up(skipped);
    }
}

static void board_end(HWND dlg, int result)
{
    boardResult = result;
    KillTimer(dlg, BOARD_TIMER);
    if (boardModal) {
        EndDialog(dlg, result);
    }
}

static void board_text(HWND dlg)
{
    char text[96];
    DWORD gone = board_tick() - boardT0;
    unsigned long left = gone >= BOARD_WAIT_MS ? 0UL :
                         (unsigned long)((BOARD_WAIT_MS - gone + 999UL) /
                                         1000UL);

    _snprintf(text, sizeof(text) - 1, "%s %lu",
              inst_page_text(INST_PT_BOARD_WAIT), left);
    text[sizeof(text) - 1] = '\0';
    SetDlgItemTextA(dlg, IDC_B_TEXT, text);
}

static void board_step(HWND dlg)
{
    if (!board_pend()) {
        board_end(dlg, BOARD_ANSWERED);
    } else if (board_tick() - boardT0 >= BOARD_WAIT_MS) {
        board_give_up(0);
        board_end(dlg, BOARD_TIMED_OUT);
    } else {
        board_text(dlg);
    }
}

static WIZ_DLGRET CALLBACK board_proc(HWND dlg, UINT msg, WPARAM wp,
                                      LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        boardT0 = board_tick();
        boardResult = 0;
        SetWindowTextA(dlg, "RDC USB Setup");
        board_text(dlg);
        SetTimer(dlg, BOARD_TIMER, 250, NULL);
        return TRUE;
    case WM_TIMER:
        if (wp == BOARD_TIMER && boardResult == 0) {
            board_step(dlg);
        }
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDCANCEL && boardResult == 0) {
            board_give_up(1);
            board_end(dlg, BOARD_SKIPPED);
            return TRUE;
        }
        break;
    default:
        break;
    }
    return FALSE;
}

/* The Thunderbolt and USB4 page's Next, the box ticked: the board's query
 * where it applies, its answer waited for in the box once a run. */
static void tbt_board_next(HWND page)
{
    int wait;

    if (!tbHave || !tbChoice || boardWaited) {
        return;
    }
    wait = stBoardFake ? stBoardPend : inst_eng_board_begin();
    if (!wait) {
        return;
    }
    boardWaited = 1;
    if (stBoardFake) {
        stBoardOpened++;
        return;
    }
    boardModal = 1;
    (void)DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_BOARD), GetParent(page),
                          board_proc, 0);
    boardModal = 0;
}

/* ---- the progress (record 26 section 5.8) --------------------------------- */

static int stepOpen = -1;       /* the list's "running" row, or -1 */

/* A step's outcome takes the place of its "running" row (matrix N2: the
 * copy's row stayed "running" above its own "done"); an
 * outcome with no step open is a row of its own. */
static void progress_add(HWND dlg, int state, const char *text)
{
    char line[600];
    static const char *const mark[] = {
        "running", "done", "FAILED", "skipped", "left for you to do"
    };
    HWND lb = GetDlgItem(dlg, IDC_STEPLIST);
    int n;

    _snprintf(line, sizeof(line) - 1, "%s - %s", text,
              (state >= 0 && state <= 4) ? mark[state] : "");
    line[sizeof(line) - 1] = '\0';
    if (state != INST_STEP_BEGIN && stepOpen >= 0) {
        SendMessageA(lb, LB_DELETESTRING, (WPARAM)stepOpen, 0);
        n = (int)SendMessageA(lb, LB_INSERTSTRING, (WPARAM)stepOpen,
                              (LPARAM)line);
        stepOpen = -1;
    } else {
        n = (int)SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)line);
        if (state == INST_STEP_BEGIN) {
            stepOpen = n;
        }
    }
    SendMessageA(lb, LB_SETCURSEL, n, 0);
}

/* The bar from the engine's position (record 26 section 5.8.1, task 46.8):
 * read on the page's timer while the run goes on, and once more at its
 * end; never moved back. */
#define PROG_TIMER          46
static int progShown = -1;

static void progress_bar(HWND dlg)
{
    int pos = inst_eng_progress();

    if (pos < 0 || pos <= progShown) {
        return;
    }
    progShown = pos;
    SendDlgItemMessageA(dlg, IDC_PROGRESSBAR, PBM_SETPOS, pos, 0);
}

static void progress_line(HWND dlg, const char *text)
{
    HWND e = GetDlgItem(dlg, IDC_DETAIL);
    char *c = crlf(text);
    int n;

    if (c == NULL) {
        return;
    }
    n = GetWindowTextLengthA(e);
    if (n > 60000) {
        SetWindowTextA(e, "");
        n = 0;
    }
    SendMessageA(e, EM_SETSEL, n, n);
    SendMessageA(e, EM_REPLACESEL, FALSE, (LPARAM)c);
    free(c);
}

/* ---- the finish (record 26 section 5.9) ----------------------------------- */

typedef BOOL (WINAPI *PFN_OPT)(HANDLE, DWORD, PHANDLE);
typedef BOOL (WINAPI *PFN_LPV)(LPCSTR, LPCSTR, PLUID);
typedef BOOL (WINAPI *PFN_ATP)(HANDLE, BOOL, PTOKEN_PRIVILEGES, DWORD,
                               PTOKEN_PRIVILEGES, PDWORD);

/* "Restart now" (W5): ExitWindowsEx(EWX_REBOOT), on NT once the shutdown
 * privilege is enabled; never forced. A refusal is shown. */
static void restart_now(HWND owner)
{
    HMODULE adv;
    PFN_OPT openToken;
    PFN_LPV lookup;
    PFN_ATP adjust;
    HANDLE tok;
    TOKEN_PRIVILEGES tp;
    char text[256];

    if (!is_9x()) {
        adv = GetModuleHandleA("advapi32.dll");
        openToken = adv != NULL ? (PFN_OPT)GetProcAddress(adv,
                                                         "OpenProcessToken")
                                : NULL;
        lookup = adv != NULL ? (PFN_LPV)GetProcAddress(adv,
                                                      "LookupPrivilegeValueA")
                             : NULL;
        adjust = adv != NULL ? (PFN_ATP)GetProcAddress(adv,
                                                      "AdjustTokenPrivileges")
                             : NULL;
        if (openToken != NULL && lookup != NULL && adjust != NULL &&
            openToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES |
                      TOKEN_QUERY, &tok)) {
            memset(&tp, 0, sizeof(tp));
            tp.PrivilegeCount = 1;
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            if (lookup(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid)) {
                adjust(tok, FALSE, &tp, 0, NULL, NULL);
            }
            CloseHandle(tok);
        }
    }
    /* 98 SE and ME restart too, a Stor98 update included (owner; record 26
     * section 5.9). */
    if (!ExitWindowsEx(EWX_REBOOT, 0)) {
        _snprintf(text, sizeof(text) - 1, "Windows could not restart (error "
                  "%lu). Restart from the Start menu.",
                  (unsigned long)GetLastError());
        text[sizeof(text) - 1] = '\0';
        MessageBoxA(owner, text, "RDC USB Setup", MB_OK | MB_ICONWARNING);
    }
}

static int page_skipped(int page);

static void finish_fill(HWND dlg)
{
    int changed;
    int failed;
    int restart;
    int steps;
    const char *last = inst_final_text_shown(finalLine,
                                             !page_skipped(P_STEPS));

    inst_eng_flags(&changed, &failed, &restart, &steps);
    if (opts->Boot.Operation >= INST_BOOT_CONVERT) {
        last = runCode == 3 ? "Restart required." :
               runCode == 0 ? "The boot operation completed." : "The boot operation ended.";
    }
    SetDlgItemTextA(dlg, IDC_F_LAST, ran ? last :
                    "No changes were made.");
    EnterCriticalSection(&textLock);
    set_edit(dlg, IDC_DETAIL, runText.Buf != NULL ? runText.Buf : "");
    LeaveCriticalSection(&textLock);
    SetDlgItemTextA(dlg, IDC_F_NOW, inst_page_text(INST_PT_NOW));
    SetDlgItemTextA(dlg, IDC_F_LATER, inst_page_text(INST_PT_LATER));
    if (ran && changed && finalLine != INST_FINAL_DONE &&
        opts->Boot.Operation < INST_BOOT_CONVERT) {
        ShowWindow(GetDlgItem(dlg, IDC_F_NOW), SW_SHOW);
        ShowWindow(GetDlgItem(dlg, IDC_F_LATER), SW_SHOW);
        /* Leave Windows running when there are manual recovery steps. */
        CheckRadioButton(dlg, IDC_F_NOW, IDC_F_LATER,
                         finalLine == INST_FINAL_UNFINISHED ||
                         finalLine == INST_FINAL_UPGRADE_DRIVER ? IDC_F_LATER
                                                               : IDC_F_NOW);
    } else {
        ShowWindow(GetDlgItem(dlg, IDC_F_NOW), SW_HIDE);
        ShowWindow(GetDlgItem(dlg, IDC_F_LATER), SW_HIDE);
    }
    buttons(PSWIZB_FINISH);
#ifndef RDCU_SCOPE_98UP
    if (inst_eng_w95_window()) {
        EnableWindow(GetDlgItem(sheet, IDCANCEL), TRUE);
        return;
    }
    if (inst_eng_ntw_window()) {
        EnableWindow(GetDlgItem(sheet, IDCANCEL), TRUE);
        return;
    }
#endif
    EnableWindow(GetDlgItem(sheet, IDCANCEL), FALSE);
}

/* ---- the steps page (record 26 section 7) --------------------------------- */

static void steps_save(HWND dlg)
{
    OPENFILENAMEA ofn;
    char path[WIZ_PATH];
    const char *dir = inst_eng_tool_dir();
    char *c;
    HANDLE h;
    DWORD n;

    if (dir[0] != '\0') {
        _snprintf(path, sizeof(path) - 1, "%s\\RDCUSB-STEPS.TXT", dir);
    } else {
        inst_copy(path, "RDCUSB-STEPS.TXT", sizeof(path));
    }
    path[sizeof(path) - 1] = '\0';
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = dlg;
    ofn.lpstrFilter = "Text files (*.TXT)\0*.TXT\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = sizeof(path);
    ofn.lpstrDefExt = "TXT";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetSaveFileNameA(&ofn)) {
        return;
    }
    c = crlf(inst_eng_steps_text());
    if (c == NULL) {
        return;
    }
    h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE ||
        !WriteFile(h, c, (DWORD)strlen(c), &n, NULL)) {
        MessageBoxA(dlg, "The steps could not be saved to that location.", "RDC USB Setup",
                    MB_OK | MB_ICONWARNING);
    }
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    free(c);
}

/* ---- the pages' procedure --------------------------------------------------- */

static int choice_page_has_rows(int wanted)
{
    int row, tier, tick, way;

    for (row = 0; row < inst_eng_fn_count(); row++) {
        if (inst_eng_fn_state(row, &tier, &tick, &way) && tier == wanted) return 1;
    }
    return 0;
}

static int page_skipped(int page)
{
    int idx[WIZ_ROWS];

#ifndef RDCU_SCOPE_98UP
    if (inst_eng_w95_window()) {
        return page != P_WELCOME && page != P_SUMMARY &&
               page != P_PROGRESS && page != P_FINISH &&
               (page != P_COMP || uninstallMode);
    }
    if (inst_eng_ntw_window() && (page == P_UPGRADE || page == P_BOOT ||
                                 page == P_TBT || choice_tier(page))) return 1;
#endif
    if (bootLegacy && (page == P_UPGRADE || page == P_TBT ||
                       choice_tier(page))) return 1;
    switch (page) {
    case P_BOOT:
        return !bootOffers || bootOnComp;
    case P_TBT:
        /* Record 26 section 5.3.5: on the effective Thunderbolt choice
         * alone, Next and Back alike. */
        return opts->Boot.Operation >= INST_BOOT_CONVERT || !tbChoice;
    case P_USB:
        return rows_for(P_USB, 0, idx, WIZ_ROWS) == 0 &&
               rows_for(P_USB, 1, idx, WIZ_ROWS) == 0;
    case P_TBS:
        return !tbChoice;
    case P_STEPS:
        return inst_eng_steps_text()[0] == '\0';
    case P_UPGRADE:
        /* The engine reports the upgrade only through the confirmation
         * text; the page shows when that text begins with the upgrade's
         * head. */
        return !inst_upg_text_head(inst_eng_confirm_text());
    case P_BASIC:
    case P_CLASS:
    case P_MFR:
        return opts->Boot.Operation >= INST_BOOT_CONVERT || !usbChoice ||
               !choice_page_has_rows(choice_tier(page));
    default:
        return 0;
    }
}

/* Next or Back on a settings page with parts (record 26 section 5.4, "The
 * layout"): another part of the same page shown, its choices already
 * taken, and 1 so the sheet stays; 0 at the page's first or last part. */
static int part_step(HWND dlg, int page, int step)
{
    ROWPAGE *rp;
    int to;

    if (page != P_USB && page != P_TBS) {
        return 0;
    }
    rp = page_rows(page);
    to = rp->Part + step;
    if (to < 0 || to >= rp->Parts) {
        return 0;
    }
    /* The focus to the button pressed first: the control that has it goes
     * with its part. */
    if (sheet != NULL) {
        SendMessageA(sheet, WM_APP_FOCUS, step < 0 ? 1 : 0, 0);
    }
    settings_fill(dlg, page, to);
    return 1;
}

/* Back from a page: its choices taken into the window's state as Next
 * takes them, so the page shows them again when it is entered (Next on
 * Welcome after Back from Components showed the boxes as they were before
 * the user's clicks). 0 stays on the page (a settings value out
 * of its range). */
static int page_back(HWND dlg, int page)
{
#ifndef RDCU_SCOPE_98UP
    if (inst_eng_w95_window() && page == P_COMP) {
        w95_comp_take(dlg);
        return 1;
    }
    if (inst_eng_ntw_window() && page == P_COMP) {
        ntw_comp_take(dlg);
        return 1;
    }
#endif
    if (page == P_TBT) {
        (void)tbt_leave(dlg, 0);
    }
    if (page == P_COMP) {
        comp_keep(dlg);
    }
    if ((page == P_USB || page == P_TBS) && !settings_leave(dlg, page)) {
        return 0;
    }
    return 1;
}

static WIZ_DLGRET CALLBACK page_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    int page = GET_PAGE(dlg);
    NMHDR *nm;
    char *text;

    switch (msg) {
    case WM_INITDIALOG:
        page = (int)((PROPSHEETPAGEA *)lp)->lParam;
        SET_PAGE(dlg, page);
        pageWnd[page] = dlg;
        if (sheet == NULL) {
            sheet = GetParent(dlg);
        }
        if (page == P_WELCOME) {
            welcome_texts(dlg);
        }
        return TRUE;
    case WM_APP_STEP:
        text = (char *)lp;
        progress_add(dlg, (int)wp, text);
        free(text);
        return TRUE;
    case WM_APP_WAIT:
        text = (char *)lp;
        SetDlgItemTextA(dlg, IDC_STATUS, text);
        free(text);
        return TRUE;
    case WM_TIMER:
        if (wp == PROG_TIMER) {
            progress_bar(dlg);
            job_poll();
            return TRUE;
        }
        break;
    case WM_APP_LINE:
        text = (char *)lp;
        progress_line(dlg, text);
        free(text);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BOOT_GATE:
            bootGate = IsDlgButtonChecked(dlg, IDC_BOOT_GATE) == BST_CHECKED;
            if (!bootGate) boot_clear();
            boot_fill(dlg);
            return TRUE;
        case IDC_BOOT_CONVERT:
        case IDC_BOOT_DISK:
            if (HIWORD(wp) == BN_CLICKED) boot_select(dlg, LOWORD(wp));
            return TRUE;
        case IDC_U_AGREE:
            welcome_state(dlg);
            return TRUE;
        case IDC_C_FOLDER:
            if (DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_FOLDER), dlg,
                                folder_proc, 0) == IDOK) {
                comp_dirline(dlg);
            }
            return TRUE;
        case IDC_C_SETTINGS:
            settings_open(dlg, SET_USB);
            return TRUE;
        case IDC_T_SETTINGS:
            settings_open(dlg, SET_TB);
            return TRUE;
        case IDC_C_TB:
            /* The boxes it carried are on the Thunderbolt and USB4 page
             * since task 45.60; the choice is taken by comp_take. The USB
             * drivers' sentence follows it (task 46.22). */
            if (HIWORD(wp) == BN_CLICKED) {
                comp_usb_state(dlg);
            }
            return TRUE;
        case IDC_C_PFW:
            if (HIWORD(wp) == BN_CLICKED) {
                pfwOwn = IsDlgButtonChecked(dlg, IDC_C_PFW) == BST_CHECKED;
            }
            return TRUE;
        case IDC_C_TAKE:
            if (HIWORD(wp) == BN_CLICKED) {
                takeOwn = IsDlgButtonChecked(dlg, IDC_C_TAKE) == BST_CHECKED;
                comp_usb_state(dlg);
            }
            return TRUE;
        case IDC_C_DRIVERS:
            if (HIWORD(wp) == BN_CLICKED) {
                comp_usb_state(dlg);
            }
            return TRUE;
        case IDC_S_ADVANCED:
            if (!settings_leave(dlg, page)) {
                return TRUE;
            }
            advPage = page;
            DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_ADVANCED), dlg,
                            adv_proc, 0);
            return TRUE;
        case IDC_SAVE:
            steps_save(dlg);
            return TRUE;
        case IDC_DEVMGR:
            open_devmgr(dlg);
            return TRUE;
        default:
            if (HIWORD(wp) == CBN_SETFOCUS || HIWORD(wp) == CBN_SELCHANGE ||
                HIWORD(wp) == EN_SETFOCUS) {
                ROWPAGE *rp = page_rows(page);
                int i;
                for (i = 0; (page == P_USB || page == P_TBS) && i < rp->Count;
                     i++) {
                    if ((HWND)lp == rp->R[i].Choice) {
                        settings_note(dlg, page, i);
                    }
                }
            }
            break;
        }
        break;
    case WM_NOTIFY:
        nm = (NMHDR *)lp;
        switch (nm->code) {
        case PSN_SETACTIVE:
            if (page_skipped(page)) {
                SET_RESULT(dlg, -1);
                return TRUE;
            }
            next_text("&Next >");
            switch (page) {
            case P_WELCOME:
                welcome_state(dlg);
                break;
            case P_FOUND:
                found_fill(dlg);
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
                break;
            case P_COMP:
#ifndef RDCU_SCOPE_98UP
                if (inst_eng_w95_window()) {
                    w95_comp_fill(dlg);
                } else if (inst_eng_ntw_window()) {
                    ntw_comp_fill(dlg);
                } else
#endif
                comp_fill(dlg);
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
                break;
            case P_BOOT:
                boot_fill(dlg);
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
                break;
            case P_TBT:
                tbt_fill(dlg);
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
                break;
            case P_USB:
            case P_TBS:
                /* Entered with Back: the last part (record 26 section
                 * 5.4, "The layout"). */
                settings_fill(dlg, page, navBack ? -1 : 0);
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
                break;
            case P_SUMMARY:
                summary_fill(dlg);
                buttons((uninstallMode ? 0 : PSWIZB_BACK) | PSWIZB_NEXT);
#ifndef RDCU_SCOPE_98UP
                if (inst_eng_w95_window()) {
                    if (planCode >= 0) {
                        buttons(uninstallMode ? 0 : PSWIZB_BACK);
                    }
                    next_text(uninstallMode ? "&Remove" : "&Install");
                    break;
                }
                if (inst_eng_ntw_window() && planCode >= 0) {
                    buttons(uninstallMode ? 0 : PSWIZB_BACK);
                }
#endif
                next_text(uninstallMode ? "&Remove" :
                          opts->Boot.Operation >= INST_BOOT_CONVERT ? "&Continue" : "&Install");
                break;
            case P_UPGRADE:
                upg_fill(dlg);
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
                break;
            case P_BASIC:
            case P_CLASS:
            case P_MFR:
                class_fill(dlg, choice_tier(page));
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
                break;
            case P_PROGRESS:
                if (bootCommand) sheet = GetParent(dlg);
                SetDlgItemTextA(dlg, IDC_TEXT, inst_page_text(INST_PT_PROGRESS));
                buttons(0);
                if (!ran && !busy) {
                    SendDlgItemMessageA(dlg, IDC_PROGRESSBAR, PBM_SETRANGE, 0,
                                        MAKELPARAM(0, 1000));
                    SendDlgItemMessageA(dlg, IDC_PROGRESSBAR, PBM_SETPOS, 0,
                                        0);
                    progShown = -1;
                    SetTimer(dlg, PROG_TIMER, 500, NULL);
#ifndef RDCU_SCOPE_98UP
                    if (inst_eng_w95_window()) {
                        int job = uninstallMode ? JOB_UNINSTALL : JOB_RUN;

                        w95Applying = 1;
                        EnableWindow(GetDlgItem(sheet, IDCANCEL), FALSE);
                        SetDlgItemTextA(dlg, IDC_STATUS, "Wait for Setup to finish. "
                                       "Cancel and Close are disabled.");
                        if (!start_job(job)) {
                            sink = &runText;
                            runCode = INST_EXIT_REFUSED;
                            end_run(runCode);
                            PostMessageA(sheet, WM_APP_DONE, (WPARAM)job, 0);
                        }
                        break;
                    }
                    if (inst_eng_ntw_window()) {
                        ntwApplying = 1;
                        EnableWindow(GetDlgItem(sheet, IDCANCEL), FALSE);
                        SetDlgItemTextA(dlg, IDC_STATUS, "Wait for Setup to finish. "
                                       "Cancel and Close are disabled.");
                    }
#endif
#ifndef RDCU_SCOPE_98UP
                    if (!start_job(uninstallMode ? JOB_UNINSTALL : JOB_RUN) &&
                        ntwApplying) {
                        runCode = INST_EXIT_REFUSED;
                        end_run(runCode);
                        if (!PostMessageA(sheet, WM_APP_DONE,
                                          uninstallMode ? JOB_UNINSTALL : JOB_RUN, 0)) {
                            job_save_completion(uninstallMode ? JOB_UNINSTALL : JOB_RUN);
                        }
                    }
#else
                    start_job(uninstallMode ? JOB_UNINSTALL : JOB_RUN);
#endif
                }
                break;
            case P_STEPS:
                SetDlgItemTextA(dlg, IDC_TEXT, inst_page_text(INST_PT_STEPS));
                set_edit(dlg, IDC_DETAIL, inst_eng_steps_text());
                buttons(PSWIZB_NEXT);
                EnableWindow(GetDlgItem(sheet, IDCANCEL), FALSE);
                break;
            case P_FINISH:
                finish_fill(dlg);
                break;
            default:
                break;
            }
            SET_RESULT(dlg, 0);
            return TRUE;
        case PSN_WIZNEXT:
            if (read_in_progress() || (page == P_WELCOME && refusal != NULL)) {
                SET_RESULT(dlg, -1);
                return TRUE;
            }
#ifndef RDCU_SCOPE_98UP
            if (page == P_COMP &&
                (inst_eng_w95_window() || inst_eng_ntw_window())) {
                if (inst_eng_w95_window()) {
                    w95_comp_take(dlg);
                } else {
                    ntw_comp_take(dlg);
                }
                navBack = 0;
                SET_RESULT(dlg, 0);
                return TRUE;
            }
#endif
            if ((page == P_COMP && !comp_leave(dlg, 1)) ||
                (page == P_BOOT && !comp_leave(pageWnd[P_COMP], 0)) ||
                (page == P_TBT && !tbt_leave(dlg, 1)) ||
                ((page == P_USB || page == P_TBS) &&
                 !settings_leave(dlg, page))) {
                SET_RESULT(dlg, -1);
                return TRUE;
            }
            if (part_step(dlg, page, 1)) {
                SET_RESULT(dlg, -1);
                return TRUE;
            }
            if (page == P_TBT) {
                tbt_board_next(dlg);
            }
            /* The direction a page is entered from: a departure's alone
             * (record 26 section 5.4, "The layout"). */
            navBack = 0;
            SET_RESULT(dlg, 0);
            return TRUE;
        case PSN_WIZBACK:
            if (!page_back(dlg, page)) {
                SET_RESULT(dlg, -1);
                return TRUE;
            }
            if (part_step(dlg, page, -1)) {
                SET_RESULT(dlg, -1);
                return TRUE;
            }
            navBack = 1;
            SET_RESULT(dlg, 0);
            return TRUE;
        case PSN_WIZFINISH:
            if (page == P_FINISH && ran &&
                IsWindowVisible(GetDlgItem(dlg, IDC_F_NOW)) &&
                IsDlgButtonChecked(dlg, IDC_F_NOW) == BST_CHECKED) {
                restart_now(dlg);
            }
            SET_RESULT(dlg, 0);
            return TRUE;
        case PSN_QUERYCANCEL:
#ifndef RDCU_SCOPE_98UP
            if (w95Applying) {
                SET_RESULT(dlg, TRUE);
                return TRUE;
            }
            if (ntwApplying) {
                SET_RESULT(dlg, TRUE);
                return TRUE;
            }
#endif
            if (read_in_progress()) {
                if (readHookFailed) {
                    /* A default action and an explicit Cancel reach the
                     * sheet through the same notification. */
                    SET_RESULT(dlg, TRUE);
                    return TRUE;
                }
                /* No run is under way: the reading ends, then the window
                 * closes (WM_APP_DONE). */
                InterlockedExchange(&closeWanted, 1);
                SetDlgItemTextA(dlg, IDC_STATUS, "Setup will close when it "
                                "has finished looking for devices.");
                SET_RESULT(dlg, TRUE);
                return TRUE;
            }
            if (busy && opts->Boot.Operation >= INST_BOOT_CONVERT) {
                SetDlgItemTextA(pageWnd[P_PROGRESS], IDC_TEXT,
                               "Wait for the boot operation to finish.");
                SET_RESULT(dlg, TRUE);
                return TRUE;
            }
            if (busy) {
                /* Record 26 section 5.8: the run stops at the next step. */
                InterlockedExchange(&cancelAsked, 1);
                SetDlgItemTextA(dlg, IDC_STATUS, "Cancel heard: the run stops "
                                "at the next step; what was done stays.");
                SET_RESULT(dlg, TRUE);
                return TRUE;
            }
            cancelledBeforeInstall = !ended && !ran;
            SET_RESULT(dlg, FALSE);
            return TRUE;
        case PSN_HELP:
            /* Record 26 section 5.10: the page's own help. */
            page_help(dlg, page);
            return TRUE;
        default:
            break;
        }
        break;
    case WM_HELP:
        /* F1 on the page's controls: as on the sheet's buttons. */
        sheet_help(GetParent(dlg));
        return TRUE;
    default:
        break;
    }
    return FALSE;
}

/* The sheet moved, never resized, so its frame lies in the work area (the
 * 43.11 finding: 7 at 120 DPI on an 800 by 600 screen); its top left kept
 * inside where it cannot all fit (record 26 section 5.0, draft 35). */
static void wiz_fit(HWND h)
{
    RECT w;
    RECT a;
    int x;
    int y;

    if (!GetWindowRect(h, &w) ||
        !SystemParametersInfoA(SPI_GETWORKAREA, 0, &a, 0)) {
        return;
    }
    x = w.left;
    y = w.top;
    if (x + (w.right - w.left) > a.right) {
        x = a.right - (w.right - w.left);
    }
    if (y + (w.bottom - w.top) > a.bottom) {
        y = a.bottom - (w.bottom - w.top);
    }
    if (x < a.left) {
        x = a.left;
    }
    if (y < a.top) {
        y = a.top;
    }
    if (x != w.left || y != w.top) {
        SetWindowPos(h, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER |
                     SWP_NOACTIVATE);
    }
}

/* The sheet's own messages: a job's end, the gate. */
static WNDPROC sheetProc;

static LRESULT CALLBACK sheet_sub(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
#ifndef RDCU_SCOPE_98UP
    if (w95Applying && (msg == WM_CLOSE ||
                        (msg == WM_SYSCOMMAND && (wp & 0xFFF0) == SC_CLOSE) ||
                        (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL))) {
        return 0;
    }
    if (ntwApplying && (msg == WM_CLOSE ||
                        (msg == WM_SYSCOMMAND && (wp & 0xFFF0) == SC_CLOSE) ||
                        (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL))) {
        return 0;
    }
#endif
    if (msg == WM_MOUSEWHEEL && othlist_wheel_over(wp, lp)) {
        return 0;
    }
    if (msg == WM_APP_FIT) {
        wiz_fit(h);
        return 0;
    }
    if (msg == WM_HELP) {
        /* F1 (record 26 section 5.10): the page's help, as Help gives. */
        sheet_help(h);
        return TRUE;
    }
    if (msg == WM_TIMER && wp == JOB_DONE_TIMER) {
        job_poll();
        return 0;
    }
    if (msg == WM_APP_DONE && (int)wp != JOB_READ && helpWnd != NULL) {
        /* The run ended under a help window (record 26 section 5.10):
         * held, the help window closed, and posted once again by
         * help_show when its DialogBoxParamA returns. */
        helpDone = 1;
        helpDoneWp = wp;
        if (!helpNested) {
            EndDialog(helpWnd, IDCANCEL);
        }
        return 0;
    }
    if (msg == WM_APP_DONE) {
        int hosted;

        EnterCriticalSection(&textLock);
        if (fallbackJob == (int)wp) {
            hosted = fallbackHosted;
            fallbackJob = 0;
        } else {
            hosted = job_complete_state((int)wp);
        }
        LeaveCriticalSection(&textLock);
        if ((int)wp == JOB_READ) {
            readDone = 1;
            if (readHookFailed) {
                EnableWindow(GetDlgItem(sheet, IDCANCEL), TRUE);
            }
            if (InterlockedExchange(&closeWanted, 0)) {
#ifndef RDCU_SCOPE_98UP
                if (inst_eng_w95_window()) {
                    inst_eng_guard_release();
                }
                if (inst_eng_ntw_window()) {
                    inst_eng_guard_release();
                }
#endif
                PropSheet_PressButton(sheet, PSBTN_CANCEL);
                return 0;
            }
            if (pageWnd[P_WELCOME] != NULL) {
                welcome_state(pageWnd[P_WELCOME]);
            }
        } else {
            if (hosted) {
                EnableWindow(GetDlgItem(sheet, IDCANCEL), TRUE);
            }
            /* The run ended: the bar's last reading (the end), then on to
             * the steps or the finish by itself. */
            if (pageWnd[P_PROGRESS] != NULL) {
                KillTimer(pageWnd[P_PROGRESS], PROG_TIMER);
                progress_bar(pageWnd[P_PROGRESS]);
            }
            PropSheet_SetWizButtons(sheet, PSWIZB_NEXT);
            PropSheet_PressButton(sheet, PSBTN_NEXT);
        }
        return 0;
    }
    if (msg == WM_APP_UNSTEADY) {
        return MessageBoxA(h, (const char *)lp, "RDC USB Setup",
                           MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING);
    }
    if (msg == WM_APP_GATE) {
        return MessageBoxA(h, inst_page_text(INST_PT_GATE), "RDC USB Setup",
                           MB_OKCANCEL | MB_ICONINFORMATION) == IDOK ? 1 : 0;
    }
    if (msg == WM_APP_FOCUS) {
        /* wParam 1: Back, a part of a settings page stepped back to. */
        HWND b = GetDlgItem(h, wp == 1 ? ID_SHEET_BACK : ID_SHEET_NEXT);

        if (b == NULL || !IsWindowVisible(b) || !IsWindowEnabled(b)) {
            b = GetDlgItem(h, ID_SHEET_FINISH);
        }
        if (b != NULL && IsWindowVisible(b) && IsWindowEnabled(b)) {
            SendMessageA(h, WM_NEXTDLGCTL, (WPARAM)b, TRUE);
            SendMessageA(h, DM_SETDEFID, (WPARAM)GetDlgCtrlID(b), 0);
        }
        return 0;
    }
    return CallWindowProcA(sheetProc, h, msg, wp, lp);
}

static int read_on_sheet(void)
{
#ifndef RDCU_SCOPE_98UP
    if (uninstallMode && (inst_eng_ntw_window() || inst_eng_w95_window()) &&
        readCode < 0) {
        return 1;
    }
#endif
    return !uninstallMode && !bootCommand;
}

static int CALLBACK sheet_cb(HWND h, UINT msg, LPARAM lp)
{
    (void)lp;
    if (msg == PSCB_INITIALIZED) {
        int timer;

        sheet = h;
        sheetProc = GET_PROC(h);
        SET_PROC(h, sheet_sub);
        /* Windows' own dialogs, and the 98 SE and ME helper's, are owned
         * by the sheet (record 26 section 3.1, record 27 section 4.1). */
        inst_eng_owner(h);
        PostMessageA(h, WM_APP_FIT, 0, 0);
        timer = SetTimer(h, JOB_DONE_TIMER, 100, NULL) != 0;
        if (read_on_sheet()) {
            /* Publish pending before the worker can complete. */
            readPending = 1;
            if (!timer || !start_job(JOB_READ)) {
                readPending = 0;
                readCode = planCode = planFirst = INST_EXIT_REFUSED;
                refusal = "Setup could not start its reading of this computer. "
                          "Close this window and run Setup again.";
                if (pageWnd[P_WELCOME] != NULL) {
                    welcome_state(pageWnd[P_WELCOME]);
                }
            } else if (readHookFailed) {
                EnableWindow(GetDlgItem(sheet, IDCANCEL), FALSE);
            }
        }
    }
    return 0;
}

/* ---- the sheet -------------------------------------------------------------- */

static const int installOrder[] = {
    P_WELCOME, P_UPGRADE, P_COMP,
#ifndef RDCU_NOBOOT
    P_BOOT,
#endif
    P_TBT, P_BASIC, P_CLASS, P_MFR,
    P_SUMMARY, P_PROGRESS, P_STEPS, P_FINISH
};

static const int bootOrder[] = { P_PROGRESS, P_STEPS, P_FINISH };

/* On a modal sheet, Return can activate Cancel even with Next disabled.
 * Filter the key before dialog processing, through JOB_READ's completion
 * on the sheet thread. Mouse clicks, Escape and the close box still work. */
static LRESULT CALLBACK sheet_keys(int code, WPARAM wp, LPARAM lp)
{
    MSG *key = (MSG *)lp;

    if (code == HC_ACTION && wp == PM_REMOVE &&
        key->message == WM_KEYDOWN && key->wParam == VK_RETURN &&
        read_in_progress() &&
        (key->hwnd == sheet || IsChild(sheet, key->hwnd))) {
        key->message = WM_NULL;
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

static int wizard_result(const INST_OPTS *options)
{
    if (!ended) {
        end_run(readCode >= 0 ? readCode : planCode >= 0 ? planCode
                                                         : INST_EXIT_REFUSED);
    }
    if (cancelledBeforeInstall && options->Boot.Operation < INST_BOOT_CONVERT) {
        MessageBoxA(NULL, finalLine != INST_FINAL_NO_CHANGES ?
                    inst_final_text(finalLine) :
                    uninstallMode ? "Uninstall was cancelled. No changes were made." :
                    inst_eng_upgrade_pending() ?
                    "The xHCI98 upgrade was cancelled. No changes were made." :
                    "Setup was cancelled. No changes were made.",
                    uninstallMode ? "RDC USB Uninstall" : "RDC USB Setup",
                    MB_OK | MB_ICONINFORMATION);
    }
    return exitCode;
}

static int run_wizard(void)
{
    static const int uorder[] = { P_WELCOME, P_SUMMARY, P_PROGRESS, P_FINISH };
    static const int tmpl[P_COUNT] = {
        IDD_WELCOME, IDD_FOUND, IDD_COMPONENTS, IDD_SETTINGS, IDD_SETTINGS,
        IDD_SUMMARY, IDD_PROGRESS, IDD_STEPS, IDD_FINISH,
        IDD_TBT, IDD_UPGRADE,
        IDD_CHOICES, IDD_BOOT, IDD_BASIC, IDD_MFR
    };
    static const char *const title[P_COUNT] = {
        "Welcome", "What was found", "Components", "USB settings",
        "Thunderbolt settings", "Summary", "Progress",
        "Steps left for you", "Finish", "Thunderbolt and USB4",
        "Upgrade from xHCI98", "Class drivers", "Boot from USB",
        "Basic drivers", "Manufacturer drivers"
    };
    PROPSHEETPAGEA pg[P_COUNT];
    HPROPSHEETPAGE hp[P_COUNT];
    PROPSHEETHEADERA h;
    HHOOK keys = NULL;
    const int *list = bootCommand ? bootOrder : uninstallMode ? uorder : installOrder;
    int n = bootCommand ? 3 : uninstallMode ? 4 :
            (int)(sizeof(installOrder) / sizeof(installOrder[0]));
    int i;

    for (i = 0; i < n; i++) {
        int p = list[i];
        memset(&pg[i], 0, sizeof(pg[i]));
        pg[i].dwSize = PROPSHEETPAGEA_V1_SIZE;
        pg[i].dwFlags = PSP_USETITLE | PSP_HASHELP;
        pg[i].hInstance = hInst;
        pg[i].pszTemplate = MAKEINTRESOURCEA(uninstallMode && p == P_WELCOME ?
                                             IDD_UWELCOME : tmpl[p]);
        pg[i].pszTitle = title[p];
        pg[i].pfnDlgProc = page_proc;
        pg[i].lParam = p;
        hp[i] = CreatePropertySheetPageA(&pg[i]);
        if (hp[i] == NULL) {
#ifdef RDCU_EARLY_WIZ
            while (i > 0) DestroyPropertySheetPage(hp[--i]);
#endif
#ifndef RDCU_SCOPE_98UP
            if (inst_eng_w95_window()) {
                while (i > 0) {
                    DestroyPropertySheetPage(hp[--i]);
                }
                end_run(INST_EXIT_REFUSED);
                return INST_EXIT_REFUSED;
            }
            if (inst_eng_ntw_window()) {
                end_run(INST_EXIT_REFUSED);
            }
#endif
            return INST_EXIT_REFUSED;
        }
    }
    memset(&h, 0, sizeof(h));
    /* Older COMCTL32 requires the version 1 header size. */
    h.dwSize = PROPSHEETHEADERA_V1_SIZE;
    h.dwFlags = PSH_WIZARD | PSH_USECALLBACK | PSH_USEICONID | PSH_HASHELP;
    h.hInstance = hInst;
    h.pszIcon = MAKEINTRESOURCEA(IDI_WIZ);
    h.pszCaption = uninstallMode ? "RDC USB Uninstall" : "RDC USB Setup";
    h.nPages = (UINT)n;
    h.phpage = hp;
    h.pfnCallback = sheet_cb;
    if (read_on_sheet()) {
        keys = SetWindowsHookExA(WH_GETMESSAGE, sheet_keys, NULL,
                                 GetCurrentThreadId());
        readHookFailed = keys == NULL;
    }
    PropertySheetA(&h);
    if (keys != NULL) {
        UnhookWindowsHookEx(keys);
    }
    return wizard_result(opts);
}

/* ---- WOW64 (W4) -------------------------------------------------------------- */

typedef BOOL (WINAPI *PFN_ISWOW64)(HANDLE, PBOOL);

/* The 32-bit window under WOW64 starts the x64 one from its own directory
 * with its own arguments, waits for it and returns its exit code. -1 when
 * this is not WOW64 or the x64 image is not there (the engine's refusal
 * then says so). */
static int wow64_start(void)
{
#ifdef _WIN64
    return -1;
#else
    PFN_ISWOW64 isWow64;
    BOOL wow = FALSE;
    char self[WIZ_PATH];
    char *cmd;
    const char *tail;
    char *slash;
    BOOL made;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = INST_EXIT_REFUSED;

    isWow64 = (PFN_ISWOW64)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                          "IsWow64Process");
    if (isWow64 == NULL || !isWow64(GetCurrentProcess(), &wow) || !wow) {
        return -1;
    }
    if (GetModuleFileNameA(NULL, self, sizeof(self)) == 0) {
        return -1;
    }
    slash = strrchr(self, '\\');
    if (slash == NULL) {
        return -1;
    }
    strcpy(slash + 1, inst_self_file(INST_ARCH_AMD64, INST_OWN_WINDOW));
    if (GetFileAttributesA(self) == 0xFFFFFFFFUL) {
        return -1;
    }
    /* The command line's tail: everything after the program's own name. */
    tail = GetCommandLineA();
    if (*tail == '"') {
        tail = strchr(tail + 1, '"');
        tail = tail != NULL ? tail + 1 : "";
    } else {
        while (*tail != '\0' && *tail != ' ' && *tail != '\t') {
            tail++;
        }
    }
    /* Sized from the parts: the x64 window gets the arguments whole, never
     * a command line cut in mid-switch. */
    cmd = (char *)malloc(strlen(self) + strlen(tail) + 3);
    if (cmd == NULL) {
        return -1;
    }
    cmd[0] = '"';
    strcpy(cmd + 1, self);
    strcat(cmd, "\"");
    strcat(cmd, tail);
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    made = CreateProcessA(self, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si,
                          &pi);
    free(cmd);
    if (!made) {
        return -1;
    }
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return (int)code;
#endif
}

/* ---- the self-test (record 26 section 11) ------------------------------------ */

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

/* 1 when a static control holds its text whole, wrapped at its width in
 * its font. */
static int fits(HWND ctl)
{
    char text[2048];
    RECT r;
    RECT need;
    HDC dc;
    HFONT f;
    HFONT old;

    if (ctl == NULL) {
        return 0;
    }
    GetWindowTextA(ctl, text, sizeof(text));
    if (text[0] == '\0') {
        return 1;
    }
    GetClientRect(ctl, &r);
    need = r;
    dc = GetDC(ctl);
    f = (HFONT)SendMessageA(ctl, WM_GETFONT, 0, 0);
    old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    DrawTextA(dc, text, -1, &need, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(ctl, dc);
    return need.bottom - need.top <= r.bottom - r.top &&
           need.right - need.left <= r.right - r.left + 1;
}

static WIZ_DLGRET CALLBACK st_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)dlg;
    (void)msg;
    (void)wp;
    (void)lp;
    return FALSE;
}

static void st_page(HWND parent, int tmpl, const int *ids, const int *texts,
                    int n, const char *what)
{
    HWND d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(tmpl), parent, st_proc,
                                0);

    /* The page templates are children: under the hidden parent here. */
    char msg[128];
    int i;

    st(d != NULL, what);
    if (d == NULL) {
        return;
    }
    for (i = 0; i < n; i++) {
        SetDlgItemTextA(d, ids[i], inst_page_text(texts[i]));
        _snprintf(msg, sizeof(msg) - 1, "%s: text %d fits its control", what,
                  texts[i]);
        msg[sizeof(msg) - 1] = '\0';
        st(fits(GetDlgItem(d, ids[i])), msg);
    }
    DestroyWindow(d);
}

/* A scrolling read-only box shows a number of whole lines of its font: its
 * formatting rectangle, where the edit control draws its text, is that
 * many lines high at least (owner: three at least). */
static void st_box_lines(HWND box, int lines, const char *what)
{
    HFONT f = (HFONT)SendMessageA(box, WM_GETFONT, 0, 0);
    HDC dc = GetDC(box);
    HFONT old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    TEXTMETRICA tm;
    RECT fmt;
    char msg[200];

    GetTextMetricsA(dc, &tm);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(box, dc);
    SendMessageA(box, EM_GETRECT, 0, (LPARAM)&fmt);
    _snprintf(msg, sizeof(msg) - 1, "%s shows %d whole lines (%ld px, a "
              "line %ld)", what, lines, (long)(fmt.bottom - fmt.top),
              (long)tm.tmHeight);
    msg[sizeof(msg) - 1] = '\0';
    st(fmt.bottom - fmt.top >= lines * tm.tmHeight, msg);
}

/* The install's Welcome page laid out by welcome_flow with its longest
 * paragraph and a two-line system line (task 44.7): the device table
 * holds four whole rows at least, under its header, with no row of it
 * lost to a horizontal bar. */
static void st_welcome_rows(HWND parent)
{
    HWND d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_WELCOME), parent,
                                st_proc, 0);
    HWND lv;
    LVITEMA it;
    RECT row;
    RECT cli;
    char msg[200];
    int i;

    st(d != NULL, "the welcome, laid out");
    if (d == NULL) {
        return;
    }
    SetDlgItemTextA(d, IDC_TEXT, inst_page_text(INST_PT_WELCOME_CM));
    SetDlgItemTextA(d, IDC_SYSTEM, "This computer: Windows 98 SE (4.10.2222 "
                    "A), 32-bit; the longest line this page gives a system, "
                    "and a second line.");
    {
        /* The log's line holds a path wider than it (record 23 section
         * 7.5.1): shortened in the middle, the name kept. */
        char line[WIZ_PATH + 16];
        int held = log_line_fit(GetDlgItem(d, IDC_LOG), "C:\\Documents and "
                                "Settings\\WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW\\"
                                "Local Settings\\WWWWWWWWWWWWWWWWWWWWWWWW\\"
                                "Temp\\RDCUINST.LOG", line, sizeof(line));
        st(held && strstr(line, "C:\\...\\") != NULL &&
           strstr(line, "\\RDCUINST.LOG") != NULL,
           "the log's line: a long path shortened to its control");
        held = log_line_fit(GetDlgItem(d, IDC_LOG), "C:\\RDCUINST.LOG", line,
                            sizeof(line));
        st(held && strcmp(line, "Log file: C:\\RDCUINST.LOG") == 0,
           "the log's line: the root file whole");
        /* Drawn as measured: an '&' in a folder's name is no prefix. */
        st((GetWindowLongA(GetDlgItem(d, IDC_LOG), GWL_STYLE) &
            SS_NOPREFIX) != 0, "the log's line: no prefix character");
    }
    SetDlgItemTextA(d, IDC_LOG, "The log: C:\\RDCUINST.LOG");
    welcome_flow(d);
    lv = GetDlgItem(d, IDC_LIST);
    found_columns(lv);
    for (i = 0; i < 6; i++) {
        memset(&it, 0, sizeof(it));
        it.mask = LVIF_TEXT;
        it.iItem = i;
        it.pszText = "USB 3 Controller (Intel Alpine Ridge) (RDC)";
        ListView_InsertItem(lv, &it);
        ListView_SetItemText(lv, i, 1, "rdcuxhci 3.2.0.0");
        ListView_SetItemText(lv, i, 2, "update (an older release)");
    }
    GetClientRect(lv, &cli);
    ListView_GetItemRect(lv, 3, &row, LVIR_BOUNDS);
    _snprintf(msg, sizeof(msg) - 1, "the welcome: the fourth row ends at %ld, "
              "the table's client at %ld", (long)row.bottom, (long)cli.bottom);
    msg[sizeof(msg) - 1] = '\0';
    st(row.bottom > 0 && row.bottom <= cli.bottom, msg);
    DestroyWindow(d);
}

/* The Components page's self-test (record 26 section 5.3.4, task 45.28):
 * the page laid out with every row's longest words in each variant of
 * shown rows, and in each the rows one below another with one gap, every
 * sentence one unit under its box at the height its words take, the gap
 * at least 2 units, the last row above the buttons, the folder's line
 * beside them, XHCIPFW's box indented under the Thunderbolt box, and on
 * 98 SE the storage row's words whole with no scroll bar for each of the
 * detection's notes (task 44.36). */
static RECT st_rect(HWND d, HWND c);

/* The folder's line beside the buttons: right of Change folder, within its
 * height, on the page. */
static int st_comp_dirline_ok(HWND d, const RECT *page)
{
    RECT l = st_rect(d, GetDlgItem(d, IDC_C_DIRLINE));
    RECT fo = st_rect(d, GetDlgItem(d, IDC_C_FOLDER));

    return l.left >= fo.right && l.top >= fo.top && l.bottom <= fo.bottom &&
           l.right <= page->right && l.bottom <= page->bottom;
}

/* Of the page texts given, the one that takes the most lines in control
 * id of d. */
static void st_comp_longest(HWND d, int id, const int *texts, int n)
{
    HWND c = GetDlgItem(d, id);
    int best = -1;
    int bestH = -1;
    int i;

    for (i = 0; i < n; i++) {
        int h;
        SetWindowTextA(c, inst_page_text(texts[i]));
        h = comp_text_h(d, id);
        if (h > bestH) {
            bestH = h;
            best = i;
        }
    }
    if (best >= 0) {
        SetWindowTextA(c, inst_page_text(texts[best]));
    }
}

/* Every row's words at their longest, the storage row's with note. */
static void st_comp_words(HWND d, const char *note)
{
    static const int drv[] = {
        INST_PT_DRIVERS_T, INST_PT_DRIVERS_T8, INST_PT_DRIVERS_OFF,
        INST_PT_DRIVERS_KEEP
    };
    static const int tb[] = {
        INST_PT_TB_T, INST_PT_TB_ABSENT, INST_PT_TB_INTEL, INST_PT_TB_PORTS
    };

    char text[1200];
    STK_BOX box;
    HWND check = GetDlgItem(d, IDC_C_DRIVERS);
    HDC dc;
    HFONT font, old;
    RECT client;
    SIZE extent;
    int labelFits = 0;

    memset(&box, 0, sizeof(box));
    box.Type = STK_T_XHCI;
    box.Count = 3;
    box.State = STK_B_OTHER;
    strcpy(box.Provider, "Advanced Micro Devices");
    strcpy(box.Driver, "amdxhc31");
    strcpy(box.Inf, "oem123.inf");
    inst_stk_label(&box, text, sizeof(text));
    SetDlgItemTextA(d, IDC_C_DRIVERS, text);
    dc = check != NULL ? GetDC(check) : NULL;
    if (dc != NULL) {
        font = (HFONT)SendMessageA(check, WM_GETFONT, 0, 0);
        old = font != NULL ? (HFONT)SelectObject(dc, font) : NULL;
        labelFits = GetClientRect(check, &client) &&
                    GetTextExtentPoint32A(dc, text, (int)strlen(text), &extent) &&
                    extent.cx <= client.right - client.left -
                                 GetSystemMetrics(SM_CXMENUCHECK) - 4;
        if (old != NULL) {
            SelectObject(dc, old);
        }
        ReleaseDC(check, dc);
    }
    st(labelFits, "the USB 3 driver label fits on one line beside the checkbox");
    st_comp_longest(d, IDC_C_DRIVERS_T, drv, 4);
    /* The takeover row at its longest (record 26 section 5.3.10): two
     * digits, a name as long as the sentence says. */
    inst_take_box_text(99, text, sizeof(text));
    SetDlgItemTextA(d, IDC_C_TAKE, text);
    inst_take_line_text(99, "WWWWWWWWWWWWWWWWWWWWWWWW", text, sizeof(text));
    SetDlgItemTextA(d, IDC_C_TAKE_T, text);
    SetDlgItemTextA(d, IDC_C_STOR, inst_page_text(INST_PT_STOR));
    SetDlgItemTextA(d, IDC_C_STOR_T, note);
    SetDlgItemTextA(d, IDC_C_TB, inst_page_text(INST_PT_TB));
    st_comp_longest(d, IDC_C_TB_T, tb, 4);
    SetDlgItemTextA(d, IDC_C_TRAY, inst_page_text(INST_PT_TRAY));
    SetDlgItemTextA(d, IDC_C_FAST, inst_page_text(INST_PT_FAST));
}

/* The page laid out as one system shows it, and checked; what names the
 * variant in a failure. */
/* A control's own shown state (its WS_VISIBLE style: the self-test's
 * parent is never shown, so IsWindowVisible would read every child hidden)
 * against the page's rule. */
static int st_comp_vis_ok(HWND d, int id, const char *what)
{
    int vis = (GetWindowLongA(GetDlgItem(d, id), GWL_STYLE) & WS_VISIBLE) != 0;

    if (vis != (comp_shown(id) != 0)) {
        printf("components (%s): control %d %s, its row %s\n", what, id,
               vis ? "shown" : "hidden", vis ? "hidden" : "shown");
        return 0;
    }
    return 1;
}

static int st_comp_row(HWND d, const int *ids, const char *what, int g,
                       int under, RECT *prev, int *first)
{
    int box = comp_shown(ids[0]);
    int sentence = ids[1] != 0 && comp_shown(ids[1]);
    int topId = box ? ids[0] : ids[1];
    RECT top;
    int ok = 1;

    if (!box && !sentence) {
        return 1;
    }
    top = st_rect(d, GetDlgItem(d, topId));
    if ((*first && top.top != comp_du(d, 2)) ||
        (!*first && top.top - prev->bottom != g)) {
        printf("components (%s): control %d at %ld, the row above ends "
               "at %ld, the gap %d px\n", what, topId,
               (long)top.top, (long)prev->bottom, g);
        ok = 0;
    }
    *prev = top;
    *first = 0;
    if (sentence) {
        RECT t = box ? st_rect(d, GetDlgItem(d, ids[1])) : top;
        int height = comp_text_h(d, ids[1]);
        if ((box && t.top - top.bottom != under) || t.bottom - t.top != height) {
            printf("components (%s): sentence %d at %ld..%ld, expected "
                   "height %d px\n", what, ids[1], (long)t.top,
                   (long)t.bottom, height);
            ok = 0;
        }
        *prev = t;
    }
    return ok;
}

static void st_comp_variant(HWND parent, const char *what, int stor, int pfw,
                            int restage, int s98, int tray, int v9x,
                            int vshown, const char *note)
{
    HWND d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_COMPONENTS),
                                parent, st_proc, 0);
    enum {
        SAVE_STOR_SHOWN, SAVE_PFW_SHOWN, SAVE_RESTAGE_SYS, SAVE_TRAY_HERE,
        SAVE_COUNT
    };
    int saved[SAVE_COUNT];
    char savedNote[sizeof(storShort)];
    RECT page;
    RECT foot;
    RECT prev;
    RECT once[sizeof(compRows) / sizeof(compRows[0])][2];
    size_t i;
    int g;
    int under;
    int first = 1;
    int ok = 1;
    char msg[300];

    _snprintf(msg, sizeof(msg) - 1, "the components (%s)", what);
    msg[sizeof(msg) - 1] = '\0';
    st(d != NULL, msg);
    if (d == NULL) {
        return;
    }
    saved[SAVE_STOR_SHOWN] = storShown;
    saved[SAVE_PFW_SHOWN] = pfwShown;
    saved[SAVE_RESTAGE_SYS] = restageSys;
    saved[SAVE_TRAY_HERE] = trayHere;
    inst_copy(savedNote, storShort, sizeof(savedNote));
    storShown = stor;
    pfwShown = pfw;
    restageSys = restage;
    trayHere = tray;
    (void)s98;      /* Stor98 and S98VSD.VXD are not carried */
    (void)v9x;
    (void)vshown;
    inst_copy(storShort, note != NULL ? note : "", sizeof(storShort));
    st_comp_words(d, storShort);
    comp_layout(d);
    /* The same however often it runs. */
    for (i = 0; i < sizeof(compRows) / sizeof(compRows[0]); i++) {
        once[i][0] = st_rect(d, GetDlgItem(d, compRows[i][0]));
        if (compRows[i][1] != 0) {
            once[i][1] = st_rect(d, GetDlgItem(d, compRows[i][1]));
        }
    }
    comp_layout(d);
    for (i = 0; i < sizeof(compRows) / sizeof(compRows[0]); i++) {
        RECT a = st_rect(d, GetDlgItem(d, compRows[i][0]));
        if (memcmp(&a, &once[i][0], sizeof(a)) != 0 ||
            (compRows[i][1] != 0 &&
             (a = st_rect(d, GetDlgItem(d, compRows[i][1])),
              memcmp(&a, &once[i][1], sizeof(a)) != 0))) {
            printf("components (%s): row %d moved at a second layout\n", what,
                   compRows[i][0]);
            ok = 0;
        }
    }
    GetClientRect(d, &page);
    foot = st_rect(d, GetDlgItem(d, IDC_C_SETTINGS));
    g = comp_du(d, compGap);
    under = comp_du(d, 1);
    /* The largest gap that fits was taken. */
    if (compGap < 4 && comp_stack(d, compGap + 1, 0) +
                       comp_du(d, compGap + 1) <= foot.top) {
        printf("components (%s): the gap %d units, %d would fit\n", what,
               compGap, compGap + 1);
        ok = 0;
    }
    memset(&prev, 0, sizeof(prev));
    for (i = 0; i < sizeof(compRows) / sizeof(compRows[0]); i++) {
        ok &= st_comp_vis_ok(d, compRows[i][0], what);
        if (compRows[i][1] != 0) {
            ok &= st_comp_vis_ok(d, compRows[i][1], what);
        }
        ok &= st_comp_row(d, compRows[i], what, g, under, &prev, &first);
    }
    if (compGap < 1 || prev.bottom + g > foot.top ||
        foot.bottom > page.bottom) {
        printf("components (%s): the gap %d units, the last row ends at %ld, "
               "the buttons at %ld..%ld, the page at %ld\n", what, compGap,
               (long)prev.bottom, (long)foot.top, (long)foot.bottom,
               (long)page.bottom);
        ok = 0;
    }
    if (!st_comp_dirline_ok(d, &page)) {
        printf("components (%s): the folder's line not beside the buttons\n",
               what);
        ok = 0;
    }
    if (stor) {
        HWND box = GetDlgItem(d, IDC_C_STOR_T);
        RECT cli;
        GetClientRect(box, &cli);
        if (comp_stor_h(d) > cli.bottom ||
            (GetWindowLongA(box, GWL_STYLE) & WS_VSCROLL) != 0) {
            printf("components (%s): the storage words take %d px, the "
                   "control holds %ld\n", what, comp_stor_h(d),
                   (long)cli.bottom);
            ok = 0;
        }
    }
    _snprintf(msg, sizeof(msg) - 1, "the components evenly spaced, all above "
              "the buttons (%s)", what);
    msg[sizeof(msg) - 1] = '\0';
    st(ok, msg);
    storShown = saved[SAVE_STOR_SHOWN];
    pfwShown = saved[SAVE_PFW_SHOWN];
    restageSys = saved[SAVE_RESTAGE_SYS];
    trayHere = saved[SAVE_TRAY_HERE];
    inst_copy(storShort, savedNote, sizeof(storShort));
    DestroyWindow(d);
}

/* The variants of shown rows the systems give (record 26 section 5.3.4):
 * 2000 to 10 and ME without the storage row, 64-bit without XHCIPFW,
 * Vista and later with the restage box, a package without Stor98 or the
 * tray tool; 98 SE with each of the detection's notes. */
static void st_comp_layout_nt(HWND parent)
{
    st_comp_variant(parent, "ME", 0, 1, 0, 1, 1, 1, 1, NULL);
    st_comp_variant(parent, "2000 and XP", 0, 1, 0, 1, 1, 0, 0, NULL);
    st_comp_variant(parent, "32-bit Vista and 7", 0, 1, 1, 1, 1, 0, 0, NULL);
    st_comp_variant(parent, "64-bit, and 8 to 10", 0, 0, 1, 1, 1, 0, 0,
                    NULL);
    st_comp_variant(parent, "no tray tool", 0, 0, 1, 1, 0, 0, 0, NULL);
    /* Record 26 section 5.3.10: the takeover row, on 2000 to 10 only. */
    takeHere = 1;
    st_comp_variant(parent, "2000 and XP, the takeover row", 0, 1, 0, 1, 1, 0,
                    0, NULL);
    st_comp_variant(parent, "32-bit Vista and 7, the takeover row", 0, 1, 1,
                    1, 1, 0, 0, NULL);
    st_comp_variant(parent, "64-bit, and 8 to 10, the takeover row", 0, 0, 1,
                    1, 1, 0, 0, NULL);
    /* Design record 0051: the leftovers' row with the most rows each
     * family shows. */
    leftHere = 1;
    st_comp_variant(parent, "32-bit Vista and 7, the takeover and "
                    "leftovers rows", 0, 1, 1, 1, 1, 0, 0, NULL);
    takeHere = 0;
    st_comp_variant(parent, "98 SE, the leftovers row", 1, 1, 0, 0, 1, 1, 1,
                    "");
    leftHere = 0;
    st_comp_variant(parent, "ME", 0, 1, 0, 1, 1, 1, 1, NULL);
    st_comp_variant(parent, "98 SE", 1, 1, 0, 0, 1, 1, 1, "");
}

static int st_boot_details(HWND parent, const BOOT_DETAILS *options)
{
    HWND dlg;
    int disk = opts->Boot.Operation == INST_BOOT_DISK;
    RECT bounds, field;

    if (disk) opts->Boot.System = 7;
    dlg = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_BOOT_DETAILS),
                            parent, boot_details, (LPARAM)options);
    st(dlg != NULL, "boot details creates the selected operation's dialog");
    if (!dlg) return 0;
    GetClientRect(dlg, &bounds);
    field = st_rect(dlg, GetDlgItem(dlg, disk ? IDC_BOOT_CD : IDC_BOOT_CONTROLLER));
    st(field.bottom <= bounds.bottom, "boot details fit inside their dialog");
    if (disk) {
        st(SendDlgItemMessageA(dlg, IDC_BOOT_SYSTEM, CB_GETCOUNT, 0, 0) ==
           (inst_boot_system_allowed(13) ? 3 : 2) &&
           SendDlgItemMessageA(dlg, IDC_BOOT_MEDIUM, CB_GETCOUNT, 0, 0) == 1 &&
           !(GetWindowLongA(GetDlgItem(dlg, IDC_BOOT_CD), GWL_STYLE) & WS_VISIBLE),
           "only carried targets, available media and available CD input are shown");
        SendDlgItemMessageA(dlg, IDC_BOOT_SYSTEM, CB_SETCURSEL, 0, 0);
        SendMessageA(dlg, WM_COMMAND, MAKEWPARAM(IDC_BOOT_SYSTEM, CBN_SELCHANGE), 0);
        st(SendDlgItemMessageA(dlg, IDC_BOOT_MEDIUM, CB_GETCOUNT, 0, 0) == 2,
           "changing target refreshes its available media");
        SendDlgItemMessageA(dlg, IDC_BOOT_MEDIUM, CB_SETCURSEL, 1, 0);
        if (inst_boot_system_allowed(13)) {
            SendDlgItemMessageA(dlg, IDC_BOOT_SYSTEM, CB_SETCURSEL, 2, 0);
            SendMessageA(dlg, WM_COMMAND, MAKEWPARAM(IDC_BOOT_SYSTEM, CBN_SELCHANGE), 0);
            st(boot_combo_value(dlg, IDC_BOOT_SYSTEM) == 13 &&
               SendDlgItemMessageA(dlg, IDC_BOOT_MEDIUM, CB_GETCOUNT, 0, 0) == 1 &&
               boot_combo_value(dlg, IDC_BOOT_MEDIUM) == INST_BOOT_FOLDER,
               "NT 4.0 xHCI offers its folder when its floppy is absent");
            opts->Boot.System = 13;
        } else {
            opts->Boot.System = 7;
        }
        opts->Boot.Medium = INST_BOOT_FOLDER;
        strcpy(opts->Boot.Destination, "E:\\");
    } else strcpy(opts->Boot.Controller, "1234:ff:1f.7");
    DestroyWindow(dlg);
    return 1;
}

static void st_boot_progress(HWND parent)
{
    HWND dlg = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_PROGRESS), parent, st_proc, 0);
    HWND savedPage = pageWnd[P_PROGRESS];
    TEXTBUF savedRun = runText;
    TEXTBUF *savedSink = sink;
    int savedBusy = busy;
    LONG savedCancel = cancelAsked;
    INST_BOOT saved = opts->Boot;
    NMHDR notice = {0};
    MSG msg;
    char line[144];
    static const char plan[] = "Test media identity and overwrite warning.";

    st(dlg != NULL, "boot command can open Progress");
    if (!dlg) return;
    st(bootOrder[0] == P_PROGRESS && bootOrder[2] == P_FINISH,
       "interactive boot switches start at Progress and show Finish");
    SET_PAGE(dlg, P_PROGRESS);
    pageWnd[P_PROGRESS] = dlg;
    memset(&runText, 0, sizeof(runText));
    sink = &runText;
    wiz_line(NULL, plan);
    if (PeekMessageA(&msg, dlg, WM_APP_LINE, WM_APP_LINE, PM_REMOVE))
        page_proc(dlg, msg.message, msg.wParam, msg.lParam);
    GetDlgItemTextA(dlg, IDC_DETAIL, line, sizeof(line));
    st(!strcmp(line, plan) && runText.Buf && !strcmp(runText.Buf, plan),
       "boot media plan reaches both Progress and the result transcript");

    busy = 1;
    cancelAsked = 0;
    opts->Boot.Operation = INST_BOOT_DISK;
    notice.code = PSN_QUERYCANCEL;
    page_proc(dlg, WM_NOTIFY, 0, (LPARAM)&notice);
    GetDlgItemTextA(dlg, IDC_TEXT, line, sizeof(line));
    st(!cancelAsked && !strcmp(line, "Wait for the boot operation to finish."),
       "boot progress explains that an active operation must finish");

    opts->Boot = saved;
    cancelAsked = savedCancel;
    busy = savedBusy;
    sink = savedSink;
    free(runText.Buf);
    runText = savedRun;
    pageWnd[P_PROGRESS] = savedPage;
    DestroyWindow(dlg);
}

static void st_boot_layout(HWND parent)
{
    INST_BOOT saved = opts->Boot;
    int saveOffer = bootOffers, saveComp = bootOnComp, saveGate = bootGate;
    int saveClear = bootCleared, saveStor = storShown, saveTray = trayHere;
    int saveEhci = ehciHere, saveLeft = leftHere, saveRestage = restageSys;
    HWND c = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_COMPONENTS), parent, st_proc, 0);
    HWND b = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_BOOT), parent, st_proc, 0);
    RECT page, note;
    LPARAM gateClick = 0;
    BOOT_DETAILS details = { (1u << 5) | (1u << 6) | (1u << 12), 1u << 5, 0 };

    st(c != NULL && b != NULL, "boot layout creates both pages");
    if (!c || !b) goto done;
#ifdef RDCU_NOBOOT
    st(installOrder[2] == P_COMP && installOrder[3] == P_TBT,
       "the scoped wizard omits the fallback page");
    comp_layout(c);
    st(!bootOffers && !bootOnComp &&
       GetDlgItem(c, IDC_BOOT_CONVERT) && GetDlgItem(c, IDC_BOOT_DISK) &&
       !(GetWindowLongA(GetDlgItem(c, IDC_BOOT_CONVERT), GWL_STYLE) & WS_VISIBLE) &&
       !(GetWindowLongA(GetDlgItem(c, IDC_BOOT_DISK), GWL_STYLE) & WS_VISIBLE),
       "the scoped wizard has no boot offers and hides both Components choices");
#else
    st(installOrder[2] == P_COMP && installOrder[3] == P_BOOT &&
       installOrder[4] == P_TBT, "the fallback follows Components and precedes Thunderbolt");
#endif
    memset(&opts->Boot, 0, sizeof(opts->Boot));
    bootOffers = 3;
    bootOnComp = bootGate = bootCleared = 0;
    storShown = trayHere = ehciHere = leftHere = restageSys = 0;
    st_comp_words(c, "");
    comp_layout(c);
    st(bootOnComp && compGap == 4 && page_skipped(P_BOOT),
       "both boot choices fit with the usual spacing");
    st(!IsDlgButtonChecked(c, IDC_BOOT_CONVERT) && !IsDlgButtonChecked(c, IDC_BOOT_DISK),
       "both normal boot choices initially clear");
    opts->Boot.Operation = INST_BOOT_DISK;
    opts->Boot.System = 6;
    strcpy(opts->Boot.Destination, "E:\\");
    page_back(c, P_COMP);
    comp_layout(c);
    st(IsDlgButtonChecked(c, IDC_BOOT_DISK) && !IsDlgButtonChecked(c, IDC_BOOT_CONVERT) &&
       !strcmp(opts->Boot.Destination, "E:\\"),
       "Back keeps a visible boot choice and its target");

    storShown = trayHere = ehciHere = leftHere = 1;
#ifdef RDCU_EARLY_WIZ
    /* Exercise the fallback with a dense note at the 3.10 dialog metrics. */
    st_comp_words(c, "Windows still needs USBSTOR.INF for some attached storage devices.\r\n"
                    "The attached storage devices will be listed separately.\r\n"
                    "The storage drivers are stored for later.\r\n"
                    "The device may need to be installed separately.\r\n"
                    "Check the Summary for the current plan.\r\n"
                    "The installer keeps the existing storage driver.\r\n"
                    "The current driver is shown beside each device.");
#else
    st_comp_words(c, "Windows still needs USBSTOR.INF for some attached storage devices.");
#endif
    SetDlgItemTextA(c, IDC_C_EHCI_T, "Windows has no driver for this controller.");
    comp_layout(c);
    st(!bootOnComp && !page_skipped(P_BOOT), "dense Components uses the fallback");
    st(!opts->Boot.Operation && !opts->Boot.Destination[0] && bootCleared,
       "moving choices behind a closed gate clears the operation and target");
    SET_PAGE(b, P_BOOT);
    boot_fill(b);
    st(!IsDlgButtonChecked(b, IDC_BOOT_GATE) &&
       !(GetWindowLongA(GetDlgItem(b, IDC_BOOT_DISK), GWL_STYLE) & WS_VISIBLE),
       "the fallback initially hides both choices");
    CheckDlgButton(b, IDC_BOOT_GATE, BST_CHECKED);
    page_proc(b, WM_COMMAND, MAKEWPARAM(IDC_BOOT_GATE, BN_CLICKED), gateClick);
    st(!IsDlgButtonChecked(b, IDC_BOOT_CONVERT) && !IsDlgButtonChecked(b, IDC_BOOT_DISK),
       "opening the gate selects neither operation");
    st(GetNextDlgTabItem(b, GetDlgItem(b, IDC_BOOT_GATE), FALSE) ==
       GetDlgItem(b, IDC_BOOT_CONVERT) &&
       GetNextDlgTabItem(b, GetDlgItem(b, IDC_BOOT_CONVERT), FALSE) ==
       GetDlgItem(b, IDC_BOOT_DISK), "Tab reaches gate, conversion and disk in order");
    note = st_rect(b, GetDlgItem(b, IDC_BOOT_NOTE));
    GetClientRect(b, &page);
    st(note.bottom <= page.bottom, "fallback choices and notice fit the fixed page");
    CheckDlgButton(b, IDC_BOOT_DISK, BST_CHECKED);
    boot_select_with(b, IDC_BOOT_DISK, st_boot_details, &details);
    st(IsDlgButtonChecked(b, IDC_BOOT_DISK) && !IsDlgButtonChecked(b, IDC_BOOT_CONVERT),
       "selecting disk leaves only disk checked");
    CheckDlgButton(b, IDC_BOOT_CONVERT, BST_CHECKED);
    boot_select_with(b, IDC_BOOT_CONVERT, st_boot_details, &details);
    st(IsDlgButtonChecked(b, IDC_BOOT_CONVERT) && !IsDlgButtonChecked(b, IDC_BOOT_DISK) &&
       !opts->Boot.Destination[0], "clicking conversion replaces the disk choice and target");
    page_back(b, P_BOOT);
    boot_fill(b);
    st(IsDlgButtonChecked(b, IDC_BOOT_CONVERT) && !IsDlgButtonChecked(b, IDC_BOOT_DISK) &&
       !strcmp(opts->Boot.Controller, "1234:ff:1f.7"), "fallback retains one visible choice and its target");
    CheckDlgButton(b, IDC_BOOT_GATE, BST_UNCHECKED);
    page_proc(b, WM_COMMAND, MAKEWPARAM(IDC_BOOT_GATE, BN_CLICKED), gateClick);
    st(!opts->Boot.Operation && !opts->Boot.Controller[0] && bootCleared,
       "closing the gate clears the operation and its target");
done:
    if (b) DestroyWindow(b);
    if (c) DestroyWindow(c);
    opts->Boot = saved;
    bootOffers = saveOffer;
    bootOnComp = saveComp;
    bootGate = saveGate;
    bootCleared = saveClear;
    storShown = saveStor;
    trayHere = saveTray;
    ehciHere = saveEhci;
    leftHere = saveLeft;
    restageSys = saveRestage;
}

static void st_comp_layout(HWND parent)
{
    static const int kinds[][2] = {
        /* found, own, of the seven */
        { 0, 0 }, { 7, 0 }, { 3, 0 }, { 0, 7 }, { 0, 3 }
    };
    int st7[INST_STOR_COUNT];
    char note[200];
    char last[20][200];
    int seen = 0;
    int k;
    int i;
    int nusb;
    int half;

    st_comp_variant(parent, "98 SE with complete NUSB", INST_STOR_BOX,
                    1, 0, 1, 1, 1, 1, inst_page_text(INST_PT_STOR_T));
    st_comp_variant(parent, "98 SE with incomplete NUSB", INST_STOR_BOX,
                    1, 0, 1, 1, 1, 1, inst_page_text(INST_PT_STOR_T));
    inst_copy(note, inst_page_text(INST_PT_STOR_HALF), sizeof(note));
    strncat(note, " ", sizeof(note) - strlen(note) - 1);
    strncat(note, inst_page_text(INST_PT_STOR_T), sizeof(note) - strlen(note) - 1);
    st_comp_variant(parent, "98 SE with lone INF and NUSB evidence", INST_STOR_BOX,
                    1, 0, 1, 1, 1, 1, note);
    inst_copy(note, "The earlier storage driver is selected for removal "
              "because this package carries no replacement. ", sizeof(note));
    strncat(note, inst_page_text(INST_PT_STOR_HALF),
            sizeof(note) - strlen(note) - 1);
    st_comp_variant(parent, "98 SE with storage removal and lone INF", INST_STOR_BOX,
                    1, 0, 1, 1, 1, 1, note);
    for (k = 0; k < (int)(sizeof(kinds) / sizeof(kinds[0])); k++) {
        for (i = 0; i < INST_STOR_COUNT; i++) {
            st7[i] = i < kinds[k][0] ? INST_STOR_SAME :
                     i < kinds[k][1] ? INST_STOR_OWN : INST_STOR_ABSENT;
        }
        for (nusb = 0; nusb <= 1; nusb++) {
            for (half = 0; half <= 1; half++) {
                int j;
                inst_stor_short_text(note, sizeof(note), st7, nusb, half);
                for (j = 0; j < seen && strcmp(last[j], note) != 0; j++) {
                }
                if (j < seen || seen >= 20) {
                    continue;
                }
                inst_copy(last[seen++], note, sizeof(last[0]));
                st_comp_variant(parent, note, 1, 1, 0, 1, 1, 1, 1, note);
            }
        }
    }
}

/* A control's rectangle in its dialog's client coordinates. */
static RECT st_rect(HWND d, HWND c)
{
    RECT r;
    POINT pt;

    GetWindowRect(c, &r);
    pt.x = r.left;
    pt.y = r.top;
    ScreenToClient(d, &pt);
    r.right = pt.x + (r.right - r.left);
    r.bottom = pt.y + (r.bottom - r.top);
    r.left = pt.x;
    r.top = pt.y;
    return r;
}

/* A drop-down's entries (record 26 section 5.4, "The layout"): each
 * within the closed box less the allowance the open list adds to the
 * longest (combo_fit), so the open list is the box's width, and that it
 * is. */
static void st_combo(HWND combo, const char *what)
{
    char text[320];
    char msg[200];
    HFONT f = (HFONT)SendMessageA(combo, WM_GETFONT, 0, 0);
    HDC dc = GetDC(combo);
    HFONT old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    int dropped = (int)SendMessageA(combo, CB_GETDROPPEDWIDTH, 0, 0);
    int n = (int)SendMessageA(combo, CB_GETCOUNT, 0, 0);
    int longest = 0;
    int measured = 0;
    int room;
    RECT r;
    SIZE sz;
    int k;

    /* Every entry measured, or the checks below prove nothing. */
    for (k = 0; k < n; k++) {
        int len = (int)SendMessageA(combo, CB_GETLBTEXTLEN, (WPARAM)k, 0);
        if (len <= 0 || len >= (int)sizeof(text) ||
            (int)SendMessageA(combo, CB_GETLBTEXT, (WPARAM)k,
                              (LPARAM)text) != len ||
            !GetTextExtentPoint32A(dc, text, len, &sz)) {
            continue;
        }
        measured++;
        if (sz.cx > longest) {
            longest = sz.cx;
        }
    }
    if (old != NULL) {
        SelectObject(dc, old);
    }
    _snprintf(msg, sizeof(msg) - 1, "%s: every entry measured (%d of %d)",
              what, measured, n);
    msg[sizeof(msg) - 1] = '\0';
    st(n > 0 && measured == n, msg);
    ReleaseDC(combo, dc);
    GetWindowRect(combo, &r);
    room = (r.right - r.left) - combo_extra(combo);
    _snprintf(msg, sizeof(msg) - 1, "%s: every entry (the longest %d) within "
              "the closed box (%d)", what, longest, room);
    msg[sizeof(msg) - 1] = '\0';
    st(n > 0 && longest <= room, msg);
    _snprintf(msg, sizeof(msg) - 1, "%s: the open list (%d) is the closed "
              "box's width (%ld)", what, dropped, (long)(r.right - r.left));
    msg[sizeof(msg) - 1] = '\0';
    st(dropped == r.right - r.left, msg);
}

/* One part of a settings page as laid out (record 26 section 5.4, "The
 * layout"): every text whole, nothing over anything else or off the page,
 * the note six lines at least, each closed box across the column and its
 * open list as wide as its longest entry. */
static void st_lay_part(HWND d, const ROWPAGE *rp, const char *what)
{
    HWND note = GetDlgItem(d, IDC_S_NOTE);
    RECT page;
    RECT head = st_rect(d, GetDlgItem(d, IDC_S_HEAD));
    RECT n = st_rect(d, note);
    RECT adv = st_rect(d, GetDlgItem(d, IDC_S_ADVANCED));
    RECT nc;
    RECT prev = head;
    TEXTMETRICA tm;
    HDC dc;
    HFONT f;
    HFONT old;
    char msg[160];
    int ok = 1;
    int i;

    GetClientRect(d, &page);
    st(fits(GetDlgItem(d, IDC_S_HEAD)), "the head fits");
    st(rp->Count >= 1 && rp->Count <= WIZ_LAY_PER_PART, "one to three rows a "
       "part");
    for (i = 0; i < rp->Count; i++) {
        const ROWCTL *rc = &rp->R[i];
        RECT l = st_rect(d, rc->Label);
        RECT w = st_rect(d, rc->Now);
        RECT c = st_rect(d, rc->Choice);
        char cls[16];
        _snprintf(msg, sizeof(msg) - 1, "%s, row %d: the label fits", what, i);
        msg[sizeof(msg) - 1] = '\0';
        st(fits(rc->Label), msg);
        _snprintf(msg, sizeof(msg) - 1, "%s, row %d: the now text fits", what,
                  i);
        msg[sizeof(msg) - 1] = '\0';
        st(fits(rc->Now), msg);
        if (l.top < prev.bottom || l.right > w.left || l.bottom > c.top ||
            w.bottom > c.top || w.right > head.right || c.right > head.right ||
            l.left != head.left || c.left != head.left) {
            printf("%s, row %d: label %ld..%ld, now %ld..%ld (x %ld..%ld), "
                   "choice %ld..%ld (x %ld..%ld), above it %ld\n", what, i,
                   (long)l.top, (long)l.bottom, (long)w.top, (long)w.bottom,
                   (long)w.left, (long)w.right, (long)c.top, (long)c.bottom,
                   (long)c.left, (long)c.right, (long)prev.bottom);
            ok = 0;
        }
        GetClassNameA(rc->Choice, cls, sizeof(cls));
        if (lstrcmpiA(cls, "COMBOBOX") == 0) {
            if (c.right != head.right) {
                printf("%s, row %d: the closed box ends at %ld, the column at "
                       "%ld\n", what, i, (long)c.right, (long)head.right);
                ok = 0;
            }
            _snprintf(msg, sizeof(msg) - 1, "%s, row %d", what, i);
            msg[sizeof(msg) - 1] = '\0';
            st_combo(rc->Choice, msg);
        }
        prev = c;
    }
    if (n.top < prev.bottom || n.bottom > page.bottom || n.left != head.left ||
        adv.left < n.right || adv.right > page.right ||
        adv.bottom > page.bottom || adv.top < prev.bottom) {
        printf("%s: the note %ld..%ld (x %ld..%ld), the last row ends at %ld, "
               "Advanced x %ld..%ld y %ld..%ld, the page %ldx%ld\n", what,
               (long)n.top, (long)n.bottom, (long)n.left, (long)n.right,
               (long)prev.bottom, (long)adv.left, (long)adv.right,
               (long)adv.top, (long)adv.bottom, (long)page.right,
               (long)page.bottom);
        ok = 0;
    }
    _snprintf(msg, sizeof(msg) - 1, "%s: no control over another, all on the "
              "page", what);
    msg[sizeof(msg) - 1] = '\0';
    st(ok, msg);
    dc = GetDC(note);
    f = (HFONT)SendMessageA(note, WM_GETFONT, 0, 0);
    old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
    GetTextMetricsA(dc, &tm);
    if (old != NULL) {
        SelectObject(dc, old);
    }
    ReleaseDC(note, dc);
    /* The edit control's formatting rectangle: where its text is drawn. */
    SendMessageA(note, EM_GETRECT, 0, (LPARAM)&nc);
    _snprintf(msg, sizeof(msg) - 1, "%s: the note shows six lines (%ld px, "
              "a line %ld)", what, (long)(nc.bottom - nc.top),
              (long)tm.tmHeight);
    msg[sizeof(msg) - 1] = '\0';
    st(nc.bottom - nc.top >= 6 * tm.tmHeight, msg);
}

/* The made-up rows of the drivers' values: every value of the table for
 * the pages and Advanced, in one form (0 mixed, 1 set machine-wide, 2
 * greyed: the values another system has alone). */
static void st_rows(int form)
{
    int i;
    int k;

    rowCount = 0;
    for (i = 0; i < instValueCount && rowCount < INST_MAX_VALUES; i++) {
        INST_ROW *r = &rows[rowCount];
        if ((instValues[i].Inf != INST_INF_XHCI &&
             instValues[i].Inf != INST_INF_CM) ||
            (form == 2 && inst_value_only(i) == NULL)) {
            continue;
        }
        memset(r, 0, sizeof(*r));
        r->Value = i;
        r->Asked = instValues[i].Asked != 0;
        r->Mask = instValues[i].Settable | instValues[i].Asked;
        r->Def = instValues[i].Def;
        r->Same = form != 0;
        r->InForce = r->Def;
        r->MwState = form == 1;
        r->MwValue = 0xFFFFFFFFUL;
        r->NowCount = 2;
        for (k = 0; k < 2; k++) {
            r->Now[k].State = 1;
            r->Now[k].Value = (INST_U32)k;
            r->Now[k].Desc = "Intel(R) USB 3.0 eXtensible Host "
                             "Controller";
        }
        r->Greyed = form == 2;
        rowCount++;
    }
}

/* Record 32 section 12.8.15.12: the reads row's note ends with the
 * board's sentence, whole, for each class; none with no ASM4242 host or
 * on a greyed row. */
static void st_board_note(void)
{
    char note[4096];
    const char *s;
    size_t n;
    int form;
    int c;
    int i;

    for (form = 0; form <= 2; form += 2) {
        st_rows(form);
        for (i = 0; i < rowCount; i++) {
            if (!inst_eq(instValues[rows[i].Value].Name,
                         "RdcUsbCmAsm4242Reads")) {
                continue;
            }
            for (c = INST_BOARD_NONE; c <= INST_BOARD_UNREAD; c++) {
                stBoard = c;
                row_note(&rows[i], note, sizeof(note));
                s = inst_board_note(c);
                n = strlen(s);
                if (form == 2 || c == INST_BOARD_NONE) {
                    st(strstr(note, "This board:") == NULL,
                       "the reads row: no board sentence greyed or with no "
                       "host");
                } else {
                    st(strlen(note) > n &&
                       strcmp(note + strlen(note) - n, s) == 0,
                       "the reads row's note ends with the board's sentence");
                }
            }
        }
    }
    stBoard = -1;
    rowCount = 0;
}

/* Record 32 section 12.8.15.12: the board's box at the Thunderbolt and
 * USB4 page's Next: an answer before the countdown's end goes on, the end
 * and Skip give up (the board then not checked), the countdown's text
 * fits, Back and Next again do not ask twice. */
static void st_board_wait(HWND parent)
{
    HWND d;
    int savedHave = tbHave;
    int savedChoice = tbChoice;
    int k;

    stBoardFake = 1;
    for (k = 0; k < 3; k++) {
        stBoardTick = 100000UL;
        stBoardPend = k != 0;
        stBoardGaveUp = 0;
        d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_BOARD), parent,
                               board_proc, 0);
        st(d != NULL, "the board's box");
        if (d == NULL) {
            continue;
        }
        st(fits(GetDlgItem(d, IDC_B_TEXT)), "the board's countdown fits");
        if (k == 0) {
            SendMessageA(d, WM_TIMER, BOARD_TIMER, 0);
            st(boardResult == BOARD_ANSWERED && stBoardGaveUp == 0,
               "the board's answer before the end: on at once");
        } else if (k == 1) {
            stBoardTick += 5000UL;
            SendMessageA(d, WM_TIMER, BOARD_TIMER, 0);
            st(boardResult == 0, "the board's countdown still running");
            stBoardTick += 5000UL;
            SendMessageA(d, WM_TIMER, BOARD_TIMER, 0);
            st(boardResult == BOARD_TIMED_OUT && stBoardGaveUp == 1,
               "the board's countdown at 0: given up, on");
        } else {
            SendMessageA(d, WM_COMMAND, IDCANCEL, 0);
            st(boardResult == BOARD_SKIPPED && stBoardGaveUp == 2,
               "Skip: given up, on");
        }
        DestroyWindow(d);
    }
    tbHave = 1;
    tbChoice = 1;
    boardWaited = 0;
    stBoardOpened = 0;
    stBoardPend = 1;
    tbt_board_next(parent);
    tbt_board_next(parent);
    st(stBoardOpened == 1, "Back and Next again: the board not asked twice");
    tbChoice = 0;
    boardWaited = 0;
    tbt_board_next(parent);
    st(stBoardOpened == 1, "the box unticked: the board never asked");
    boardWaited = 0;
    stBoardFake = 0;
    stBoardPend = 0;
    boardResult = 0;
    tbHave = savedHave;
    tbChoice = savedChoice;
}

/* A choice made on a part kept across Next and Back (record 26 section
 * 5.4, "The layout"): the first row's first entry that writes chosen, the
 * page left to its last part and back to its first. */
static void st_keep(HWND d, int page)
{
    ROWPAGE *rp = page_rows(page);
    const INST_ROW *r;
    int n;
    int k;

    settings_fill(d, page, 0);
    if (rp->Count == 0) {
        return;
    }
    r = &rows[rp->R[0].Row];
    if (r->Greyed || instValues[r->Value].Hi != 0) {
        rows_clear(rp);
        return;
    }
    n = (int)SendMessageA(rp->R[0].Choice, CB_GETCOUNT, 0, 0);
    for (k = 0; k < n; k++) {
        INST_U32 data = (INST_U32)(size_t)SendMessageA(rp->R[0].Choice,
                                                        CB_GETITEMDATA,
                                                        (WPARAM)k, 0);
        if (data != 0xFFFFFFFFUL && choice_writes(r, 0, data)) {
            break;
        }
    }
    if (k < n) {
        SendMessageA(rp->R[0].Choice, CB_SETCURSEL, (WPARAM)k, 0);
        st(settings_leave(d, page), "the part left");
        settings_fill(d, page, -1);
        st(settings_leave(d, page), "the last part left");
        settings_fill(d, page, 0);
        st(choiceSet[r->Value] &&
           (int)SendMessageA(rp->R[0].Choice, CB_GETCURSEL, 0, 0) == k,
           "a choice made on the first part kept after Next and Back");
        choiceSet[r->Value] = 0;
    }
    rows_clear(rp);
}

/* The Advanced dialog with each of a page's advanced values shown in
 * turn: its list's entries within the closed box, the open list as wide
 * as the longest. */
static void st_advanced(HWND parent, int page, const char *form)
{
    HWND a;
    char what[96];
    int i;

    advPage = page;
    a = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_ADVANCED), parent,
                           adv_proc, 0);
    st(a != NULL, "the Advanced dialog");
    if (a == NULL) {
        return;
    }
    for (i = 0; i < advCount; i++) {
        adv_show(a, i);
        if (instValues[rows[advIdx[i]].Value].Hi != 0 ||
            instValues[rows[advIdx[i]].Value].Kind == INST_VK_TEXT) {
            continue;
        }
        _snprintf(what, sizeof(what) - 1, "Advanced, %s, %s", form,
                  instValues[rows[advIdx[i]].Value].Name);
        what[sizeof(what) - 1] = '\0';
        st_combo(GetDlgItem(a, IDC_A_CHOICE), what);
    }
    DestroyWindow(a);
}

/* Every settings page laid out (record 26 sections 5.4 and 11), every
 * part, at the IDD_SETTINGS template's size and at the sheet's (the
 * Components template's): the drivers' pages with every asked value of
 * the table, mixed, set machine-wide and greyed, and Stor98's with its
 * asked rows on both systems, set and not set; a choice kept across
 * parts; the Advanced dialog's lists. */
static void st_settings_layout(HWND parent)
{
    static const char *const form[] = { "mixed", "machine-wide", "greyed" };
    static const char *const size[] = { "the template", "the sheet" };
    static const int pages[] = { P_USB, P_TBS };
    HWND d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_SETTINGS), parent,
                                st_proc, 0);
    HWND c = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_COMPONENTS),
                                parent, st_proc, 0);
    RECT win;
    RECT cli;
    RECT big;
    char what[128];
    int idx[WIZ_ROWS];
    int s;
    int v;
    int p;
    int i;
    int k;
    int seen;

    st(d != NULL && c != NULL, "the settings page for its layout");
    if (d == NULL || c == NULL) {
        return;
    }
    GetClientRect(c, &big);
    DestroyWindow(c);
    for (s = 0; s < 2; s++) {
        if (s == 1) {
            /* The sheet gives every page its largest template's size. */
            GetWindowRect(d, &win);
            GetClientRect(d, &cli);
            SetWindowPos(d, NULL, 0, 0, big.right + (win.right - win.left) -
                         cli.right, big.bottom + (win.bottom - win.top) -
                         cli.bottom, SWP_NOMOVE | SWP_NOZORDER |
                         SWP_NOACTIVATE);
        }
        for (v = 0; v < 3; v++) {
            st_rows(v);
            for (p = 0; p < 2; p++) {
                ROWPAGE *rp = page_rows(pages[p]);
                int n = rows_for(pages[p], 0, idx, WIZ_ROWS);
                settings_fill(d, pages[p], 0);
                seen = 0;
                for (k = 0; k < rp->Parts; k++) {
                    settings_fill(d, pages[p], k);
                    _snprintf(what, sizeof(what) - 1, "%s settings at %s, "
                              "%s, part %d of %d", pages[p] == P_USB ? "USB" :
                              "Thunderbolt", size[s], form[v], k + 1,
                              rp->Parts);
                    what[sizeof(what) - 1] = '\0';
                    if (n > 0) {
                        st_lay_part(d, rp, what);
                    }
                    for (i = 0; i < rp->Count; i++) {
                        st(seen + i < n && rp->R[i].Row == idx[seen + i],
                           "the rows in their order across the parts");
                    }
                    seen += rp->Count;
                }
                st(seen == n, "every row in one part");
                tab_ok_default(d);
                st((GetWindowLongA(GetDlgItem(d, IDC_S_ADVANCED), GWL_STYLE) &
                    0x0FL) == BS_PUSHBUTTON &&
                   (GetWindowLongA(GetDlgItem(d, IDC_S_PART), GWL_STYLE) &
                    0x0FL) == BS_PUSHBUTTON,
                   "a tab's Advanced and More not the default button");
                settings_fill(d, pages[p], -1);
                st(rp->Part == rp->Parts - 1, "entered by Back: the last "
                   "part");
                rows_clear(rp);
                st_keep(d, pages[p]);
                if (s == 0) {
                    st_advanced(parent, pages[p], form[v]);
                }
            }
        }
        rowCount = 0;
    }
    DestroyWindow(d);
}

/* Record 26 section 5.3.5: the page skipped on the Thunderbolt choice
 * alone; the approval's buttons from the row in their three states (1, 0,
 * neither where the controllers differ); the networking box and its
 * sentence shown when wired, open or greyed (record 35 section 9.5); the
 * rows above the page's foot. */
static void st_tbt(HWND parent)
{
    HWND d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_TBT), parent,
                                st_proc, 0);
    int savedTb = tbChoice;
    int savedCount = rowCount;
    INST_ROW savedRow = rows[0];
    int v = inst_value_find("RdcUsbCmApprove");
    RECT cli;
    RECT last;
    int ok;

    st(d != NULL, "the Thunderbolt and USB4 page made");
    tbChoice = 0;
    st(page_skipped(P_TBT), "the page skipped with the Thunderbolt choice "
       "off");
    tbChoice = 1;
    st(!page_skipped(P_TBT), "the page shown with it on");
    tbChoice = savedTb;
    if (d == NULL || v < 0) {
        st(v >= 0, "RdcUsbCmApprove in the table");
        if (d != NULL) {
            DestroyWindow(d);
        }
        return;
    }
    memset(&rows[0], 0, sizeof(rows[0]));
    rows[0].Value = v;
    rows[0].Def = 1;
    rows[0].Same = 1;
    rows[0].NowCount = 1;
    rows[0].InForce = 1;
    rowCount = 1;
    choiceSet[v] = 0;
    st(tbt_approve_row() == 0, "the approval's row found");
    st(rows_for(P_TBS, 0, &ok, 1) == 0, "the approval not on the Settings "
       "dialog's Thunderbolt tab");
    tbt_fill(d);
    st(IsDlgButtonChecked(d, IDC_T_APPR1) == BST_CHECKED &&
       IsDlgButtonChecked(d, IDC_T_APPR0) != BST_CHECKED,
       "the approval preselected 1 from the value in force");
    /* The keyboard reaches both: one group, the arrow keys moving between
     * the two buttons. */
    st(GetNextDlgGroupItem(d, GetDlgItem(d, IDC_T_APPR1), FALSE) ==
       GetDlgItem(d, IDC_T_APPR0) &&
       GetNextDlgGroupItem(d, GetDlgItem(d, IDC_T_APPR0), FALSE) ==
       GetDlgItem(d, IDC_T_APPR1), "the two approval buttons one group");
    rows[0].InForce = 0;
    tbt_fill(d);
    st(IsDlgButtonChecked(d, IDC_T_APPR0) == BST_CHECKED &&
       IsDlgButtonChecked(d, IDC_T_APPR1) != BST_CHECKED,
       "the approval preselected 0 from the value in force");
    rows[0].Same = 0;
    rows[0].MwState = 0;
    tbt_fill(d);
    st(IsDlgButtonChecked(d, IDC_T_APPR0) != BST_CHECKED &&
       IsDlgButtonChecked(d, IDC_T_APPR1) != BST_CHECKED,
       "neither selected where the controllers differ");
    rows[0].CmNew = 1;
    tbt_fill(d);
    {
        char note[400];
        GetDlgItemTextA(d, IDC_T_APPR_NOTE, note, sizeof(note));
        st(strstr(note, "different approval setting") != NULL &&
           strstr(note, "after restart") != NULL &&
           fits(GetDlgItem(d, IDC_T_APPR_NOTE)),
           "the mixed and the new-install notes both said, whole");
    }
    {
        /* Task 45.59 (record 35 section 9.5): the networking box and its
         * sentence, every other row shown too and the new-install note
         * said, the page's tallest common form (the two notes together
         * need controllers that differ as well); then greyed where the
         * package carries no network driver. */
        int sNetShown = netShown;
        int sNetOpen = netOpen;
        int sNetChoice = netChoice;
        int sPfw = pfwShown;
        netShown = 1;
        netOpen = 1;
        netChoice = 1;
        pfwShown = 1;
        rows[0].Same = 1;
        tbt_fill(d);
        st((GetWindowLongA(GetDlgItem(d, IDC_T_NET), GWL_STYLE) &
            WS_VISIBLE) == (INST_TBNET_WIRED ? WS_VISIBLE : 0) &&
           (GetWindowLongA(GetDlgItem(d, IDC_T_NET_T), GWL_STYLE) &
            WS_VISIBLE) == (INST_TBNET_WIRED ? WS_VISIBLE : 0),
           "the networking box and its sentence shown when wired");
        st(IsDlgButtonChecked(d, IDC_T_NET) == BST_CHECKED &&
           IsWindowEnabled(GetDlgItem(d, IDC_T_NET)),
           "the networking box open and ticked as chosen");
        st(fits(GetDlgItem(d, IDC_T_NET_T)), "the networking sentence whole");
        GetClientRect(d, &cli);
        last = st_rect(d, GetDlgItem(d, INST_TBNET_WIRED ? IDC_T_NET_T :
                                        IDC_T_APPR_NOTE));
        st(last.bottom <= cli.bottom, "the page's rows above its foot, "
           "every row shown");
        {
            /* Record 26 section 5.4.2 (task 46.7): Settings... at the
             * foot, every row above it. */
            RECT sb = st_rect(d, GetDlgItem(d, IDC_T_SETTINGS));
            st(last.bottom <= sb.top && sb.bottom <= cli.bottom &&
               sb.bottom >= cli.bottom - dlu_y(d, 4),
               "the page's Settings... at its foot, every row above it");
        }
        netOpen = 0;
        tbt_fill(d);
        st(IsDlgButtonChecked(d, IDC_T_NET) != BST_CHECKED &&
           !IsWindowEnabled(GetDlgItem(d, IDC_T_NET)),
           "the networking box greyed and unticked without the driver");
        netShown = sNetShown;
        netOpen = sNetOpen;
        netChoice = sNetChoice;
        pfwShown = sPfw;
    }
    choiceSet[v] = 0;
    rows[0] = savedRow;
    rowCount = savedCount;
    DestroyWindow(d);
}

/* Record 26 section 5.4.2 (task 46.7): the tabs each page's Settings...
 * offers, and the Components page's button greyed where the USB tab has
 * nothing to show. */
static void st_set_split(HWND parent)
{
    HWND d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_COMPONENTS),
                                parent, st_proc, 0);
    int savedCount = rowCount;
    INST_ROW savedRow = rows[0];
    int v = inst_value_find("RdcUsbInterruptMode");

    st(set_tabs(SET_USB, 1, 1, 1) == 1 &&
       set_tabs(SET_USB, 0, 1, 1) == 0 &&
       set_tabs(SET_USB, 1, 0, 1) == 0,
       "Components: the USB tab alone, where it has a row");
    st(set_tabs(SET_TB, 1, 1, 1) == 2 &&
       set_tabs(SET_TB, 0, 0, 1) == 2 &&
       set_tabs(SET_TB, 1, 1, 0) == 0,
       "Thunderbolt and USB4: its tab");
    st(d != NULL && v >= 0, "the Components page made, a USB row found");
    if (d == NULL || v < 0) {
        if (d != NULL) {
            DestroyWindow(d);
        }
        return;
    }
    memset(&rows[0], 0, sizeof(rows[0]));
    rows[0].Value = v;
    rows[0].Asked = 0;
    rowCount = 1;
    CheckDlgButton(d, IDC_C_DRIVERS, BST_CHECKED);
    comp_usb_state(d);
    st(IsWindowEnabled(GetDlgItem(d, IDC_C_SETTINGS)) != 0,
       "Components' Settings... open with the USB drivers ticked and an "
       "Advanced row");
    CheckDlgButton(d, IDC_C_DRIVERS, BST_UNCHECKED);
    comp_usb_state(d);
    st(!IsWindowEnabled(GetDlgItem(d, IDC_C_SETTINGS)),
       "Components' Settings... greyed with the USB drivers unticked");
    rowCount = 0;
    CheckDlgButton(d, IDC_C_DRIVERS, BST_CHECKED);
    comp_usb_state(d);
    st(!IsWindowEnabled(GetDlgItem(d, IDC_C_SETTINGS)),
       "Components' Settings... greyed with no USB row");
    {
        /* The last plan made with the USB drivers out of the run (no USB
         * row in it), the box ticked again: open, the press planning
         * again. */
        int savedUsb = usbChoice;
        usbChoice = 0;
        comp_usb_state(d);
        st(IsWindowEnabled(GetDlgItem(d, IDC_C_SETTINGS)) != 0,
           "Components' Settings... open with the USB drivers ticked again "
           "after a plan without them");
        /* Ticked again, then Back and Next: the choice kept, the plan
         * still owed (comp_keep). */
        {
            int savedOwed = compOwed;
            usbChoice = 1;
            compOwed = 2;
            comp_usb_state(d);
            st(IsWindowEnabled(GetDlgItem(d, IDC_C_SETTINGS)) != 0,
               "Components' Settings... open with a change still owed to "
               "the plan");
            compOwed = savedOwed;
        }
        usbChoice = savedUsb;
    }
    {
        /* Task 46.22 (record 26 section 5.3, draft 71): the USB drivers
         * unticked lock nothing on any system; with both unticked the
         * sentence is the tools-alone one off 8 to 10, with the
         * Thunderbolt box ticked the connection manager's. */
        int savedHave = tbHave;
        int savedNot = usbNotHere;
        int savedKeeps = xhciKeeps;
        int savedTake = takeOwn;
        int pass;
        tbHave = 1;
        xhciKeeps = 1;
        takeOwn = 0;
        for (pass = 0; pass < 2; pass++) {
            char got[400];
            usbNotHere = pass;
            if (!pass) {
                CheckDlgButton(d, IDC_C_DRIVERS, BST_CHECKED);
                comp_usb_state(d);
                GetDlgItemTextA(d, IDC_C_DRIVERS_T, got, sizeof(got));
                st(strcmp(got, inst_page_text(INST_PT_DRIVERS_KEEP)) == 0,
                   "Components: USB ticked, the current drivers stay");
            }
            CheckDlgButton(d, IDC_C_TB, BST_UNCHECKED);
            CheckDlgButton(d, IDC_C_DRIVERS, BST_UNCHECKED);
            comp_usb_state(d);
            GetDlgItemTextA(d, IDC_C_DRIVERS_T, got, sizeof(got));
            st(IsDlgButtonChecked(d, IDC_C_TB) == BST_UNCHECKED &&
               IsWindowEnabled(GetDlgItem(d, IDC_C_TB)) != 0 &&
               strcmp(got, inst_page_text(pass ? INST_PT_DRIVERS_T8 :
                                          INST_PT_DRIVERS_TOOLS)) == 0,
               "Components: the Thunderbolt box the user's with the USB "
               "drivers unticked, the tools-alone line");
            CheckDlgButton(d, IDC_C_TB, BST_CHECKED);
            comp_usb_state(d);
            GetDlgItemTextA(d, IDC_C_DRIVERS_T, got, sizeof(got));
            st(IsDlgButtonChecked(d, IDC_C_TB) == BST_CHECKED &&
               strcmp(got, inst_page_text(pass ? INST_PT_DRIVERS_T8 :
                                          INST_PT_DRIVERS_OFF)) == 0,
               "Components: the Thunderbolt box ticked alone, the "
               "connection manager's line");
        }
        tbHave = savedHave;
        usbNotHere = savedNot;
        xhciKeeps = savedKeeps;
        takeOwn = savedTake;
    }
    rows[0] = savedRow;
    rowCount = savedCount;
    DestroyWindow(d);
}

/* Record 26 section 5.10: the help windows' routing, and each topic's text
 * in the help window's text control, whole, the window inside 640 by 452
 * (480 less a taskbar) at this system's DPI. */
static void st_help(HWND parent)
{
    static const int kinds[P_COUNT] = {
        INST_HK_WELCOME, INST_HK_WELCOME, INST_HK_COMP, INST_HK_SET_USB,
        INST_HK_SET_TB, INST_HK_SUMMARY, INST_HK_PROGRESS,
        INST_HK_STEPS, INST_HK_FINISH,
        INST_HK_TBT, INST_HK_SUMMARY, INST_HK_CLASS, INST_HK_BOOT,
        INST_HK_CLASS, INST_HK_CLASS
    };
    char msg[160];
    HWND d;
    int i;

    for (i = 0; i < P_COUNT; i++) {
        _snprintf(msg, sizeof(msg) - 1, "help: page %d's kind", i);
        msg[sizeof(msg) - 1] = '\0';
        st(helpKind[i] == kinds[i], msg);
    }
    st(adv_help_kind(P_USB) == INST_HK_ADV &&
       adv_help_kind(P_TBS) == INST_HK_ADV,
       "help: the Advanced dialog's kind for each tab");
    /* The Finish page's variant follows its buttons. */
    d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_FINISH), parent,
                           st_proc, 0);
    st(d != NULL, "help: the finish page made");
    if (d != NULL) {
        SetDlgItemTextA(d, IDC_F_NOW, inst_page_text(INST_PT_NOW));
        ShowWindow(GetDlgItem(d, IDC_F_NOW), SW_SHOW);
        st(finish_variant(d) == INST_FV_RESTART, "help: finish, restart");
        ShowWindow(GetDlgItem(d, IDC_F_NOW), SW_HIDE);
        st(finish_variant(d) == INST_FV_NONE, "help: finish, none shown");
        DestroyWindow(d);
    }
    /* The Progress page's topic names this system's hardware wizard. */
    st(page_help_variant(NULL, P_PROGRESS) == (is_9x() ? INST_PV_9X
                                                       : INST_PV_NT) &&
       inst_help_topic(INST_HK_PROGRESS, 0,
                       page_help_variant(NULL, P_PROGRESS)) ==
       (is_9x() ? INST_HELP_PROGRESS_9X : INST_HELP_PROGRESS),
       "help: the Progress page's topic for this system's hardware wizard");
    for (i = 0; i < INST_HELP_COUNT; i++) {
        HWND e;
        HFONT f;
        HFONT old;
        HDC dc;
        RECT fmt;
        RECT need;
        RECT w;
        RECT cli;
        RECT b1;
        RECT b2;
        RECT x;
        char text[4096];
        size_t want;
        const char *s;
        int scrolls;

        d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_HELP), NULL,
                               st_proc, 0);
        _snprintf(msg, sizeof(msg) - 1, "help: topic %d's window made", i);
        msg[sizeof(msg) - 1] = '\0';
        st(d != NULL, msg);
        if (d == NULL) {
            continue;
        }
        help_set(d, i);
        e = GetDlgItem(d, IDC_H_TEXT);
        GetWindowTextA(e, text, sizeof(text));
        SendMessageA(e, EM_GETRECT, 0, (LPARAM)&fmt);
        need = fmt;
        dc = GetDC(e);
        f = (HFONT)SendMessageA(e, WM_GETFONT, 0, 0);
        old = f != NULL ? (HFONT)SelectObject(dc, f) : NULL;
        DrawTextA(dc, text, -1, &need, DT_CALCRECT | DT_WORDBREAK |
                  DT_EDITCONTROL | DT_NOPREFIX);
        if (old != NULL) {
            SelectObject(dc, old);
        }
        ReleaseDC(e, dc);
        /* Whole, as wide as the edit; a text taller than it scrolls
         * there, to its last line (owner). */
        want = 0;
        for (s = inst_help_text(i); *s != '\0'; s++) {
            want += *s == '\n' ? 2 : 1;
        }
        scrolls = need.bottom - need.top > fmt.bottom - fmt.top;
        _snprintf(msg, sizeof(msg) - 1, "help: topic %d (%s) holds its text "
                  "whole (%ld of %ld pixels%s)", i, inst_help_title(i),
                  (long)(need.bottom - need.top),
                  (long)(fmt.bottom - fmt.top), scrolls ? ", scrolled" : "");
        msg[sizeof(msg) - 1] = '\0';
        st(strlen(text) == want &&
           need.right - need.left <= fmt.right - fmt.left + 1 &&
           (!scrolls || (GetWindowLongA(e, GWL_STYLE) & WS_VSCROLL) != 0),
           msg);
        if (scrolls) {
            LRESULT n = SendMessageA(e, EM_GETLINECOUNT, 0, 0);
            SendMessageA(e, EM_LINESCROLL, 0, (LPARAM)n);
            _snprintf(msg, sizeof(msg) - 1, "help: topic %d (%s) scrolls "
                      "past its first line (%ld lines)", i,
                      inst_help_title(i), (long)n);
            msg[sizeof(msg) - 1] = '\0';
            st(SendMessageA(e, EM_GETFIRSTVISIBLELINE, 0, 0) > 0, msg);
        }
        GetWindowRect(d, &w);
        _snprintf(msg, sizeof(msg) - 1, "help: topic %d's window inside 640 "
                  "by 452 (%ld by %ld)", i, (long)(w.right - w.left),
                  (long)(w.bottom - w.top));
        msg[sizeof(msg) - 1] = '\0';
        st(w.right - w.left <= 640 && w.bottom - w.top <= 452, msg);
        GetClientRect(d, &cli);
        b1 = st_rect(d, GetDlgItem(d, IDC_H_README));
        b2 = st_rect(d, GetDlgItem(d, IDCANCEL));
        st(b1.left >= 0 && b2.right <= cli.right && b1.bottom <= cli.bottom &&
           b2.bottom <= cli.bottom && !IntersectRect(&x, &b1, &b2) &&
           b1.top >= st_rect(d, e).bottom && b2.top >= st_rect(d, e).bottom,
           "help: its buttons inside it, apart, under the text");
        DestroyWindow(d);
    }
}

/* Record 26 section 5.3.8: over an installed Thunderbolt part the box
 * starts ticked, but over Intel's driver and where Secure Boot refuses
 * the connection manager; the Components page shows it so. */
static void st_tb_installed(HWND parent)
{
    HWND d;
    enum {
        SAVE_TB_HAVE, SAVE_TB_PRESENT, SAVE_TB_CHOICE, SAVE_TB_OWN,
        SAVE_COUNT
    };
    int saved[SAVE_COUNT];

    st(tb_first_box(1, 1, 0, 0, 1, 0) && tb_first_box(1, 0, 0, 0, 1, 0),
       "tb installed: the box starts ticked, a controller found or not");
    st(!tb_alone_box(1, 0, 0, 0) && tb_alone_box(1, 0, 1, 0),
       "CM with USB drivers out: unticked without a host, ticked with one");
    st(tb_alone_box(1, 1, 0, 0) && tb_alone_box(1, 0, 0, 1) &&
       !tb_alone_box(0, 1, 1, 1),
       "CM with USB drivers out: keep installed CM and /cmonly");
    st(!tb_first_box(1, 1, 0, 0, 0, 0) && !tb_first_box(1, 1, 0, 0, 1, 1) &&
       !tb_first_box(1, 1, 0, 1, 1, 0) && !tb_first_box(0, 1, 0, 0, 1, 0),
       "tb installed: unticked when not installed, refused by Secure "
       "Boot, over Intel's driver, or with no driver in the package");
    d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_COMPONENTS), parent,
                           st_proc, 0);
    st(d != NULL, "tb installed: the components made");
    if (d == NULL) {
        return;
    }
    saved[SAVE_TB_HAVE] = tbHave;
    saved[SAVE_TB_PRESENT] = tbPresent;
    saved[SAVE_TB_CHOICE] = tbChoice;
    saved[SAVE_TB_OWN] = tbOwn;
    tbHave = 1;
    tbPresent = 1;
    tbOwn = tb_first_box(1, 1, 0, 0, 1, 0);
    tbChoice = tbOwn;
    comp_fill(d);
    st(IsDlgButtonChecked(d, IDC_C_TB) == BST_CHECKED,
       "tb installed: the Components page shows the box ticked");
    DestroyWindow(d);
    tbHave = saved[SAVE_TB_HAVE];
    tbPresent = saved[SAVE_TB_PRESENT];
    tbChoice = saved[SAVE_TB_CHOICE];
    tbOwn = saved[SAVE_TB_OWN];
}

/* Back from the Components page keeps the boxes as the user left them,
 * so they show so again at the next entry (on XP the
 * Thunderbolt box, ticked, came back unticked after Back to Welcome and
 * Next); the engine is not called, the change owed to the page's Next. */
static void st_comp_back(HWND parent)
{
    HWND d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_COMPONENTS),
                                parent, st_proc, 0);
    enum {
        SAVE_TB_HAVE, SAVE_TB_PRESENT, SAVE_TB_CHOICE, SAVE_TB_OWN,
        SAVE_USB_CHOICE, SAVE_USB_OFFERED, SAVE_USB_NOT_HERE, SAVE_XHCI_KEEPS,
        SAVE_TRAY_CHOICE,
        SAVE_FAST_CHOICE, SAVE_STOR_SHOWN, SAVE_PFW_SHOWN, SAVE_RESTAGE_HERE,
        SAVE_RESTAGE_CHOICE, SAVE_STOR_CHOICE, SAVE_PFW_CHOICE, SAVE_COMP_OWED,
        SAVE_LEFT_HERE, SAVE_LEFT_CHOICE, SAVE_COUNT
    };
    int saved[SAVE_COUNT];
    int ok;

    st(d != NULL, "back: the components made");
    if (d == NULL) {
        return;
    }
    saved[SAVE_TB_HAVE] = tbHave;
    saved[SAVE_TB_PRESENT] = tbPresent;
    saved[SAVE_TB_CHOICE] = tbChoice;
    saved[SAVE_TB_OWN] = tbOwn;
    saved[SAVE_USB_CHOICE] = usbChoice;
    saved[SAVE_USB_OFFERED] = usbOffered;
    saved[SAVE_USB_NOT_HERE] = usbNotHere;
    saved[SAVE_XHCI_KEEPS] = xhciKeeps;
    saved[SAVE_TRAY_CHOICE] = trayChoice;
    saved[SAVE_FAST_CHOICE] = fastChoice;
    saved[SAVE_STOR_SHOWN] = storShown;
    saved[SAVE_PFW_SHOWN] = pfwShown;
    saved[SAVE_RESTAGE_HERE] = restageHere;
    saved[SAVE_RESTAGE_CHOICE] = restageChoice;
    saved[SAVE_STOR_CHOICE] = storChoice;
    saved[SAVE_PFW_CHOICE] = pfwChoice;
    saved[SAVE_COMP_OWED] = compOwed;
    saved[SAVE_LEFT_HERE] = leftHere;
    saved[SAVE_LEFT_CHOICE] = leftChoice;
    leftHere = 0;
    leftChoice = 0;
    tbHave = 1;
    tbPresent = 1;
    tbChoice = 0;
    tbOwn = 0;
    usbChoice = 1;
    usbOffered = 1;
    usbNotHere = 0;
    xhciKeeps = 0;
    trayChoice = 1;
    fastChoice = 1;
    storShown = 0;
    pfwShown = 0;
    restageHere = 0;
    restageChoice = 0;
    compOwed = 0;
    comp_fill(d);
    st(IsDlgButtonChecked(d, IDC_C_TB) == BST_UNCHECKED &&
       IsDlgButtonChecked(d, IDC_C_TRAY) == BST_CHECKED,
       "back: the components filled from the state");
    CheckDlgButton(d, IDC_C_TB, BST_CHECKED);
    CheckDlgButton(d, IDC_C_TRAY, BST_UNCHECKED);
    CheckDlgButton(d, IDC_C_FAST, BST_UNCHECKED);
    ok = page_back(d, P_COMP);
    DestroyWindow(d);
    d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_COMPONENTS), parent,
                           st_proc, 0);
    if (d != NULL) {
        comp_fill(d);
    }
    {
        int savedRead = readCode;
        int savedPlan = planCode;
        int savedFirst = planFirst;
        readCode = -1;
        planFirst = -1;
        planCode = INST_EXIT_REFUSED;
        st(!welcome_refused(), "back: a plan refused for the boxes keeps "
           "Welcome's Next");
        planFirst = first_plan_code(planCode, inst_cm_boot_refuse_text(), 0);
        st(!welcome_refused(), "optional x64 CM refusal reaches Components");
        planFirst = first_plan_code(planCode, inst_cm_boot_refuse_text(), 1);
        st(welcome_refused() &&
           welcome_reason(inst_cm_boot_refuse_text(), NULL, NULL) ==
           inst_cm_boot_refuse_text(), "forced x64 CM refusal stays on Welcome");
        st(welcome_reason(NULL, NULL, NULL)[0] != '\0',
           "Welcome has a fallback for a missing refusal reason");
        planFirst = INST_EXIT_REFUSED;
        st(welcome_refused(), "back: the reading's plan refused greys "
           "Welcome's Next");
        planFirst = -1;
        readCode = INST_EXIT_REFUSED;
        st(welcome_refused(), "back: the reading refused greys Welcome's "
           "Next");
        readCode = savedRead;
        planCode = savedPlan;
        planFirst = savedFirst;
    }
    st(ok && d != NULL && tbChoice && (compOwed & 2) != 0 &&
       IsDlgButtonChecked(d, IDC_C_TB) == BST_CHECKED &&
       IsDlgButtonChecked(d, IDC_C_TRAY) == BST_UNCHECKED &&
       IsDlgButtonChecked(d, IDC_C_FAST) == BST_UNCHECKED,
       "back: Back from the components keeps their boxes for the next "
       "entry, the plan owed to its Next");
    if (d != NULL) {
        DestroyWindow(d);
    }
    tbHave = saved[SAVE_TB_HAVE];
    tbPresent = saved[SAVE_TB_PRESENT];
    tbChoice = saved[SAVE_TB_CHOICE];
    tbOwn = saved[SAVE_TB_OWN];
    usbChoice = saved[SAVE_USB_CHOICE];
    usbOffered = saved[SAVE_USB_OFFERED];
    usbNotHere = saved[SAVE_USB_NOT_HERE];
    xhciKeeps = saved[SAVE_XHCI_KEEPS];
    trayChoice = saved[SAVE_TRAY_CHOICE];
    fastChoice = saved[SAVE_FAST_CHOICE];
    storShown = saved[SAVE_STOR_SHOWN];
    pfwShown = saved[SAVE_PFW_SHOWN];
    restageHere = saved[SAVE_RESTAGE_HERE];
    restageChoice = saved[SAVE_RESTAGE_CHOICE];
    storChoice = saved[SAVE_STOR_CHOICE];
    pfwChoice = saved[SAVE_PFW_CHOICE];
    compOwed = saved[SAVE_COMP_OWED];
    leftHere = saved[SAVE_LEFT_HERE];
    leftChoice = saved[SAVE_LEFT_CHOICE];
}

/* The Manufacturer page (0.1.3.0): under Other manufacturer drivers one
 * indented box per driver with no device present, its header tri-state;
 * and which Windows shows the page at all. */
static void st_mfr_children(HWND d)
{
    static const struct {
        const char *Name;
        int Nt, Major, Minor, Arch;
        int Pad, Cdcm, Realtek;         /* the drivers it lists */
    } os[] = {
        { "98 SE", 0, 4, 10, INST_ARCH_X86, 1, 0, 1 },
        { "ME", 0, 4, 90, INST_ARCH_X86, 1, 0, 1 },
        { "2000", 1, 5, 0, INST_ARCH_X86, 1, 1, 0 },
        { "XP", 1, 5, 1, INST_ARCH_X86, 1, 0, 0 },
        { "XP x64", 1, 5, 2, INST_ARCH_AMD64, 1, 0, 0 },
        { "Vista", 1, 6, 0, INST_ARCH_X86, 1, 0, 0 },
        { "Vista x64", 1, 6, 0, INST_ARCH_AMD64, 1, 0, 0 },
        { "7", 1, 6, 1, INST_ARCH_X86, 0, 0, 0 },
        { "7 x64", 1, 6, 1, INST_ARCH_AMD64, 0, 0, 0 },
        { "8.1", 1, 6, 3, INST_ARCH_X86, 0, 0, 0 },
        { "8.1 x64", 1, 6, 3, INST_ARCH_AMD64, 0, 0, 0 },
        { "10", 1, 10, 0, INST_ARCH_X86, 0, 0, 0 },
        { "10 x64", 1, 10, 0, INST_ARCH_AMD64, 0, 0, 0 }
    };
    char what[96];
    int savedUsb = usbChoice;
    int row, tier, tick, way, i, kids, ticked, miss, extra;
    HWND b;

    /* The 2000 fixture: the absent rows, listed and indented. */
    kids = ticked = miss = 0;
    for (row = 0; row < inst_eng_fn_count(); row++) {
        if (!inst_eng_fn_state(row, &tier, &tick, &way) ||
            tier != INST_TIER_MFR || inst_eng_fn_present(row)) {
            continue;
        }
        kids++;
        b = GetDlgItem(othList, othlist_id(row));
        miss += b == NULL;
        ticked += tick;
    }
    st(kids == 2 && miss == 0 && ticked == 0,
       "mfr: 2000 lists rdcupad and rdcucdcm, each its own clear box");
    b = GetDlgItem(othList, othlist_id(FN_REST_BOX));
    SendMessageA(othList, WM_COMMAND,
                 MAKEWPARAM(othlist_id(FN_REST_BOX), BN_CLICKED), (LPARAM)b);
    ticked = 0;
    for (row = 0; row < inst_eng_fn_count(); row++) {
        if (inst_eng_fn_state(row, &tier, &tick, &way) &&
            tier == INST_TIER_MFR && !inst_eng_fn_present(row)) {
            ticked += tick &&
                IsDlgButtonChecked(othList, othlist_id(row)) == BST_CHECKED;
        }
    }
    st(ticked == kids &&
       IsDlgButtonChecked(othList, othlist_id(FN_REST_BOX)) == BST_CHECKED,
       "mfr: the header ticks every box under it");
    b = GetDlgItem(othList, othlist_id(INST_FN_GAMEPAD));
    CheckDlgButton(othList, othlist_id(INST_FN_GAMEPAD), BST_UNCHECKED);
    SendMessageA(othList, WM_COMMAND,
                 MAKEWPARAM(othlist_id(INST_FN_GAMEPAD), BN_CLICKED), (LPARAM)b);
    st(IsDlgButtonChecked(othList, othlist_id(FN_REST_BOX)) ==
       BST_INDETERMINATE,
       "mfr: clearing one box leaves the header mixed");
    inst_eng_fn_rest(0);
    /* Every system: the drivers listed, and the page skipped where none. */
    usbChoice = 1;
    for (i = 0; i < (int)(sizeof(os) / sizeof(os[0])); i++) {
        int pad, cdcm, rtk;

        inst_eng_choice_test_os(os[i].Nt, os[i].Major, os[i].Minor, os[i].Arch);
        pad = inst_eng_fn_state(INST_FN_GAMEPAD, &tier, &tick, &way) &&
              tier == INST_TIER_MFR;
        cdcm = inst_eng_fn_state(INST_FN_MFR, &tier, &tick, &way) &&
               tier == INST_TIER_MFR;
        rtk = inst_eng_fn_state(INST_FN_REALTEK, &tier, &tick, &way) &&
              tier == INST_TIER_MFR;
        extra = 0;
        for (row = 0; row < inst_eng_fn_count(); row++) {
            extra += row != INST_FN_GAMEPAD && row != INST_FN_MFR &&
                     row != INST_FN_REALTEK &&
                     inst_eng_fn_state(row, &tier, &tick, &way) &&
                     tier == INST_TIER_MFR;
        }
        _snprintf(what, sizeof(what) - 1,
                  "mfr: %s offers the manufacturer drivers it should",
                  os[i].Name);
        what[sizeof(what) - 1] = '\0';
        st(pad == os[i].Pad && cdcm == os[i].Cdcm && rtk == os[i].Realtek &&
           !extra, what);
        _snprintf(what, sizeof(what) - 1,
                  "mfr: %s %s the Manufacturer page", os[i].Name,
                  os[i].Pad || os[i].Cdcm || os[i].Realtek ? "shows" :
                  "skips");
        what[sizeof(what) - 1] = '\0';
        st(page_skipped(P_MFR) ==
           !(os[i].Pad || os[i].Cdcm || os[i].Realtek), what);
    }
    usbChoice = savedUsb;
    inst_eng_choice_test_os(1, 5, 0, INST_ARCH_X86);
}

static void st_choices(HWND parent)
{
    HWND d;
    HWND b;
    int row;
    int tier;
    int tick;
    int way;
    int savedPos;
    char detail[1200];
    inst_eng_choice_test(1);
    d = CreateDialogParamA(hInst, MAKEINTRESOURCEA(IDD_CHOICES), parent,
                           st_proc, 0);
    st(d != NULL, "choices: the page is created");
    if (d == NULL) { inst_eng_choice_test(0); return; }
    SetWindowPos(GetDlgItem(d, IDC_O_AREA), NULL, dlu_x(d, 8), dlu_y(d, 30),
                 dlu_x(d, 284), dlu_y(d, 44),
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
    class_fill(d, INST_TIER_CLASS);
    for (row = 0; row < INST_FN_COUNT; row++) {
        SetDlgItemTextA(d, IDC_O_DETAIL, inst_fn_description(row));
        st(fits(GetDlgItem(d, IDC_O_DETAIL)),
           "choices: each driver description fits the detail box");
    }
    st(GetDlgItem(othList, othlist_id(INST_FN_UAS)) == NULL,
       "choices: Class has no UAS row");
    st(GetDlgItem(othList, othlist_id(INST_FN_AUDIO)) != NULL &&
       GetDlgItem(othList, othlist_id(INST_FN_MIDI)) == NULL &&
       GetDlgItem(othList, othlist_id(INST_FN_UAC1)) == NULL,
       "choices: Class draws one Audio and MIDI box");
    othlist_detail(INST_FN_AUDIO);
    st(fits(GetDlgItem(d, IDC_O_DETAIL)),
       "choices: the combined Audio and MIDI details fit");
    b = GetDlgItem(othList, othlist_id(90 + INST_TIER_CLASS));
    st(b != NULL && inst_eng_fn_group_state(INST_TIER_CLASS) == 1,
       "choices: Class starts selected");
    SendMessageA(othList, WM_COMMAND,
                 MAKEWPARAM(othlist_id(90 + INST_TIER_CLASS), BN_CLICKED),
                 (LPARAM)b);
    st(inst_eng_fn_group_state(INST_TIER_CLASS) == 0,
       "choices: the Class group clears its rows");
    othlist_scroll(othListH);
    savedPos = othListPos;
    st(savedPos > 0, "choices: the Class list scrolls");
    class_fill(d, INST_TIER_BASIC);
    row = INST_FN_UAS;
    b = GetDlgItem(othList, othlist_id(row));
    st(b != NULL && inst_eng_uas_state(), "choices: Basic UAS starts selected");
    CheckDlgButton(othList, othlist_id(row), BST_UNCHECKED);
    SendMessageA(othList, WM_COMMAND, MAKEWPARAM(othlist_id(row), BN_CLICKED),
                 (LPARAM)b);
    inst_eng_usb_choose(0);
    inst_eng_usb_choose(1);
    inst_eng_fn_state(row, &tier, &tick, &way);
    st(!tick, "choices: clearing UAS survives a Components change");
    othlist_detail(row);
    GetDlgItemTextA(d, IDC_O_DETAIL, detail, sizeof(detail));
    st(strstr(detail, inst_fn_description(row)) == detail &&
       strstr(detail, "\r\n\r\nrdcuas") != NULL,
       "choices: focus details show the description above the driver outcome");
    st(fits(GetDlgItem(d, IDC_O_DETAIL)), "choices: UAS details fit");
    class_fill(d, INST_TIER_MFR);
    st(GetDlgItem(othList, othlist_id(FN_REST_BOX)) != NULL &&
       IsDlgButtonChecked(othList, othlist_id(FN_REST_BOX)) == BST_UNCHECKED,
       "choices: remaining manufacturer drivers start unticked");
    class_fill(d, INST_TIER_CLASS);
    st(othListPos == savedPos && inst_eng_fn_group_state(INST_TIER_CLASS) == 0,
       "choices: Back retains the Class selection and scroll");
    class_fill(d, INST_TIER_MFR);
    st_mfr_children(d);
    DestroyWindow(d);
    othList = NULL;
    inst_eng_choice_test(0);
}

static int selftest(void)
{
    static const int wIds[] = { IDC_TEXT };
    static const int wTexts[] = { INST_PT_WELCOME };
    static const int uIds[] = { IDC_TITLE, IDC_TEXT, IDC_U_AGREE };
    static const int uTexts[] = { INST_PT_UN_TITLE, INST_PT_UN_WARN,
                                  INST_PT_UN_AGREE };
    static const int fIds[] = { IDC_C_DIR_L, IDC_C_DIR_T };
    static const int fTexts[] = { INST_PT_DIR, INST_PT_DIR_9X };
    static const int cIds[] = {
        IDC_C_DRIVERS, IDC_C_DRIVERS_T, IDC_C_TB, IDC_C_TB_T, IDC_C_TRAY,
        IDC_C_FAST, IDC_C_STOR, IDC_C_STOR
    };
    static const int cTexts[] = {
        INST_PT_DRIVERS, INST_PT_DRIVERS_T, INST_PT_TB, INST_PT_TB_T,
        INST_PT_TRAY, INST_PT_FAST, INST_PT_STOR, INST_PT_STOR_OLD
    };
    /* Record 26 section 5.3.5 (task 45.60): the Thunderbolt and USB4
     * page. */
    static const int bIds[] = {
        IDC_T_HEAD, IDC_T_APPR_H,
        IDC_T_APPR1, IDC_T_APPR1_T, IDC_T_APPR0, IDC_T_APPR0_T,
        IDC_T_APPR_NOTE, IDC_T_APPR_NOTE, IDC_T_NET, IDC_T_NET_T
    };
    static const int bTexts[] = {
        INST_PT_TBT_HEAD,
        INST_PT_APPR_HEAD, INST_PT_APPR_1, INST_PT_APPR_1_T, INST_PT_APPR_0,
        INST_PT_APPR_0_T, INST_PT_APPR_MIXED, INST_PT_APPR_NEW, INST_PT_TBNET,
        INST_PT_TBNET_T
    };
    static const int c2Ids[] = { IDC_C_TB_T };
    static const int c2Texts[] = { INST_PT_TB_ABSENT };
    /* Record 26 section 5.3.6 (task 46.5): the router not listed. */
    static const int c5Ids[] = { IDC_C_TB_T };
    static const int c5Texts[] = { INST_PT_TB_PORTS };
    static const int s4Ids[] = { IDC_S_HEAD, IDC_S_NOTE };
    static const int s4Texts[] = { INST_PT_TBSET, INST_PT_TB_LATER_ROUTER };
    static const int c4Ids[] = { IDC_C_PFW, IDC_C_PFW };
    static const int c4Texts[] = { INST_PT_PFW, INST_PT_PFW_SYS };
    static const int c3Ids[] = { IDC_C_DRIVERS_T, IDC_C_DRIVERS_T,
                                 IDC_C_DRIVERS_T };
    static const int c3Texts[] = { INST_PT_DRIVERS_T8, INST_PT_DRIVERS_OFF,
                                   INST_PT_DRIVERS_KEEP };
    /* Task 46.22: both boxes unticked. */
    static const int c6Ids[] = { IDC_C_DRIVERS_T };
    static const int c6Texts[] = { INST_PT_DRIVERS_TOOLS };
    static const int w2Ids[] = { IDC_TEXT };
    static const int w2Texts[] = { INST_PT_WELCOME_CM };
    static const int u2Ids[] = { IDC_TITLE, IDC_TEXT, IDC_U_AGREE };
    static const int u2Texts[] = { INST_PT_UN_TITLE_CM, INST_PT_UN_WARN_CM,
                                   INST_PT_UN_AGREE_CM };
    static const int sIds[] = { IDC_S_HEAD, IDC_S_NOTE };
    static const int sTexts[] = { INST_PT_USB, INST_PT_TB_LATER };
    static const int s2Ids[] = { IDC_S_HEAD };
    static const int s2Texts[] = { INST_PT_TBSET };
    static const int yIds[] = { IDC_TEXT };
    static const int yTexts[] = { INST_PT_SUMMARY };
    static const int y2Ids[] = { IDC_TEXT };
    static const int y2Texts[] = { INST_PT_UN_SUMMARY };
    static const int kIds[] = { IDC_O_HEAD };
    static const int kTexts[] = { INST_PT_CLASS };
    static const int pIds[] = { IDC_TEXT };
    static const int pTexts[] = { INST_PT_PROGRESS };
    static const int tIds[] = { IDC_TEXT };
    static const int tTexts[] = { INST_PT_STEPS };
    static const int nIds[] = { IDC_F_NOW, IDC_F_LATER };
    static const int nTexts[] = { INST_PT_NOW, INST_PT_LATER };
    static const int aIds[] = { IDC_A_HEAD };
    static const int aTexts[] = { INST_PT_ADVANCED };
    char *argv1[3];
    INST_OPTS o;
    char err[128];
    HWND parent;
    int i;

    for (i = 0; i < instPageTextCount; i++) {
        const INST_PAGE_TEXT *t = &instPageTexts[i];
        st(t->Text != NULL && t->Text[0] != '\0', "a page text is there");
        if (t->Width != 0 &&
            inst_text_lines(t->Text, inst_page_cols(t->Width)) >
            inst_page_rows(t->Height + 2)) {
            printf("page text %d: %lu lines at %lu columns, room for %lu\n",
                   t->Id, inst_text_lines(t->Text, inst_page_cols(t->Width)),
                   inst_page_cols(t->Width), inst_page_rows(t->Height + 2));
            st(0, "a page text fits by count");
        }
    }
    argv1[0] = "x";
    argv1[1] = "/yes";
    st(inst_parse_args(2, argv1, &o, err, sizeof(err)) == 0 &&
       inst_window_refusal(&o, 2, argv1) != NULL, "/yes is the console's");
    argv1[1] = "/console";
    st(inst_window_refusal(&o, 2, argv1) != NULL, "/console is INSTALL.BAT's");
    argv1[1] = "/uninstall";
    st(inst_parse_args(2, argv1, &o, err, sizeof(err)) == 0 &&
       inst_window_refusal(&o, 2, argv1) == NULL, "/uninstall is the window's");
    InitCommonControls();
#ifdef RDCU_EARLY_WIZ
    st(rdcu31_register_bar(hInst), "early progress bar class registered");
#endif
    parent = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 640, 480, NULL,
                             NULL, hInst, NULL);
    if (parent == NULL) {
        printf("No window could be made (no desktop here): the pure texts "
               "were checked alone.\n");
    } else {
        st_page(parent, IDD_WELCOME, wIds, wTexts, 1, "the welcome");
        st_page(parent, IDD_UWELCOME, uIds, uTexts, 3, "the uninstall's "
                "welcome");
        st_page(parent, IDD_FOLDER, fIds, fTexts, 2, "the install folder");
        st_page(parent, IDD_COMPONENTS, cIds, cTexts,
                sizeof(cIds) / sizeof(cIds[0]), "the components");
        st_page(parent, IDD_TBT, bIds, bTexts, 10, "the Thunderbolt and "
                "USB4 page");
        st_tbt(parent);
        st_set_split(parent);
        st_welcome_rows(parent);
#ifdef RDCU_EARLY_WIZ
        rdcu31_selftest(hInst, st);
#endif
        st_comp_layout(parent);
        st_boot_layout(parent);
        st_boot_progress(parent);
        inst_btm_selftest(st);
        inst_eng_boot_selftest(st);
        st_comp_layout_nt(parent);
        st_page(parent, IDD_COMPONENTS, c2Ids, c2Texts, 1, "the components, "
                "no controller");
        st_page(parent, IDD_COMPONENTS, c5Ids, c5Texts, 1, "the components, "
                "the router not listed");
        st_page(parent, IDD_SETTINGS, s4Ids, s4Texts, 2, "the Thunderbolt "
                "settings, the router not listed");
        st_page(parent, IDD_COMPONENTS, c3Ids, c3Texts, 3, "the components, "
                "the connection manager alone");
        st_page(parent, IDD_COMPONENTS, c6Ids, c6Texts, 1, "the components, "
                "the tools alone");
        st_page(parent, IDD_TBT, c4Ids, c4Texts, 2, "the Thunderbolt and "
                "USB4 page, RDCUPFW's box on each system");
        st_page(parent, IDD_WELCOME, w2Ids, w2Texts, 1, "the welcome, the "
                "connection manager alone");
        st_page(parent, IDD_UWELCOME, u2Ids, u2Texts, 3, "the uninstall's "
                "welcome, the connection manager alone");
        st_page(parent, IDD_SETTINGS, sIds, sTexts, 2, "the USB settings");
        st_page(parent, IDD_SETTINGS, s2Ids, s2Texts, 1, "the Thunderbolt "
                "settings");
        st_page(parent, IDD_SUMMARY, yIds, yTexts, 1, "the summary");
        st_page(parent, IDD_SUMMARY, y2Ids, y2Texts, 1, "the uninstall's "
                "summary");
        st_page(parent, IDD_BASIC, kIds, kTexts, 1, "Basic drivers");
        st_page(parent, IDD_CHOICES, kIds, kTexts, 1, "Class drivers");
        st_page(parent, IDD_MFR, kIds, kTexts, 1, "Manufacturer drivers");
        st_page(parent, IDD_PROGRESS, pIds, pTexts, 1, "the progress");
        st_page(parent, IDD_STEPS, tIds, tTexts, 1, "the steps");
        st_page(parent, IDD_FINISH, nIds, nTexts, 2, "the finish");
        st_page(parent, IDD_ADVANCED, aIds, aTexts, 1, "the Advanced dialog");
        st_settings_layout(parent);
        st_board_note();
        st_board_wait(parent);
        st_help(parent);
        st_comp_back(parent);
        st_tb_installed(parent);
        st_choices(parent);
        DestroyWindow(parent);
    }
    printf("%d checks, %d failures\n", stChecks, stFailures);
    return stFailures == 0 ? 0 : 1;
}

/* A refusal before any page: printed when standard output goes to a file
 * or a pipe (selftest.cmd's switch refusals, a script), else shown. */
static void say(const char *text)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD type = (h != NULL && h != INVALID_HANDLE_VALUE) ? GetFileType(h)
                                                          : FILE_TYPE_UNKNOWN;

    if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE ||
        type == FILE_TYPE_CHAR) {
        printf("rdcuwiz: %s\n", text);
        fflush(stdout);
        return;
    }
    MessageBoxA(NULL, text, "RDC USB Setup", MB_OK | MB_ICONSTOP);
}

/* ---- the unattended mode (design record 0002, section 9.3) -------------------- */

/* A refusal before the log is open, in the unattended mode: printed when
 * standard output goes to a file or a pipe, never shown in a box, so that
 * no script is held by one; the exit code says it. */
static void una_say(const char *text)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD type = (h != NULL && h != INVALID_HANDLE_VALUE) ? GetFileType(h)
                                                          : FILE_TYPE_UNKNOWN;

    if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE ||
        type == FILE_TYPE_CHAR) {
        printf("rdcuwiz: %s\n", text);
        fflush(stdout);
    }
}

/* Every line to the log alone. */
static void una_line(void *ctx, const char *text)
{
    (void)ctx;
    inst_eng_log_text(text);
    if (opts->Boot.Operation >= INST_BOOT_CONVERT) una_say(text);
}

/* No question is asked under /yes; one that still is gets no answer, and
 * the engine ends the run there with nothing changed. */
static int una_ask(void *ctx, const INST_ASK *q, char *answer, size_t cap)
{
    (void)ctx;
    if (q->Text != NULL && q->Text[0] != '\0') {
        inst_eng_log_text(q->Text);
        inst_eng_log_text("\n");
    }
    if (cap > 0) {
        answer[0] = '\0';
    }
    return 0;
}

/* The run with no page: the engine as the console's /yes runs it, the
 * window's own program names kept for the uninstall's copy. */
static int una_run(void)
{
    INST_FRONT u;

    memset(&u, 0, sizeof(u));
    u.Line = una_line;
    u.Ask = una_ask;
    inst_eng_init(&u, inst_self_file(INST_MY_ARCH, INST_OWN_WINDOW),
                  inst_self_file(INST_ARCH_AMD64, INST_OWN_WINDOW), 0);
    inst_eng_tag(INST_UNA_TAG);
    inst_una_opts(opts);
    return inst_una_run(gArgc, gArgv);
}

/* ---- WinMain ------------------------------------------------------------------- */

int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR cmdLine, int show)
{
    INST_FRONT f;
    char err[256];
    int r;
    int asked;
    int stripped;
    int unattended;

    (void)prev;
    (void)cmdLine;
    (void)show;
    hInst = hi;
    gArgc = __argc;
    gArgv = __argv;
    /* Design record 0002, section 9.3: /unattended is the window's own,
     * taken out before the engine reads the switches. */
    asked = inst_una_cmd_on(gArgc, gArgv);
    stripped = inst_una_strip(&gArgc, gArgv);
#ifdef RDCU_SCOPE_GATE
    {
        const char *message = inst_eng_scope_refusal();

        if (message != NULL) {
            if (asked) una_say(message);
            else say(message);
            return INST_EXIT_REFUSED;
        }
    }
#endif
    InitializeCriticalSection(&textLock);
    memset(&f, 0, sizeof(f));
    f.Line = wiz_line;
    f.Ask = wiz_ask;
    f.Progress = wiz_progress;
    f.Waiting = wiz_waiting;
    inst_eng_init(&f, inst_self_file(INST_MY_ARCH, INST_OWN_WINDOW),
                  inst_self_file(INST_ARCH_AMD64, INST_OWN_WINDOW), 1);
    if (inst_eng_parse(gArgc, gArgv, err, sizeof(err)) != 0) {
        /* Either spelling of the unattended mode, wherever it stands,
         * keeps a command line the engine refuses out of a box. */
        if (asked) {
            una_say(err);
        } else {
            say(err);
        }
        return INST_EXIT_REFUSED;
    }
    opts = inst_eng_opts();
    if (opts->SelfTest) {
        return selftest();
    }
    /* The switches first, whatever the architecture: a refusal is said
     * here, never by the x64 window started below. /yes is the unattended
     * mode too (question 160). */
    unattended = inst_una_window_on(stripped, opts);
    refusal = inst_una_window_refusal(unattended, opts, gArgc, gArgv);
    if (refusal != NULL) {
        if (asked) {
            una_say(refusal);
        } else {
            say(refusal);
        }
        return refusal == inst_boot_inputs(&opts->Boot) ? 4 : INST_EXIT_REFUSED;
    }
    r = wow64_start();
    if (r >= 0) {
        return r;
    }
    bootCommand = opts->Boot.Operation >= INST_BOOT_CONVERT && !unattended;
    if (unattended) {
        return una_run();
    }
    uninstallMode = opts->Uninstall;
    InitCommonControls();
    if (uninstallMode) {
        /* Record 26 section 9.2: a run from the install directory hands
         * the uninstall to a temporary copy before any page is shown. */
        sink = &readText;
        r = inst_eng_begin(gArgc, gArgv);
#ifndef RDCU_SCOPE_98UP
        if (r < 0 && inst_eng_w95_window()) {
            readCode = r;
            return run_wizard();
        }
        if (r < 0 && inst_eng_ntw_window()) {
            readCode = r;
            return run_wizard();
        }
#endif
        if (r < 0) {
            r = inst_eng_read();
        }
        if (r < 0) {
            r = inst_eng_un_route();
            if (r >= 0) {
                exitCode = inst_eng_end(r, &finalLine);
                ended = 1;
                return exitCode;
            }
        }
        readCode = r;
    }
    trayChoice = !opts->NoTray;
    return run_wizard();
}
