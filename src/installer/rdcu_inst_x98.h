/* rdcu_inst_x98.h - the guard on an installed xHCI98 (design record 0002,
 * section 6; roadmap tasks 11.17 and 11.19).
 *
 * Before anything is changed, Setup reads whether xHCI98 3.6.0.0 is
 * installed. Installed (active, bound or filter evidence, or a package
 * program registration whose file is present) stops the run with
 * INST_EXIT_XHCI98; a recorded folder alone is a leftover.
 * Evidence that cannot be read stops it the same way; everything else of
 * xHCI98's found is a leftover, written to the log and left as it is.
 *
 * This file and rdcu_inst_x98.c are this project's own, outside the
 * arrival plan and its name maps, so that xHCI98's names stay as xHCI98
 * spells them. The reading itself is behind X98_IO: rdcu_inst_x98w.c
 * reads the system, tests\host\test_x98.c reads fixtures. Pure C, no
 * Windows header. */

#ifndef RDCU_INST_X98_H
#define RDCU_INST_X98_H

#include <stddef.h>

/* Each read answers one of three (design record 0002, section 6.2). */
#define X98_ABSENT      0
#define X98_PRESENT     1
#define X98_UNREADABLE  (-1)

/* The verdict. */
#define X98_NONE        0   /* nothing installed; leftovers logged      */
#define X98_INSTALLED   1   /* stops the run                            */
#define X98_UNREAD      2   /* evidence not read: stops the run         */

/* The values read, each by its own name at the one place the system is
 * read (rdcu_inst_x98w.c), so every name read is a literal there. */
#define X98_V_DELETEFLAG        1   /* DWORD                            */
#define X98_V_IMAGEPATH         2   /* text                             */
#define X98_V_SERVICE           3   /* text                             */
#define X98_V_UPPERFILTERS      4   /* text, multi or binary            */
#define X98_V_LOWERFILTERS      5   /* text, multi or binary            */
#define X98_V_DRIVER            6   /* text (98 SE and ME)              */
#define X98_V_NTMPDRIVER        7   /* text, multi or binary (98 SE, ME) */
#define X98_V_STATICVXD         8   /* text (98 SE and ME)              */
#define X98_V_UNINSTALLSTRING   9   /* text                             */
#define X98_V_INSTALLDIR        10  /* text                             */
#define X98_V_TRAYRUN           11  /* text: xHCI98's Tree at login     */
#define X98_V_TRAYCMD           12  /* text: the command of msconfig's
                                       copy of a turned-off Run value   */
#define X98_V_TRAYAPPROVED      13  /* binary, read as hex: the Tree's
                                       start-up approval (8 and 10)     */

/* The text a value reads as: REG_SZ and REG_EXPAND_SZ as stored (not
 * expanded), each entry of a REG_MULTI_SZ or of a REG_BINARY list ended by
 * '\n', a DWORD in decimal. A value of a type its X98_V_ does not take, or
 * longer than cap, is X98_UNREADABLE (read whole, never cut). */
typedef struct X98_IO {
    void *Ctx;
    int Nt;                     /* 1 the NT family, 0 98 SE and ME      */
    const char *Windir;         /* "C:\WINDOWS", no backslash at the end */
    const char *SysDrive;       /* "C:"                                 */
    /* Paths under HKEY_LOCAL_MACHINE. */
    int (*Key)(void *ctx, const char *path);
    int (*Value)(void *ctx, const char *path, int value, char *buf,
                 size_t cap);
    /* The index-th subkey's name: X98_ABSENT once there are no more. */
    int (*Subkey)(void *ctx, const char *path, unsigned long index,
                  char *name, size_t cap);
    /* A file or a folder. */
    int (*File)(void *ctx, const char *path);
    /* Each file of dir matching pattern, by name to fn; X98_PRESENT once
     * all were given, X98_ABSENT when dir is not there. */
    int (*Each)(void *ctx, const char *dir, const char *pattern,
                void (*fn)(void *arg, const char *name), void *arg);
    /* A text file whole, ended by '\0'; longer than cap - 1:
     * X98_UNREADABLE. */
    int (*Text)(void *ctx, const char *path, char *buf, size_t cap);
    /* One line for the log, without its '\n'. */
    void (*Log)(void *ctx, const char *line);
} X98_IO;

#define X98_FOUND_CHARS 480

/* The parts of xHCI98 (design record 0002, section 6.3, "Each part, and
 * what replaces it"), as each finding counts for one. */
#define X98_P_USB       0x0001UL    /* xhci98 and its bus's children     */
#define X98_P_HLPR      0x0002UL    /* the x86 helper xhcihlpr           */
#define X98_P_MSI       0x0004UL    /* 2.3.x's xhcimsi: nothing replaces
                                       it, none is needed                */
