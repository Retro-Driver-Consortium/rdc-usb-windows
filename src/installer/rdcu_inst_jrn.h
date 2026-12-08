/* rdcu_inst_jrn.h - the upgrade from xHCI98: its write-ahead journal, its
 * states, its boot marker, its trigger and its attempts (design record
 * 0002, sections 6.6 and 6.7; roadmap tasks 11.31 and 11.32).
 *
 * The pure half. Everything the journal reads or changes goes through
 * JRN_IO: rdcu_inst_jrnw.c gives it the system (the registry, RegFlushKey,
 * the marker file, the trigger), tests\host\test_jrn.c gives it fixtures in
 * which an interruption can be made before any call. What a step of the
 * upgrade does to a device, and stage 2's check and removals, are the
 * engine's, through JRN_OPS and JRN_IO's target calls: the journal only
 * orders them, records them and decides what a run that finds it does.
 * Pure C, no Windows header. */

#ifndef RDCU_INST_JRN_H
#define RDCU_INST_JRN_H

#include <stddef.h>

/* Each read answers one of three, as the detection's (section 6.2). */
#define JRN_ABSENT      0
#define JRN_PRESENT     1
#define JRN_UNREADABLE  (-1)

/* The states (section 6.6, "The state"), as the store's text spells them:
 * "open", "committed", "checked", "rolling back", "rolled back",
 * "rollback failed". A journal with no state, or one that is none of these,
 * is read as open. JRN_S_NONE: no journal at all. */
#define JRN_S_NONE          0
#define JRN_S_OPEN          1
#define JRN_S_COMMITTED     2
#define JRN_S_CHECKED       3
#define JRN_S_ROLLING       4
#define JRN_S_ROLLED        5
#define JRN_S_RBFAILED      6

/* An entry's mark (section 6.6, "An entry per change"). Done-pending is a
 * device install that answered with a restart flag: done, not checked. */
#define JRN_M_INTENDED      'i'
#define JRN_M_DONE          'd'
#define JRN_M_PENDING       'p'
#define JRN_M_UNDONE        'u'

/* What an entry changes. The journal compares the target's data as text
 * and never reads its meaning; the kinds tell the system half how to read
 * and change it. */
#define JRN_K_VALUE         'v'     /* a registry value: "key|name"       */
#define JRN_K_DEVICE        'n'     /* a device's driver: its instance id */
#define JRN_K_OTHER         'o'     /* any other the engine journals      */

/* The bound of finishing runs per state (section 6.6, "The attempts"; a
 * draft of three). */
#define JRN_ATTEMPTS        3

#define JRN_TARGET_CHARS    520
#define JRN_DATA_CHARS      8200
#define JRN_TEXT_CHARS      (JRN_TARGET_CHARS + 2 * JRN_DATA_CHARS + 64)
#define JRN_ID_CHARS        40
#define JRN_LINE_CHARS      600

typedef struct JRN_ENTRY {
    int Kind;                           /* JRN_K_*                         */
    int Mark;                           /* JRN_M_*                         */
    char Target[JRN_TARGET_CHARS];
    char Former[JRN_DATA_CHARS];        /* the target's data before        */
    char New[JRN_DATA_CHARS];           /* the data it is to get           */
} JRN_ENTRY;

/* The store, the targets, the marker, the trigger and the result. Every
 * call that writes returns 1 done, 0 not; the reads return JRN_PRESENT,
 * JRN_ABSENT or JRN_UNREADABLE. */
