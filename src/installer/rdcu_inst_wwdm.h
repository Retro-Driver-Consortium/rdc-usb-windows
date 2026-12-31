/* rdcu_inst_wwdm.h - whether rdc-winwdm is installed, on the systems where
 * this project's drivers need it (design record 0054; roadmap task 25.7,
 * decided by question 497: "Detect, don't bundle (Recommended)").
 *
 * Windows 95 and Windows NT 3.1 to 4.0 load this project's WDM drivers
 * through rdc-winwdm, which the user installs first (roadmap questions 491
 * and 493); Windows 98 first edition does not need it (question 494, its
 * later answer), and Windows 98 SE and later have their own WDM. Nothing
 * of rdc-winwdm is bundled, copied in or tracked: the installer only looks
 * for it, by the keys rdc-winwdm's own documents give an installer for
 * that (rdc-winwdm's docs/using/wdmhost-keys.md, "Whether the host is
 * installed", for NT; its docs/using/vmm-libraries.md, the StaticVxD value
 * of Services\VxD\WDMKIT, for Windows 95).
 *
 * This file is this project's own, outside the arrival plan. Pure C, no
 * Windows header: the reads are rdcu_inst_wwdmw.c's, which hands their
 * results to inst_wwdm_judge; tests\host\test_wwdm.c runs the rules on
 * their own. */

#ifndef RDCU_INST_WWDM_H
#define RDCU_INST_WWDM_H

#include <stddef.h>

#define WWDM_PATH   300

/* The system, as inst_wwdm_kind reads it. */
#define WWDM_SYS_NONE   0   /* rdc-winwdm not needed: 98 and later, 2000 and later */
#define WWDM_SYS_95     1   /* Windows 95, every release (4.00)                   */
#define WWDM_SYS_NT3    2   /* Windows NT 3.1, 3.5 and 3.51                       */
#define WWDM_SYS_NT4    3   /* Windows NT 4.0                                     */

/* A read, as the guard's reads answer (rdcu_inst_x98w.c). */
#define WWDM_ABSENT     0   /* the key, value or file is not there            */
#define WWDM_PRESENT    1
#define WWDM_UNREAD     (-1) /* neither: the read failed some other way       */

/* The registry value types the rules look at (winnt.h's numbers). */
#define WWDM_REG_SZ         1UL
#define WWDM_REG_EXPAND_SZ  2UL
#define WWDM_REG_DWORD      4UL

/* What the system half read. Key: Services\WDMHOST on NT,
 * Services\VxD\WDMKIT on Windows 95. Start (NT only): the service's Start
 * value. Path: ImagePath on NT, StaticVxD on Windows 95, with its type.
 * File: the state of the file the path names, set by inst_wwdm_judge. */
typedef struct _WWDM_SEEN {
    int Key;
    int Start;
    unsigned long StartType;
    unsigned long StartValue;
    int Path;
    unsigned long PathType;
    char PathText[WWDM_PATH];
    int File;
    int Kit;    /* NT only: the kit's own %SystemRoot%\WINWDM\KIT.ID */
} WWDM_SEEN;

/* The verdict. */
#define WWDM_FOUND      0
#define WWDM_NO_KEY     1   /* no key: rdc-winwdm is not installed          */
#define WWDM_DISABLED   2   /* NT: Start is 4, or not a REG_DWORD, or none  */
#define WWDM_NO_PATH    3   /* Windows 95: no StaticVxD value               */
#define WWDM_BAD_PATH   4   /* a path in a form the check does not follow   */
#define WWDM_NO_FILE    5   /* the file the path names is not there         */
#define WWDM_NOT_READ   6   /* a read neither present nor absent            */
#define WWDM_NO_HOST    7   /* NT: the kit is there, its host service is not */

int inst_wwdm_kind(int nt, unsigned long major, unsigned long minor);

/* The registry key the system half opens for kind, under
 * HKEY_LOCAL_MACHINE; NULL for WWDM_SYS_NONE. */
const char *inst_wwdm_key(int kind);

/* The file the path value names, made a full path in out (cap bytes).
 * NT (ImagePath, REG_SZ or REG_EXPAND_SZ, as NT's loader takes it):
 * \SystemRoot\..., \??\X:\..., \DosDevices\X:\..., or a path with no
 * leading backslash, which the loader takes from the system root; no value
 * at all is the loader's default, System32\drivers\WDMHOST.SYS. Windows
 * 95 (StaticVxD, REG_SZ): a full path X:\... . Every form: printable
 * ASCII, no wild card, no empty part, no part ending in a period or a
 * space (the Win32 lookup would drop them), and the result shorter than
 * cap. SysRoot is the Windows folder (GetWindowsDirectory), with no
 * trailing backslash. Returns 1 made, 0 a form the check does not follow
 * (which says nothing of whether the system would load it). */
int inst_wwdm_file_path(int kind, const WWDM_SEEN *s, const char *SysRoot,
                        char *out, size_t cap);

/* The state of a file: WWDM_PRESENT, WWDM_ABSENT or WWDM_UNREAD (a folder
 * by that name is not read). The system half's is GetFileAttributes. */
typedef int (*WWDM_FILE_FN)(void *Ctx, const char *Path);

/* The verdict from what was read, the file's state asked of FileState
 * once its path is made (s->File is set then). Where (WCap bytes) is the
 * name the message gives: the key, the value (key\value), the service
 * (WDMHOST) or the file. SysRoot as inst_wwdm_file_path has it. */
