/* rdcu_inst_w95.h - the install on Windows 95, its rules (design record
 * 0057, section 7 and step 5; roadmap tasks 19.2 and 25.7; questions 1192,
 * 1194 and 1327 to 1331).
 *
 * On Windows 95 this project's WDM drivers run under rdc-winwdm's
 * WINWDM.386, which takes a devnode whose software key names DevLoader
 * *WDMKIT (design record 0053, section 3). The installer, once design
 * record 0054's check has found rdc-winwdm, puts the older systems' INFs of
 * the package's 95\ folder (and USBDRV\<class>\95\) where Windows 95 looks for an INF, places
 * rdcuusbd.sys as usbd.sys where the system has none (design record 0024,
 * sections 8 and 9), and has the Win16 helper RDCUDI.EXE install each
 * ticked controller from those INFs through SETUPX.DLL, as on 98 SE
 * (question 1192); the uninstall removes each controller it installed
 * through the same helper and takes its files away again.
 *
 * Windows 95 has no SETUPAPI.DLL and no CFGMGR32.DLL (design record 0057,
 * section 7). The controllers are read from the registry the configuration
 * manager keeps: HKEY_DYN_DATA\Config Manager\Enum, one key per devnode
 * with its HardWareKey, Status and Problem, and HKLM\Enum\<HardWareKey>
 * with its ids and its Driver value (question 1328).
 *
 * This file and rdcu_inst_w95.c are this project's own, outside the
 * arrival plan. Pure C, no Windows header: the reads and the actions are
 * rdcu_inst_w95w.c's, which hands what it read to the rules here;
 * tests\host\test_w95.c runs the rules on their own. */

#ifndef RDCU_INST_W95_H
#define RDCU_INST_W95_H

#include <stddef.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_stk.h"

/* The package's folder for these systems and its files (design record
 * 0053, section 11; scripts\make-packages.ps1, 95\; the class files are in
 * USBDRV\<class>\95\, by instPkgFiles). */
#define W95_FOLDER      "95"
#define W95_INF_XHCI    "rdcuxhcw.inf"
#define W95_INF_EHCI    "rdcuehcw.inf"
#define W95_INF_CM      "rdcucmw.inf"
#define W95_T_CM        STK_TYPES
#define W95_INFS        3
#define W95_USBD_SRC    "rdcuusbd.sys"
#define W95_USBD_NAME   "usbd.sys"

/* The install's record, in the Windows folder (question 1330): its text at
 * most W95_REC_BYTES, the whole record with every field at its widest. */
#define W95_REC_NAME    "RDCUW95.REC"
#define W95_REC_BYTES   16384

/* The program's place in the package: <root>\tools\rdcuinst\<name>. 1
 * with the package root (no trailing backslash) in out; 0 where self is
 * not there. */
int inst_w95_root(const char *self, const char *name, char *out, size_t cap);

/* The INF that serves a controller type (STK_T_*): rdcuxhcw.inf for xHCI,
 * rdcuehcw.inf for EHCI, UHCI and OHCI (its models name all three class
 * codes); NULL for none. */
const char *inst_w95_inf(int type);

/* This project's own service for a type on these systems: the NTMPDriver
 * the type's INF writes, without its extension ("rdcuxhci", "rdcuehci", "rdcucm"). */
const char *inst_w95_ours(int type);

/* The switches the Windows 95 route takes (question 1331): /uninstall,
 * /list, /yes, /defaults, /force, /nopause, /log, /dir (read, not used:
 * the route reads 95\), the console's word, the four boxes'
 * switches (with /usb, which /xhci sets), and those of the class driver sets
 * (inst_set_switch). NULL when every switch given is
 * one of these, else the refusal's text. */
const char *inst_w95_switches(const INST_OPTS *o);

/* ---- question 1194: the OSR 2.1 USB supplement ----------------------------- */

#define W95_SUPP_NONE   0   /* NTKERN.VXD not in the VMM32 folder        */
#define W95_SUPP_FOUND  1   /* it is: the run stops before any change    */
#define W95_SUPP_UNREAD 2   /* could not be read: the run stops too      */

/* ntkern: the state of <windows>\SYSTEM\VMM32\NTKERN.VXD, 1 there, 0 not
 * there, -1 not read (a folder by that name included). */
