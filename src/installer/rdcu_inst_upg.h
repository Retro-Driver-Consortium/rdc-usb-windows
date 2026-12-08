/* rdcu_inst_upg.h - the upgrade from xHCI98, its first stage, as the engine
 * runs it (design record 0056; design record 0002, sections 6.3 to 6.6;
 * roadmap task 11.31).
 *
 * The pure half: what a Setup run does after it took a journal up, the
 * facts the decision reads that are rules rather than readings, the data
 * texts of stage 1's entries, the rollback material's files an INF copies,
 * and stage 1's steps over the journal (rdcu_inst_jrn.h) in their order.
 * Every read and change goes through JRN_IO, so that the order, the skips
 * and every stop are host tests (tests\host\test_upg.c). The system half
 * is rdcu_inst_upgw.c and the engine (rdcu_inst_eng.c). Pure C, no Windows
 * header. */

#ifndef RDCU_INST_UPG_H
#define RDCU_INST_UPG_H

#include <stddef.h>

#include "rdcu_inst_jrn.h"
#include "rdcu_inst_x98.h"

/* ---- the texts (scripts/arrival-installer/drafts.json) ---------- */

/* What a stop row of the decision says (inst_x98_decide's X98_D_*, other
 * than X98_D_INSTALL and X98_D_UPGRADE, which stop nothing): the reason,
 * what to do, and that nothing was changed. missing: the parts with no
 * replacement (X98_D_PART). 1 when it fits. */
int inst_upg_stop_text(int row, unsigned long missing, char *buf,
                       size_t cap);

/* The upgrade's paragraph at the head of the plan and of the window's
 * confirmation text (record 0056, section 2.6): the release found (rel may
 * have read none), the parts found (found, inst_x98_check's Found), the
 * pause of the USB keyboard and mouse, the restart. 1 when it fits. */
int inst_upg_plan_text(const X98_REL *rel, const char *found, char *buf,
                       size_t cap);

/* ---- a journal found by a Setup run (record 0056, section 2.1) ---------- */

#define UPG_GO_ON   0   /* the run goes on as asked                       */
#define UPG_STOP    1   /* the run ends with the journal's exit code      */
#define UPG_OFFER   2   /* the attempts were spent: the run ends, and the
                           console alone asks whether to try again        */

/* What a Setup run does after inst_jrn_take_up answered outcome (JRN_T_*). */
int inst_upg_after_take(int outcome);

/* 1 when the offer is asked: the console, not /yes, not the unattended
 * mode or the script installer, not the window (its page is task 11.33's). */
int inst_upg_offer_here(int window, int yes, int unattended);

/* ---- the facts (record 0056, section 2.2) -------------------------------- */

/* 1 when the result's text (inst_jrn_result_id's form, "<id>;<outcome>")
 * says a previous upgrade was put back: its outcome begins "put back:". */
int inst_upg_rolled(const char *result);

/* The journal's id: the run's start time and its process id in
 * hexadecimal, "<hi><lo>-<pid>". 1 when it fits. */
int inst_upg_id(unsigned long hi, unsigned long lo, unsigned long pid,
                char *buf, size_t cap);

/* ---- the controllers and the devices beneath (record 0056, sections 2.3
 * to 2.5) ------------------------------------------------------------------ */

/* A binding's name from a driver image's file name ("xhci98.sys" gives
 * "xhci98"), in lower case: the part before the first '.'. 1 when it
 * fits and is not empty. */
int inst_upg_binding(const char *image, char *out, size_t cap);

/* 1 when an instance id is a root hub xHCI98 gives (USB\XHCI98_ROOT_HUB from
 * 2.4.0.0, XHCI98\ROOT_HUB before). */
int inst_upg_x98_root(const char *id);

/* An old UAS disk or IOS child. */
int inst_upg_x98_uas_child(const char *id);

/* The device id of an instance id: the id without its last part (after the
 * last backslash), which a new parent changes. 1 when it fits and has one. */
int inst_upg_dev_part(const char *id, char *out, size_t cap);

/* A list of device ids, each ended by '\t'. One appended: 1 when it fits. */
int inst_upg_list_add(char *list, size_t cap, const char *devId);