int inst_wwdm_judge(int kind, WWDM_SEEN *s, const char *SysRoot,
                    WWDM_FILE_FN FileState, void *Ctx, char *Where,
                    size_t WCap);

/* The message for the user (design record 0054, section 5), into out (cap bytes): what was found or why
 * not, what to do, and that nothing has been changed. Where names the key
 * or the file of the verdict. */
void inst_wwdm_text(int kind, int verdict, const char *Where, char *out,
                    size_t cap);

/* One line for the log: "winwdm: ..." with the verdict's name. */
void inst_wwdm_log_line(int kind, int verdict, const char *Where, char *out,
                        size_t cap);

/* Windows 95 needs this rdc-winwdm version or later (design record 0054,
 * section 9): with an earlier one a start can stop where a USB serial
 * adapter is plugged in (docs/issues/0115). NT has no such rule. */
#define WWDM_95_MAJOR 1
#define WWDM_95_MINOR 7
#define WWDM_TEXT_OF(n) #n
#define WWDM_TEXT(n) WWDM_TEXT_OF(n)
#define WWDM_95_NEEDED WWDM_TEXT(WWDM_95_MAJOR) "." WWDM_TEXT(WWDM_95_MINOR)

/* rdc-winwdm's installed version: DisplayVersion of its uninstall key, which
 * its Setup writes on every install and update. */
#define WWDM_KIT_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\WdmKit"

/* 1 when text is <major>.<minor>, alone or followed by further
 * numeric parts, and at least major.minor; 0 for an older one and for any other
 * form. */
int inst_wwdm_version_from(const char *text, unsigned long major,
                           unsigned long minor);

/* The message for the user where rdc-winwdm is found on Windows 95 and its
 * version is not WWDM_95_NEEDED or later: the version found (text; "" or
 * another form says that it could not be read), the version needed, what to
 * do, and that nothing has been changed. */
void inst_wwdm_old_text(const char *text, char *out, size_t cap);

/* The system by release (design record 0227). inst_wwdm_kind says whether
 * rdc-winwdm is needed; this says which release of those systems it is,
 * from GetVersionEx's major, minor and build (the build's low word): 95 is
 * 4.00 with build 950 (first release and its service pack 1), or 1111 and
 * later (OSR2, OSR2.1 and OSR2.5, which report 1111 or more); NT 3.1 is
 * 3.10, NT 3.5 is 3.50, NT 3.51 is 3.51 and NT 4.0 is 4.00. NT 3.x with
 * another minor, and any other system, is WWDM_ID_NONE. The build is read
 * for Windows 95 alone. */
#define WWDM_ID_NONE     0
#define WWDM_ID_95_RTM   1   /* 4.00.950, 950A                        */
#define WWDM_ID_95_OSR2  2   /* 4.00.1111 and later: OSR2 and after   */
#define WWDM_ID_NT31     3
#define WWDM_ID_NT350    4
#define WWDM_ID_NT351    5
#define WWDM_ID_NT40     6
#define WWDM_ID_COUNT    7

int inst_wwdm_system(int nt, unsigned long major, unsigned long minor,
                     unsigned long build);

/* The release's name for a log or a message ("Windows 95 OSR2", ...);
 * "none" for WWDM_ID_NONE and anything out of range. */
const char *inst_wwdm_system_name(int id);

/* What the installer offers on a release: the package's pieces, as the
 * bits below. Each bit is an install the older systems' route already
 * makes (design records 0057, 0071, 0082 and 0097); the table is the one
 * place that says which releases get which. 0 for WWDM_ID_NONE. */
#define WWO_XHCI      0x0001UL /* rdcuxhcw.inf: USB 3 controllers                */
#define WWO_EHCI      0x0002UL /* rdcuehcw.inf: EHCI, and UHCI and OHCI          */
#define WWO_CM        0x0004UL /* rdcucmw.inf: Thunderbolt and USB4              */
#define WWO_USBD      0x0008UL /* rdcuusbd.sys as usbd.sys, where none is there  */
#define WWO_HID       0x0010UL /* rdcuhdu and hidclass.sys: keyboard, mouse      */
#define WWO_MSC       0x0020UL /* rdcumsc: USB disks (rdcumsio.pdr on 95)        */
#define WWO_SERIAL    0x0040UL /* rdcuser: USB serial adapters                   */
#define WWO_PRINTER   0x0080UL /* rdcuprn: the printer transport                 */
#define WWO_AUDIO     0x0100UL /* optional USB audio and MIDI                    */
#define WWO_SETUPDISK 0x0400UL /* the NT text-mode Setup driver disk             */
#define WWO_CONSOLE   0x0800UL /* the console and script installer               */
#define WWO_WINDOW    0x1000UL /* the Setup window serves here (shows the plan) */

/* What a release's install has as a known limit, as bits. */
#define WWL_DISK_LATE  0x0001UL /* a USB disk that starts after the system gets
                                 * a drive letter through the storage driver's
                                 * rescan or native class load; NT 3.1 and 3.5
                                 * take that from function-drivers record 0091,
                                 * in a class commit that carries it            */
#define WWL_NO_USB_OWN 0x0002UL /* the system has no USB support of its own    */

unsigned long inst_wwdm_offer(int id);
unsigned long inst_wwdm_limits(int id);

/* One log line, "winwdm: system <name>", into out (cap bytes). */
void inst_wwdm_system_line(int id, char *out, size_t cap);

#endif