int inst_w95_supp(int ntkern);
/* The user's text for a verdict, path the file looked for. */
void inst_w95_supp_text(int verdict, const char *path, char *out, size_t cap);

/* ---- the controllers --------------------------------------------------------- */

#define W95_DESC_CHARS  128
#define W95_MAX_CTLS    32
#define W95_IDS_BYTES   1024

/* One USB host controller as read. Id is the devnode's HardWareKey, the
 * key under HKLM\Enum. */
typedef struct W95_CTL {
    char Id[INST_ID_CHARS];
    char Desc[W95_DESC_CHARS];
    char DevLoader[STK_NAME_CHARS]; /* the driver key's DevLoader, ""
                                       none                             */
    char Service[STK_NAME_CHARS];   /* the driver key's NTMPDriver without
                                       its extension, else its DevLoader;
                                       "" none                          */
    STK_FACTS Facts;                /* Facts.Service is set to Service  */
    STK_CTRL Ctrl;                  /* inst_w95_classify's answer       */
    int Install;                    /* the plan: an install job runs    */
    char Ids[W95_IDS_BYTES];        /* its HardwareID then CompatibleIDs
                                       items, one multi-string          */
    size_t IdsBytes;
    int Model;                      /* inst_w95_model over its type's
                                       INF: 1 a model names one of Ids,
                                       2 the class route (design record
                                       0257), 0 none                    */
    int ClassOnly;                  /* its type read by pciread (question
                                       1333): its ids gave PCI\CC_0C03
                                       alone                            */
} W95_CTL;

/* The controller type from a devnode's ids: inst_stk_type over its
 * HardwareID and CompatibleIDs, each a list of items ended by '\0',
 * bytes long. */
int inst_w95_type(const char *hw, size_t hwBytes, const char *compat,
                  size_t compatBytes);

/* Question 1333: Windows 95's PCI enumerator gives a USB controller the
 * class id PCI\CC_0C03 alone, with no programming interface (the reading
 * of question 1328, testing/installer-win95-install.md). 1 when the ids
 * give no type (inst_w95_type) and one of them is PCI\CC_0C03 itself: the
 * type is then read from the controller's PCI configuration space by
 * RDCUDI.EXE's pciread job. */
int inst_w95_class_only(const char *hw, size_t hwBytes, const char *compat,
                        size_t compatBytes);

/* The type from pciread's double word at offset 08h (bits 15-8 the
 * programming interface, 23-16 the subclass, 31-24 the base class): for
 * base class 0Ch and subclass 03h, STK_T_UHCI, _OHCI, _EHCI or _XHCI for
 * the interface 00h, 10h, 20h or 30h and STK_T_NONE for any other (no
 * host controller this project serves); W95_PCI_NOT_USB where the class
 * is not 0C03h, which the ids said it is: the read is not taken and the
 * run stops before any change. */
#define W95_PCI_NOT_USB (-2)
int inst_w95_config_type(INST_U32 config);

/* Whether an INF of the package names one of a controller's ids for its
 * controller section (Xhci.Dev, Ehci.Dev): its [Manufacturer] lines' models
 * sections read, each line of the form "<description>=<section>,<id>[,
 * <id>...]" whose section is that one, each id compared without case with
 * the items of ids (a multi-string, bytes long). Windows 95's own install
 * (SETUPX, from this INF alone) matches the same ids. 1 a model names
 * one, 0 none, -1 the INF has no [Manufacturer] section or a models
 * section it names is not there. */
int inst_w95_inf_names(const char *inf, const char *section,
                       const char *ids, size_t idsBytes);

/* The controller section of the INF that serves a type: "Xhci.Dev",
 * "Ehci.Dev" or "Cm.Dev"; NULL for none. */
const char *inst_w95_inf_section(int type);

/* Design record 0257: the class-code id of a USB controller type, the
 * hardware id of its class-code model ("PCI\CC_0C0300", "PCI\CC_0C0310",
 * "PCI\CC_0C0320", "PCI\CC_0C0330"); NULL for any other type. */
const char *inst_w95_class_id(int type);

/* How a controller's INF installs it (W95_CTL.Model): 1 a model names one
 * of its ids for its type's section (inst_w95_inf_names), as Windows 95's
 * own matching takes it; else, for a controller whose type pciread gave
 * (classOnly), 2 where a model has its type's class-code id
 * (inst_w95_class_id) as its first id, its hardware id, for that section:
 * the class route, whose install
 * job names that id in its CLASSID line (design record 0257); else 0.
 * -1 the INF could not be read as one (inst_w95_inf_names). */