/* 1 when every device id of kept is found in now, each as many times as
 * it is kept (two keyboards of one model are two), without regard to case;
 * *missing (may be NULL) the first that is not. Lists as
 * inst_upg_list_add makes them. */
int inst_upg_below_met(const char *kept, const char *now, const char **missing);

/* ---- the data texts (the journal's system half reads a value as
 * "<type>:<bytes in hex>", "-" for no such value) -------------------------- */

#define UPG_REG_SZ          1UL
#define UPG_REG_EXPAND_SZ   2UL
#define UPG_REG_DWORD       4UL

/* A DWORD's text: "4:" and its four bytes, low first. */
int inst_upg_dword(unsigned long v, char *buf, size_t cap);

/* One value appended to a key's copy (Q1176, Q1177): "<n>:<name>" then
 * "=<type>:<hex>;", n the name's length, so that no character of a name
 * ends a field. 1 when it fits. */
int inst_upg_copy_add(char *buf, size_t cap, const char *name,
                      unsigned long type, const unsigned char *data,
                      size_t n);

/* A key's copy put in the order of its names (any case), so that a key
 * read again after it was written back reads as the same text. 1 when the
 * text parses whole (at most UPG_COPY_MAX values). */
#define UPG_COPY_MAX    256
int inst_upg_copy_sort(char *text);

/* The copy's values one by one: index from 0; 1 and the value's parts,
 * 0 after the last, -1 when the text does not parse. name and data are
 * written ended by '\0' (data as hex, as stored). */
int inst_upg_copy_item(const char *text, unsigned index, char *name,
                       size_t nameCap, unsigned long *type, char *data,
                       size_t dataCap);

/* A key given a copy whole (record 0056, section 2.4, Durable): each value
 * of the copy set, every other value of the key deleted, then the key read
 * again against the copy, both put in the order of their names. The same
 * whatever was written before, so a run stopped part-way is finished by
 * the next. */
typedef struct UPG_KEYIO {
    void *Ctx;
    /* The key's values as a copy (inst_upg_copy_add's form, any order):
     * JRN_PRESENT, or JRN_UNREADABLE. */
    int (*Read)(void *ctx, char *buf, size_t cap);
    /* One value set from its type and its bytes in hex: 1 done. */
    int (*Set)(void *ctx, const char *name, unsigned long type,
               const char *hex);
    /* One value deleted (already gone is done): 1 done. */
    int (*Del)(void *ctx, const char *name);
} UPG_KEYIO;

/* 1 the key reads as the copy; 0 a write failed, the key did not read, or
 * it does not read back so. */
int inst_upg_key_put(const UPG_KEYIO *io, const char *copy);

/* DevicePath on 98 SE and ME with xHCI98's folders taken out (record 0056,
 * section 2.3, step 8): every entry that is C:\XHCI98, windir\XHCI98, the
 * recorded install folder x98Dir (may be NULL or ""), or a folder under
 * one of them, compared without regard to case; every other entry kept in
 * its order, the type kept. former and out are value texts. 1 done (out may
 * equal former); 0 the text is not a REG_SZ or REG_EXPAND_SZ value, or out
 * does not fit. */
int inst_upg_devicepath(const char *former, const char *windir,
                        const char *x98Dir, char *out, size_t cap);

/* ---- the rollback material (Q1178) ---------------------------------------- */

/* The files an INF's install section copies: fn(arg, dirid, path) for
 * each, dirid the folder [DestinationDirs] gives the list (its own entry,
 * else DefaultDestDir), path the file's name after the entry's subfolder
 * where it has one ("System32\Drivers\xhci98.sys"). A list named with '@'
 * is that one file, placed by DefaultDestDir. Returns 1 every file given;
 * 0 the section is not in the INF; -1 a list's folder is not given, its
 * directory id is none of 10, 11, 12 and 17, a list's section is missing,
 * or a name does not fit (not read). The text is the INF's, narrowed to
 * ASCII. */
#define UPG_DIRID_WINDIR    10
#define UPG_DIRID_SYSTEM    11
#define UPG_DIRID_DRIVERS   12
#define UPG_DIRID_INF       17
#define UPG_PATH_CHARS      272
int inst_upg_inf_files(const char *inf, const char *section,
                       void (*fn)(void *arg, int dirid, const char *path),
                       void *arg);

