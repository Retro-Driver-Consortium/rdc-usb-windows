/* rdcu_inst_nt.h - the install on Windows NT 3.1 to 4.0 under rdc-winwdm,
 * its pure half (design record 0057, section 6 and step 4; roadmap tasks
 * 19.2 and 25.7; questions 1193 and 1318 to 1322).
 *
 * On these systems rdc-winwdm's WDMHOST.SYS hosts this project's WDM
 * drivers, with no Plug and Play: a hosted driver is a key
 * Services\WDMHOST\Drivers\<NAME> (rdc-winwdm's docs/using/wdmhost-keys.md,
 * "A hosted driver"), written here by the installer in the form rdc-winwdm's
 * HOSTCTL install /inf writes it (its src/qa/hostctl.c: infIds, infModels,
 * infInstall, infAddReg, infFunction, importId), from the older systems'
 * INFs of the package folder nt3-4\ (rdcuxhcw.inf, rdcuehcw.inf,
 * rdcucmw.inf; design record 0053, section 11), each controller type's ids
 * kept or left out by the boxes (design record 0002, section 8.8).
 *
 * This file is this project's own, outside the arrival plan. Pure C, no
 * Windows header: the reads and writes are rdcu_inst_ntw.c's; the host
 * suite tests\host\test_ntinst.c runs these rules on their own. C89. */

#ifndef RDCU_INST_NT_H
#define RDCU_INST_NT_H

#include <stddef.h>

/* ---- the older systems' INF, read as HOSTCTL reads it ------------------- */

#define NTI_FIELD       256     /* a field, expanded (HOSTCTL's 256)        */
#define NTI_VALUE       1024    /* a key's value, expanded (HOSTCTL's 1024) */
#define NTI_LINES       4096    /* lines of one INF (HOSTCTL's INF_LINES)   */

/* An INF's text: Raw, the file as read (HOSTCTL's raw scan of ids reads
 * it, comments included); Text, its copy cut into lines, each with its
 * comment cut (a ';' outside quotes), trailing blanks and leading blanks
 * taken away, empty lines dropped (HOSTCTL's infLoad). */
typedef struct _NTI_INF {
    char *Raw;
    size_t RawLen;
    char *Text;
    char **Line;
    int Count;
    int Cut;            /* more lines than NTI_LINES: the rest not read */
} NTI_INF;

/* 1 loaded, 0 out of memory (nothing held then). */
int inst_nt_inf_load(NTI_INF *inf, const char *text, size_t len);
void inst_nt_inf_free(NTI_INF *inf);
/* The index of the first line after [name] (without case), or -1. */
int inst_nt_inf_section(const NTI_INF *inf, const char *name);
/* The fields of a line ("a, b, c", quotes kept together), each expanded:
 * %strings% from [Strings], quotes taken away, blanks trimmed. Returns the
 * count (at most max). */
int inst_nt_inf_fields(const NTI_INF *inf, const char *line,
                       char fields[][NTI_FIELD], int max);
/* "key = value" in a section, the first match, expanded: 1 found. */
int inst_nt_inf_value(const NTI_INF *inf, int section, const char *key,
                      char *out, size_t cap);

/* ---- one hosted driver's plan ------------------------------------------- */

/* The controller types, design record 0002's boxes (STK_T_* of
 * rdcu_inst_stk.h, the same numbers), and the two kinds of id no box
 * filters. */
#define NTI_T_UHCI      0
#define NTI_T_OHCI      1
#define NTI_T_EHCI      2
#define NTI_T_XHCI      3
#define NTI_TYPES       4
#define NTI_T_CHILD     4   /* the driver's own child id (USB\RDCU...)     */
#define NTI_T_HOST      5   /* a host no box names: the connection
                               manager's Thunderbolt and USB4 hosts         */

