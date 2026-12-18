/* rdcu_inst_stk.h - the USB stacks already on the system, and their boxes
 * (design record 0002, section 8; roadmap task 11.28).
 *
 * Before anything is chosen, Setup reads, for each USB host controller of
 * the machine, whether a driver serves it and whose (the rule of
 * docs\testing\usb-stack-detection-facts.md, "The rule, per family"), and
 * from that the first state of one box per controller type (maintainers:
 * "Ticked only where no stack serves it"; "Yes, same rule for xHCI";
 * "Type box, unserved only").
 *
 * This file and rdcu_inst_stk.c are this project's own, outside the
 * arrival plan. Pure C, no Windows header: the engine reads the devices
 * and fills STK_FACTS; tests\host\test_stk.c fills them from tables. The
 * EHCI rule's INF reading uses rdcu_inst_core.c's INF reader. */

#ifndef RDCU_INST_STK_H
#define RDCU_INST_STK_H

#include <stddef.h>

/* The controller types, in the page's order. */
#define STK_T_NONE  (-1)
#define STK_T_UHCI  0
#define STK_T_OHCI  1
#define STK_T_EHCI  2
#define STK_T_XHCI  3
#define STK_TYPES   4

/* A controller's type by an exact PCI\CC_0C0300, _0C0310, _0C0320 or
 * _0C0330 item of its hardware or compatible ids (each a list of items
 * ended by '\0', bytes long; PCI\CC_0C03 alone is no type). As read, the
 * item is among the compatible ids on every system. */
int inst_stk_type(const char *hw, size_t hwBytes, const char *compat,
                  size_t compatBytes);
const char *inst_stk_type_name(int type);       /* "UHCI" ...           */

/* One controller's answer. */
#define STK_S_ABSENT    0   /* not present: its keys say nothing        */
#define STK_S_SERVED    1
#define STK_S_FAILED    2   /* bound, not working                       */
#define STK_S_DISABLED  3   /* disabled by the user (problem 22), with
                               a driver or with none: left alone
                               (roadmap question 69)                    */
#define STK_S_UNSERVED  4   /* nothing serves it                        */
#define STK_S_UNREAD    5

/* Whose driver. */
#define STK_O_NONE      0
#define STK_O_OURS      1   /* this project's: an update                */
#define STK_O_WINDOWS   2   /* Windows' own                             */
#define STK_O_NUSB      3   /* NUSB's, on 98 SE                         */
#define STK_O_OTHER     4   /* another's, named by its service or file  */

#define STK_PROB_DISABLED   22UL
#define STK_DN_STARTED      0x00000008UL

/* What was read of one controller. */
typedef struct STK_FACTS {
    int Type;               /* STK_T_*                                  */
    int Present;            /* located as present by the configuration
                               manager                                  */
    int StatusRead;         /* its status and problem were read         */
    unsigned long Status;
    unsigned long Problem;
    int HasDriver;          /* its Enum key names a driver key          */
    int KeyGone;            /* that driver key is not there             */
    const char *Service;    /* 2000 to 10: its Service value; 98 SE and
                               ME: the driver key's NTMPDriver without
                               its extension; "" none                   */
    const char *Provider;   /* the bound driver, NULL or "" if unknown */
    const char *Inf;
    int FileState;          /* 98 SE and ME: the NTMPDriver file in
                               SYSTEM32\DRIVERS: 1 there, 0 not, -1 not
                               read. Not used on 2000 to 10             */
} STK_FACTS;

/* The system the controllers are on. */
typedef struct STK_ENV {
    int Nt;                 /* 1: 2000 to 10; 0: 98 SE and ME           */
    int Win2000;            /* 1: Windows 2000                          */
    int OwnXhci;            /* 1: native USBXHCI or known Microsoft backport */
    int XhciBackport;       /* OwnXhci came from a Windows 7 backport   */
    int Is98se;
    /* 98 SE: the classifier's reading (rdcu_inst_nusb.h), so that the two
     * never disagree: whose bytes UHCD.SYS, OPENHCI.SYS and USBEHCI.SYS
     * are (NUSB_FO_*), and whether NUSB reads as supported and coherent. */
    int UhcdOwner;
    int OpenhciOwner;
    int UsbehciOwner;
    int NusbCoherent;
    int NusbLeft;           /* 98 SE: the classifier reads what NUSB's own
                               uninstall leaves (NUSB_LEFT, roadmap
                               question 68): an EHCI controller still set
                               to USBEHCI.SYS, which is not there, is
                               NUSB's and not working, never served     */
} STK_ENV;

#define STK_NAME_CHARS  24