typedef struct JRN_IO {
    void *Ctx;
    /* The journal's store (HKLM\Software\RdcUsb\Upgrade):
     * one text per name. Exists reads the store itself. */
    int (*Exists)(void *ctx);
    int (*Get)(void *ctx, const char *name, char *buf, size_t cap);
    int (*Put)(void *ctx, const char *name, const char *text);
    /* The store's hive written to the disk (RegFlushKey on its key). */
    int (*Flush)(void *ctx);
    /* The store deleted whole, and that flushed. */
    int (*Drop)(void *ctx);
    /* A target's data as text: JRN_PRESENT (data in buf) or
     * JRN_UNREADABLE. */
    int (*Read)(void *ctx, int kind, const char *target, char *buf,
                size_t cap);
    /* The target given data: 1 done, 2 done with a restart owed (a device
     * install's restart flag), 0 not. */
    int (*Apply)(void *ctx, int kind, const char *target, const char *data);
    /* Every key the change touched written to the disk. */
    int (*Durable)(void *ctx, int kind, const char *target);
    /* The boot marker (RDCUUPG.BOT): made, and its deletion
     * at the next start queued, in one call. */
    int (*Marker)(void *ctx);
    int (*MarkerMake)(void *ctx);
    /* The marker deleted now (its queued deletion left: it then finds
     * nothing, or a marker made again, which it is to delete). */
    int (*MarkerDrop)(void *ctx);
    /* The trigger (Q35; section 6.6, "The trigger"): registered, or
     * removed, and that flushed, in one call. */
    int (*Trigger)(void *ctx);
    int (*TriggerSet)(void *ctx);
    int (*TriggerDel)(void *ctx);
    /* The result (HKLM\Software\RdcUsb\UpgradeResult), kept apart from
     * the journal: written and flushed in one call.
     * UpgradeResult is approved in roadmap question 30. */
    int (*ResultGet)(void *ctx, char *buf, size_t cap);
    int (*ResultPut)(void *ctx, const char *text);
    int (*ResultDel)(void *ctx);
    /* One line for the log, without its '\n'. */
    void (*Log)(void *ctx, const char *line);
} JRN_IO;

#define JRN_REMOVE_RESTART 3   /* removals resume after restarting Windows */

/* The engine's steps the journal orders (sections 6.6 and 6.7). */
typedef struct JRN_OPS {
    void *Ctx;
    /* Stage 2's check: 1 passed; 0 failed or not read. */
    int (*Check)(void *ctx);
    /* Stage 2's removals, in xHCI98's uninstall order: 1 every removal
     * ended, 2 ended with a file left for the next start, 0 some left,
     * or JRN_REMOVE_RESTART to keep the journal open for a restart. */
    int (*Remove)(void *ctx);
    /* The rollback's read-back of every device given back: 1 each present
     * device on xHCI98 at its recorded version, started, no problem code,
     * its root hub present; 0 not. */
    int (*ReadBack)(void *ctx);
    /* The last flush of the rollback (on NT HKLM\SYSTEM and HKLM\SOFTWARE,
     * on 98 SE and ME HKEY_LOCAL_MACHINE): 1 done. */
    int (*FlushAll)(void *ctx);
    /* This project's package removed by its own uninstall, its changes
     * flushed: 1 done, 2 done with a restart owed, 0 not, 3 left to the
     * finishing step at the next start (a Setup run's answer). */
    int (*RemoveOurs)(void *ctx);
    /* What is left and on which device, for the result (may be NULL). */
    void (*Left)(void *ctx, char *buf, size_t cap);
    /* SetupX can clear a binding before an install finishes. */
    int RestoreUnbound;
    /* 1 when an entry is one the rollback puts back last, only once every
     * other entry is back and every device read back (ReadBack), and
     * removes again whenever a rollback stops short of that: xHCI98's
     * registrations, its Tree at login and its uninstall entry, which
     * must never be there while this package runs the hardware (design
     * record 0056, section 10; the maintainers: "Devices first + safety
     * net"). May be NULL: none is. */
    int (*Late)(void *ctx, int kind, const char *target);
    /* What the removals' done result adds after its own text (the UAS
     * drives Windows reinstalled; design record 0056, section 11): buf
     * left empty when nothing. May be NULL. */
    void (*Said)(void *ctx, char *buf, size_t cap);
    /* A late key's data as read now still xHCI98's (1) or another
     * program's (0): the safety net and the late recheck leave another's.
     * May be NULL: every key is xHCI98's. */
    int (*Theirs)(void *ctx, int kind, const char *target, const char *data);
    /* The safety net's last step: registrations of xHCI98's no entry
     * names taken out; 1 none left, 0 one left. May be NULL. */
    int (*Sweep)(void *ctx);
} JRN_OPS;