/* ---- stage 1's steps (record 0056, section 2.3) ---------------------------- */

#define UPG_R_DEVICE        1   /* a controller: xhci98 to rdcuxhci        */
#define UPG_R_SET           2   /* a value or a key given New; absent left */
#define UPG_R_DEVICEPATH    3   /* DevicePath with xHCI98's folders out    */
#define UPG_R_HOSTIF        4   /* a Thunderbolt or USB4 host interface:
                                   xhcicm to rdcucm (section 8)            */
#define UPG_R_FILTERS       5   /* a filter list, xHCI98's filters taken
                                   out of it as read now (section 8)       */
#define UPG_R_UAS          6   /* a UAS parent: xhciuas to rdcuas     */
#define UPG_R_TREEOFF       7   /* a turned-off copy of the Tree's Run
                                   value (a value, or a key's copy with
                                   its command): deleted only when it
                                   starts xHCI98's Tree; absent or another
                                   program's left (record 0002, 6.13)    */

typedef struct UPG_STEP {
    int Rule;                       /* UPG_R_*                             */
    int Kind;                       /* JRN_K_*                             */
    const char *Target;
    const char *New;                /* Value for SET, or a 9x UAS clear   */
} UPG_STEP;

/* What UPG_R_DEVICEPATH reads. */
typedef struct UPG_CTX {
    const char *Windir;
    const char *X98Dir;
} UPG_CTX;

/* The service names a controller's data text is (record 0056, section
 * 2.4). */
#define UPG_SVC_THEIRS  "xhci98"
#define UPG_SVC_OURS    "rdcuxhci"
/* A host interface's (record 0056, section 8, Q1299). */
#define UPG_CM_THEIRS   "xhcicm"
#define UPG_CM_OURS     "rdcucm"
#define UPG_UAS_THEIRS  "xhciuas"
#define UPG_UAS_OURS    "rdcuas"

/* 1 when name is xHCI98's (theirs) or this package's (ours) binding of a
 * device entry, a controller's or a host interface's, without regard to
 * case. */
int inst_upg_theirs(const char *name);
int inst_upg_ours(const char *name);

/* The finish's check of a UAS parent stage 1 moved to rdcuas (design
 * record 0056, section 10; the maintainers: "Accept, log, no rollback"):
 * one sample of it. binding is its Enum key's Service as read (NULL: not
 * read; "-": none); state UPG_DEV_STARTED, UPG_DEV_NOT_STARTED (present,
 * not started, or a problem code), UPG_DEV_ABSENT or UPG_DEV_UNREAD; last
 * is 1 at the last sample of the check's bound. On rdcuas and started, or
 * absent (its binding read or not): passed. A UAS drive never rolls the
 * upgrade back (the maintainers' decision refining Q2258): at the last
 * sample, one still on xHCI98's xhciuas, one on rdcuas that did not start
 * (a problem code), or one not read, is to be reinstalled by Windows after
 * xHCI98's removals (UPG_UAS_REINSTALL); anything else (on another driver,
 * Bulk-Only's among them, or none) is accepted. The caller logs the
 * binding, the status and the problem code. Before the last sample: the
 * caller waits and samples again. */
#define UPG_DEV_STARTED      1
#define UPG_DEV_NOT_STARTED  0
#define UPG_DEV_ABSENT       (-1)
#define UPG_DEV_UNREAD       (-2)
#define UPG_UAS_PASSED       1
#define UPG_UAS_WAIT         0
#define UPG_UAS_REINSTALL    (-1)
#define UPG_UAS_ACCEPTED     2
int inst_upg_uas_sample(const char *binding, int state, int last);

/* The UAS drives to be reinstalled by Windows (the maintainers' decision
 * refining Q2258; design record 0056, section 11), kept in the journal's
 * store as one text: entries "<mark>|<device id>|<parent id>;". Marks:
 * UPG_REDO_NOTED (the check found it), UPG_REDO_REMOVED (its device node
 * is about to be removed), UPG_REDO_GONE (removed, or found gone; the
 * parent re-enumerated once xHCI98's removals end), UPG_REDO_WORKS (Windows installed it again and it
 * started), UPG_REDO_REPLUG (it has no working driver: unplug and plug in
 * again). */