typedef struct STK_CTRL {
    int Type;
    int State;              /* STK_S_*                                  */
    int Owner;              /* STK_O_*                                  */
    unsigned long Problem;
    int FileGone;           /* 98 SE, ME: started with its file gone    */
    char Driver[STK_NAME_CHARS];    /* the service or file, for the texts */
    char Provider[64];
    char Inf[64];
    int Backport;
} STK_CTRL;

void inst_stk_classify(const STK_FACTS *f, const STK_ENV *env, STK_CTRL *c);

/* Roadmap question 69 (a controller the user disabled is left alone, its
 * box unticked): 1 when a controller of the type with this problem code
 * and this driver ("" none) is one the user disabled in Device Manager
 * and Setup leaves as it is: nothing is installed on it, by the type's
 * box, by a switch or by the takeover. This project's own driver on a
 * disabled controller is still updated with the package (the controller
 * stays disabled). */
int inst_stk_disabled_left(int type, unsigned long problem,
                           const char *service);
/* The plan's row and the step's line for such a controller. */
#define STK_DISABLED_ROW    "Skip (disabled in Device Manager)"
#define STK_DISABLED_STEP   "Disabled in Device Manager; Setup leaves it."

/* Roadmap question 73 (entries with no device present are skipped): 1
 * when a controller's entry counts as work of the run. An entry of the
 * registry with no device node (98 SE and ME: what an earlier controller
 * at another address leaves) reads "not present": it is reported in the
 * log and is no device to install, so it gets no row, no step and no part
 * in the exit code. */
int inst_stk_entry_counts(int hasNode);

/* The Windows disk behind a controller whose driver a tick replaces (a
 * code review found it; design record 0002, sections 8.4 and 8.7). On 8,
 * 8.1 and 10 the ticked box installs over Windows' own USBXHCI, which the
 * arrived code kept out of the takeover and so out of its refusal where
 * the disk Windows starts from is below the controller. 1 when such a
 * controller is left as it is: tickTakesAll (8, 8.1 and 10), its service
 * Windows' own xHCI driver, and bootPath > 0 (inst_boot_path_has: the
 * disk is below it). Where that cannot be read (bootPath < 0) it is
 * installed over, with the warning the box gives on those systems, as the
 * takeover replaces with its warning (owner's rule of the arrived code). */
int inst_stk_inbox_boot_left(int tickTakesAll, const char *service,
                             int bootPath);

/* A controller the takeover replaced, read at the uninstall's give-back or
 * after a replacement that did not start (design record 0002, section
 * 8.10; a code review found the arrived give-back called any driver not
 * this package's given back and dropped the record whatever it read).
 * settled: Windows' installs settled; present: the device found; recorded:
 * the service the record holds; service: the Service value now ("" none,
 * NULL unread); problem: its problem code, problemRead 0 when the status
 * was not read. */
#define STK_BACK_OK     0   /* on the recorded service, problem 0: given
                             * back, its record value goes               */
#define STK_BACK_WAIT   1   /* not found, unread or still being set up:
                             * the record kept, the run not failed       */
#define STK_BACK_WRONG  2   /* settled on another driver, none, or not
                             * working: its recorded driver is put back;
                             * still so after that, the run fails and the
                             * record is kept                            */
int inst_stk_back(int settled, int present, const char *recorded,
                  const char *service, unsigned long problem,
                  int problemRead);
/* The same, with whether the recorded driver had the controller started
 * before the takeover (the record's fourth field; design record 0002,
 * sections 8.4 and 8.10): 1 started, 0 not, -1 unknown (a record of the
 * three-field form). A controller that was not started before counts as
 * given back once it is on its recorded service again, settled, whatever
 * its problem code (its state before); started or unknown, it must work
 * (problem 0). inst_stk_back is this with -1. */
int inst_stk_back_was(int settled, int present, const char *recorded,
                      const char *service, unsigned long problem,
                      int problemRead, int wasStarted);

/* The takeover's record value (design record 0002, section 8.10): the
 * arrived form is "<state>;<service>;<InfPath>"; new values carry a fourth
 * field, "1" where the controller was started on its old driver when it
 * was taken and "0" where it was not. inst_stk_rec_split copies the first
 * three fields of data into three (for the arrived parser) and sets
 * *started to 1, 0, or -1 for the three-field form or a fourth field it
 * does not know; 0 when three is too small. inst_stk_rec_add appends the
 * field to a three-field value (started 1 or 0; nothing for -1); 0 when it
 * does not fit. */
int inst_stk_rec_split(const char *data, char *three, size_t cap,
                       int *started);
int inst_stk_rec_add(char *data, size_t cap, int started);