typedef struct JRN {
    const JRN_IO *Io;
    const JRN_OPS *Ops;
    int State;                          /* JRN_S_*                         */
    unsigned Attempts;
    int Checked;                        /* committed to checked was made   */
    int Rolled;                         /* rolling back was entered        */
    int Spent;                          /* the attempts were spent         */
    int Boot;                           /* the rollback's read-back waits
                                           for the restart it asked for    */
    char Id[JRN_ID_CHARS];              /* this journal's, in its result   */
    unsigned long Entries;              /* E0001 to E<Entries> are written */
    int Restart;                        /* a step owed a restart           */
} JRN;

/* What a run that takes the journal up ended in. */
#define JRN_T_NONE      0   /* no journal                                  */
#define JRN_T_RESTART   1   /* committed, the marker still there: restart
                               Windows; nothing changed, nothing charged   */
#define JRN_T_DONE      2   /* the check passed, every removal ended, the
                               journal closed                              */
#define JRN_T_LEFT      3   /* removals left, or this project's package not
                               removed after a rollback: the journal and
                               the trigger kept, tried again               */
#define JRN_T_ROLLED    4   /* put back, read back, the journal closed     */
#define JRN_T_RBFAILED  5   /* the rollback did not read back whole: both
                               packages kept, tried again                  */
#define JRN_T_SPENT     6   /* the attempts were spent: the result written,
                               the trigger removed, the journal kept       */
#define JRN_T_CLOSED    7   /* a closing interrupted after its result was
                               written, finished                           */
#define JRN_T_UNREAD    8   /* the journal could not be read or written,
                               or its trigger not registered: nothing more
                               changed                                     */
#define JRN_T_REBOOT    9   /* the rollback put a device back with a restart
                               owed: the marker made, the read-back after
                               the restart; restart Windows                */
#define JRN_T_DEFER     10  /* rolled back and read back; this project's
                               package removed by the finishing step at the
                               next start (RemoveOurs answered 3): the
                               journal and the trigger kept                */

/* Who takes the journal up: the trigger at a start, or a Setup run. */
#define JRN_BY_TRIGGER  0
#define JRN_BY_SETUP    1

/* Reads the journal's head into j. JRN_PRESENT, JRN_ABSENT (no journal)
 * or JRN_UNREADABLE. */
int inst_jrn_load(JRN *j, const JRN_IO *io, const JRN_OPS *ops);

/* Stage 1's step 1 (section 6.6): the journal opened, state open, attempts
 * 0, its id written, flushed and read back; then the trigger registered.
 * 1 done; 0 not (nothing of xHCI98's has been changed: the run stops). */
int inst_jrn_begin(JRN *j, const JRN_IO *io, const JRN_OPS *ops,
                   const char *id);

/* One change of stage 1, write-ahead (section 6.6, "An entry per change",
 * "Durable, not only visible"): the entry written "intended", flushed and
 * read back; the change made, read back and made durable; the mark set to
 * "done" (or done-pending) and flushed. 1 done; 0 the stage stops (the
 * caller rolls back). e->Mark is ignored. */
int inst_jrn_change(JRN *j, const JRN_ENTRY *e);

/* A copy kept for the rollback (section 6.5, "What is kept"), written,
 * flushed and read back as K<n>. 1 done. */
int inst_jrn_keep(JRN *j, const char *text);

/* The number of copies kept, and the n-th (1-based). */
int inst_jrn_kept(JRN *j, unsigned long n, char *buf, size_t cap);