#define UPG_REDO_CHARS      32768   /* 30 drives at the longest ids */
#define UPG_REDO_NOTED      'n'
#define UPG_REDO_REMOVED    'x'
#define UPG_REDO_WORKS      'w'
#define UPG_REDO_REPLUG     'u'
#define UPG_REDO_STARTED    's'     /* started on its own since: said nothing */
#define UPG_REDO_GONE       'r'     /* its node removed (or found gone)    */
/* id added as noted, unless there already: 1 done or there; 0 no room or
 * not a usable id (empty, or holding '|' or ';'). */
int inst_upg_redo_add(char *list, size_t cap, const char *id);
/* Entry i (from 0): 1 and its mark, id and parent; 0 no such entry; -1 an
 * entry not well formed or too long for the buffers. */
int inst_upg_redo_get(const char *list, unsigned i, char *mark, char *id,
                      size_t idCap, char *parent, size_t parentCap);
/* id's entry given mark and parent (NULL: kept): 1 done; 0 no such entry,
 * no room, or a parent that is not usable. */
int inst_upg_redo_set(char *list, size_t cap, const char *id, char mark,
                      const char *parent);
/* What the finish's result says of the list: "UAS drive <id> reinstalled
 * by Windows" for each that works, "UAS drive <id> has no working driver:
 * unplug it and plug it in again" for each that does not, joined by "; ",
 * as far as cap allows (an entry that does not fit is left out whole).
 * Noted or removed entries say nothing. 1 something said; 0 nothing. */
int inst_upg_redo_said(const char *list, char *buf, size_t cap);

/* The Intel port switchover across the upgrade (0.1.3.0): xHCI98 reads its
 * XhciIntelPortSwitch with the machine-wide key first (Services/USB, any
 * type there stands) and the controller's driver key only where the
 * machine-wide value is absent. Where the value in force is the DWORD 1
 * and Windows Setup is complete (setupDone), the controller's
 * RdcUsbIntelPortSwitchReady is set to 1 at the upgrade, so the first
 * Windows session after it does not hold the shared connectors back
 * (rdcuxhci.inf writes 0 only where the value is absent). devHas, mwHas:
 * 0 absent, 1 a DWORD, -1 another type; devVal, mwVal: the DWORD. Returns 1
 * to write Ready 1. */
int inst_upg_psw_ready(int devHas, unsigned long devVal, int mwHas,
                       unsigned long mwVal, int setupDone);

/* Mirrors of the driver's Windows PE and image-state words (xhci_psw.c
 * XhciPswOptionsMinint, XhciPswImageComplete): 1 when the boot options
 * hold the MININT word; 1 when ImageState is IMAGE_STATE_COMPLETE. */
int inst_upg_options_minint(const char *text);
int inst_upg_image_complete(const char *text);

/* The steps in their order, each read first: a target already holding its
 * data, or a value or key absent, is done and gets no entry; a controller
 * neither on xhci98 nor on rdcuxhci stops the stage; every other step is an
 * entry through inst_jrn_change. The journal must be open (inst_jrn_begin).
 * 1 every step done; 0 stopped (why names the step), the caller then rolls
 * back (inst_jrn_rollback). *changed counts the entries made. */
int inst_upg_stage1(JRN *j, const UPG_STEP *steps, unsigned count,
                    const UPG_CTX *ctx, unsigned *changed, char *why,
                    size_t cap);

/* Stage 1's steps 8 and 9 by xHCI98's names (record 0056, sections 2.3 and
 * 8), in their order: the starts of xhcihlpr, xhcimsi, xhcipfw and xhcipff
 * (NT), DevicePath and XHCIPFW.VXD's StaticVxD value (98 SE and ME), the
 * Tree's value at login, then the copies of it that a turned-off entry
 * leaves (the UPG_TREE_ names below), the uninstall entry. They are
 * here, outside the arrival's maps, so that the names stay xHCI98's. The
 * count written (at most cap). */
