/* rdcu_inst_nusb.h - the NUSB classifier on Windows 98 SE (design record
 * 0002, section 7; roadmap tasks 11.21 to 11.27).
 *
 * NUSB's files are never carried, copied or removed. What is here reads
 * what a 98 SE machine holds of NUSB 3.3 or NUSB 3.6 (English), by each
 * file's SHA-256, and gives one of four outcomes: supported and coherent,
 * cleanly absent, NUSB's storage part left by NUSB's own uninstall
 * (roadmap question 68), unknown or inconsistent. The same reading answers
 * section 8's question of whose driver file runs a UHCI, OHCI or EHCI
 * controller on 98 SE, so the two never disagree (section 7.3). The
 * storage devices' bindings, parent and child, and their filters are
 * judged here too, from the values the engine reads (section 7.6), each
 * device's record made here from what the engine read of it (section
 * 7.7).
 *
 * This file and rdcu_inst_nusb.c are this project's own, outside the
 * arrival plan. Pure C, no Windows header: the engine reads the system
 * and fills NUSB_INPUT; tests\host\test_nusb.c fills it from tables. */

#ifndef RDCU_INST_NUSB_H
#define RDCU_INST_NUSB_H

#include <stddef.h>

/* The supported profiles (section 7.3). */
#define NUSB_P_NONE     (-1)
#define NUSB_P_33       0       /* NUSB 3.3, English */
#define NUSB_P_36       1       /* NUSB 3.6, English */
#define NUSB_98SE_PROFILES  2    /* entries in the NUSB hash table */
#define NUSB_P_ME       NUSB_98SE_PROFILES /* separate inbox profile */

/* The parts of a profile, read apart: NUSB's own uninstall removes one
 * and leaves the others. */
#define NUSB_PART_STOR  0       /* the storage drivers and their INFs   */
#define NUSB_PART_USB2  1       /* the USB 2.0 stack and USB2.INF       */
#define NUSB_PART_USB11 2       /* the USB 1.1 files 3.6 replaces       */
#define NUSB_PARTS      3

/* Where a file is. */
#define NUSB_DIR_DRIVERS    0   /* %windir%\SYSTEM32\DRIVERS            */
#define NUSB_DIR_IOS        1   /* %windir%\SYSTEM\IOSUBSYS             */
#define NUSB_DIR_INF        2   /* %windir%\INF, and INF\OTHER          */

/* What a profile, or 98 SE itself, has of a file: a SHA-256 (64 hex
 * digits, upper case), NUSB_NO for "not there", NUSB_ANY for "there, its
 * bytes not known to this table" (98 SE's own INFs, not yet read from the
 * media). */
#define NUSB_NO     ""
#define NUSB_ANY    "*"

typedef struct NUSB_FILE {
    const char *Name;
    int Dir;
    int Part;
    const char *Hash[NUSB_98SE_PROFILES];
    const char *Se;             /* 98 SE's own, with no NUSB            */
    const char *KeyFile;        /* an INF found under another name by
                                   the file its text names; else NULL   */
    int SeMayLack;              /* 98 SE puts its own copy in place only
                                   once a device that needs it has been
                                   installed: a machine that never had a
                                   UHCI or OHCI controller has none of the
                                   four USB 1.1 drivers, as read on a 98 SE
                                   guest with an xHCI controller alone;
                                   and NTMAP.SYS, which only 98 SE's
                                   1394.INF and SBP2.INF copy (section
                                   7.6)                                   */
} NUSB_FILE;

#define NUSB_FILES  22
extern const NUSB_FILE instNusbFile[NUSB_FILES];

/* The index of a name in the table (any case), -1 none. */
int inst_nusb_index(const char *name);

/* One file as read. */
#define NUSB_ABSENT     0
#define NUSB_PRESENT    1
#define NUSB_UNREAD     (-1)

typedef struct NUSB_FILE_IN {
    int State;              /* NUSB_ABSENT, _PRESENT, _UNREAD           */
    char Hash[65];          /* with _PRESENT                            */
    int Copies;             /* an INF: its copies in INF and INF\OTHER,
                               by name or by text (renamed ones too)    */
    int Differ;             /* an INF: two copies of other bytes        */
} NUSB_FILE_IN;

/* The names of the INF copies found (inst_nusb_inf_copy), so that a
 * driver key's InfPath can be told for one of the table's INFs. */