int inst_w95_model(const char *inf, int type, int classOnly,
                   const char *ids, size_t idsBytes);

/* inst_stk_classify on these systems (STK_ENV with Nt 0 and nothing of 98
 * SE's), with this project's own service for the type (inst_w95_ours,
 * rdcuehci serving UHCI and OHCI too) read as ours. */
void inst_w95_classify(W95_CTL *c);

/* The boxes and the plan. For each type with a present controller its box
 * (inst_stk_box) and its first state (inst_stk_first, no type taking all;
 * tick and untick the switches, STK_T_* indexed), the UHCI, OHCI and EHCI
 * boxes acting as one (question 1435, inst_stk_boxes_one: a type with no
 * controller present takes no part in the first state; a tick or an
 * untick of one is made on all three, and each of the three is held to
 * inst_stk_switch as ticked or unticked so); then each controller is
 * installed where its type's box is ticked, it is present and read, the
 * user has not disabled it (inst_stk_disabled_left), and its type's INF
 * names one of its ids (Model 1, question 1333) or its class-code id
 * after pciread typed it (Model 2, design record 0257). Returns the
 * number of installs; *refusal a switch's refusal (inst_stk_switch), or
 * NULL. */
int inst_w95_plan(W95_CTL *c, int n, const int tick[STK_TYPES],
                  const int untick[STK_TYPES], STK_BOX box[STK_TYPES],
                  int first[STK_TYPES], const char **refusal);

/* The INF slot: xHCI 0, EHCI/UHCI/OHCI 1, connection manager 2. */
int inst_w95_slot(int type);

/* A separate connection-manager box and its selected installs. The USB
 * boxes and switches are unchanged; include is the Thunderbolt choice. */
int inst_w95_cm_plan(W95_CTL *c, int n, int include, STK_BOX *box);

/* Defer an already served controller to the next boot (record 0057). */
int inst_w95_nocm(const W95_CTL *c);

/* Whether a controller's install job passes nocopy, decided as the jobs
 * run (inst_di_nocopy): only after a job of the same INF (xHCI's, or the
 * one of EHCI, UHCI and OHCI, or the connection manager) has installed, so that its files are in
 * place; done[W95_INFS] is set by inst_w95_done after each job's verdict. */
int inst_w95_nocopy(int type, const int done[W95_INFS]);
void inst_w95_done(int type, int installed, int done[W95_INFS]);

/* The plan's row for one controller (within 60 characters). */
const char *inst_w95_row(const W95_CTL *c, const int first[STK_TYPES]);

/* ---- the give-back at an update (design record 0061, section 6.1;
 * questions 1467, 1469 and 1471) ------------------------------------------- */

/* Which types' give-back the user asked for: a type's untick switch, the
 * UHCI, OHCI and EHCI ones as one (question 1435). The route has no window,
 * so a switch is the only way to ask (question 1467). */
void inst_w95_gb_asked(const int untick[STK_TYPES], int asked[STK_TYPES]);

#define W95_GB_NONE     0   /* not asked, not this project's, not present  */
#define W95_GB_REMOVE   1   /* this project's driver on it: the helper's
                               remove job on it, as the uninstall runs it
                               (inst_w95_un_takes read again first), its CTL
                               line then out of the record; Windows finds
                               it again at its next start                  */
#define W95_GB_STOP     2   /* not read: the run refused before any change */
int inst_w95_gb(const W95_CTL *c, const int asked[STK_TYPES]);

/* Whether the copies of an INF of the package (rdcuxhcw.inf for xHCI,
 * rdcuehcw.inf for the other three) and its image go in this run, as the
 * uninstall takes them away: no controller of n is W95_GB_STOP (act[i]
 * each one's inst_w95_gb), at least one of the INF's types is given back,
 * and no present controller of the INF's types stays on this project's
 * driver. type: any of the INF's types. */
int inst_w95_gb_inf_goes(const W95_CTL *c, int n, const int *act, int type);