/* The type of an id, upper case: PCI\CC_0C0300 UHCI, PCI\CC_0C0310 OHCI,
 * PCI\CC_0C0320 EHCI, PCI\CC_0C0330 xHCI (with anything after); any other
 * PCI\ id pciType, the INF's own (NTI_T_XHCI for rdcuxhcw.inf's makers'
 * lines, NTI_T_HOST for rdcucmw.inf's); every other id NTI_T_CHILD. */
int inst_nt_id_type(const char *id, int pciType);

#define NTI_NAME        64
#define NTI_KEY         160
#define NTI_DATA        256
#define NTI_ID          128
#define NTI_IDS         320
#define NTI_SECTS       24
#define NTI_VALS        320
#define NTI_SVC         16

/* A registry entry under an id's key Drivers\<NAME>\AddReg\<ID>: Key the
 * path below it ("Driver", "Driver\\sub", "Hardware", "Interfaces\\ref");
 * Name "" with KeyOnly set is the key alone, made empty as HOSTCTL makes it
 * (RegCreateKey before the section's lines). Delete: HKR's flag 4, the
 * value deleted. Type: REG_SZ 1, REG_EXPAND_SZ 2, REG_BINARY 3, REG_DWORD
 * 4, REG_MULTI_SZ 7, with Size bytes of Data. */
#define NTI_REG_SZ          1UL
#define NTI_REG_EXPAND_SZ   2UL
#define NTI_REG_BINARY      3UL
#define NTI_REG_DWORD       4UL
#define NTI_REG_MULTI_SZ    7UL

typedef struct _NTI_VAL {
    char Key[NTI_KEY];
    char Name[NTI_NAME];
    int KeyOnly;
    int Delete;
    unsigned long Type;
    unsigned long Size;
    unsigned char Data[NTI_DATA];
} NTI_VAL;

/* A models line's install section as HOSTCTL imports it: the values of its
 * chosen section's AddReg (.NTX86, .NT or undecorated: "Driver"), of its
 * .HW (Hardware) and of its .Interfaces' AddInterface lines; its Function
 * (1: the driver's AddService line has 0x2; 0: named without it; -1: not
 * named, no value written and an earlier one deleted). */
typedef struct _NTI_SECT {
    char Name[NTI_NAME];
    int First;
    int Count;
    int Function;
} NTI_SECT;

/* An id of the driver's HardwareIds: from the raw scan or a models line
 * (Sect, -1 for an id of the raw scan alone, which gets no AddReg key, as
 * in HOSTCTL); its type; Kept by the boxes. */
typedef struct _NTI_HWID {
    char Id[NTI_ID];
    int Sect;
    int Type;
    int Kept;
} NTI_HWID;

/* Errors of a read or add: the caller stops before writing any value. */
#define NTI_E_NONE      0
#define NTI_E_IDS       1
#define NTI_E_SECTS     2
#define NTI_E_VALS      3
#define NTI_E_LONG      4   /* a value longer than NTI_DATA, a key path
                               longer than NTI_KEY, an id longer than
                               NTI_ID                                      */
#define NTI_E_CUT       5   /* the INF has more lines than NTI_LINES       */
#define NTI_E_NOMODELS  6   /* no id in its undecorated models            */
#define NTI_E_CLASS     7   /* added INF has a different class or GUID    */
#define NTI_E_DUPSECT   8   /* added INF reuses an earlier section name   */

typedef struct _NTI_DRV {
    char Name[NTI_SVC];         /* the service name, rdcuxhci             */
    char Image[NTI_SVC];        /* rdcuxhci.sys                            */
    char Class[NTI_FIELD];      /* [Version] Class, "" none                */
    char ClassGuid[NTI_FIELD];  /* [Version] ClassGUID, "" none            */
    unsigned long HidPollMs;    /* rdcuhdu service seed, 0 when omitted */
    int IdCount;
    NTI_HWID Ids[NTI_IDS];
    int SectCount;
    NTI_SECT Sects[NTI_SECTS];
    int ValCount;
    NTI_VAL Vals[NTI_VALS];
    int Error;                  /* NTI_E_*                                 */
} NTI_DRV;

