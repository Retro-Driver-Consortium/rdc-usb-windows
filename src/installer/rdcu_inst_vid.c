/* rdcu_inst_vid.c - the webcam driver rdcuvdu and the plan of each run for
 * it. The rules alone; the reads are the engine's. See rdcu_inst_vid.h. */

#include <string.h>

#include "rdcu_inst_vid.h"

int inst_vid_for(int nt, unsigned long major, unsigned long minor, int arch)
{
    if (arch != INST_VID_ARCH_X86) {
        /* No amd64 image (record 0044, section 2). */
        return 0;
    }
    if (!nt) {
        /* 95 is 4.00 in every release; 98 is 4.10 and ME 4.90. */
        return major == 4UL && (minor == 10UL || minor == 90UL);
    }
    /* NT: 2000 (5.0) and XP (5.1); NT 3.x and 4.0 are 3.x and 4.0, XP x64
     * and Server 2003 are 5.2, Vista and later 6.0 and up. */
    return major == 5UL && minor <= 1UL;
}

int inst_vid_way(int nt, unsigned long major, unsigned long minor, int arch,
                 int served, int staged)
{
    if (!inst_vid_for(nt, major, minor, arch)) {
        return INST_VID_OUT;
    }
    if (served < 0) {
        /* When service evidence is unreadable, staging
         * could take cameras from Windows' own driver, and removing could
         * leave them driverless. Do neither, and say so. */
        return INST_VID_UNREAD;
    }
    if (served == 0) {
        /* The stage way applies when there is no effective service. */
        return INST_VID_STAGE;
    }
    /* An effective driver already serves the kind. */
    if (staged < 0) {
        return INST_VID_UNREAD;
    }
    return staged > 0 ? INST_VID_REMOVE : INST_VID_KEEP;
}

/* src\wdm\class\rdcuvdu.inf's [Models], in its order. */
const char *const instVidIds[INST_VID_IDS + 1] = {
    "USB\\Class_0E&SubClass_03&Prot_00",
    "USB\\Class_0E&SubClass_01&Prot_00",
    "USB\\Class_0E&SubClass_01&Prot_01",
    NULL
};

/* 1 when a and b are one name, letters in either case. */
static int same_name(const char *a, const char *b)
{
    char x;
    char y;

    do {
        x = *a++;
        y = *b++;
        if (x >= 'a' && x <= 'z') {
            x = (char)(x - 'a' + 'A');
        }
        if (y >= 'a' && y <= 'z') {
            y = (char)(y - 'a' + 'A');
        }
        if (x != y) {
            return 0;
        }
    } while (x != '\0');
    return 1;
}

int inst_vid_carried(int inf, int sys)
{
    if (inf == 1 && sys == 1) {
        return INST_VID_P_BOTH;
    }
    if (inf == 0 && sys == 0) {
        return INST_VID_P_NONE;
    }
    return INST_VID_P_BROKEN;
}

int inst_vid_file_is(const char *name)
{
    return same_name(name, INST_VID_INF) || same_name(name, INST_VID_SYS);
}
