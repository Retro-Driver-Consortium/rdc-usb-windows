/* rdcu_inst_ntw.h - the install on Windows NT 3.1 to 4.0 under rdc-winwdm,
 * its reads and writes (rdcu_inst_ntw.c; design record 0057, section 6 and
 * step 4). The engine calls it where design record 0054's check found
 * rdc-winwdm on these systems. No Windows type: the engine includes it
 * beside its own headers. */

#ifndef RDCU_INST_NTW_H
#define RDCU_INST_NTW_H

#include <stddef.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_nt.h"

/* What the engine gives the route: its output (said, and in the log), its
 * log alone, and its questions (INST_Q_* of rdcu_inst_eng.h, asked as the
 * engine's own ask does: 1 with an answer, 0 none). */
typedef struct _NTW_FRONT {
    void (*Out)(const char *text);
    void (*Log)(const char *text);
    int (*Ask)(int kind, const char *text, int retry, int defaultYes,
               char *answer, size_t cap);
    int (*Reading)(void);   /* window only: continue the read */
    void (*Refuse)(const char *text);
} NTW_FRONT;

/* The run as the switches give it, and what it did. */
typedef struct _NTW_RUN {
    int Kind;               /* WWDM_SYS_NT3 or WWDM_SYS_NT4              */
    const char *Found;      /* the 0054 check's line: where it found the host */
    int Uninstall;          /* /uninstall                                 */
    int Force;              /* /force                                     */
    int List;               /* /list: the plan, nothing changed           */
    int Audio;
    int NoAudio;
    int Yes;                /* /yes: no question asked                    */
    int Window;             /* the window, not its unattended mode        */
    int Refused;            /* a switch this route does not take, set by
                               the engine (/devices, /eject, /set)        */
    const char *RefusedWhy;
    const int *Tick;        /* /uhci, /ohci, /ehci, /xhci                 */
    const int *Untick;      /* /nouhci ...                                */
    const char *Dir;        /* /dir: empty, nt3-4 or nt-x86              */
    const char *To;         /* /to: the install folder, unasked           */
    /* Task 19.4 (design record 0057, section 14): the /set values to write
     * machine-wide into Services\RdcUsb, as on 98 SE to 10. */
    int SetCount;
    const int *SetIndex;    /* the rows in instValues                      */
    const INST_U32 *SetValue;
    const char *SetText;    /* the text rows, INST_TEXT_CHARS apart        */
    int Defaults;           /* /defaults: an update keeps the INF's values */
    int Major;              /* the OS version, for the value gate          */
    int Minor;
    int TbNet;
    int NoTbNet;
    int NoThunderbolt;      /* the hosted window's Components page */
    int Sets[INST_SETS];    /* a class driver set's switch or box: 0 not
                               given, 1 left out, 2 ticked                 */
    int Changed;            /* out: something was written                 */
    int HostChanged;        /* a write affecting the hosted install       */
} NTW_RUN;

/* The run: the reads before any change, the plan said, the question, the
 * writes or the uninstall. Returns an INST_EXIT_* code. */
int inst_ntw_run(NTW_RUN *r, const NTW_FRONT *f);

#define NTW_C_TB    NTI_TYPES
#define NTW_C_AUDIO (NTI_TYPES + 1)
#define NTW_C_NET   (NTI_TYPES + 2)
#define NTW_C_SETS  (NTI_TYPES + 3)   /* INST_SET_* */
#define NTW_CHOICES (NTW_C_SETS + INST_SETS)

typedef struct _NTW_CHOICES_STATE {
    int Offered[NTW_CHOICES];
    int On[NTW_CHOICES];
} NTW_CHOICES_STATE;

typedef struct _NTW_PREPARED NTW_PREPARED;

int inst_ntw_prepare(NTW_RUN *r, const NTW_FRONT *f, NTW_PREPARED **held,
                     NTW_CHOICES_STATE *choices);
int inst_ntw_confirm(const NTW_RUN *r, const NTW_FRONT *f,
                     const NTW_PREPARED *held);
int inst_ntw_apply(NTW_RUN *r, const NTW_FRONT *f, NTW_PREPARED *held);
void inst_ntw_discard(NTW_PREPARED *held);

/* Phases of the hosted window, with the same run guard as the console. */
typedef struct _NTW_WINDOW {
    int Active;
    int Guarded;
    int Confirmed;
    int Result;
    NTW_RUN Run;
    char Found[512];
    NTW_FRONT Front;
    NTW_PREPARED *Held;
    NTW_CHOICES_STATE Choices;
    int Tick[NTI_TYPES];
    int Untick[NTI_TYPES];
    int (*Take)(void);
    void (*Give)(void);
} NTW_WINDOW;

int inst_ntwf_use(const NTW_RUN *r, int unattended);
int inst_ntwf_begin(NTW_WINDOW *w, const NTW_RUN *r, const NTW_FRONT *f,
                    int (*take)(void), void (*give)(void));
int inst_ntwf_read(NTW_WINDOW *w);
int inst_ntwf_plan(NTW_WINDOW *w, const int *selected);
int inst_ntwf_un_route(NTW_WINDOW *w);
int inst_ntwf_ask(NTW_WINDOW *w);
int inst_ntwf_run(NTW_WINDOW *w, int uninstall);
int inst_ntwf_answer(const NTW_WINDOW *w, int kind, int retry,
                      char *answer, size_t cap);
void inst_ntwf_end(NTW_WINDOW *w);

int inst_eng_ntw_window(void);
void inst_eng_ntw_choices(NTW_CHOICES_STATE *choices);
int inst_eng_ntw_choose(const int *choices);

#endif
