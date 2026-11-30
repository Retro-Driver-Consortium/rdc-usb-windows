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
} WWDM_SEEN;

/* The verdict. */
#define WWDM_FOUND      0
#define WWDM_NO_KEY     1   /* no key: rdc-winwdm is not installed          */
#define WWDM_DISABLED   2   /* NT: Start is 4, or not a REG_DWORD, or none  */
#define WWDM_NO_PATH    3   /* Windows 95: no StaticVxD value               */
#define WWDM_BAD_PATH   4   /* a path in a form the check does not follow   */
#define WWDM_NO_FILE    5   /* the file the path names is not there         */
#define WWDM_NOT_READ   6   /* a read neither present nor absent            */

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

#endif