/* Reads one driver's plan from its INF: the ids of the raw scan (PCI\VEN_,
 * USB\VID_, USB\CLASS_ anywhere, comments included, upper case, to the
 * first ',', blank, ';' or line end) then those of every undecorated
 * models section [Manufacturer] names (upper case), each once, in that
 * order; each models id's install section with its values and Function
 * for the service name; the INF's class and class GUID. Every id Kept.
 * Returns 1, or 0 with d->Error set. */
int inst_nt_drv_read(const NTI_INF *inf, const char *name, const char *image,
                     int pciType, NTI_DRV *d);

/* Adds another INF to a plan made by inst_nt_drv_read, in the same order.
 * An id already there keeps its section. New sections come from this INF;
 * a name already held from an earlier INF fails with NTI_E_DUPSECT.
 * Non-empty Class and ClassGUID must agree without case (NTI_E_CLASS);
 * an empty held value takes this INF's. Returns 1, or 0 with d->Error set;
 * after failure the caller must stop without writing the plan. */
int inst_nt_drv_add(const NTI_INF *inf, int pciType, NTI_DRV *d);

/* The box types the driver's ids serve: has[t] 1 where an id of type t is
 * there. Returns how many types. */
int inst_nt_drv_types(const NTI_DRV *d, int has[NTI_TYPES]);

/* The boxes applied: an id of a box type is Kept where ticked[type], every
 * child and NTI_T_HOST id Kept. Returns the controller ids kept (box types
 * and hosts): 0 means the driver has nothing to serve in this run. */
int inst_nt_drv_filter(NTI_DRV *d, const int ticked[NTI_TYPES]);

/* Whether the driver is installed in a run (design record 0071), called
 * after inst_nt_drv_filter set the Kept marks: a controller only where a
 * box type of it is kept; a driver with no box type (the connection
 * manager's hosts, or a class driver whose ids are the devices' own) where
 * any id of it is kept. */
int inst_nt_drv_in(const NTI_DRV *d);

/* The HardwareIds value: the kept ids, each with its NUL, and the list's
 * closing NUL. Returns its size in bytes, 0 where cap is too small. */
size_t inst_nt_hwids(const NTI_DRV *d, char *out, size_t cap);

/* The keys, under HKEY_LOCAL_MACHINE. */
#define NTI_HOST_KEY    "SYSTEM\\CurrentControlSet\\Services\\WDMHOST"
#define NTI_SVC_ROOT    "SYSTEM\\CurrentControlSet\\Services"
/* Drivers\<name> under the host's key. 1 made, 0 too long. */
int inst_nt_drv_key(const char *name, char *out, size_t cap);
/* Drivers\<name>\AddReg\<id>, each '\' of the id written '#'. */
int inst_nt_addreg_key(const char *name, const char *id, char *out,
                       size_t cap);
/* The ImagePath HOSTCTL install writes: \SystemRoot\System32\drivers\<image>. */
int inst_nt_image_path(const char *image, char *out, size_t cap);
/* One machine-wide setting value's full path under HKLM (task 19.4): the
 * shared key Services\RdcUsb, then the value's name. 1 made, 0 too long. */
int inst_nt_set_key(const char *name, char *out, size_t cap);

/* ---- the boxes on NT 3.1 to 4.0 (design record 0002, section 8.8) ------- */

/* The first state of each box (the rule's, inst_stk_box_ntold, from the
 * system half), with the switches: tick[t] /uhci ..., untick[t] /nouhci
 * ...; carried[t] the package's INFs serve the type. out[t] the box. A
 * refusal before any change, into why (cap bytes), returns 0: both
 * switches of one box, or a tick of a type the package does not serve. */
int inst_nt_boxes(const int rule[NTI_TYPES], const int tick[NTI_TYPES],
                  const int untick[NTI_TYPES], const int carried[NTI_TYPES],
                  int out[NTI_TYPES], char *why, size_t cap);