/* A give-back an earlier run began and did not finish (the record's
 * Pending): 1 when that INF's copies and image may be taken away now, no
 * present controller of its types being this project's, being installed
 * in this run (Install, inst_w95_plan), or not read; 0 otherwise, the
 * pending mark then kept. */
int inst_w95_gb_inf_resume(const W95_CTL *c, int n, int type);

/* The plan's row for W95_GB_REMOVE (within 60 characters). */
#define W95_GB_ROW  "Give back (removed; Windows finds it again)"

/* ---- usbd.sys (design record 0024, sections 8 and 9) ------------------------- */

/* One place a usbd.sys may be: SYSTEM32\DRIVERS, then SYSTEM. */
typedef struct W95_USBD_SEEN {
    int State;              /* 1 there, 0 not there, -1 not read        */
    int Ours;               /* its version resource's company, internal
                               name and original name all this
                               project's; a file not read is not ours   */
    int VersionRead;
    INST_U32 Version[4];
} W95_USBD_SEEN;

#define W95_USBD_COPY       0   /* none: copied to SYSTEM32\DRIVERS      */
#define W95_USBD_REPLACE    1   /* ours, older: replaced where it is     */
#define W95_USBD_KEEP       2   /* ours, not older: left                 */
#define W95_USBD_OTHER      3   /* not ours, or not read: left, nothing
                                   copied                                */

/* The decision, made once before any change. seen[0] SYSTEM32\DRIVERS,
 * seen[1] SYSTEM; pkg the package's rdcuusbd.sys's version. *where: the
 * place (0 or 1) a REPLACE or OTHER names, 0 for COPY. */
int inst_w95_usbd(const W95_USBD_SEEN seen[2], const INST_U32 pkg[4],
                  int *where);

/* The uninstall's rule (design record 0024, section 9; question 687):
 * removed when the file is still the bytes the install recorded (recHash,
 * nowHash: 64 hex digits, any case; "" none) or, the record lost
 * (recorded 0), when its version resource is ours (nowOurs). 1 removed. */
int inst_w95_usbd_goes(int recorded, const char *recHash,
                       const char *nowHash, int nowOurs);

/* Whether a usbd.sys's version resource is this project's (design record
 * 0024, sections 8 and 9): its CompanyName "Retro Driver Consortium", its
 * InternalName "rdcuusbd" and its OriginalFilename "usbd.sys", all three,
 * compared without case. 1 ours. */
int inst_w95_usbd_names(const char *company, const char *internal,
                        const char *original);

/* A file name the uninstall may take away by its name alone where the
 * record is lost (question 1330): the package's INFs and images of these
 * systems, the controllers' rdcuxhcw.inf, rdcuehcw.inf, rdcuxhci.sys and
 * rdcuehci.sys, and the class drivers' of design record 0071, rdcuhdu.inf,
 * rdcuserw.inf, rdcuhdu.sys, hidclass.sys and rdcuser.sys, and the storage
 * front end's rdcumscw.inf, rdcumsiw.inf, rdcumsc.sys and rdcumsio.pdr;
 * names no medium read carries (docs\names-to-avoid.md). 1 one of them. */
int inst_w95_own_name(const char *name);

/* ---- the class drivers' carry (design record 0071) ----------------------------- */

#define W95_CLS_NONE    0   /* the INF and its image both not there: the
                               class build did not make it, nothing carried */
#define W95_CLS_CARRY   1   /* both there: the pair is carried              */
#define W95_CLS_PARTIAL (-1) /* one without the other, or one not read: a
                               package fault that stops the run             */

/* The verdict for one class driver's pair (design record 0071): its INF's
 * and its image's states, each 1 there, 0 not there, -1 not read. Both
 * there is carried; neither there is none (a class driver the class build
 * did not make is no fault); anything else is a partial package, which
 * stops the run before any change. */
int inst_w95_class_pair(int inf, int img);
int inst_w95_class_triplet(int inf, int img, int mon);
/* 1 where a device entry's Driver and Class values (each 1 read, 0 absent,
 * -1 unreadable) are those Windows leaves for a device without a driver. */
int inst_w95_refused(int driver, int hasClass, const char *cls);

int inst_w95_prn_owned(int key, int driver, int file, int owned, int intent);
/* A command for the warm registration. shortDll is the absolute short
 * path returned by Windows. 0 if it cannot be used as an unquoted token
 * or the command does not fit. */
