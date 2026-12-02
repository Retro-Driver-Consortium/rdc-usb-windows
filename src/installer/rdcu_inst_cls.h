/* rdcu_inst_cls.h - the class drivers of rdc-usb-function-drivers the package
 * carries as INF-only packages, and the way each goes on a system (design
 * record 0012, sections 11.5 and 11.11; roadmap task 11.30).
 *
 * Each goes one of three ways: left out (not for this system); copied to
 * the install folder's CLASS folder only, neither staged nor bound; or the
 * third way of section 11.5, copied, staged and bound, on 2000 and later
 * alone, where nothing on the system serves the kind and the row names a
 * passing reading of its device on that system (roadmap question 650;
 * design record 0012, section 11.12; questions 1272 to 1275). No row of
 * the table names one yet, so no driver goes the third way today.
 *
 * This file and rdcu_inst_cls.c are this project's own, outside the
 * arrival plan. Pure C, no Windows header; tests\host\test_cls.c. */

#ifndef RDCU_INST_CLS_H
#define RDCU_INST_CLS_H

#include <stddef.h>
#include "rdcu_inst_core.h"

struct _INST_ENV;

/* The folder in the install folder, apart from what DevicePath names on
 * 98 SE and ME (roadmap question 651). */
#define INST_CLS_DIR        "CLASS"

#define INST_CLS_COUNT      7
#define INST_CLS_IDS        4

typedef struct INST_CLS {
    const char *Inf;        /* in the family folder and in CLASS         */
    int Nt;                 /* 1: 2000 and later; 0: 98 SE and ME        */
    unsigned int Min;       /* the systems, major * 256 + minor          */
    unsigned int Max;
    int Pack;               /* needs a storage pack's files and its
                               binding of the floppy child (98 SE)       */
    const char *Ids[INST_CLS_IDS + 1];  /* the device ids of the kind that
                               a driver already on the system would
                               bind; ended by NULL                       */
    unsigned int ReadMin;   /* the systems, as Min and Max, on which
                               rdc-usb-function-drivers' test records hold a
                               passing reading of the kind's device with
                               this INF (its question 27, open: its
                               recommended option (a), as section 11.5
                               of design record 0012 takes it);
                               0 and 0: none                             */
    unsigned int ReadMax;
    int Tier;
    const char *Id;
} INST_CLS;
extern const INST_CLS instCls[INST_CLS_COUNT];

/* The id a storage pack's INF binds for a floppy's child. */
#define INST_CLS_CHILD      "USBSTOR\\GenSfloppy"

/* 1 when the family folder of these systems (nt 1: nt-x86 and nt-x64, 0:
 * 98-me) holds the row's INF: the package check requires it there. */
int inst_cls_carried(const INST_CLS *c, int nt);

/* 1 when the row is for this system, by its family and version. */
int inst_cls_for(const INST_CLS *c, const struct _INST_ENV *env);

/* 1 when an INF's [Version] names this project's provider: a copy of one
 * of these, of no account as a driver already on the system. */
int inst_cls_ours(const char *text);

/* 1 when an INF's text may name an id of the table or INST_CLS_CHILD: it
 * holds "SubClass_" or "GenSfloppy", any case, or a line does once its
 * tokens are expanded, where its value has a %token% in a field after its
 * first, as a models line whose id is built from [Strings] has (a number
 * is a folder's only where [Strings] has none of that name); such a line too long to be read whole counts. Any
 * other INF is not read further (Windows has some thousand). text is as
 * inst_stk_inf_narrow leaves it. */
int inst_cls_may(const char *text);

/* The CLASS folder by its attributes, or the error where they could not be
 * read (0xFFFFFFFF): a folder; proven absent; something else of that name,
 * a reparse point included, that is never written or deleted through; or
 * not known. */
#define INST_CLS_D_ABSENT   0
#define INST_CLS_D_FOLDER   1
#define INST_CLS_D_FOREIGN  2
#define INST_CLS_D_UNREAD   (-1)
int inst_cls_dir(unsigned long attrs, unsigned long error);

/* The way. Each fact is 1 yes, 0 no, -1 could not be read: pack the
 * storage pack's files, child an INF that binds INST_CLS_CHILD, served an
 * installed INF that binds one of the row's ids with a driver. */
#define INST_CLS_OUT        0   /* not for this system                   */
#define INST_CLS_NOPACK     1   /* left out: no storage pack             */
#define INST_CLS_SERVED     2   /* copied: the system has a driver       */
#define INST_CLS_UNREAD     3   /* copied: could not be read             */
#define INST_CLS_NOREADING  4   /* copied: no reading on this system     */
#define INST_CLS_STAGE      5   /* copied, staged and bound: nothing
                                   serves the kind, a reading here, 2000
                                   and later                             */