/* "UHCI", "OHCI", "EHCI", "xHCI". */
const char *inst_nt_type_name(int type);

/* ---- the give-back at an update (design record 0061, section 6.1;
 * question 1471) ----------------------------------------------------------
 *
 * Nothing on these systems lists a controller, so a hosted driver's
 * controllers are given back by taking its ids out of the host's keys:
 * where a box type of a driver stays ticked, the install's own rewrite of
 * its keys leaves the unticked types' ids out (inst_nt_drv_filter); where
 * every box type of an installed driver is unticked by the user, the
 * driver is taken out as the uninstall takes it out. */
#define NTI_GB_NONE     0   /* not installed, or a box type of it ticked, or
                               no box type at all: the install's own path */
#define NTI_GB_OUT      1   /* installed, and every box type of it unticked
                               by the user: its Drivers\<NAME> key deleted
                               whole, its image where it still holds the
                               recorded bytes, its INF out of the install
                               folder, their entries out of the record    */
#define NTI_GB_LEFT     2   /* installed, its box types unticked with no
                               untick switch of the user's: left as it is
                               (question 1467)                             */
/* d the driver's plan as read (its Kept marks are not read); installed: its
 * Drivers\<NAME> key is there; boxes: inst_nt_boxes' out; untick: the
 * switches (/nouhci ...), the UHCI, OHCI and EHCI ones as one (question
 * 1435). */
int inst_nt_gb(const NTI_DRV *d, int installed, const int boxes[NTI_TYPES],
               const int untick[NTI_TYPES]);

/* ---- the reads before any change ---------------------------------------- */

/* A read, as rdcu_inst_wwdm.h's. */
#define NTI_ABSENT      0
#define NTI_PRESENT     1
#define NTI_UNREAD      (-1)

/* Record 0097. The package result is NTI_PRESENT, NTI_ABSENT or NTI_UNREAD
 * (including an incomplete set). The selection is NTI_PRESENT for install,
 * NTI_ABSENT for skip, or NTI_UNREAD to refuse the requested operation. */
#define NTI_AUDIO_FILES 4
int inst_nt_audio_os(int nt, unsigned long major, unsigned long minor);
int inst_nt_audio_set(const int states[NTI_AUDIO_FILES]);
int inst_nt_audio_choice(int set, int select);
int inst_nt_audio_owned(int state, int recorded, int matches);
int inst_nt_audio_keys_gone(int audio, int midi);

/* Record 0097, "Sound connected by Setup". The kit's HOSTCTL.EXE that can
 * connect hosted sound is found by what it holds, not by a version. */
#define NTI_WINMM_PLACES 4
#define NTI_HC_NO_SOUND  3      /* HOSTCTL winmm auto: not connected */

/* The i-th place looked at: the kit's Add/Remove InstallLocation (arp,
 * "" where there is none), then win\WINWDM; HOST\ before the folder
 * itself. 0 where the place does not exist or does not fit. */
int inst_nt_winmm_place(int i, const char *arp, const char *win, char *out,
                        size_t cap);
/* 1 where the image holds HOSTCTL's help line for winmm auto. */
int inst_nt_winmm_image(const unsigned char *image, size_t len);
/* The WDMWAVE.DLL beside the HOSTCTL.EXE path. */
int inst_nt_winmm_dll(const char *hostctl, char *out, size_t cap);

/* What the Service Control Manager says of a service. */
#define NTI_SCM_ABSENT  0   /* OpenService: ERROR_SERVICE_DOES_NOT_EXIST   */
#define NTI_SCM_STOPPED 1   /* SERVICE_STOPPED                             */
#define NTI_SCM_ACTIVE  2   /* running, starting, stopping, paused ...    */
#define NTI_SCM_RUNNING 3   /* SERVICE_RUNNING                            */
#define NTI_SCM_UNREAD  (-1)