int inst_w95_prn_cmd(char *out, size_t cap, const char *exe,
                     const char *shortDll);

/* hidclass.sys beside the HID minidriver (design record 0071): the
 * minidriver's class stand-in must be there where the minidriver's pair is
 * carried, or the minidriver would be installed with no class driver to
 * load it. pair: inst_w95_class_pair of rdcuhdu.inf and rdcuhdu.sys; extra:
 * hidclass.sys's state (1 there, 0 not there, -1 not read). 1 the package
 * is whole, 0 a fault. */
int inst_w95_hid_extra(int pair, int extra);

/* The storage set on Windows 95 (design record 0071): rdcumscw.inf and
 * rdcumsiw.inf, rdcumsc.sys and rdcumsio.pdr, all four there is carried
 * (W95_CLS_CARRY), all four not there is none (W95_CLS_NONE), anything else
 * is a partial package (W95_CLS_PARTIAL) that stops the run. Each state: 1
 * there, 0 not there, -1 not read. */
int inst_w95_msc_set(int wInf, int ioInf, int img, int pdr);

/* ---- the install's record (question 1330) ------------------------------------ */

#define W95_REC_MAX     W95_MAX_CTLS
/* The package files an install and its updates record by their SHA-256: the
 * fifteen files the Windows 95 route installs - the four controllers' INFs
 * and images, the HID minidriver's rdcuhdu.inf and rdcuhdu.sys with its
 * stand-in hidclass.sys, the serial front end's rdcuserw.inf and rdcuser.sys,
 * the storage front end's rdcumscw.inf, rdcumsiw.inf, rdcumsc.sys and
 * rdcumsio.pdr, and the networking pair rdcunetw.inf and rdcunet.sys -
 * several SUM lines per name allowed, an older generation's
 * kept until its file is replaced or removed (design record 0071, section 8).
 * W95_SUM_MAX holds the current package, one older generation of each file
 * and the copies a delete that failed can leave; sums_prune
 * (rdcu_inst_w95w.c) drops a hash once no installed file has those bytes,
 * at the end of a run and again before an update's files are added, and the
 * update deletes an older copy of an INF it still holds, so the record does
 * not grow with each update. */
#define W95_INF_MAX     16
#define W95_SUM_MAX     64
#define W95_SET_MAX     16

typedef struct W95_REC {
    int Whole;              /* its first line and its END line read      */
    int CtlCount;
    char CtlId[W95_REC_MAX][INST_ID_CHARS];
    int Printer;            /* durable monitor registration intent       */
    int InfCount;           /* the INFs this install put in place        */
    char InfPath[W95_INF_MAX][260];
    int SumCount;           /* the package files' SHA-256, several per
                               name, for the copies SETUPX makes of an INF
                               and the images the uninstall takes away    */
    char SumName[W95_SUM_MAX][16];
    char SumHash[W95_SUM_MAX][65];
    int NetSet;             /* Legacy NET line read for upgrade cleanup */
    int Net;
    int Usbd;               /* usbd.sys written by this install          */
    char UsbdPath[260];
    char HidPath[260];
    char HidHash[65];
    char HidNextPath[260];  /* the stand-in being published: saved before its
                               first file is written, so that a stopped run's
                               files are known (design record 0284)       */
    char HidNextHash[65];
    unsigned long UsbdSize;
    char UsbdHash[65];
    int Pending[2];         /* a give-back begun and not finished (design
                               record 0061, section 6.2): rdcuxhcw.inf's [0]
                               and rdcuehcw.inf's [1] copies and image still
                               to be taken away                          */
    int SetCount;           /* the machine-wide setting values this install
                               wrote (task 19.4, design record 0057, section
                               14), each a SET line                    */
    char SetName[W95_SET_MAX][INST_NAME_CHARS];
} W95_REC;

/* The record as text, CRLF: "RDCUW95 1", one line per item ("CTL <id>",
 * "INF <path>", "SUM <name> <hash>", "HID <hash> <path>", "HIDN <hash>
 * <path>", "USBD <size> <hash> <path>", and "PEND <inf>" for each Pending,
 * its INF's name), "END". 1 written; 0
 * where it does not fit cap. */
int inst_w95_rec_text(const W95_REC *r, char *out, size_t cap);
/* The record read back: 1 with r filled and Whole set; 0 for no record of
 * this form (r->Whole 0), a line of no kind above, a field that does not
 * fit, more items than the record holds, or no END line. */