/* Design record 0002, section 8.12 (question 1714): 1 when a controller the
 * xHCI box takes outside the takeover gets a restoration record before
 * the call, in the takeover's record and form, so that the uninstall puts
 * its driver back from it: on 8, 8.1 and 10 (tickTakesAll) a controller
 * Windows' own USBXHCI runs that the plan installs over (not left for the
 * Windows disk below it, bootLeft, nor disabled and left, disabledLeft).
 * A controller with no driver gets none: its give-back is its removal
 * (question 1468). */
int inst_stk_rec_inbox(int tickTakesAll, const char *service, int bootLeft,
                       int disabledLeft);

/* The takeover's record at the uninstall (design record 0002, section
 * 8.10, items 3 and 6). inst_stk_rec_whole: 1 when every value of the
 * record was read, the enumeration having ended on its own (ended 1, not
 * at the table's limit or an error) with no value passed over (skipped);
 * only then can the run call every recorded controller given back.
 * inst_stk_rec_goes: 1 when the record's key may be deleted, its reading
 * answered (queried 1) with no value and no subkey left in it. */
int inst_stk_rec_whole(int ended, unsigned long skipped);
int inst_stk_rec_goes(int queried, unsigned long values,
                      unsigned long subkeys);

/* The line for STK_BACK_WRONG after the recorded driver was put back or
 * could not be (with its newline): name the controller's name. */
void inst_stk_back_text(const char *name, const char *recorded,
                        const char *service, unsigned long problem,
                        char *out, size_t cap);

/* A type's box. */
#define STK_B_NONE      0   /* no controller of the type: no box        */
#define STK_B_FREE      1   /* nothing serves any of them               */
#define STK_B_OURS      2   /* this project's driver runs them          */
#define STK_B_WINDOWS   3   /* Windows' own runs them                   */
#define STK_B_NUSB      4   /* NUSB's runs them                         */
#define STK_B_OTHER     5   /* another's, named                         */
#define STK_B_FAILED    6   /* a driver is installed and not working    */
#define STK_B_DISABLED  7   /* disabled by the user                     */
#define STK_B_UNREAD    8   /* could not be read                        */
#define STK_B_MIXED     9   /* some free or ours, some run by others    */
#define STK_B_OTHERS    10  /* none free, run by more than one kind     */

typedef struct STK_BOX {
    int Type;
    int State;              /* STK_B_*                                  */
    int Ticked;             /* the rule's first state                   */
    int Count;              /* present controllers of the type          */
    int Free;               /* nothing serves them                      */
    int Ours;
    int Windows;
    int Nusb;
    int Other;
    int Failed;
    int Disabled;
    int Unread;
    unsigned long Problem;          /* of the first failed one          */
    char Driver[STK_NAME_CHARS];    /* the other driver's name, or the
                                       failed one's                     */
    int Backport;
    char Provider[64];
    char Inf[64];
} STK_BOX;

/* The box of one type over n controllers (those of other types and those
 * not present are passed over). */
void inst_stk_box(const STK_CTRL *c, int n, int type, STK_BOX *b);

/* Whether a tick leaves the controllers on their current drivers. */
int inst_stk_keeps(const STK_BOX *b);
const char *inst_stk_found_none_text(int keeps);
const char *inst_stk_found_none_plan(int keeps);

/* Windows NT 3.1 to 4.0 (design record 0002, section 8.8; roadmap question
 * 71). Nothing of the system's lists a USB controller or says who holds
 * one, and the system has no USB driver of its own. So a box there starts
 * ticked unless a known third-party USB stack is installed, and then that
 * stack's own report is used. There is no installer for these systems
 * yet: this is the rule for it, with its host tests. */
#define STK_NTO_NONE    0   /* no known third-party stack is installed  */
#define STK_NTO_REPORTS 1   /* one is, and its report was read          */
#define STK_NTO_SILENT  2   /* one is, and it gave no report            */
/* The known third-party stack a service name is, as said in a label
 * ("USBNT"), or NULL: WINUSB 1.4's service is usbnt. This project's own
 * drivers for these systems are not a third party's. */
const char *inst_stk_ntold_known(const char *service);
/* A type's box on NT 3.1 to 4.0. stack: STK_NTO_*; name: the stack, for
 * the label; held: the controllers of the type its report lists (used
 * with STK_NTO_REPORTS alone); ours: this project's driver is installed
 * (an update). The box: STK_B_OURS ticked where ours; STK_B_FREE ticked
 * with no stack, or with a report that lists none of the type; STK_B_OTHER
 * unticked, the stack named, where the report lists one; STK_B_UNREAD
 * unticked where a stack is installed and does not report. Count is the
 * report's count and 0 where nothing can list the controllers. */
void inst_stk_box_ntold(int type, int stack, const char *name, int held,
                        int ours, STK_BOX *b);

