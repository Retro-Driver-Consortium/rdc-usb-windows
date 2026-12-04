/* Single-run uninstall, design record 0002 section 9.13. Pure C. */
#ifndef RDCU_INST_UNJ_H
#define RDCU_INST_UNJ_H

#include <stddef.h>

#define UNJ_ABSENT       0
#define UNJ_PRESENT      1
#define UNJ_EMPTY        2  /* the key exists without values or subkeys */
#define UNJ_UNREADABLE (-1)
#define UNJ_FOREIGN    (-2)
#define UNJ_NO_ID      (-3)
#define UNJ_ATTEMPTS     3
#define UNJ_PATH       272
#define UNJ_COMMAND    (UNJ_PATH * 2)
#define UNJ_QUEUE      8192
#define UNJ_ID          64

#define UNJ_PENDING_COMMENT "Restart Windows to finish the removal automatically."
#define UNJ_MANUAL_COMMENT  "Restart Windows if needed, then run INSTALL.BAT /uninstall."

typedef enum UNJ_STATE {
    UNJ_NONE, UNJ_INTENDED, UNJ_ARMING, UNJ_PENDING, UNJ_RESUMING,
    UNJ_DONE, UNJ_SPENT, UNJ_MANUAL
} UNJ_STATE;

typedef struct UNJ_IO {
    void *Ctx;
    int (*Exists)(void *);
    int (*Get)(void *, const char *, char *, size_t);
    int (*Put)(void *, const char *, const char *);
    int (*Flush)(void *);
    int (*Drop)(void *);
    int (*MarkerMake)(void *, const char *id);
    int (*MarkerDrop)(void *);
    /* Present for this Id, unreadable for a bad or foreign marker. */
    int (*Marker)(void *, const char *id);
    int (*TriggerSet)(void *, const char *id);
    int (*TriggerDel)(void *);
    int (*Trigger)(void *, const char *id);
    int (*ResultGet)(void *, char *, size_t);
    int (*ResultPut)(void *, const char *);
    int (*ResultDel)(void *);
    int (*CommentPut)(void *, const char *);
    int (*CommentClear)(void *);
    int (*UserClean)(void *);
    int (*Queue)(void *, const char *dir, char *, size_t);
    void (*Log)(void *, const char *);
    /* 1 alive with this identity, 0 gone, -1 unknown. */
    int (*OwnerAlive)(void *, const char *);
} UNJ_IO;

typedef struct UNJ {
    UNJ_STATE State;
    int Version;
    int Attempts;
    int Armed;
    /* The optional UasOnly value matches this intent's Id after the
     * run continued past proven UAS deletion. */
    int UasOnly;
    int Changing;
    int OwnIntent;
    char Owner[UNJ_ID];
    char Id[UNJ_ID];
    char Dir[UNJ_PATH];
    char Command[UNJ_COMMAND];
    char Os[8];
} UNJ;

typedef struct UNJ_OPS {
    void *Ctx;
    /* The run guard spans all three calls and the outcome write. */
    int (*Run)(void *, const UNJ *, const char **gate);
    int (*Verify)(void *, const UNJ *);
    /* Machine cleanup returns an installer exit code, including restart. */
    int (*Close)(void *, const UNJ *);
} UNJ_OPS;

/* Ownership is decided with both reads under the guard. */
int inst_unj_owns(const UNJ *j, int upgrade);
int inst_unj_supported(int nt, int x86, unsigned major, unsigned minor);
int inst_unj_lock(int (*take)(void), void (*wait)(unsigned long));
UNJ_STATE inst_unj_load(UNJ *j, const UNJ_IO *io);
int inst_unj_intent(UNJ *j, const UNJ_IO *io, int upgrade, const char *id,
                    const char *dir, const char *command, const char *os,
                    const char *owner);
/* Under the run guard: 0 continue, 1 owner may be live, -1 cleanup failed. */
int inst_unj_check_intent(UNJ *j, const UNJ_IO *io);
int inst_unj_abort_intent(UNJ *j, const UNJ_IO *io);
int inst_unj_changing(UNJ *j, const UNJ_IO *io);
int inst_unj_arm(UNJ *j, const UNJ_IO *io, const char *gate, int first);
int inst_unj_manual(UNJ *j, const UNJ_IO *io);
int inst_unj_arm_exit(UNJ *j, const UNJ_IO *io, const char *gate);
int inst_unj_close(UNJ *j, const UNJ_IO *io, const UNJ_OPS *ops);
int inst_unj_resume(UNJ *j, const UNJ_IO *io, const UNJ_OPS *ops,
                    const char *os, const char *dir, const char *command);
/* 0 allows Setup, 1 asks for a restart, 2 asks for an uninstall run. */
int inst_unj_setup(const UNJ *j, const UNJ_IO *io, const char *dir,
                   int serviceRunning);

#endif
