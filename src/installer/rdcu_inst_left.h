/* rdcu_inst_left.h - what an uninstalled xHCI98 leaves behind, and the
 * installer's offer to remove it (design record 0002, sections 4.4 and
 * 6.4; roadmap task 11.18, decided by question 33: "Offer to remove").
 *
 * The installer reads the system, makes a list of the leftovers by a known
 * list read from xHCI98 3.6.0.0's own install and uninstall
 * (xhciinst/inst_eng.c, its
 * uninstall in design record 23 section 9, the footprint in
 * docs/design/notes-xhci98-footprint.md), and, when the user agrees,
 * removes them. It plans only when rdcu_inst_x98.c's check found no
 * xHCI98 installed (X98_NONE): an installed xHCI98 is the guard's and the
 * upgrade's, never this file's.
 *
 * What it never touches, each by name and again at the moment of the
 * change (design record 0002, section 6.4, last rows; questions 38 and 39;
 * docs/design/notes-silentclasses.md): Services\USB and everything of it
 * but the values named in the settings table below, Services\USB\
 * SilentClasses with its values, Windows' own usbd.sys and usbui.dll, the
 * USB storage files xHCI98 placed for NUSB on 98 SE, Stor98's services,
 * files and records, the other drivers' sets (Software\xhci98\Other), the
 * log XHCIINST.LOG, any device's own entry (Enum, driver keys), and every
 * name of this project's (rdcu, RdcUsb). Each removal is of a name the
 * known list holds; a read that is neither present nor absent leaves that
 * item alone and is said.
 *
 * This file is this project's own, outside the arrival plan and its name
 * maps, so xHCI98's names stay as xHCI98 spells them. Pure C, no Windows
 * header: the system is behind LEFT_IO. rdcu_inst_leftw.c (not written
 * yet; the engine's wiring) reads and changes the system; tests\host\
 * test_left.c does it on a fixture. */

#ifndef RDCU_INST_LEFT_H
#define RDCU_INST_LEFT_H

#include <stddef.h>

#include "rdcu_inst_x98.h"

#define LEFT_PATH   320     /* includes the CDDB root and a full subkey */
#define LEFT_NAME   64
#define LEFT_SUBKEY_CHARS 256
#define LEFT_MAX    700     /* items of one plan; more stops the plan   */

/* The kinds of leftover, in the order they are removed. */
#define LEFT_RUN        1   /* xHCI98's Tree at login (Run value), its
                               turned-off copy in Run- (98 SE and ME)
                               and its start-up approval (8 and 10)    */
#define LEFT_DEVPATH    2   /* 98 SE and ME: a folder named by
                               DevicePath                               */
#define LEFT_CDDB_FILT  3   /* xhcicm in a CriticalDeviceDatabase entry's
                               filter list                              */
#define LEFT_INF        4   /* a staged or plain copy of one of xHCI98's
                               INFs                                     */
#define LEFT_SVC        5   /* a service of xHCI98's (NT), by its key   */
#define LEFT_VXDKEY     6   /* XHCIPFW's static VxD key (98 SE and ME)  */
#define LEFT_FILE       7   /* a driver, VxD or mark service file       */
#define LEFT_CDDB_KEY   8   /* a CriticalDeviceDatabase entry naming one
                               of xHCI98's services, after the services
                               and files as xHCI98's uninstall does     */
#define LEFT_FFILE      9   /* a file in a folder of xHCI98's           */
#define LEFT_DIR        10  /* a folder, once empty                     */
#define LEFT_VALUE      11  /* a setting of xHCI98's in Services\USB    */
#define LEFT_ARP        12  /* the uninstall entry                      */
#define LEFT_RECVAL     13  /* a value of Software\xhci98               */
#define LEFT_RECKEY     14  /* a subkey of Software\xhci98              */
#define LEFT_RECROOT    15  /* Software\xhci98 itself, once empty       */
#define LEFT_RUNOFF     16  /* msconfig's copy of xHCI98's turned-off
                               Run value, a key of its store (2000 to
                               7); last by its number, as nothing reads
                               it                                       */

/* What one removal came to. */
#define LEFT_GONE       1   /* removed, or already gone                 */
#define LEFT_PENDING    2   /* a file in use: deleted at the restart     */
#define LEFT_NOT        0   /* not removed                              */