int inst_cls_way(const INST_CLS *c, const struct _INST_ENV *env, int pack,
                 int child, int served);
int inst_cls_copied(int way);

/* 1 when the row names a passing reading on this system (ReadMin to
 * ReadMax, in its family). */
int inst_cls_read(const INST_CLS *c, const struct _INST_ENV *env);

/* The third way's record (design record 0012, section 11.12): a value of
 * HKLM\Software\RdcUsb\Class for each INF this project staged, named by
 * the INF, its data the name Windows gave the staged copy (oemNN.inf). */
#define INST_CLS_KEY_NAME   "Class"

/* What becomes of a staged copy kept from an earlier run: way is the
 * row's this run (-1 for the uninstall). 1 the copy stays (the row goes
 * the third way again and is staged anew); 0 it is uninstalled. */
int inst_cls_keep_staged(int way);

/* The name Windows gave a staged copy, from the path SetupCopyOEMInf
 * gives back: its file name, within cap; 0 when there is none or it is no
 * oemNN.inf. */
int inst_cls_oem_name(const char *path, char *out, size_t cap);

/* What a RegEnumValue answer past the records the uninstall holds says:
 * INST_CLS_ENUM_MORE another record is there (ERROR_SUCCESS, or
 * ERROR_MORE_DATA for one too long for the buffer); INST_CLS_ENUM_END
 * none (ERROR_NO_MORE_ITEMS); INST_CLS_ENUM_ERROR any other answer, said
 * with its code. */
#define INST_CLS_ENUM_END   0
#define INST_CLS_ENUM_MORE  1
#define INST_CLS_ENUM_ERROR (-1)
int inst_cls_enum_more(unsigned long result);

/* The line of the plan, the log and the Summary: the INF, where
 * it goes and why; by names the INF that serves the kind (way SERVED). ""
 * for a driver that is for another system. Way STAGE says the copy is
 * also staged and installed on the devices present. */
void inst_cls_line(const INST_CLS *c, int way, const char *by, char *out,
                   size_t cap);

/* 1 the first time path is given, 0 when it is the one given last (any
 * case): said holds it, "" at first. What the uninstall says of a folder it
 * leaves is said once, though it goes over the folder twice. */
int inst_cls_once(char *said, size_t cap, const char *path);

/* The manufacturer set the package carries (rdc-usb-function-drivers' record
 * 0011, section 2.1; design record 0012, section 11.3): INFs bound by
 * vendor and product id, each in its family folder. Until task 11.30's
 * list offers the package's manufacturer set by device name (question
 * 184), none is copied, staged or offered; the class drivers' page names
 * the ones for this system (question 1827). */
#define INST_MFR_COUNT      2

typedef struct INST_MFR {
    const char *Inf;        /* in the family folder                      */
    int Fam;                /* the family folder, INST_FAM_*             */
    unsigned int Min;       /* the systems, major * 256 + minor          */
    unsigned int Max;
    int Tier;
    const char *Id;
    int Declared;           /* package declaration, not source presence */
} INST_MFR;
extern const INST_MFR instMfr[INST_MFR_COUNT];

/* 1 when the row is for this system, by its family folder (the system's
 * and its architecture's) and version. */
int inst_mfr_for(const INST_MFR *m, const struct _INST_ENV *env);

/* The class drivers' page's line: the INF, carried and not
 * copied; "" for an INF that is for another system. */
void inst_mfr_line(const INST_MFR *m, const struct _INST_ENV *env,
                   char *out, size_t cap);

/* The 98/ME bridges to the I/O Supervisor (design record 0063, sections 2
 * and 7): each a port driver of the class drivers' and its INF, staged on
 * Windows 98 first edition, 98 SE and ME; not for 2000 and later. The
 * storage bridge, rdcumsio.pdr and rdcumsio.inf, goes with the storage
 * front end, and is not served on 95 (its upper side is class task 5.3);
 * the UAS bridge, rdcuasio.pdr and rdcuasio.inf, goes with the UAS image,
 * whose INF is for 98, ME and 2000 and later, so it is not for 95 at all
 * (questions 1631 and 1632). Each INF binds its own image's child ids with
 * DevLoader *IOS and its PortDriver; the file goes where its CopyFiles
 * takes it from, the INF's DefaultDestDir 12, SYSTEM\IOSUBSYS. Each row is
 * a transaction of its own (rdcu_inst_pdr.h), under names made from its
 * own port driver's, and neither row's outcome changes the other's
 * (question 1633). */