#define X98_P_UAS       0x0008UL    /* xhciuas                           */
#define X98_P_CM        0x0010UL    /* the connection manager, its filter
                                       INF and the tunnel bridges        */
#define X98_P_PFW       0x0020UL    /* xhcipfw, xhcipff, XHCIPFW.VXD     */
#define X98_P_MARK      0x0040UL    /* the mark service                  */
#define X98_P_NET       0x0080UL    /* USB4 networking                   */
#define X98_P_TOOLS     0x0100UL    /* the Tree, the records, the folder */
/* The Thunderbolt and USB4 parts this package replaces where it holds the
 * connection manager: rdcucm, RDCUPFW and the mark service go together
 * (design record 0002, section 9.4; design record 0056, section 8). */
#define X98_P_TB        (X98_P_CM | X98_P_PFW | X98_P_MARK)
/* What this package replaces as it stands: the USB driver, the helper, the
 * tools and the Thunderbolt and USB4 parts; xhcimsi needs nothing. The
 * caller takes X98_P_TB out where the package holds no connection manager,
 * and adds the UAS driver's replacement, the class set's, where the package
 * carries it. */
#define X98_P_REPLACED  (X98_P_USB | X98_P_HLPR | X98_P_MSI | X98_P_TOOLS | \
                         X98_P_TB)

typedef struct X98_RESULT {
    int Verdict;                    /* X98_NONE, _INSTALLED, _UNREAD    */
    char Found[X98_FOUND_CHARS];    /* the parts found, ", " between    */
    char Unread[X98_FOUND_CHARS];   /* what could not be read           */
    unsigned long Leftovers;        /* leftovers logged                 */
    unsigned long Parts;            /* X98_P_* of the installed findings */
} X98_RESULT;

/* Reads the system through io and decides. Every leftover and every
 * finding is also written to io->Log. */
void inst_x98_check(const X98_IO *io, X98_RESULT *r);

/* The text the window and the console show (design record 0002, section
 * 11): empty for X98_NONE. */
void inst_x98_message(const X98_RESULT *r, char *buf, size_t cap);

/* The log's line for the verdict. */
void inst_x98_log_line(const X98_RESULT *r, char *buf, size_t cap);

/* The system read (rdcu_inst_x98w.c, the programs alone): each finding and
 * leftover to log, a line at a time. */
void inst_x98_run(X98_RESULT *r, void (*log)(const char *line));

/* 1 when an INF's text names one of xHCI98's services or device ids. */
int inst_x98_inf_is_xhci98(const char *text);

/* 1 when an instance id is one xHCI98 gives (its bus's children of every
 * release, the tunnel bridge, the network adapter); *part its X98_P_. */
int inst_x98_is_id(const char *instanceId, unsigned long *part);

/* ---- the release, and what the run decides (section 6.3) ---------------- */

/* The release found: the file version of each of xHCI98's images present
 * (its version resource's fixed part, four words) and the uninstall
 * entry's DisplayVersion, each added as read; the highest is the release,
 * versions that disagree are mixed. */
typedef struct X98_REL {
    int Read;                   /* versions read                         */
    int Unread;                 /* an image present, its version not read */
    int Mixed;                  /* two versions read differ              */
    unsigned long Top[4];
} X98_REL;

/* state X98_PRESENT with v, or X98_UNREADABLE for an image present whose
 * version could not be read. */
void inst_x98_release_add(X98_REL *r, int state, const unsigned long v[4]);
/* A DisplayVersion's text ("3.6.0.0"): 1 and v when it is four numbers. */
int inst_x98_version_text(const char *text, unsigned long v[4]);
/* -1, 0, 1 as a is below, equal to or above b. */
int inst_x98_version_cmp(const unsigned long a[4], const unsigned long b[4]);

/* The highest release this Setup knows: 3.6.0.0 (Q30). */
#define X98_TOP_0 3UL
#define X98_TOP_1 6UL
#define X98_TOP_2 0UL
#define X98_TOP_3 0UL

/* What the decision reads, each found before any change. A reading is 1
 * yes, 0 no, -1 could not be read. */
typedef struct X98_FACTS {
    const X98_RESULT *Found;    /* inst_x98_check's                      */
    const X98_REL *Release;
    int RestartOwed;            /* a [rename] line, a pending rename or a
                                   service marked for deletion of xHCI98's */
    unsigned long Replaces;     /* X98_P_* the package replaces          */
    int Unattended;             /* the unattended mode or the script
                                   installer                             */
    int UpgradeSwitch;          /* its upgrade switch given (Q37)        */
    int Material;               /* the rollback material complete (Q31) */
    int RolledBefore;           /* a previous upgrade was rolled back     */
    int Force;                  /* /force                                */
} X98_FACTS;

