/* rdcu_inst_wpa.c - the WPA supplicant's one plan-and-summary line
 * (rdc-winwdm's design record 0036, section 3.13, its last bullet, and its
 * question 485; this repository's design record 0069). See rdcu_inst_wpa.h.
 */

#include "rdcu_inst_wpa.h"

/* The line's two halves (rdc-winwdm's
 * record 0036, section 3.13; entered in scripts/arrival-installer/
 * drafts.json). Each within 79 columns. */
#define INST_WPA_LABEL      "WPA supplicant (rdc-winwdm): "
#define INST_WPA_INSTALLED  INST_WPA_LABEL "installed"
#define INST_WPA_NOT        INST_WPA_LABEL "not installed; offered by " \
                                           "rdc-winwdm's setup"

int inst_wpa_sys(int nt, unsigned long major, unsigned long minor)
{
    if (!nt) {
        /* 95 (4.0), 98 and 98 SE (4.10), ME (4.90). */
        return (major == 4 &&
                (minor == 0 || minor == 10 || minor == 90))
               ? INST_WPA_SYS_9X : INST_WPA_SYS_NONE;
    }
    /* NT 3.1 to 4.0 (3.x, 4.0) and 2000 (5.0). XP (5.1) and later have a
     * supplicant of their own or none rdc-winwdm offers. */
    if (major < 5 || (major == 5 && minor == 0)) {
        return INST_WPA_SYS_NT;
    }
    return INST_WPA_SYS_NONE;
}

const char *inst_wpa_line(int sys, int installed)
{
    if (sys == INST_WPA_SYS_NONE) {
        return NULL;
    }
    return installed == 1 ? INST_WPA_INSTALLED : INST_WPA_NOT;
}