/* Services\<NAME> of a hosted driver (question 1321): the installer writes
 * there no ImagePath, Type or Start, so NT's own loader never starts the
 * driver beside the host. A key there whose Start is a REG_DWORD other
 * than 4 could be started by the loader: the run stops. 0 none (no key, no
 * Start, or Start 4); 1 a key the loader could start; 2 not read. */
int inst_nt_svc_clash(int key, int start, unsigned long startType,
                      unsigned long startValue);
/* 1 when a value name is one the installer never writes under
 * Services\<NAME>: ImagePath, Type, Start, ErrorControl, Group, Tag,
 * DependOnService, DependOnGroup (without case). */
int inst_nt_svc_value_refused(const char *name);

/* The end (design record 0057, section 6, item 5): 1 a restart asked for
 * (the host running, or its state not read, or its Start 0, 1 or 2, or
 * Start not read); 0 left to the host's demand start (stopped, Start 3). */
#define NTI_HOST_NONE     0
#define NTI_HOST_PROMOTE  1
#define NTI_HOST_REFUSE   2
#define NTI_HOST_RESTORE  3

/* Prior is 2 or 3 when Setup owns the promotion, 0 otherwise.
 * Enable is 1 for /tbnet in force, 0 for /notbnet or uninstall. */
int inst_nt_host_start(int start, unsigned long type, unsigned long value,
                       unsigned long prior, int enable);
int inst_nt_restart(int hostScm, int start, unsigned long startType,
                    unsigned long startValue);

/* ---- usbd.sys (design record 0024, sections 8 and 9; question 498) ------ */

/* This project's file by its version resource: company Retro Driver
 * Consortium, the internal name and the original file name all three
 * (without case); a string not read is NULL, and not ours. */
int inst_nt_is_ours(const char *company, const char *internal,
                    const char *original, const char *wantInternal,
                    const char *wantOriginal);

/* A file name the uninstall may take away by its name alone where the
 * record is lost (design record 0071, section 8): the class drivers'
 * images, which carry no version resource to be read as this project's,
 * rdcuhdu.sys, hidclass.sys, rdcumsc.sys and rdcuser.sys; the controllers'
 * images are read by their version resource. 1 one of them. */
int inst_nt_own_name(const char *name);

#define NTI_USBD_COPY       0   /* none there: rdcuusbd.sys copied           */
#define NTI_USBD_REPLACE    1   /* ours, older than the package's: replaced */
#define NTI_USBD_KEEP       2   /* ours, the same or newer: left            */
#define NTI_USBD_LEAVE      3   /* not ours, or not read: left              */
/* present: the file's read; ours: inst_nt_is_ours (0 where not read);
 * have and pkg: the file versions (major, minor, build, revision). */
int inst_nt_usbd(int present, int ours, const unsigned long have[4],
                 const unsigned long pkg[4]);

/* ---- the install's record (design record 0057, section 6, item 6) ------- */

/* The record is a text file in the install folder, one entry a line:
 *   RDCU NT INSTALL RECORD 1       its first line
 *   key|<path under HKLM>          a key the uninstall deletes, whole
 *   file|<path>|<size>|<sha256>    a file the install wrote
 *   usbd|<path>|<size>|<sha256>    usbd.sys, the install's copy
 *   inf|<path>|<size>|<sha256>     an INF kept in the install folder
 *   set|<path under HKLM>|<type>|<size>|<hex>
 *                                  a machine-wide setting value the user set
 *                                  with /set, its name the path's last part;
 *                                  the uninstall deletes the value, never
 *                                  the key, and an update re-applies it
 *                                  (task 19.4, design record 0057,
 *                                  section 14); type a REG_* number; size
 *                                  the byte count; hex the bytes in
 *                                  lower-case hex, two per byte */
/* This reserved set| path stores the prior DWORD (2 or 3) while Setup
 * owns the change to system start (1). It is outside the /set table.
 * It uses the version 1 grammar, so earlier readers still carry the row. */