/* The system. Paths under HKEY_LOCAL_MACHINE for the registry; files and
 * folders by full path. Every read answers X98_ABSENT, X98_PRESENT or
 * X98_UNREADABLE as rdcu_inst_x98.h says (values as text: REG_SZ as
 * stored, a REG_MULTI_SZ or REG_BINARY list one entry to a line, ended by
 * '\n'). Every change answers 1 done (or already as asked) and 0 not. */
typedef struct LEFT_IO {
    void *Ctx;
    int Nt;                     /* 1 the NT family, 0 98 SE and ME      */
    const char *Windir;         /* "C:\WINDOWS", no backslash at the end */
    const char *SysDrive;       /* "C:"                                 */
    int (*Key)(void *ctx, const char *path);
    int (*Value)(void *ctx, const char *path, const char *name, char *buf,
                 size_t cap);
    int (*ValueName)(void *ctx, const char *path, unsigned long index,
                     char *name, size_t cap);
    int (*Subkey)(void *ctx, const char *path, unsigned long index,
                  char *name, size_t cap);
    int (*File)(void *ctx, const char *path);
    /* Each file (not folder) of dir matching pattern, by name to fn. */
    int (*Each)(void *ctx, const char *dir, const char *pattern,
                void (*fn)(void *arg, const char *name), void *arg);
    /* Each folder of dir, by name to fn. */
    int (*Dirs)(void *ctx, const char *dir,
                void (*fn)(void *arg, const char *name), void *arg);
    /* The file's text, whole: a file holding a NUL byte, or one larger
     * than cap, answers X98_UNREADABLE (its text would not be read whole). */
    int (*Text)(void *ctx, const char *path, char *buf, size_t cap);
    /* The wizard's version resource identifies xHCI98: 1 yes, 0 no,
     * X98_UNREADABLE on a read error. */
    int (*X98Wizard)(void *ctx, const char *path);
    /* 1 when a device's driver key names the INF (InfPath), 0 when none
     * does, X98_UNREADABLE when that could not be read. May be NULL: no
     * INF is then removed (it is not known to be unused). */
    int (*InfInUse)(void *ctx, const char *name);
    /* 1 when a PCI root bus devnode (*PNP0A03, *PNP0A08), present or not,
     * names the service in its UpperFilters, 0 when none does,
     * X98_UNREADABLE when that could not be read. May be NULL: the
     * filter's services xhcipfw and xhcipff, and their images, are then
     * kept: a root bus naming a filter whose file is gone does not start
     * (design record 0002, section 6.4), and that one naming a filter
     * whose service key is gone does not either is inferred, not read. */
    int (*RootBusNames)(void *ctx, const char *service);
    /* Writes. DelKey must refuse a key that still has a subkey (98 SE's
     * RegDeleteKey would take them with it). SetList writes a list as the
     * multi-string it was and, given an empty text, deletes the value.
     * DelInf removes the INF dir\name, its .PNF and, where the system has
     * one, the driver store's package (SetupUninstallOEMInf with flags 0
     * from XP on; on 2000 and 98 SE and ME the .PNF, then the .INF). DelFile
     * answers LEFT_PENDING for a file it scheduled for the restart. DelDir
     * removes an empty folder only. */
    int (*DelValue)(void *ctx, const char *path, const char *name);
    int (*SetValue)(void *ctx, const char *path, const char *name,
                    const char *text);
    int (*SetList)(void *ctx, const char *path, const char *name,
                   const char *text);
    int (*DelKey)(void *ctx, const char *path);
    int (*DelInf)(void *ctx, const char *dir, const char *name);
    int (*DelFile)(void *ctx, const char *path);
    int (*DelDir)(void *ctx, const char *path);
    /* 1 when dir, resolved through junctions, substituted drives and short
     * names, is not a drive's root, the Windows folder, a folder inside it
     * other than its own XHCI98 folder, or a program folder of the system;
     * 0 when it is; X98_UNREADABLE when that could not be read. May be NULL
     * (the text of the path alone is then judged). */
    int (*DirSafe)(void *ctx, const char *dir);
    /* One line for the log, without its '\n'. */
    void (*Log)(void *ctx, const char *line);
} LEFT_IO;