#define UPG_TAIL_MAX    10
/* Where a turned-off start at login of xHCI98's Tree is kept (design record
 * 0002, section 6.4; design record 0056, section 2.5, step 9). msconfig of
 * 2000 to 7 moves the Run value into a key of its own store named after
 * the value (UPG_TREE_OFF_NT). Task Manager of 8 and 10 leaves the Run
 * value where it is and records the state in StartupApproved
 * (UPG_TREE_APPROVED, the value named as the Run value). msconfig of 98 SE
 * and ME moves the value into the key Run- (UPG_TREE_OFF_9X). Each is taken
 * by xHCI98's value name, as the Run value is. */
#define UPG_TREE_NAME       "xHCI98 USB Tree"
#define UPG_TREE_OFF_NT \
    "SOFTWARE\\Microsoft\\Shared Tools\\MSConfig\\startupreg\\" UPG_TREE_NAME
#define UPG_TREE_APPROVED \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved" \
    "\\Run"
#define UPG_TREE_OFF_9X     "Software\\Microsoft\\Windows\\CurrentVersion\\Run-"

/* 1 when a journal entry is one of step 9's registrations of xHCI98's (the
 * Tree's value at login, its turned-off copies, the uninstall entry): the
 * rollback puts them back last and takes them out again when it stops
 * short (JRN_OPS.Late; design record 0056, section 10). */
int inst_upg_late_target(int kind, const char *target);

/* inst_upg_tail_steps's steps of one part, in their order: late 1 step 9's
 * registrations (inst_upg_late_target), which stage 1 takes before any
 * device is moved, so that a rollback that cannot put a device back always
 * has their entries to take out again; late 0 the rest, after the devices
 * (design record 0056, section 10). The count written (at most cap). */
unsigned inst_upg_tail_part(int nt, int late, UPG_STEP *steps, unsigned cap);
unsigned inst_upg_tail_steps(int nt, UPG_STEP *steps, unsigned cap);

/* ---- stage 1's steps 4 to 6 (record 0056, section 8) ---------------------- */

/* Step 4's entry by xHCI98's names: on NT the mark service's start set to 4
 * (the engine then stops it, UPG_MARK_SVC); none on 98 SE and ME, which run
 * no mark service. The count written (at most cap). */
#define UPG_MARK_SVC    "xhcimark"
unsigned inst_upg_mark_steps(int nt, UPG_STEP *steps, unsigned cap);

/* 1 when name is one of the filters stage 1 takes out of every filter list
 * (Q1297): the connection manager xhcicm (the marks' LowerFilters, the
 * bridges' and the ASM4242 xHCI's UpperFilters) and the PCI-port filters
 * xhcipfw and xhcipff (the root buses' UpperFilters); any case. */
int inst_upg_filter_name(const char *name);

/* A filter list's value text ("7:<hex>", a REG_MULTI_SZ, or "-" for none)
 * with every name inst_upg_filter_name knows taken out, the other names
 * kept in their order. 1 and out: the same text where none was there ("-"
 * stays "-"), "-" where no name is left (the value deleted), else the list
 * written again, each name ended by a NUL and the list by one more. 0 the
 * text is not "-" and not a REG_MULTI_SZ in hex, or out does not fit. */
int inst_upg_filters_out(const char *former, char *out, size_t cap);

/* The kind other's target of a device's filter list, read and written
 * through the device installer: "prop|<instance id>|U" (UpperFilters) or
 * "|L" (LowerFilters). 1, the id (up to idCap) and *upper. */
int inst_upg_prop_target(const char *target, char *id, size_t idCap,
                         int *upper);

/* A value text ("<type>:<bytes in hex>", the journal's form) as its type
 * and bytes: 1, *type and out[0..*n); 0 "-", a text that does not parse, or
 * more than cap bytes. */
int inst_upg_value_bytes(const char *text, unsigned long *type,
                         unsigned char *out, size_t cap, size_t *n);

/* The keys whose values step 3 keeps (Q1176), by xHCI98's names: the
 * machine-wide Services\USB, Software\xhci98, the USB driver's, the
 * helper's, the mark service's and the PCI-port filter's Parameters, and
 * XHCIPFW.VXD's key. The count written (at most cap). */