#define NUSB_INF_SEEN   24
#define NUSB_INF_NAME   64

typedef struct NUSB_INPUT {
    int Me;             /* read the inbox mapper profile on Windows ME */
    int Fe;             /* 98 first edition: its own USB drivers are the
                           system's, with no NUSB (design record 0226)  */
    NUSB_FILE_IN File[NUSB_FILES];
    char InfSeen[NUSB_INF_SEEN][NUSB_INF_NAME];
    int InfSeenKind[NUSB_INF_SEEN];
    int InfSeenCount;
    int InfSeenMore;    /* copies beyond the list: a name not in it
                           cannot be told                               */
    /* Bindings (section 7.1, item 3), counted over the present devices. */
    int StorNusb;       /* Bulk-Only devices whose driver is USBSTOR    */
    int StorOurs;       /* ... this project's storage driver            */
    int StorOther;      /* ... another driver                           */
    int StorFree;       /* ... no driver                                */
    int UnitNusb;       /* disk units whose port driver is USBMPHLP     */
    int UnitOther;      /* ... another                                  */
    int EhciNusb;       /* EHCI controllers whose driver key names
                           usbehci                                      */
    /* Filled by inst_nusb_bindings (section 7.6); zero where the engine
     * counts the bindings itself. */
    int StorOdd;        /* a USB device or disk unit on NUSB's driver
                           file, not as NUSB's INF sets it              */
    int Split;          /* a disk unit and its USB device not both on
                           NUSB's drivers                               */
    /* Filters (item 4). */
    int FilterGone;     /* a filter value naming a table file that is
                           absent                                       */
    int FilterForeign;  /* a filter naming a file of no profile, on a
                           device bound to NUSB's drivers               */
    /* A read that failed: a directory listing, an INF's text, a key. */
    int Unread;
    /* Clues (item 5): logged, never deciding. */
    int Usb20u;         /* the Uninstall\USB20U entry                   */
    /* This project's record of a migration it made (item 6): none can
     * exist until its storage driver arrives. */
    int Migrated;
} NUSB_INPUT;

void inst_nusb_input_clear(NUSB_INPUT *in);

/* A file of the table as read: state NUSB_ABSENT, _PRESENT (hash its
 * SHA-256, any case) or _UNREAD. For an INF, call once for each copy
 * found: the copies are counted and compared. */
void inst_nusb_file(NUSB_INPUT *in, int index, int state, const char *hash);

/* Which INF of the table a file of the INF folders is: by its name, or,
 * for a non-RDC device INF (one with a [Manufacturer] section), by the
 * key file its text names as a word. text, when supplied, is NUL-terminated
 * with n bytes before the NUL. -1 none. */
int inst_nusb_inf_kind(const char *name, const char *text, size_t n);

/* One copy of a table INF found under name (its file name, with no
 * folder) as inst_nusb_inf_kind told it: inst_nusb_file for it, and the
 * name kept for inst_nusb_inf_named. */
void inst_nusb_inf_copy(NUSB_INPUT *in, const char *name, int kind,
                        int state, const char *hash);

/* The table INF a driver key's InfPath names (its folder part ignored):
 * the index of the table's INF, -1 none of them, or none there, -2 it
 * cannot be told (more copies were found than the list holds). */
int inst_nusb_inf_named(const NUSB_INPUT *in, const char *infPath);

/* 98 SE's own bytes of a file the table holds as NUSB_ANY (USB.INF,
 * NTMAP.INF), read from the 98 SE media; NULL for every other file. They
 * name the file as 98 SE's own (inst_nusb_file_owner) and are not
 * required by the rule (roadmap question 1362). */
const char *inst_nusb_se_media(int index);

/* ---- The bindings as rules (design record 0002, section 7.6) ---------
 *
 * One record per present device the engine finds of three kinds, as its
 * registry has them on 98 SE, and the verdict on each. NUSB's USBSTOR.INF
 * sets on the USB device's driver key DevLoader *NTKERN and NTMPDriver
 * USBSTOR.SYS, and on its Enum key upperfilters USBNTMAP.SYS (every
 * install section with a driver, 3.3 and 3.6 alike); its USBNTMAP.INF sets
 * on the disk unit's driver key DevLoader *IOS and PortDriver
 * USBMPHLP.PDR. */