/* Stage 1's commit (step 10): every entry done, the marker made and its
 * deletion queued, the state committed and flushed. 1 done. */
int inst_jrn_commit(JRN *j);

/* The rollback (section 6.7), from whatever state the journal is in; why
 * goes into the result. Stage 1 calls it at once on a failure. */
int inst_jrn_rollback(JRN *j, const char *why);

/* One run that finds the journal (section 6.6, "The attempts"; section
 * 6.7, "The cases"): the finishing step at a start (JRN_BY_TRIGGER) or a
 * Setup run (JRN_BY_SETUP). Returns JRN_T_*. A Setup run that finds the
 * state rolled back charges nothing and answers JRN_T_RESTART: this
 * package's removal is the finishing step's. */
int inst_jrn_take_up(JRN *j, const JRN_IO *io, const JRN_OPS *ops, int by);

/* Setup's offer once the attempts are spent, accepted by the user at the
 * keyboard (never by the unattended mode or the script installer): one
 * more budget of three and the trigger registered again; in state
 * committed, rollbackInstead takes the rollback in place of the finish.
 * 1 done. */
int inst_jrn_offer(JRN *j, int rollbackInstead);

/* The exit code an outcome gives (section 6.8): the finish 0, or 3 where a
 * file or a step is left for the next start; a rollback 2 (this package's
 * removal left to the next start too); steps left, a
 * failed rollback or spent attempts 4; a restart still owed, or one the
 * rollback asks for, 3; a journal not read 5. */
int inst_jrn_exit(const JRN *j, int outcome);

/* The name a state is stored under ("open", ...), "none" for JRN_S_NONE. */
const char *inst_jrn_state_name(int state);

/* The result's parts: the journal id it was written for, and its text
 * after the id. 1 when text is a result of that form. */
int inst_jrn_result_id(const char *text, char *id, size_t cap);

/* An entry as the store keeps it, and back: "<kind><mark>" then the
 * target, the former and the new data, each as "<length>:<bytes>". 1 when
 * it fits or parses whole. */
int inst_jrn_encode(const JRN_ENTRY *e, char *buf, size_t cap);
int inst_jrn_decode(const char *text, JRN_ENTRY *e);

/* The boot marker's deletion on 98 SE and ME: a "NUL=<path>" line in
 * WININIT.INI's [rename] section, the section made where there is none,
 * every other line kept as it is (WritePrivateProfileString would replace
 * an existing NUL= line, which names another file). text may be NULL (no
 * WININIT.INI). 1 when out holds the new text; 0 when it does not fit. */
int inst_jrn_wininit_add(const char *text, const char *path, char *out,
                         size_t cap);

/* Write the UAS deletion and its adjacent ownership comment. 1 when out
 * holds the new text, 0 if it does not fit or the NUL line already exists. */
int inst_jrn_wininit_add_uas(const char *text, const char *path, char *out,
                             size_t cap);

/* Return the start of the NUL line paired with its marker in [rename],
 * or NULL. */
char *inst_jrn_wininit_uas_line(char *text, const char *path);

/* The same line taken out again (every "NUL=<path>" of the [rename]
 * section, without regard to case), every other line kept: the finishing
 * program's queued deletion cancelled before its path is registered again.
 * 1 when out holds the new text. */
int inst_jrn_wininit_drop(const char *text, const char *path, char *out,
                          size_t cap);

/* On NT, PendingFileRenameOperations (REG_MULTI_SZ, a source and a target
 * per operation, an empty target a deletion): every deletion of
 * "\??\<path>" taken out, without regard to case, every other operation
 * kept in order. in has inLen bytes; *outLen the bytes written, 0 when
 * nothing is left (the value then deleted). 1 done; 0 the list does not
 * parse or does not fit. */
int inst_jrn_pending_drop(const char *in, size_t inLen, const char *path,
                          char *out, size_t cap, size_t *outLen);

#endif