#define NTI_HOST_START_PATH NTI_HOST_KEY "\\Start"
unsigned long inst_nt_host_prior(const char *text);

#define NTI_REC_HEAD    "RDCU NT INSTALL RECORD 1"
#define NTI_REC_NAME    "rdcuwwnt.txt"
#define NTI_REC_KEY     1
#define NTI_REC_FILE    2
#define NTI_REC_USBD    3
#define NTI_REC_INF     4
#define NTI_REC_SET     5
#define NTI_PATH        300
/* One record line at most: a path, its separators and fields, or a set
 * value's hex data (two per byte of NTI_DATA). */
#define NTI_REC_LINE    (NTI_PATH + 2 * NTI_DATA + 96)
/* The record holds at most this many distinct set| entries, the /set list's
 * limit (INST_MAX_SET in rdcu_inst_core.h): a new distinct setting is
 * refused once this many are recorded, replacing a recorded one is allowed
 * (task 19.4). */
#define NTI_SET_MAX     16

/* One line, with its CR LF, into out (cap bytes): 1 made, 0 too long or a
 * path holding '|' or a control byte. size and sha unused for a key; a set
 * value is made by inst_nt_set_line, not here. */
int inst_nt_rec_line(char *out, size_t cap, int kind, const char *path,
                     unsigned long size, const char *sha);
/* One line read (CR, LF taken off): 1 with its parts, 0 not an entry. */
int inst_nt_rec_parse(const char *line, int *kind, char *path, size_t pcap,
                      unsigned long *size, char *sha65);

/* The record's last line, "end|<entries>" with its CR LF, into out (cap
 * bytes): 1 made. */
int inst_nt_rec_footer(char *out, size_t cap, int entries);
/* Whether a record read from its file is whole: its first line exactly
 * NTI_REC_HEAD, no NUL byte in its len bytes, every line ending in CR LF,
 * every line between an entry, and its last line the footer whose count is
 * theirs. Returns that count, or -1 where any of it fails (the record is
 * then not used: the uninstall goes by name and version resource). */
int inst_nt_rec_whole(const char *text, size_t len);

/* The record being made, as text (its head line first, no footer):
 * inst_nt_rec_text_add adds an entry, an earlier entry of the same path
 * (without case) taken out first; 1 done, 0 refused (the line not made, or
 * no room) with text unchanged. inst_nt_rec_text_find reads the entry of a
 * path: 1 with its parts. inst_nt_rec_text_count: its entries. */
int inst_nt_rec_text_add(char *text, size_t cap, int kind, const char *path,
                         unsigned long size, const char *sha);
int inst_nt_rec_text_find(const char *text, const char *path, int *kind,
                          unsigned long *size, char *sha65);
int inst_nt_rec_text_count(const char *text);
/* Every entry of text whose path equals path (without case), of any kind,
 * taken out (task 19.4: a set| entry undone). */
void inst_nt_rec_text_drop(char *text, const char *path);
/* One set| line, with its CR LF, into out (cap bytes): 1 made, 0 too long
 * or a path the record cannot hold. */
int inst_nt_set_line(char *out, size_t cap, const char *path,
                     unsigned long type, unsigned long size,
                     const unsigned char *data);
/* One set| line read back whole: 1 with its parts (data at most dcap
 * bytes; size larger than dcap is refused). */
int inst_nt_set_parse(const char *line, char *path, size_t pcap,
                      unsigned long *type, unsigned long *size,
                      unsigned char *data, size_t dcap);
/* A set| entry added to a record being made (text), an earlier set| entry
 * of the same path taken out first, and a new distinct setting refused once
 * NTI_SET_MAX are recorded (task 19.4): 1 done, 0 refused (the line not
 * made, no room, or the record full) with text unchanged. */