#define INST_PDR_COUNT      2
#define INST_PDR_FILES      2
#define INST_PDR_STOR       0   /* the storage bridge's row, instPdr[0]  */
#define INST_PDR_UAS        1   /* the UAS bridge's row, instPdr[1]      */

typedef struct INST_PDR {
    const char *Inf;        /* in the 98-me family folder                  */
    const char *Pdr;        /* in the 98-me family folder                  */
    const char *What;       /* the bridge's name in the plan and messages  */
    int On95;               /* 1: said as not served on 95; 0: not for 95  */
} INST_PDR;
extern const INST_PDR instPdr[INST_PDR_COUNT];

/* The way of a bridge on a system. */
#define INST_PDR_OUT        0   /* not for this system                    */
#define INST_PDR_STAGE      1   /* staged: 98 first edition, 98 SE, ME    */
#define INST_PDR_95         2   /* not served: 95, until class task 5.3   */
int inst_pdr_way(const INST_PDR *p, const struct _INST_ENV *env);

/* The line of the plan and the log: the bridge's two files,
 * where they go and why; "" for a system the bridge is not for. */
void inst_pdr_line(const INST_PDR *p, int way, char *out, size_t cap);

/* The storage front end's place (design record 0072, section 3): rdcumsc.sys
 * and rdcumsc.inf staged where NUSB is absent, beside the storage bridge,
 * and taken back by the uninstall. These decide it; the engine's Windows
 * half carries them out. */

/* 1 when the package carries the storage driver: its INF and its image are
 * both in the family folder (section 3.1). */
int inst_cls_stor_carried(int haveInf, int haveSys);

/* 1 when the storage front end is staged this run (sections 3.2 and 3.3):
 * the package carries it, the storage bridge is in place, the outcome is
 * cleanly absent, the box is ticked and /nostorage is not given. */
int inst_cls_stor_stage(int carried, int bridge, int outcome, int chosen,
                        int noStorage);

/* 1 when the plan says the storage front end will be staged this run, the
 * bridge apart (sections 3.2 and 3.3): the package carries it, the outcome
 * is cleanly absent, the box is ticked and /nostorage is not given. The
 * plan says this before the bridge is known; a bridge that then fails is
 * said in the run's steps. */
int inst_cls_stor_pending(int carried, int outcome, int chosen,
                          int noStorage);

/* 1 when the front end's copy is in place and the next one may follow
 * (own_put's 1); an in-use destination (own_put's 2) queues no replacement,
 * so 0 stops the run and publishes nothing against the old image (section
 * 3.2). */
int inst_cls_stor_put_done(int put);

/* The test set of rdc-usb-function-drivers (design record 0012, section
 * 11.10): the 98 SE UAC1 choice copies its USBDRV folder for testing.
 * INST_TST_DIR identifies the earlier layout for cleanup. */
#define INST_TST_DIR        "TEST"
#define INST_TST_COUNT      1
#define INST_TST_FILES      3

typedef struct INST_TST {
    const char *Dir;        /* below INST_TST_DIR, 8.3                   */
    const char *Rel;        /* INST_TST_DIR\Dir                          */
    const char *Pkg;        /* in the package                            */
    int Nt;                 /* 1: 2000 and later; 0: 98 SE and ME        */
    unsigned int Min;       /* the systems, major * 256 + minor          */
    unsigned int Max;
    const char *File[INST_TST_FILES];   /* the INF first                 */
    int Tier;
    const char *Id;
} INST_TST;
extern const INST_TST instTst[INST_TST_COUNT];

/* 1 when the package of these systems carries it; when this system
 * can use it. */
int inst_tst_carried(const INST_TST *t, int nt);
int inst_tst_for(const INST_TST *t, const struct _INST_ENV *env);

/* Selectable carried units; bridges are dependencies, the test set apart.
 * Source is an instCls index, or one of the special units below. */
#define INST_FN_FLOPPY_NT 4
#define INST_FN_STORAGE 7
#define INST_FN_UAS     8
#define INST_FN_MFR     9
#define INST_FN_HIDCLASS 10
#define INST_FN_REALTEK 11
#define INST_FN_VIDEO   12
#define INST_FN_UAC1    13
#define INST_FN_GAMEPAD  14
#define INST_FN_MIDI     15
#define INST_FN_PRINTER  16
#define INST_FN_SERIAL   17
#define INST_FN_AUDIO    18
#define INST_FN_COUNT    19