/* Question 1435 (design record 0061, section 4.3): on NT 3.1 to 4.0 and
 * Windows 95 the UHCI, OHCI and EHCI boxes act as one, one image
 * (rdcuehci.sys) serving the three types with one core instance, so a type
 * left unticked beside a ticked one would leave its controllers' ports
 * with no driver. first[t], tick[t] and untick[t] are the three types'
 * (STK_T_UHCI, STK_T_OHCI, STK_T_EHCI) first states (each box's Ticked)
 * and switches. Returns 1 with *ticked the shared state: a tick of any of
 * the three ticks all three, an untick of any unticks all three, and with
 * no switch ticked only where all three first states are ticked; 0 with
 * why set where a tick and an untick are given together (the three act as
 * one, so they contradict). The xHCI box takes no part. */
int inst_stk_boxes_one(const int first[3], const int tick[3],
                       const int untick[3], int *ticked, char *why,
                       size_t cap);
/* The note under the list: the three act as one. */
void inst_stk_boxes_one_note(char *out, size_t cap);

/* What the package carries for a type (carried): no driver of this
 * project's for it on this Windows; a driver Setup installs; or a driver
 * the package's folder holds that this Setup does not install, as
 * rdcuehci.sys on 98 SE, ME, 2000 and XP (design record 0002, section
 * 8.12; question 1713). */
#define STK_CARRY_NONE      0
#define STK_CARRY_SETUP     1
#define STK_CARRY_PACKAGE   2

/* RDCU_EHCI_OFFER, the one switch of the EHCI box, is in rdcu_inst_core.h
 * (the uninstall's lists of rdcu_inst_core.c read it too). */

/* What the package's folder holds of the EHCI driver (both files, 1) gives
 * as STK_CARRY_*, by RDCU_EHCI_OFFER (offer). */
int inst_stk_ehci_carry(int both, int offer);

/* Design record 0002, section 8.13 (question 1718): 1 when the EHCI box,
 * acting and ticked, installs this project's driver on the controller: an
 * EHCI controller present with no driver (not one the user disabled,
 * question 69), or with this project's driver (an update, disabled or
 * not). */
int inst_stk_ehci_takes(const STK_CTRL *c);

/* Whether the EHCI part is in this run: the box acts (acts 1), the rule
 * offers it (offered), and it is ticked. In the window (window 1 ticked,
 * 0 unticked) the box's state decides, the box starting from the
 * switches; on the console (window -1) its first state, ticked, or /ehci
 * (tick) puts it in and /noehci (untick) leaves it out. */
int inst_stk_ehci_in(int acts, int offered, int tick, int untick, int window);

/* The controller read again just before its install (design record 0002,
 * section 8.13): 1 when it is still one the part takes: present, and with
 * no driver (hasDriver 0) and not disabled (problem 22), or with this
 * project's (service rdcuehci, whatever its state); 0 otherwise, left as
 * it now is. */
int inst_stk_ehci_still(int present, int hasDriver, const char *service,
                        unsigned long problem);

/* 1 when the type's box can act: the package carries this project's
 * driver for the type and Setup installs it (STK_CARRY_SETUP), and, for
 * EHCI, no companion controller is run by Windows' own UHCI or OHCI
 * driver (maintainers: "Not until it is read"): then the box only reports
 * (STK_ACTS_COMPANIONS). beside (1 where RDCU_EHCI_OFFER is 2, question
 * 36's lift): the companions' reason is not returned, so an EHCI carried
 * as STK_CARRY_SETUP acts beside Windows' own companions too.
 * STK_CARRY_PACKAGE: the box only reports (STK_ACTS_PACKAGE), the
 * companions' reason first. 0: no driver. */
#define STK_ACTS_COMPANIONS (-1)
#define STK_ACTS_PACKAGE    (-2)
int inst_stk_acts(int type, int carried, const STK_BOX *uhci,
                  const STK_BOX *ohci, int beside);

/* A box's switches: /uhci and /nouhci, /ohci, /ehci, /xhci. */
#define STK_SW_NONE     0
#define STK_SW_TICK     1
#define STK_SW_UNTICK   2
/* The refusal of a switch before any change, or NULL: both switches of a
 * box given, a tick where the package has no driver for the type or the
 * box only reports, a tick where the detection could not be read. */
const char *inst_stk_switch(int type, int tick, int untick, int acts,
                            const STK_BOX *b);

/* The xHCI box's first state. arrived: what the arrived engine decided
 * (the USB drivers in the run). tickTakesAll: a tick installs on every
 * xHCI controller, those another driver runs included (8, 8.1 and 10 as
 * arrived; record 0002, Q19 and roadmap question 76): there the box
 * starts unticked while another driver runs, or does not run, any xHCI
 * controller, whatever arrived says. sw: STK_SW_*. */