#define UPG_COPY_KEYS_MAX   8
unsigned inst_upg_copy_keys(const char **keys, unsigned cap);

/* The kind other's target of a whole key: "key|" and the key's path under
 * HKEY_LOCAL_MACHINE. 1 and *path when target is one. */
int inst_upg_key_target(const char *target, const char **path);

/* ---- the changed-settings list (design record 0002, section 6.5; ------- */
/* roadmap question 1481) -------------------------------------------------- */

/* One changed setting of xHCI98's as the list words it: its scope and its
 * name, in fixed buffers, and the place of its value in the copy it was
 * scanned from, whose value is read whole when its lines are made
 * (inst_upg_settings_value); rdcu_inst_core.c's INST_UPG_SET and line take
 * them. A name is as long as the registry reader takes one
 * (rdcu_inst_upgw.c, UPGW_NAME_MAX, held there to fit), and a value's text
 * as long as a key's copy can hold. */
#define UPG_SET_MAX         128
#define UPG_SET_SCOPE       256
#define UPG_SET_NAME        256
#define UPG_SET_VALUE       128
#define UPG_SET_TEXT        (JRN_DATA_CHARS + 16)

typedef struct UPG_SET {
    char Scope[UPG_SET_SCOPE];
    char Name[UPG_SET_NAME];
    unsigned Item;              /* its index in the scanned copy          */
} UPG_SET;

/* A key's values as step 3 kept them (inst_upg_copy_add's form) and the
 * INFs whose defaults apply to them. */
typedef struct UPG_SETSCAN {
    const char *Scope;          /* the wording of the key it was read from */
    const char *Copy;           /* the key's values, inst_upg_copy_add's
                                   form, in any order                      */
    const char *const *InfTexts;/* the INFs' texts the defaults come from;
                                   NULL or none: every value is listed     */
    unsigned InfCount;
    int Notice;                 /* the Tree's notice (TrayFasterNotice) too */
} UPG_SETSCAN;

/* 1 when name is an xHCI98 setting of the kind the list holds: every name
 * beginning "Xhci" (any case), and, with notice, Software\xhci98's
 * TrayFasterNotice. */
int inst_upg_setting_name(const char *name, int notice);

/* Every value of the copy that is an xHCI98 setting and differs from the
 * default the INFs give it, and every one no INF writes (the Tree's or
 * Setup's own value), added to set: 1 done, *n the entries; 0 the copy does
 * not parse, the list is full, or a scope or name does not fit whole. A
 * value at its default, and a value that is not a setting, are skipped,
 * whatever its name's length or its data's. With no INF text every setting
 * the copy holds is listed, its default not being known. */
int inst_upg_settings_scan(const UPG_SETSCAN *s, UPG_SET *set, unsigned cap,
                           unsigned *n);

/* An entry's value whole, read from the copy it was scanned from: a DWORD
 * of four bytes in decimal; a string (REG_SZ, REG_EXPAND_SZ) as its text
 * when it is printable, has no space at either end and its data ends at its
 * one NUL; anything else as its type in decimal, ':' and every byte in hex.
 * 1 written; 0 the copy does not hold the entry or the text does not fit
 * cap (UPG_SET_TEXT holds any value of a key's copy). */
int inst_upg_settings_value(const char *copy, const UPG_SET *e, char *out,
                            size_t cap);

/* Line `part` of an entry with its value whole (rdcu_inst_core.c's
 * inst_upg_setting_line): 1 written, 0 no such part, -1 it does not fit. */
int inst_upg_settings_line(const UPG_SET *e, const char *value, unsigned part,
                           char *out, size_t cap);

/* A value of a key's copy as its text (REG_SZ or REG_EXPAND_SZ, printable
 * up to its NUL): 1 and out. 0 absent, another type, or not such a text. */
int inst_upg_copy_value(const char *copy, const char *name, char *out,
                        size_t cap);

/* The list's treatment of a key of inst_upg_copy_keys (question 1481's
 * scope wordings): 1 with the scope and whether the Tree's notice is part
 * of it; 0 a key kept for the rollback alone and not listed (the drivers'
 * Parameters keys). No INF writes these keys (the INFs' AddReg lines write
 * a device's driver key), so every setting in them is listed. */
