/* rdcu_inst_wpa.h - the WPA supplicant's one plan-and-summary line
 * (rdc-winwdm's design record 0036, section 3.13, its last bullet, and its
 * question 485; this repository's design record 0069).
 *
 * rdc-usb-windows' installer carries nothing of rdc-winwdm (design record
 * 0054). It shows one line of its plan and summary saying whether the
 * supplicant is installed, read only from the supplicant's service or its
 * RunServices value, and installs nothing of it.
 *
 * What is decided here is pure C over two facts the caller already read:
 * which system this is (nt, major and minor) and whether the marker is
 * present (installed). The reads themselves are the engine's
 * (rdcu_inst_eng.c), so tests/host/test_wpa.c can drive every answer.
 * This file and rdcu_inst_wpa.c are this project's own, outside the
 * arrival plan. C89, no Windows header. */

#ifndef RDCU_INST_WPA_H
#define RDCU_INST_WPA_H

#include <stddef.h>

/* The supplicant's service (NT 3.1 to 4.0 and 2000) and its RunServices
 * value (Windows 95, 98 and ME), as rdc-winwdm's record 0036 installs
 * them. */
#define INST_WPA_SERVICE    "WKWPASVC"
#define INST_WPA_RUNSVC_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\RunServices"
#define INST_WPA_RUNSVC_VALUE   "WINWDM WPA"

/* Which marker proves the supplicant on a system. */
#define INST_WPA_SYS_NONE   0   /* not offered here: no line             */
#define INST_WPA_SYS_9X     1   /* 95, 98 and ME: the RunServices value  */
#define INST_WPA_SYS_NT     2   /* NT 3.1 to 4.0 and 2000: the service   */

/* The system this is for the supplicant's line, from the installer's own
 * reading of the system (nt 1 on the NT family; major and minor the
 * version, as 95 is 4.0, 98 and 98 SE 4.10, ME 4.90, NT 3.1 to 3.51 3.x,
 * NT 4.0 4.0, 2000 5.0). The four families rdc-winwdm's record 0036,
 * section 3.2 serves map to their two markers; everything later is NONE
 * (Windows XP has its own supplicant, its section 3.11, and later Windows
 * its own wireless settings). */
int inst_wpa_sys(int nt, unsigned long major, unsigned long minor);

/* The line for a system of inst_wpa_sys and the marker's answer
 * (1 present, 0 absent, -1 unreadable; absent and unreadable read alike,
 * as the line's purpose is the offer): within 79 columns, NULL where the
 * system is INST_WPA_SYS_NONE. */
const char *inst_wpa_line(int sys, int installed);

#endif /* RDCU_INST_WPA_H */