typedef struct LEFT_ITEM {
    int Kind;                   /* LEFT_*                               */
    int Done;                   /* 0 not tried, else a run's answer     */
    char Path[LEFT_PATH];       /* the key, file or folder              */
    char Name[LEFT_NAME];       /* the value, the INF, the service      */
} LEFT_ITEM;

typedef struct LEFT_PLAN {
    unsigned long Count;
    unsigned long Unread;       /* reads that could not be made: those
                                   items are left alone                 */
    int Full;                   /* more than LEFT_MAX: nothing is
                                   removed                              */
    LEFT_ITEM Item[LEFT_MAX];
} LEFT_PLAN;

typedef struct LEFT_RESULT {
    unsigned long Removed;
    unsigned long Pending;      /* at the restart                       */
    unsigned long Kept;         /* left on purpose, said                */
    unsigned long Unread;       /* of those kept, the ones kept because a
                                   read could not be made (design record
                                   0051: a step left)                   */
    unsigned long Failed;
} LEFT_RESULT;

/* Reads the system through io and lists the leftovers; each is also
 * written to the log. verdict is the guard's (X98_NONE, X98_INSTALLED,
 * X98_UNREAD): anything but X98_NONE plans nothing. */
void inst_left_plan(const LEFT_IO *io, int verdict, LEFT_PLAN *plan);

/* The same list for the upgrade's stage 2 (design record 0056, section 7),
 * whose check has passed: xHCI98 is then installed in name only (its
 * controllers on this project's driver, none of its services running), so
 * the plan is made without the guard's verdict. Called by the upgrade's
 * removals alone, never by a Setup run's offer. */
void inst_left_plan_upgrade(const LEFT_IO *io, LEFT_PLAN *plan);

/* How many of xHCI98's INFs the INF folder still holds (oem*.inf, in use or
 * not), each named in the log; -1 when the folder or an INF was not read.
 * Before a UAS drive is re-enumerated (design record 0056, section 11). */
int inst_left_x98_infs(const LEFT_IO *io);

/* The INF at path is xHCI98's (as the leftover plan reads one): 1 so; 0
 * not, or absent; -1 not read. */
int inst_left_inf_is_x98(const LEFT_IO *io, const char *path);

/* A line a person reads: what was found, or "" when nothing. */
void inst_left_summary(const LEFT_PLAN *plan, char *buf, size_t cap);

/* The offer (design record 0051, Q1): what a run does with the leftovers
 * it found. */
#define LEFT_O_NONE     0   /* nothing found, or the uninstall          */
#define LEFT_O_LIST     1   /* /list: the removal listed, nothing changed */
#define LEFT_O_ASK      2   /* the console asks, Enter for yes          */
#define LEFT_O_BOX      3   /* the window's box, ticked at first        */
#define LEFT_O_REMOVE   4   /* /leftovers, the console or /yes: removed */
#define LEFT_O_KEEP     5   /* /yes without /leftovers: left, logged    */

/* found: the plan holds an item; window: the Setup window's pages (not
 * its unattended mode, which sets yes); yes: /yes, the unattended mode or
 * the script installer; sw: /leftovers. Returns LEFT_O_*. */
int inst_left_offer(int found, int uninstall, int list, int window, int yes,
                    int sw);

/* Removes what plan lists, in its order, each change checked against the
 * never-touched list again and read back; a failure leaves the item and
 * goes on to the next that does not depend on it (a folder is removed only
 * once empty, a folder's files only once DevicePath no longer names it, an
 * image only once its service's key reads gone or marked for deletion, or
 * on 98 SE and ME XHCIPFW's VxD once its key reads gone, and a folder's
 * list only once every file it names reads gone).
 * listOnly writes what would be removed to the log and changes nothing. */
void inst_left_run(const LEFT_IO *io, LEFT_PLAN *plan, int listOnly,
                   LEFT_RESULT *r);

/* The tests of the list, for the tests: 1 when name is one of the
 * settings, files and keys the known list holds (any case). */
int inst_left_is_setting(const char *name);
int inst_left_is_service(const char *name);
/* 1 when path (a registry path or a file's) is one the run never touches,
 * whatever the plan says. */
int inst_left_never_key(const char *path);
int inst_left_never_file(const char *name);

#endif