int inst_w95_rec_parse(const char *text, W95_REC *r);
/* 1 when hash (64 hex digits, any case) is one of the record's SUM lines:
 * a file of those bytes is one of the package's INFs. */
int inst_w95_rec_ours(const W95_REC *r, const char *hash);
/* A controller added to the record (once); 0 when it is full. */
int inst_w95_rec_ctl(W95_REC *r, const char *id);
/* A controller given back (design record 0061, section 6.1): its CTL line
 * taken out of the record, the others kept in order. 1 taken out, 0 not
 * there. */
int inst_w95_rec_unctl(W95_REC *r, const char *id);
/* 1 when hash is the SUM line of one of the record's files named name (any
 * case): a file of those bytes is that package file of an install, so that
 * one INF's or image's copies can be taken away alone. */
int inst_w95_rec_ours_as(const W95_REC *r, const char *name,
                         const char *hash);
/* A package file's SHA-256 added to the record's SUM lines, several per
 * name: an older generation's hash is kept until its file is replaced or
 * removed, so the uninstall and the give-back still find the older copies
 * (inst_w95_rec_ours_as); inst_w95_rec_sum_prune drops them once no
 * installed file holds their bytes. A name and hash already recorded add
 * nothing, so an update retried with the same package does not grow the
 * record. 0 when the record is full or the field is not of its form. */
int inst_w95_rec_sum(W95_REC *r, const char *name, const char *hash);

/* The SUM lines named name (any case) pruned to exactly the hashes in keep
 * (keep[0..keepCount-1], each 64 hex digits): every other line of the name
 * goes. keepCount 0 (the file is gone) drops every one of the name. 1 the
 * record changed, 0 it did not. */
int inst_w95_rec_sum_prune(W95_REC *r, const char *name,
                           const char *const keep[], int keepCount);

/* The update's cleanup of one older copy of a package INF (design record
 * 0071, section 8): whether the copy whose bytes are hash, a recorded SUM
 * hash of name, is deleted. cur is the hash this run computed from the
 * package's file (the current package's bytes for name), ok 1 the name's
 * replacement copy was put in place and read back as those bytes. 1
 * delete: ok, and hash is a recorded hash of name that is not cur (an
 * older generation). 0 keep: the replacement failed (every older copy and
 * its hash stay, the installed INF being still the older bytes), hash is
 * cur (the new copy itself, kept under any name), or hash is no recorded
 * hash of name. */
int inst_w95_rec_sum_remove(const W95_REC *r, const char *name,
                            const char *cur, int ok, const char *hash);

/* The SUM lines named name held to the evidence the write side read of the
 * name's files (design record 0071, section 8): read the install place's
 * state (1 there and read, atPlace its hash; 0 not there; -1 there but not
 * read), and listed 1 every folder of copies was listed to its end and
 * every copy's bytes were read (an INF's copies in INF and INF\OTHER; a
 * name with no copies passes listed 1), with copy[0..copyCount-1] the
 * hashes of copies read. staged is the hash of SETUPX's same-stem .TMP
 * if read, NULL if absent or unreadable. It counts only if recorded for
 * this name. With read 0 or 1 and listed 1, hashes matching atPlace,
 * copy or staged stay. With read -1 or listed 0, all hashes for the
 * name stay so an incomplete read of installed files cannot drop their
 * ownership. 1 the record changed, 0 it did not. */
int inst_w95_rec_sum_keep(W95_REC *r, const char *name, int read,
                          const char *atPlace, int listed,
                          const char *const copy[], int copyCount,
                          const char *staged);

/* A machine-wide setting value this install wrote (task 19.4): its name
 * added to the record's SET lines, once; 0 when the record is full or the
 * name is not of its form. */
int inst_w95_rec_set(W95_REC *r, const char *name);

/* 1 when name is one of the record's SET lines (task 19.4). */
int inst_w95_rec_has_set(const W95_REC *r, const char *name);

/* A machine-wide setting value's SET line taken out of the record (task
 * 19.4): /defaults clears the recorded /set list. 1 taken out, 0 not
 * there. */
int inst_w95_rec_unset(W95_REC *r, const char *name);