/* The rows of section 6.3's table, the first that applies. */
#define X98_D_UNREAD    1   /* evidence not read: stop, exit 5           */
#define X98_D_INSTALL   2   /* nothing installed: the install as before  */
#define X98_D_NEWER     3   /* above 3.6.0.0, or a version not read: stop */
#define X98_D_RESTART   4   /* a restart owed for xHCI98: stop           */
/* Row 5 was the boot-disk guard. Keep the remaining row numbers. */
#define X98_D_PART      6   /* a part with no replacement here: stop     */
#define X98_D_SWITCH    7   /* unattended without the switch: stop       */
#define X98_D_MATERIAL  8   /* the rollback material not complete: stop  */
#define X98_D_UPGRADE   9   /* the upgrade, after the confirmation       */
#define X98_D_ROLLED    10  /* rolled back before, unattended, no /force:
                               stop                                      */

/* The row; *missing (may be NULL) the parts with no replacement. */
int inst_x98_decide(const X98_FACTS *f, unsigned long *missing);

/* 1 when name is one of the table's services (any case). */
int inst_x98_is_service(const char *name);

/* The table's index-th service's name, NULL after the last. */
const char *inst_x98_service_at(unsigned index);

/* 1 when the last component of path is a file of the table: an image of a
 * service (either of its alternating names, or its .tmp name as xHCI98's
 * INFs copy it), a tool, an INF under xHCI98's name, XHCIPFW.VXD (design
 * record 0056, section 2.2, a restart owed). */
int inst_x98_is_file(const char *path);

/* 1 when the program a Run value's text starts has the file name of this
 * project's Tree, RDCUTR32.EXE or RDCUTR64.EXE: the path taken from the
 * command line as full_path takes it (a quoted path to its closing quote,
 * an unquoted one to the first space after a component ending .exe), the
 * whole final name compared. An earlier build of this project wrote its
 * Tree's value under xHCI98's name, xHCI98 USB Tree; a value starting a
 * program of that name is never xHCI98's evidence, nor a leftover of it
 * (design record 0002, section 6.2). The name alone is not ownership: the
 * removal below also asks whether the path is this install's own Tree. */
int inst_x98_run_is_ours(const char *text);

/* 1 when the program a Run value's text starts, read as
 * inst_x98_run_is_ours reads it, has the file name of xHCI98's Tree,
 * XHCITR.EXE or XHCITR64.EXE (a turned-off copy is xHCI98's by it; design
 * record 0002, section 6.13). */
int inst_x98_run_is_theirs(const char *text);

/* The Run value under xHCI98's name (X98_V_TRAYRUN), cleared when it
 * starts this install's own Tree: the install, /notray and the uninstall
 * each do it. xHCI98's own value under that name is left to the upgrade;
 * a program of the Tree's name elsewhere is left and said. */
#define X98_OLDRUN_NONE     0       /* no value of that name            */
#define X98_OLDRUN_OURS     1       /* this install's Tree: removed (or,
                                       with listOnly, would be)         */
#define X98_OLDRUN_THEIRS   2       /* xHCI98's own, or another
                                       program's: left as it is         */
#define X98_OLDRUN_ELSEWHERE 3      /* the Tree's file name, but not in
                                       a folder of this install's: left */
#define X98_OLDRUN_FAILED   (-1)    /* not read, or not removed         */

typedef struct X98_RUNIO {
    void *Ctx;
    const char *Windir;         /* as X98_IO's                          */
    const char *SysDrive;
    /* The value's text, as X98_IO's Value reads X98_V_TRAYRUN. */
    int (*Value)(void *ctx, char *buf, size_t cap);
    /* 1 when path (full) is this install's own Tree: the engine compares
     * its folder with the folders it installs to, short and long forms. */
    int (*Own)(void *ctx, const char *path);
    /* The value deleted: 1 deleted or already gone, 0 not. */
    int (*Delete)(void *ctx);
} X98_RUNIO;

/* path (may be NULL) receives the program's full path when one was read. */
int inst_x98_old_run_clear(const X98_RUNIO *io, int listOnly, char *path,
                           size_t cap);

/* The same on the system (rdcu_inst_x98w.c, the programs alone):
 * HKEY_LOCAL_MACHINE's Run key, own the engine's test of ownership. */
int inst_x98_old_run(int listOnly, int (*own)(const char *path),
                     char *path, size_t cap);

#endif
