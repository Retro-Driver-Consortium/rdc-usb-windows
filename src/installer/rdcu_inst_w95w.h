/* rdcu_inst_w95w.h - the install on Windows 95, read from and done on the
 * system (design record 0057, section 7 and step 5; rdcu_inst_w95.h has
 * the rules). This project's own file, outside the arrival plan.
 *
 * The engine (rdcu_inst_eng.c) runs this route in place of its own on
 * Windows 95 once design record 0054's check has found rdc-winwdm: each of
 * its phases (the read, the plan, the question, the run, the uninstall)
 * hands over to the function of the same phase here, which reaches the
 * engine's output, questions, guard and device install helper through
 * INST_W95_OPS. Include <windows.h> first. C89. */

#ifndef RDCU_INST_W95W_H
#define RDCU_INST_W95W_H

#include "rdcu_inst_w95.h"

typedef struct INST_W95_OPS {
    /* Text for the user, and for the log alone; each a whole text. */
    void (*Out)(const char *text);
    void (*Refuse)(const char *text);
    void (*Log)(const char *text);
    /* The engine's yes-or-no confirmation of a plan ("Install these
     * drivers"): 1 go on, 0 cancelled (said). /yes is the engine's. */
    int (*Confirm)(const char *what);
    /* A question through the front end (INST_Q_*): 1 with the answer. */
    int (*Ask)(int kind, const char *text, char *answer, size_t cap);
    /* The run's guard (on these systems the 9x event and the helper's
     * marker): 1 taken; 0 refused, said. */
    int (*Guard)(void);
    /* The window reads a plan before offering Install or Remove. */
    int Window;
    /* Optional stop point during the window's read. */
    int (*Waiting)(int kind, DWORD elapsed, DWORD bound, const char *what);
    /* The helper found beside the program and probed (once per run): 1
     * usable; 0 said why not. */
    int (*HelperReady)(void);
    /* One helper job (INST_DI_INSTALL or INST_DI_REMOVE) on the devnode
     * id: the verdict (INST_DI_V_*), its detail copied to detail. classId:
     * for an install on the class route, the class-code model its CLASSID
     * line names (design record 0257); NULL otherwise. */
    int (*HelperJob)(int job, const char *id, const char *desc,
                     const char *inf, const char *classId, int force,
                     int nocopy, char *detail, size_t cap);
    /* The helper's pciread job on the devnode id (question 1333), after
     * HelperReady: the verdict (W95_DI_V_READ with *config the double
     * word at offset 08h of its PCI configuration space, 0 otherwise),
     * its detail copied to detail. */
    int (*HelperPci)(const char *id, const char *desc, INST_U32 *config,
                     char *detail, size_t cap);
    /* 1 once no further job may be given to the helper in this run: a
     * job whose end was not seen (its verdict may still be one read
     * whole), or a cancel. Asked after every job. */
    int (*HelperStopped)(void);
    /* 1 done, 0 removal failed, -1 scan incomplete. */
    int (*RemoveSerialPorts)(int *restart);
    /* rdc-winwdm is one that can serve USB serial ports here
     * (inst_wwdm_serial_95). */
    int SerialHost;
    /* Windows 95's first release, 4.00.950 with no letter. After the
     * restart it asks for the driver of a new root hub and of each new
     * device (docs/using/install-winwdm.md); OSR2 finds them itself. */
    int FirstRelease;
    /* The run changed something: the end asks for the restart. */
    void (*Changed)(void);
    /* Validate the package VxD, or run its owned-file transaction. */
    int (*PfwRead)(const char *packageRoot, int *present);
    int (*PfwRun)(int mode, int needMailbox, int decodeOnly);
    const INST_OPTS *Opts;
    const char *SelfName;   /* the program's own file name               */
    const char *Version;    /* the package's version, a.b.c.d            */
} INST_W95_OPS;

/* The route taken for this run (inst_eng_begin, rdc-winwdm found). */
void inst_w95_start(const INST_W95_OPS *ops);

/* The engine's phases on Windows 95: each returns -1 to go on, or the exit
 * code the run ends with, as the engine's own phases do. */
int inst_w95_read(void);
int inst_w95_plan_out(void);
/* The choices printed in the held install plan. */
void inst_w95_plan_choices(int *tb, int *audio, int *net);
int inst_w95_ask(void);
int inst_w95_run(void);
int inst_w95_uninstall(void);

#endif