int inst_nt_rec_set_add(char *text, size_t cap, const char *path,
                        unsigned long type, unsigned long size,
                        const unsigned char *data);
/* How many set| entries text holds (task 19.4). */
int inst_nt_rec_set_count(const char *text);
/* A set| entry set into text (an earlier one of the same path taken out
 * first), then the record saved through save(ctx). Where the save fails,
 * the earlier entry is restored, so the record keeps what its file still
 * holds. Returns 1 set and saved, 0 not added (text unchanged), -1 not
 * saved (the earlier entry restored, or none where there was none). */
int inst_nt_rec_set_put(char *text, size_t cap, const char *path,
                        unsigned long type, unsigned long size,
                        const unsigned char *data,
                        int (*save)(void *ctx), void *ctx);
/* Every recorded set| entry walked (task 19.4): for each, drop(ctx, name)
 * deletes the value. drop returns 1 deleted (the entry is dropped), 0 the
 * deletion failed (the entry stays for a later run, and this run reports
 * the failure), or -1 not a value /defaults clears (the entry stays, no
 * failure). Returns 1 every one deleted (or none recorded), 0 one or more
 * stayed. */
int inst_nt_rec_set_defaults(char *text,
                             int (*drop)(void *ctx, const char *name),
                             void *ctx);
/* Every set| entry of text taken out (task 19.4): /defaults clears the
 * recorded /set list. */
void inst_nt_rec_set_drop_all(char *text);
/* Each set| entry of text, at most max, into vals: each value's name the
 * path's last part, its Key left empty. Returns how many taken. */
int inst_nt_rec_set_collect(const char *text, NTI_VAL *vals, int max);
/* An update's carry-forward (question 1322): text, a record begun with its
 * head alone, takes every entry of the record of the folder registered
 * before (prev, prevLen; prevLen 0: none) and then of the record already
 * in the folder this run installs to (cur, curLen; 0: none, or the same
 * folder), so that a driver an update leaves out, and the files of the
 * earlier folder, stay in the uninstall's inventory. Returns the entries
 * taken, or -1 where a record given is not whole or text has no room
 * (text then unchanged: the run stops before any change). */
int inst_nt_rec_carry(char *text, size_t cap, const char *prev,
                      size_t prevLen, const char *cur, size_t curLen);

/* The folders of a run (question 1322): dir, the install folder (/to,
 * else the folder InstallDir names, else def); prev, the registered one
 * whose record is carried first ("" none); *carryDir 1 where dir's own
 * record is carried after it (dir is not the registered folder by its
 * spelling). 1 made, 0 a name too long. */
int inst_nt_folders(const char *to, const char *registered, const char *def,
                    char *dir, size_t dcap, char *prev, size_t pcap,
                    int *carryDir);

/* The install's order (design record 0057, section 6; question 1322):
 * the folder, the record carried forward and saved there, then
 * InstallDir, then the images, usbd.sys, the keys, the INFs and the
 * record's last save. No step removes the earlier folder's record: it
 * is kept (the uninstall through the new record lists all it named), so
 * that no stop leaves InstallDir naming a folder whose record is gone.
 * Into out (cap entries); returns the count. */
#define NTI_ST_FOLDER       1
#define NTI_ST_RECORD       2
#define NTI_ST_INSTALLDIR   3
#define NTI_ST_IMAGES       4
#define NTI_ST_USBD         5
#define NTI_ST_KEYS         6
#define NTI_ST_INFS         7
#define NTI_ST_RECORD_END   8
int inst_nt_install_steps(int *out, int cap);

/* Whether path (a full Win32 path) is the source of a rename or delete
 * Windows does at its next start: Session Manager's
 * PendingFileRenameOperations, a REG_MULTI_SZ of pairs, each source
 * written \??\<path> (size bytes). 1 named there, without case. */
int inst_nt_pending(const char *multi, size_t size, const char *path);

/* The uninstall of a file (design record 0024, section 9): removed where
 * it is still the bytes the install recorded, or, with no record, where
 * its version resource is this project's (ours); left otherwise. */