int inst_stk_first(const STK_BOX *b, int arrived, int tickTakesAll, int sw);

/* ---- EHCI: where rdcuehci.sys is offered (design record 0015, sections
 * 2.2 and 2.3; roadmap task 24.3) -------------------------------------------
 *
 * (maintainers: "On 2K and XP, RTM an service pack levels may not have
 * ehci, installer will only offer to place them if system does not have
 * it"): the EHCI box is offered, ticked, only where the system has no EHCI
 * driver of its own and no third party's; where one is found, bound or
 * not, or where that cannot be read, no box is offered and the line says
 * what was found. */

/* The system families of record 0015, section 2.1. */
#define STK_EF_OTHER    0   /* Vista to 10, XP x64, 64-bit Windows: no line */
#define STK_EF_98       1   /* 98 first edition: offered as 98 SE (0226)    */
#define STK_EF_98SE     2
#define STK_EF_ME       3
#define STK_EF_2000     4
#define STK_EF_XP       5   /* 32-bit XP                                    */
/* nt: the NT platform; build: the build number's low word; x86: the
 * program and the system are 32-bit x86. */
int inst_stk_ehci_family(int nt, unsigned long major, unsigned long minor,
                         unsigned long build, int x86);

/* The service pack level from which a family carries Windows' own EHCI
 * driver (record 0015, section 2.2: 2000 SP4, XP SP1), or -1 for a family
 * that never does. */
int inst_stk_ehci_level(int family);

/* What was read of the system beside the controllers' bindings (section
 * 2.2, item 2). Each reading: 1 found, 0 read and not found, -1 could not
 * be read; CacheFile also STK_R_SKIPPED. */
#define STK_R_SKIPPED   (-2)    /* not read: not 2000 or XP, or an earlier
                                   reading found Windows' own driver     */
typedef struct STK_EHCI_SYS {
    int Family;             /* STK_EF_*                                 */
    int LevelRead;          /* 2000, XP: the service pack level was read
                               (GetVersionEx with OSVERSIONINFOEX)      */
    int Level;              /* its wServicePackMajor                    */
    int DiskFile;           /* 2000, XP: usbehci.sys in
                               %windir%\system32\drivers                */
    int SysInf;             /* 2000, XP: an INF of %windir%\inf whose
                               models name PCI\CC_0C0320 with the
                               service usbehci                          */
    char SysInfName[STK_NAME_CHARS];    /* that INF's file name, for
                                           question 171's hand-back       */
    int CacheFile;          /* 2000, XP: usbehci.sys in a cabinet of the
                               driver cache (DriverCachePath's i386
                               folder: DRIVER.CAB and every SP<n>.CAB),
                               read where usbehci.sys and the system
                               INF were not found (roadmap question
                               220); -1 is "could not be read"          */
    int OtherInf;           /* another's INF naming PCI\CC_0C0320 or one
                               of the controllers' ids with a driver,
                               this project's rdcuehci.inf apart        */
    char OtherName[STK_NAME_CHARS];     /* that INF's file name         */
    int NusbUsb2;           /* 98 SE: the classifier's state of NUSB's
                               USB 2.0 part (NUSB_PS_*)                 */
    int NusbLeft;           /* 98 SE: the classifier reads NUSB_LEFT    */
} STK_EHCI_SYS;

/* The answer. */
#define STK_E_NONE      0   /* no EHCI controller: no line              */
#define STK_E_NOLINE    1   /* not a system rdcuehci.sys serves: no line */
#define STK_E_LATER     2   /* no longer produced (98 first edition is
                               offered, design record 0226)             */
#define STK_E_FREE      3   /* offered, ticked                          */
#define STK_E_OURS      4   /* offered, ticked: this project's EHCI
                               driver runs one, an update               */
#define STK_E_WINDOWS   5   /* Windows' own: bound, on the disk, or in
                               the driver cache                         */
#define STK_E_NUSB      6   /* NUSB's USB 2.0 driver                    */
#define STK_E_OTHER     7   /* another's driver on a controller, named  */
#define STK_E_STAGED    8   /* another's INF names the controllers      */
#define STK_E_UNREAD    9   /* could not be read                        */
#define STK_E_LEVEL     10  /* the level says Windows' own should be
                               there and none was found: could not be
                               read                                     */
#define STK_E_DISABLED  11  /* every controller disabled by the user
                               with no driver (question 69): nothing to
                               place it on                              */

typedef struct STK_EHCI {
    int State;              /* STK_E_*                                  */
    int Offered;            /* the box is offered, ticked               */
    int Count;              /* present EHCI controllers                 */
    int Free;
    int Ours;
    int How;                /* STK_E_OTHER and STK_E_WINDOWS from a
                               binding: that controller's STK_S_*; 0
                               from the disk                            */
    unsigned long Problem;  /* with How STK_S_FAILED                    */
    char Driver[STK_NAME_CHARS];    /* the driver or INF named          */
} STK_EHCI;