#define INST_AUDIO_INF  "rdcuaud.inf"
#define INST_AUDIO_SYS  "rdcuaud.sys"
#define INST_AUDIO_CAT  "rdcuaud.cat"
typedef struct INST_FN {
    const char *Id;
    int Tier;
} INST_FN;
extern const INST_FN instFn[INST_FN_COUNT];
extern const char instFnAllDescription[];
const char *inst_fn_description(int row);
const char *inst_fn_group_description(int tier);
typedef struct INST_FN_STATE {
    int Tick[INST_FN_COUNT];
    int All;
    int BeforeAll[INST_FN_COUNT]; /* zero if unaffected, otherwise prior tick plus one */
} INST_FN_STATE;
int inst_fn_for(int row, const INST_ENV *env);
/* File zero is the applicable INF. Subsequent files are its Have Disk media. */
int inst_fn_release(int row);
const char *inst_fn_release_file(int row, const INST_ENV *env, int file);
/* Served: 0 proved absent, 1 served, -1 unread, one per selectable row.
 * Installed: proved completed owned selections, including Windows 9x UAS
 * withdrawal retries with a proved Selection and a missing private file.
 * NULL selects fresh defaults.
 * On updates, installed is the initial set, rather than fresh defaults. */
void inst_fn_first(INST_FN_STATE *s, const INST_ENV *env, const int *served,
                   const int *installed);
int inst_fn_offer(int row);
void inst_fn_all(INST_FN_STATE *s, const INST_ENV *env, const int *blocked,
                 int tick);
void inst_fn_tick(INST_FN_STATE *s, const INST_ENV *env, int row, int tick);
void inst_fn_group(INST_FN_STATE *s, const INST_ENV *env, int tier, int tick);
/* 0 clear (also empty), 1 all, 2 partial; only eligible children count. */
int inst_fn_group_state(const INST_FN_STATE *s, const INST_ENV *env, int tier);
/* Existing way supplied by the driver-specific prerequisite checks. Unticked
 * gives OUT; served/unread can only retain their install-folder-only way. */
int inst_fn_way(const INST_FN_STATE *s, const INST_ENV *env, int row,
                 int served, int way);
int inst_fn_bridge(const INST_FN_STATE *s, const INST_ENV *env, int bridge);
/* Validate each driver ID for the running system before applying choices.
 * Return 1 valid, 0 refused with a line. Ids normalize to declared spelling. */
int inst_fn_validate(INST_OPTS *opts, const INST_ENV *env,
                     const int *blocked, char *line, size_t cap);
void inst_fn_apply(INST_FN_STATE *s, const INST_ENV *env, const INST_OPTS *opts,
                  const int *blocked);

/* Versioned ownership data. Paths are checked again against the install
 * directory in the Windows half; no parsed path alone authorizes removal. */
#define INST_FN_PATH 520
int inst_fn_storage_served(int scanned, int outcome, int part);
int inst_fn_adopt_copy(int recorded, const char *actual, const char *incoming,
                       const char *owned);

typedef struct INST_FN_RECORD {
    char Mode;
    char Token[9];
    char Hash[65];
    char ImageHash[65];
    char CatalogHash[65];
    char Path[INST_FN_PATH];
} INST_FN_RECORD;
int inst_fn_record_parse(const char *text, INST_FN_RECORD *record);
int inst_fn_record_owns(const INST_FN_RECORD *record, const char *expected,
                        const char *actualHash);

/* A driver transaction, independent of the next driver's context. Each
 * callback returns 1 only after durable write and readback. Recover runs
 * before Begin; Undo retains unresolved intent. Complete is the commit
 * boundary; Notify is allowed to enumerate/bind only after that boundary.
 * Failed names the first boundary, Left says recovery is still owed. */
#define INST_FN_TX_RECOVER  1
#define INST_FN_TX_BEGIN    2
#define INST_FN_TX_COPY     3
#define INST_FN_TX_STAGE    4
#define INST_FN_TX_READ     5
#define INST_FN_TX_COMMIT   6
#define INST_FN_TX_REMOVE   7

typedef struct INST_FN_IO {
    void *Ctx;
    int (*Recover)(void *ctx);
    int (*Begin)(void *ctx);
    int (*Copy)(void *ctx);
    int (*Stage)(void *ctx);
    int (*Read)(void *ctx);
    int (*Complete)(void *ctx);
    int (*Undo)(void *ctx);
    int (*Remove)(void *ctx);
    void (*Notify)(void *ctx);
} INST_FN_IO;
typedef struct INST_FN_RUN {
    int Ok;
    int Failed;
    int Left;
} INST_FN_RUN;
void inst_fn_run(const INST_FN_IO *io, int remove, INST_FN_RUN *run);

#endif