int inst_upg_setting_scope(const char *key, const char **scope, int *notice);

/* 1 when the changed-settings list may let the upgrade go on: every key
 * was read and every setting listed whole (complete), and either nothing
 * was listed or the log took every line (ok). The list is kept in the log
 * alone once the journal's copies of the values are dropped, so a list not
 * made whole, or one the log did not take, stops the upgrade before its
 * first change, so that xHCI98's values stay where they are. */
int inst_upg_report_kept(unsigned shown, int complete, int ok);

/* ---- the finish and the rollback (record 0056, section 7; task 11.32) ---- */

/* What stage 2's removals came to (section 7.2): the device entries left,
 * the driver keys' settings left, the plan's reads not made and whether it
 * was too long to hold, and record 0051's run (rdcu_inst_left.h,
 * LEFT_RESULT): items failed, items kept because a read was not made, files
 * queued for the next start. */
typedef struct UPG_REMOVED {
    unsigned long DevLeft;
    unsigned long SetLeft;
    unsigned long PlanUnread;
    int PlanFull;
    unsigned long Failed;
    unsigned long Unread;
    unsigned long Pending;
} UPG_REMOVED;

/* JRN_OPS.Remove's answer: 0 some left (any count but Pending, or the plan
 * too long); else 2 a file left for the next start (Pending); else 1. */
int inst_upg_removed(const UPG_REMOVED *r);

/* The order the device entries xHCI98 gave are removed in, children first
 * by kind (section 7.2, step 1): 0 the devices (a composite device, the
 * network adapter, a device bound by one of xHCI98's services), 1 the hubs,
 * 2 the root hubs, 3 the tunnel bridge (PCI\XHCI98_). */
#define UPG_RANK_MAX    3
int inst_upg_remove_rank(const char *id);

/* A legacy device node Windows made for the legacy driver service (NT):
 * ROOT\LEGACY_<service>\<instance>, any case, one instance part, not
 * empty. 1 or 0. Such a node of one of xHCI98's services is not step 1's
 * entry: it is removed after step 4 has removed its service (record 0056,
 * section 7.2, step 5; Q1346). */
int inst_upg_legacy_node(const char *id, const char *service);

/* A text value of a key's copy (inst_upg_copy_add's form), by its name in
 * any case: 1 and out (REG_SZ or REG_EXPAND_SZ, up to its first NUL); 0 no
 * such value; -1 the copy does not parse, the value is of another type, or
 * it does not fit. */
int inst_upg_copy_text(const char *copy, const char *name, char *out,
                       size_t cap);

/* Two versions "w.x.y.z" (fewer parts are 0, each part 0 to 65535, no
 * leading zeros counted): 1 the same, 0 not, -1 either does not parse. */
int inst_upg_version_same(const char *a, const char *b);

/* The version of an INF's DriverVer ("date,version") in its [Version]
 * section: 1 and out; 0 no [Version] section or no DriverVer in it; -1 two
 * DriverVer lines, or one that does not parse. */
int inst_upg_inf_version(const char *inf, char *out, size_t cap);

/* The whole readiness window (record 0056, section 7.7). Controller is
 * 1 started without a problem, 0 pending, -1 absent, -2 unreadable.
 * Pause waits one second. BindingRead distinguishes an unreadable value. */
typedef struct UPG_READY_STATE {
    char Binding[64];
    int BindingRead;
    int Controller;
    unsigned long Status;
    unsigned long Problem;
    int Root;
    int RootStarted;
    int Below;
} UPG_READY_STATE;
typedef struct UPG_READY_IO {
    void *Ctx;
    const char *Expected;
    void (*Sample)(void *ctx, UPG_READY_STATE *state);
    void (*Pause)(void *ctx);
    void (*Log)(void *ctx, const char *line);
} UPG_READY_IO;
int inst_upg_ready(const UPG_READY_IO *io, unsigned seconds);

/* Check one destination against its saved SHA-256. read is 1, 0 absent,
 * -1 unreadable; saved NULL means unrecorded. A failure names the file. */
int inst_upg_file_same(const char *path, int read, const char *seen,
                        const char *saved, void (*log)(const char *line));

#endif