#define NUSB_ROLE_USB   0   /* a Bulk-Only USB device (inst_stor_kind)  */
#define NUSB_ROLE_DISK  1   /* a disk unit, USBSTOR\DISK...             */
#define NUSB_ROLE_EHCI  2   /* an EHCI controller                       */

#define NUSB_ROLE_UAS   3
#define NUSB_ROLE_UAS_UNIT 4

typedef struct NUSB_DEV {
    int Role;
    int Parent;             /* NUSB_ROLE_DISK: the index of its USB
                               device in the same array, -1 not found   */
    int Package;            /* one of this package's own INFs matches it
                               (a UAS device): not counted              */
    int Rdc;                /* on this project's storage driver, read by
                               inst_nusb_dev_fill from the driver key's
                               file and INF                             */
    int Unread;             /* a key or value could not be read         */
    int HasDriver;          /* its Enum key names a driver key          */
    unsigned long Problem;  /* its configuration manager problem        */
    const char *DevLoader;  /* the driver key's values; "" none         */
    const char *Driver;     /* NTMPDriver (USB, EHCI), PortDriver (DISK) */
    const char *InfPath;
    const char *Upper;      /* the Enum key's UpperFilters as read: one
                               string, or names separated by NULs (the
                               multi-string and binary forms); NULL none */
    size_t UpperBytes;
    const char *Lower;      /* LowerFilters, the same way               */
    size_t LowerBytes;
} NUSB_DEV;

/* A device's binding. */
#define NUSB_B_NONE     0   /* no driver                                */
#define NUSB_B_NUSB     1   /* NUSB's drivers, as NUSB's INF sets them  */
#define NUSB_B_OTHER    2   /* another driver                           */
#define NUSB_B_ODD      3   /* NUSB's driver file, not as NUSB's INF
                               sets it: through another INF or none, with
                               another loader, in a list with another
                               file, or (a USB device) without the
                               USBNTMAP.SYS upper filter                */
#define NUSB_B_RDC      4   /* this project's storage driver            */
#define NUSB_B_UNREAD   5
#define NUSB_B_SKIP     6   /* the package's own, or under it           */
#define NUSB_B_ME       7   /* Windows ME inbox storage binding         */

/* The binding of devs[i]; the INFs and files must have been read into in
 * first. */
int inst_nusb_dev_bound(const NUSB_INPUT *in, const NUSB_DEV *devs, int n,
                        int i);

/* Every device of devs counted into in: the bindings (StorNusb ...
 * EhciNusb, StorOdd, Split), the filters (FilterGone, FilterForeign) and
 * the failed reads (Unread). The files and INFs must have been read into
 * in first: a filter is judged by whether its file is there. */
void inst_nusb_bindings(NUSB_INPUT *in, const NUSB_DEV *devs, int n);

/* A verdict's name for the log. */
const char *inst_nusb_bound_name(int bound);

/* ---- The engine's reading of a device, as rules (task 11.22's wiring) --
 *
 * The engine reads each present device of its list on 98 SE and hands
 * what it read here, each value with how its read went; these make the
 * device's record. Nothing here reads the system. */

/* A device's role from what the engine knows of it: ehci, it has the EHCI
 * class id; bulk and unit, inst_stor_kind's Bulk-Only device and disk
 * unit. -1: none of the three, no record. */
int inst_nusb_role(int ehci, int bulk, int unit);

/* How a key or value was read. */
#define NUSB_RD_NOT     0       /* not there                            */
#define NUSB_RD_READ    1
#define NUSB_RD_UNREAD  (-1)    /* there, or perhaps there, not read    */

typedef struct NUSB_READ {
    int Role;               /* inst_nusb_role                           */
    int Package;            /* one of this package's own INFs matches it */
    unsigned long Problem;
    int Key;                /* the driver key: NUSB_RD_NOT where the
                               Enum entry names none or names one that
                               is not there                             */
    int LoaderRd;           /* DevLoader                                */
    const char *Loader;
    int DriverRd;           /* NTMPDriver (USB, EHCI), PortDriver (DISK) */
    const char *Driver;
    int InfRd;              /* InfPath                                  */
    const char *InfPath;
    int UpperRd;            /* the Enum key's UpperFilters, any form     */
    const char *Upper;
    size_t UpperBytes;
    int LowerRd;
    const char *Lower;
    size_t LowerBytes;
    int ParentRd;           /* NUSB_ROLE_DISK: its parent's id read     */
} NUSB_READ;