/* The rule over the n classified controllers (others than EHCI and those
 * not present are passed over) and the system's reading. */
void inst_stk_ehci(const STK_CTRL *c, int n, const STK_EHCI_SYS *s,
                   STK_EHCI *r);

/* The installer's RdcUsbEhciSystemOwn value (record 0015, section 6.4,
   "Both families"; question 1778): 1 where the system INF names
   PCI\CC_0C0320 with the service usbehci (s->SysInf 1; 2000 and XP alone
   read it), else 0. The value written into the driver's service key. */
int inst_stk_ehci_own_value(const STK_EHCI_SYS *s);

/* The installer's RdcUsbEhciSystemOwn write (record 0015, section 6.4,
   "Both families"; question 1778): 1 when either step failed - the service
   key could not be opened (keyFailed) or the value could not be written
   (valueFailed) - so the run fails rather than leave the value absent or
   stale while the driver reads it. */
int inst_stk_ehci_own_failed(int keyFailed, int valueFailed);

/* Question 171's handback when its system INF could not be obtained (record
 * 0015, section 6.4): 1 when the handback acts in this run (acts 1) but the
 * INF's name was not read (infGot 0), so the run fails rather than skip the
 * planned handback and report success. */
int inst_stk_ehci_handback_inf_failed(int acts, int infGot);

/* /ehci's refusal before any change, or NULL (record 0015, section 2.3):
 * both switches; a tick where the box is not offered; a tick where the
 * package has no EHCI driver (acts 0) or the box only reports (acts -1,
 * question 36). The text may be in a buffer the next call reuses. A tick
 * where the line reads Windows' own with a controller this project's
 * (question 171's handback) is accepted: it keeps this project's driver
 * on them (question 1470). */
const char *inst_stk_ehci_switch(int tick, int untick, int acts,
                                 const STK_EHCI *r);

/* The EHCI line (within 70 characters; "" for STK_E_NONE and
 * STK_E_NOLINE; Windows' own with a controller this project's reads
 * question 171's "Windows' own EHCI driver is now installed") and the
 * log's line. */
void inst_stk_ehci_label(const STK_EHCI *r, char *out, size_t cap);
/* The line under it where the box is offered and only reports (acts
 * STK_ACTS_COMPANIONS or STK_ACTS_PACKAGE; within 76
 * characters), "" otherwise (design record 0002, section 8.12). */
void inst_stk_ehci_report(const STK_EHCI *r, int acts, char *out,
                          size_t cap);
void inst_stk_ehci_log(const STK_EHCI *r, const STK_EHCI_SYS *s, char *out,
                       size_t cap);

/* Another INF that an Include= line names, for the INF reading below:
 * name is the file name as the line gives it. Returns 1 with *text that
 * INF's text as inst_stk_inf_narrow leaves it (the loader keeps it until
 * the reading returns), 0 where there is no such INF, -1 where it could
 * not be read. */
typedef int (*STK_INF_LOAD)(void *ctx, const char *name, const char **text);

/* The INF reading of section 2.2, item 2, on one INF's text as
 * inst_stk_inf_narrow leaves it: whether a models section the system reads
 * names PCI\CC_0C0320 or one of ids (n of them) and what its install
 * section adds as a service (on NT: the install section the system takes,
 * .NTx86, .NT or none, and its .Services section's AddService lines, and
 * those of the sections its Needs= lines name, in this INF or in an INF
 * its Include= lines name, which load reads (NULL: none is read); on 98 SE
 * and ME no service is read). As Windows reads an INF: every section of a
 * name is read (a name given twice is one section), and a %token% of a
 * field is taken from [Strings]. STK_INF_DRIVER on 98 SE and ME for any
 * such model; on NT only where the model's install adds a service, its
 * name copied to svc ("usbehci" preferred where models differ);
 * STK_INF_UNREAD where none does and an included INF one of them needs
 * could not be read; STK_INF_NAMES where none adds one, a name-only INF
 * (roadmap question 221). *ours: the INF's [SourceDisksFiles] names
 * rdcuehci.sys, this project's rdcuehci.inf. */
struct _INST_ENV;
#define STK_INF_NONE    0
#define STK_INF_NAMES   1
#define STK_INF_DRIVER  2
#define STK_INF_UNREAD  3
int inst_stk_ehci_inf(const char *text, const struct _INST_ENV *env,
                      const char *const *ids, int n, STK_INF_LOAD load,
                      void *ctx, char *svc, size_t cap, int *ours);