/* /defaults (task 19.4): every recorded SET line walked, del(ctx, name)
 * deletes the value; where it succeeds the line is dropped, where it fails
 * the line stays for a later run. Returns 1 every one deleted (or none
 * recorded), 0 one or more stayed. */
int inst_w95_rec_defaults(W95_REC *r,
                          int (*del)(void *ctx, const char *name), void *ctx);

/* The uninstall's look at one recorded controller before its removal:
 * state 1 its Enum entry read, 0 none there, -1 not read; service its
 * driver key's NTMPDriver without the extension ("" none). */
#define W95_UN_REMOVE   0   /* this project's driver on it: removed      */
#define W95_UN_GONE     1   /* no entry: nothing to remove               */
#define W95_UN_OTHER    2   /* another driver on it now, or none: left   */
#define W95_UN_UNREAD   3   /* not read: left, the uninstall unfinished  */
int inst_w95_un_takes(int state, const char *service);

/* Whether the uninstall may take any file away once its controllers have
 * been gone through: only when no controller was left unread, no removal
 * ended in a failure (failed counts both) and no removal was cancelled or
 * kept the controller on its driver (steps), because a controller still
 * bound to a driver image must not lose that image. 1 the files may go. */
int inst_w95_un_files_go(int failed, int steps);

/* ---- question 1333: the helper's pciread job ----------------------------------- */

/* The job and its verdict "read", numbered beside the engine's INST_DI_*
 * jobs and INST_DI_V_* verdicts (13 is INST_DI_V_TIMEOUT), which the
 * engine's helper_job takes for this job alone (rdcu_inst_eng.c). */
#define W95_DI_PCIREAD  4
#define W95_DI_V_READ   14

/* The job file of RDCUDI.EXE's pciread (record 27 section 4.1's form, as
 * the engine writes the others): RDCUDI-JOB 1, JOB pciread, RESULT,
 * HWND, DEVICE, END, CRLF. The result path drive-rooted and 8.3 in every
 * part (inst_di_path), at most 255 characters; the id at most 200
 * characters with no space or control character; the handle 0 to 65535;
 * the whole at most INST_DI_JOB_BYTES. 1 with the text in out. */
int inst_w95_pci_jobfile(char *out, size_t cap, const char *result,
                         unsigned long hwnd, const char *devId);

/* Design record 0257: the install job of a controller on the class route,
 * the engine's install job (inst_di_jobfile_section, no SECTION line) with
 * the line "CLASSID <classId>" after its INF line, before FLAGS: RDCUDI.EXE
 * then takes, where the compatible list is empty, the node of the INF's
 * class list whose hardware id is classId. The id at most 63 characters
 * with no space or control character. 1 with the text in out. */
int inst_w95_class_jobfile(char *out, size_t cap, const char *result,
                           unsigned long hwnd, const char *devId,
                           const char *inf, const char *classId, int force,
                           int quiet, int nocopy);

/* Its result file read: the first line "RDCUDI <version>" equal to the
 * installer's, "JOB pciread <devId>", one RESULT line, and END with the
 * number of lines above it, nothing after. "read" is taken only with
 * exactly one line "CONFIG 00000008 <eight hex digits>" (*config the
 * double word); "not-present" and "failed" (r->Error and r->Number its
 * name and number, r->Detail what follows the word) only with none.
 * Returns W95_DI_V_READ, INST_DI_V_NOT_PRESENT, INST_DI_V_FAILED,
 * INST_DI_V_REFUSED (a RESULT refused, whatever the version line says, as
 * inst_di_parse takes it), or INST_DI_V_NONE; *config is 0 unless read. */
int inst_w95_pci_parse(const char *text, const char *version,
                       const char *devId, INST_DI_RESULT *r,
                       INST_U32 *config);

/* ---- the helper's verdicts ---------------------------------------------------- */

/* What a job's outcome (inst_di_outcome over its verdict, INST_DI_OUT_*)
 * adds to the counts the run's exit code is made from (inst_exit_code):
 * one of *failed, *restart or *steps, or nothing for INST_DI_OUT_OK.
 * INST_DI_OUT_REFUSED and INST_DI_OUT_ABSENT add failed: on these systems
 * no other route installs the controller, and a controller read as
 * present that the helper does not find is not installed. */
void inst_w95_count(int outcome, int *failed, int *restart, int *steps);

#endif