/* The record from what was read: a value is taken only where it was
 * read and its key is there; any read that failed, a disk unit's parent
 * included, makes the record unread. Parent is left -1 (see
 * inst_nusb_parent). */
void inst_nusb_dev_fill(NUSB_DEV *d, const NUSB_READ *r);

/* The index among ids[0..n-1] of parentId (any case), -1 none; for a disk
 * unit's Parent. */
int inst_nusb_parent(const char *const *ids, int n, const char *parentId);

/* Win32's answers taken as numbers, so that no Windows header is needed:
 * RegOpenKeyEx's result for a driver key (ERROR_FILE_NOT_FOUND, 2: not
 * there); and RegQueryValueEx's result, type and byte count for a filter
 * value read into cap bytes, two of which are kept for the NULs after it
 * (REG_SZ 1, REG_BINARY 3, REG_MULTI_SZ 7; any other type, any other
 * failure, or a value that fills more than cap - 3 bytes: unread). */
int inst_nusb_rd_key(unsigned long err);
int inst_nusb_rd_filter(unsigned long err, unsigned long type,
                        unsigned long n, unsigned long cap);

/* A device of the engine's list, as the engine knows it before reading. */
typedef struct NUSB_DEVIN {
    int Uas;
    int UasUnit;
    const char *Id;
    int Ehci;               /* the EHCI class id                        */
    int Bulk;               /* inst_stor_kind: a Bulk-Only device       */
    int Unit;               /* ... a disk unit                          */
    int PackageInf;         /* one of this package's INFs matches it    */
    unsigned long Problem;
    int DriverNamed;        /* its Enum entry's Driver value is set     */
    const char *KeyPath;    /* the driver key it names; NULL where the
                               path cannot be built. Read before the next
                               device is asked for; Id is kept to the end */
} NUSB_DEVIN;

/* The driver file this project's INF sets for a device of the role: the USB
 * device's NTMPDriver or the unit's PortDriver; NULL for another role. */
const char *inst_nusb_rdc_file(int role);

/* What the engine gives the reading: its device list and its readers, each
 * answering NUSB_RD_*. Nothing here calls Windows. */
#define NUSB_VALUE_CHARS    260
#define NUSB_FILTER_BYTES   1024
typedef struct NUSB_REG {
    void *Ctx;
    int Count;                                  /* devices in the list  */
    /* 1 device i described (a present devnode), 0 skipped. */
    int (*Dev)(void *ctx, int i, NUSB_DEVIN *out);
    int (*Key)(void *ctx, const char *keyPath);
    /* A string value of a driver key, NUL-terminated within cap. */
    int (*Text)(void *ctx, const char *keyPath, const char *name, char *buf,
                size_t cap);
    /* A filter value of the Enum key of id, its bytes in *bytes. */
    int (*Filter)(void *ctx, const char *id, const char *name, char *buf,
                  size_t cap, size_t *bytes);
    /* The id of the devnode's parent, 1, or 0 when it cannot be read. */
    int (*Parent)(void *ctx, const char *id, char *buf, size_t cap);
    /* 1 when the INF of that file name in INF or INF\OTHER is this
     * project's for the role (inst_nusb_rdc_file), by its text. */
    int (*RdcInf)(void *ctx, const char *name, int role);
    void *(*Alloc)(size_t n);   /* zeroed memory, NULL none            */
    void (*Free)(void *p);
    void (*Log)(void *ctx, const char *line);
} NUSB_REG;

/* Items 3 and 4 (section 7.7): every device of reg's list read, one
 * record per device of the three roles, the parents found, the bindings
 * counted into in (inst_nusb_bindings) and each record logged. The files
 * and INFs must have been read into in first. Records that cannot be
 * allocated are one failed read. Returns the records made. */
int inst_nusb_read_devs(const NUSB_REG *reg, NUSB_INPUT *in);

/* The outcome. */
#define NUSB_COHERENT   1   /* supported and coherent                   */
#define NUSB_CLEAN      2   /* cleanly absent                           */
#define NUSB_UNKNOWN    3   /* unknown or inconsistent                  */
#define NUSB_LEFT       4   /* NUSB's storage part left by NUSB's own
                               uninstall: a profile's storage part whole
                               and serving as before, its USB 2.0 part
                               gone (roadmap question 68: storage
                               coherent and left alone, the USB 2.0
                               controllers not working, nothing offered
                               to repair)                               */