/* 1 when the INF's models name PCI\CC_0C0320 (the generic EHCI class id,
 * matching every EHCI controller) with the service usbehci: the one system
 * INF the handback (question 171) reuses for each controller. An INF naming
 * a controller's own id alone serves that controller and no other, and a
 * generic model on another service would bind each controller to that
 * service, so neither is the handback's. */
int inst_stk_ehci_inf_generic(const char *text, const struct _INST_ENV *env,
                              STK_INF_LOAD load, void *ctx);

/* The service the install section inst adds on NT, as inst_stk_ehci_inf reads
 * a model's: the section the system takes (inst.NTx86, inst.NT, inst), its
 * .Services section's AddService lines and those its Needs= lines name (in
 * this INF or one its Include= lines name; load reads it, NULL none). svc ""
 * where none. 0, or -1 where an included INF could not be read or the reading
 * does not fit. */
int inst_stk_ehci_service(const char *text, const char *inst,
                          STK_INF_LOAD load, void *ctx, char *svc, size_t cap);

/* Question 171's handback (record 0015, section 6.4): the compatible-driver
 * list's entry whose service is usbehci, from the entries' services in the
 * list's order, so a higher-ranked controller-specific model on another
 * service is never taken for Windows' own EHCI driver. Its index, or -1 when
 * none is usbehci. */
int inst_stk_ehci_choose(const char *const *svc, int n);

/* The same reading for the ids alone, PCI\CC_0C0320 not among them: an
 * INF that binds a device kind (design record 0012, section 11.11). */
int inst_stk_inf_ids(const char *text, const struct _INST_ENV *env,
                     const char *const *ids, int n, STK_INF_LOAD load,
                     void *ctx, char *svc, size_t cap, int *ours);

/* 1 when a controller's hardware or compatible id is one an INF of
 * another's driver for that controller names: PCI\VEN_ with &DEV_, or a
 * vendor's PCI\VEN_v&CC_0C0320. PCI\CC_0C03 and PCI\VEN_v&CC_0C03, which
 * name the companions as well, are not. */
int inst_stk_ehci_id(const char *id);

/* in with its %tokens% taken from text's [Strings], as that reading takes a
 * field's. */
void inst_stk_inf_expand(const char *text, const char *in, char *out,
                         size_t cap);

/* An INF's bytes as the INF reader takes them: UTF-16LE text (FF FE first)
 * narrowed in place, each character above 7Fh read '?'; then its continued
 * lines joined (inst_stk_inf_join). The length after, with a '\0' at
 * buf[length]. cap is the buffer's size, at least n + 1. */
size_t inst_stk_inf_narrow(char *buf, size_t n, size_t cap);

/* An INF's continued lines joined in place: a line whose last character
 * other than a space or a tab, outside quotes and before a comment, is a
 * backslash goes on with the next line, as Windows reads it; the
 * backslash, the comment after it and the line's end become spaces. */
void inst_stk_inf_join(char *text);

/* ---- the driver cache (roadmap question 220) -------------------------------
 *
 * Read on 2000 and XP where usbehci.sys and the system INF were not found:
 * the cabinets of DriverCachePath's i386 folder, by their headers and file
 * lists alone (Microsoft's cabinet format specification, [MS-CAB], its
 * CFHEADER and CFFILE structures); nothing is expanded. */

/* The folder of the cabinets from DriverCachePath's value: %SystemRoot%
 * and %windir% (any case) replaced by windir, then "\i386". 1 done; 0
 * where the value holds another %token% or the path does not fit. */
int inst_stk_cache_dir(const char *value, const char *windir, char *out,
                       size_t cap);

/* 1 for a cabinet of the driver cache: DRIVER.CAB, or SP<n>.CAB with n one
 * or more digits (any case). */
int inst_stk_cache_cab(const char *name);

/* A cabinet's first bytes (CFHEADER, at least 36): 1 with the offset of
 * its first CFFILE entry and the number of entries; 0 for no cabinet. */
int inst_stk_cab_head(const unsigned char *b, size_t n, unsigned long *coff,
                      unsigned int *count);

/* The CFFILE entries from coff on, n bytes of them, count entries: 1 when
 * one is name (its last path part, any case), 0 when none of the count
 * is, -1 when the entries run past n or a name has no end. */
int inst_stk_cab_has(const unsigned char *b, size_t n, unsigned int count,
                     const char *name);

/* The cache's answer from each cabinet's (n of them; 1, 0, -1): 1 where
 * any holds the file, else -1 where any could not be read, else 0 (also
 * for no cabinet). */
int inst_stk_cache_answer(const int *each, int n);