#define NTI_RM_GONE     0   /* not there: nothing to do                    */
#define NTI_RM_REMOVE   1
#define NTI_RM_LEAVE    2   /* changed since, or not this project's        */
int inst_nt_file_remove(int present, int recorded, unsigned long recSize,
                        const char *recSha, unsigned long size,
                        const char *sha, int ours);

/* ---- a system installed from the NT driver disk (question 1696) --------- */

/* The boot piece's service (design record 0068): where it is there, the
 * system was installed from the driver disk and may start through the
 * hosted drivers. */
#define NTI_BOOT_KEY    "SYSTEM\\CurrentControlSet\\Services\\rdcuboot"
#define NTI_BOOT_IMAGE  "rdcuboot.sys"
/* The piece's mark of a boot start's key list not written whole (question
 * 1761), under NTI_BOOT_KEY's Parameters: the install deletes it once it
 * has written its own keys, so that the piece does not write the whole
 * list again over the installer's choices. */
#define NTI_BOOT_PARAMS "SYSTEM\\CurrentControlSet\\Services\\rdcuboot\\Parameters"
#define NTI_BOOT_PENDING "RdcUsbBootKeysPending"

/* The packaged replacement from BOOT\CONVERT\NT\RDCUBOOT.SYS. */
int inst_nt_boot_source(const char *root, unsigned long major,
                        unsigned long minor, char *out, size_t cap);

/* The installed piece's file, from its service's ImagePath and the
 * Windows folder (no trailing backslash): \SystemRoot\<rest>,
 * %SystemRoot%\<rest> and a path relative to the Windows folder
 * (System32\drivers\rdcuboot.sys, as Setup writes one) are under the
 * Windows folder; an empty ImagePath is System32\drivers\rdcuboot.sys
 * there. Any other form (a drive or a device path) is refused, as is a
 * file name other than rdcuboot.sys or a ".." part. 1 with the path in
 * out, 0 otherwise. */
int inst_nt_boot_path(const char *imagePath, const char *windir, char *out,
                      size_t cap);

/* Whether the uninstall keeps an entry of the record (NTI_REC_*) on such
 * a system: the hosted drivers' keys, the configuration the boot stack
 * needs (ImagePath, HardwareIds and AddReg), and the machine-wide setting
 * values (NTI_REC_SET, task 19.4). 1 kept. */
int inst_nt_boot_keeps(int boot, int kind);

/* ---- where the package is ------------------------------------------------ */

/* The package's root from the program's own path: its folder must be
 * <root>\tools\rdcuinst (without case). 1 with the root (no trailing
 * backslash) in out, 0 otherwise. */
int inst_nt_pkg_root(const char *self, char *out, size_t cap);

/* The keyboard and mouse class drivers' ConnectMultiplePorts (design
 * record 0002, section 8.14; questions 1758 and 1759): NT 3.1 to 4.0's
 * kbdclass and mouclass read it from their Parameters key at their start,
 * and at 0, their default, give each port device a class device of its
 * own that the window system does not read (rdc-usb-function-drivers'
 * record 0032); WINUSB 1.4's NT driver set it to 1 where missing or not 1
 * (design record 0006, section 4). The keys, under HKLM. */
#define NTI_CMP_KBD     "SYSTEM\\CurrentControlSet\\Services\\Kbdclass\\Parameters"
#define NTI_CMP_MOU     "SYSTEM\\CurrentControlSet\\Services\\Mouclass\\Parameters"
#define NTI_CMP_VALUE   "ConnectMultiplePorts"
#define NTI_REG_DWORD   4UL
/* 1 when the install writes it to 1: state 1 the value read, with its
 * type and value; 0 not there; -1 not read (written, as rdcuusb wrote it
 * where it was not 1). */
int inst_nt_cmp_write(int state, unsigned long type, unsigned long value);

#endif