/* A part's state against a profile. */
#define NUSB_PS_ABSENT  0   /* as 98 SE alone has it                    */
#define NUSB_PS_WHOLE   1   /* every file the profile's                 */
#define NUSB_PS_PARTIAL 2   /* some of it                               */
#define NUSB_PS_FOREIGN 3   /* a file of bytes no profile has           */
#define NUSB_PS_UNREAD  4

#define NUSB_ITEMS      12
#define NUSB_ITEM_CHARS 100

typedef struct NUSB_RESULT {
    int Outcome;
    int Profile;            /* the profile found, or the nearest one;
                               NUSB_P_NONE                              */
    int Part[NUSB_PARTS];   /* against Profile                          */
    int Uninstalled;        /* the storage part whole and the USB 2.0
                               part gone: what NUSB's own uninstall
                               leaves (section 7.2; Q16). With the
                               bindings in order the outcome is
                               NUSB_LEFT; otherwise NUSB_UNKNOWN, the
                               state named in its list                  */
    int EhciLeft;           /* with Uninstalled: the EHCI controllers
                               still set to USBEHCI.SYS, which is not
                               there (said, never repaired)             */
    int Ours;               /* a drive here is on this project's driver */
    int StorByNusb;         /* NUSB's storage drivers serve a device    */
    int ItemCount;          /* the unexplained items, for the list the
                               user confirms                            */
    int ItemsMore;          /* items beyond NUSB_ITEMS                  */
    char Item[NUSB_ITEMS][NUSB_ITEM_CHARS];
} NUSB_RESULT;

void inst_nusb_classify(const NUSB_INPUT *in, NUSB_RESULT *r);

/* A read of one live UAS LUN. A missing Removable value is not
 * affirmative evidence of a fixed disk. */
enum {
    NUSB_UAS_UNKNOWN = 0,
    NUSB_UAS_FIXED = 1,
    NUSB_UAS_OPTICAL = 2,
    NUSB_UAS_REMOVABLE = 4
};

int inst_nusb_uas_unit(const char *id, int removable);
int inst_nusb_uas_profile(const NUSB_RESULT *r, int me);
const char *inst_nusb_uas_plan(int mapped, unsigned units, unsigned fixed,
                               int incomplete, int profile);

/* A profile's name as said: "3.3", "3.6". */
const char *inst_nusb_profile_name(int profile);

/* 1 when the outcome is one in which NUSB's files are what a profile has
 * of them, part by part: supported and coherent, or left by NUSB's own
 * uninstall. Section 8 takes it for "NUSB reads as coherent". */
int inst_nusb_sound(const NUSB_RESULT *r);

/* Whose a file is, for section 8: by its bytes alone. */
#define NUSB_FO_ABSENT  0
#define NUSB_FO_SE      1   /* 98 SE's own                              */
#define NUSB_FO_NUSB    2   /* a profile's                              */
#define NUSB_FO_OTHER   3   /* other bytes                              */
#define NUSB_FO_UNREAD  4
int inst_nusb_file_owner(const NUSB_INPUT *in, const char *name);

/* The storage box (section 7.2; maintainers: "Yes, a storage box too";
 * "Offered after confirming"). haveDriver: the package carries this
 * project's storage driver (it does not yet); confirmed: the user has
 * confirmed the list of unexplained items. NUSB_LEFT is offered as
 * NUSB_COHERENT is: there is no list to confirm. */
typedef struct NUSB_BOX {
    int Available;      /* the box can be changed                       */
    int Ticked;         /* its first state                              */
    int Confirm;        /* the list is to be confirmed first            */
} NUSB_BOX;
void inst_nusb_box(const NUSB_RESULT *r, int haveDriver, int confirmed,
                   NUSB_BOX *b);

/* The row's texts (design record 0002, section 11). The note is
 * the whole of it, for the Summary and the console; the short one is the
 * Components page's line, within 62 characters. haveDriver: the package
 * carries this project's storage driver; install: this run installs it (the
 * clean outcome, the box ticked and /nostorage not given, the bridge
 * apart), which only the clean outcome can. */
void inst_nusb_note(const NUSB_RESULT *r, int haveDriver, int install,
                    char *out, size_t cap);
void inst_nusb_short(const NUSB_RESULT *r, int haveDriver, int install,
                     char *out, size_t cap);
/* The log's line for the outcome. */
void inst_nusb_log_line(const NUSB_RESULT *r, char *out, size_t cap);

#endif