/* The texts (design record 0002, section 11). */
/* The box's label: within 70 characters. "" for STK_B_NONE. */
void inst_stk_label(const STK_BOX *b, char *out, size_t cap);
/* The full label, wrapped to INST_WARN_COLUMNS without a final newline. */
void inst_stk_console_label(const STK_BOX *b, char *out, size_t cap);
/* The log's line for one controller (id its instance id) and for a type. */
void inst_stk_ctrl_line(const char *id, const STK_CTRL *c, char *out,
                        size_t cap);
void inst_stk_box_line(const STK_BOX *b, int acts, char *out, size_t cap);

/* ---- the give-back at an update (design record 0061, section 6 and
 * section 6.1; roadmap questions 1436 and 1467 to 1472) ---------------------
 *
 * At an update, a type's box unticked by the user over controllers this
 * project's driver serves gives each of them back by the uninstall's own
 * path for one instance (design record 0002, section 8.4, "The uninstall,
 * per instance"), and this project's part for that type goes with the last
 * of them. What is decided here is the rule, per controller and per type,
 * on 2000 to 10, 98 SE and ME; the engine's reads and actions behind it
 * are another step's. */

/* Question 1467: 1 when the user asked for a type's give-back: its untick
 * switch (sw STK_SW_UNTICK), or, with no switch, a box whose first state
 * was ticked (first 1) and which the user unticked in the window (final
 * 0). A box the rule leaves unticked asks nothing: this project's
 * controllers under it stay as they are, as before. */
int inst_stk_gb_asked(int first, int final, int sw);

/* What is done with one controller. */
#define STK_GB_NONE     0   /* not this project's, or not present: nothing   */
#define STK_GB_RECORD   1   /* the takeover's record holds the driver it had:
                               that driver put back by a selected-driver
                               install from the recorded INF, then read as
                               inst_stk_back_was reads it                  */
#define STK_GB_REMOVE   2   /* no record value, so no driver before: the
                               device removed once this project's part for
                               the type is out, so that Windows finds it
                               again with nothing of this project's to
                               choose (question 1468)                       */
#define STK_GB_WINDOWS  3   /* question 171: given to Windows' own EHCI
                               driver by a selected-driver install of
                               Windows' INF on the instance                */
#define STK_GB_STOP     4   /* cannot be told: the run refused before any
                               change (question 1469)                      */

/* One controller of a type whose give-back was asked (or, for EHCI, whose
 * handback is made). recorded: 1 a value of the takeover's record names
 * its instance; 0 none, the record read whole (inst_stk_rec_whole); -1
 * none, the record not read whole. handback: inst_stk_gb_handback. A
 * controller not present keeps its record value for a later run; one not
 * read may be this project's, so the type cannot be given back. */
int inst_stk_gb(const STK_CTRL *c, int recorded, int handback);

/* The give-back of one type over n controllers (those of other types are
 * passed over, their act STK_GB_NONE): rec[i] each one's recorded, act[i]
 * each one's STK_GB_*. asked: inst_stk_gb_asked; handback: for EHCI,
 * inst_stk_gb_handback, which gives back without being asked. Stop: a
 * controller is STK_GB_STOP, and then no act is made (each act set to
 * STK_GB_NONE but the stopping ones). PartGoes: this project's part for
 * the type goes in this run (its INF, its service and its image, as the
 * uninstall removes them): asked or handed back, not stopped, and at
 * least one controller given back. */
typedef struct STK_GB {
    int Record;
    int Remove;
    int Windows;
    int Stop;
    int PartGoes;
} STK_GB;
void inst_stk_gb_type(const STK_CTRL *c, const int *rec, int n, int type,
                      int asked, int handback, int *act, STK_GB *s);

/* Question 1470 (question 171 at an update; design record 0015, section
 * 6.4): 1 when the EHCI controllers this project's driver serves are given
 * to Windows' own EHCI driver in this run: the EHCI line reads Windows' own
 * (STK_E_WINDOWS) with at least one controller this project's, and the
 * user did not keep them (keep: /ehci, or the window's handback box
 * unticked). */
int inst_stk_gb_handback(const STK_EHCI *r, int keep);

/* Question 171's handback, gated by the offer's switch (design record 0002,
 * section 8.13): 1 when it acts in this run - the handback of
 * inst_stk_gb_handback, the EHCI box acts (offer 1 or 2), and the run
 * includes controller drivers (cmOnly 0). */
int inst_stk_ehci_handback_acts(const STK_EHCI *r, int keep, int offer,
                                int cmOnly);

/* The plan's row for a controller's act (within 60 characters),
 * or NULL for STK_GB_NONE. */
const char *inst_stk_gb_row(int act);

/* The refusal before any change for a type that cannot be given back (with its
 * newline). */
void inst_stk_gb_stop_text(int type, char *out, size_t cap);

#endif
