/* rdcu_inst_vid.h - webcam policy (design records 0062 and 0002 section
 * 9.7). The engine reads the effective installed INF and driver image,
 * earlier staging on this system, and carriage of the package pair. */

#ifndef RDCU_INST_VID_H
#define RDCU_INST_VID_H

#include <stddef.h>

/* The image is built by rdc-usb-function-drivers (record 0044, step 5).
 * The INF is this repository's (src\wdm\class\rdcuvdu.inf). */
#define INST_VID_INF        "rdcuvdu.inf"
#define INST_VID_SYS        "rdcuvdu.sys"

/* The architecture the image serves (INST_ARCH_X86 of rdcu_inst_core.h).
 * There is no amd64 image: every x64 system has Windows' own driver (record
 * 0044, section 2). */
#define INST_VID_ARCH_X86   0

/* The way of this run. Each fact is 1 yes, 0 no, -1 could not be read. */
#define INST_VID_OUT        0   /* not for this system: nothing           */
#define INST_VID_STAGE      1   /* stage rdcuvdu.inf and rdcuvdu.sys      */
#define INST_VID_KEEP       2   /* a service is present, nothing staged:
                                   Windows' own driver serves the kind    */
#define INST_VID_REMOVE     3   /* a service is present, an earlier run
                                   staged it: remove it                   */
#define INST_VID_UNREAD     4   /* service (or stage record) unread:
                                   do nothing, and say so                 */

/* 1 when the driver is for this system (its family and version, x86):
 * 98 first edition and 98 SE (4.10), ME (4.90), 2000 (5.0) and XP (5.1),
 * none of them amd64. nt is INST_ENV.Nt, 1 for the NT family, 0 for 9x;
 * arch is INST_ENV.Arch. */
int inst_vid_for(int nt, unsigned long major, unsigned long minor, int arch);

/* Stage where the kind is unserved. Where a service is present, retire an
 * earlier stage. Preserve the stage if the service evidence is unreadable,
 * or when the stage record is unreadable and a service is present. */
int inst_vid_way(int nt, unsigned long major, unsigned long minor, int arch,
                 int served, int staged);

/* The pair in the package (design record 0062, section 9.1): the folder
 * USBDRV\video for the 98-me and nt-x86 families, made by the class
 * pin that builds the image; no other family carries it. */
#define INST_VID_DIR        "video"
#define INST_VID_FILES      2

/* The ids the INF's models bind (record 0044, section 2), ended by NULL:
 * on 2000 and XP the engine installs the staged copy on the devices
 * present by each of them. */
#define INST_VID_IDS        3
extern const char *const instVidIds[INST_VID_IDS + 1];

/* What the package holds of the pair, from each file's state (1 there, 0
 * absent, -1 not read): both; neither (a pin before the image, said in
 * the log only); or one without the other, or a state not read, which is
 * no pair to stage and is said. */
#define INST_VID_P_NONE     0
#define INST_VID_P_BOTH     1
#define INST_VID_P_BROKEN   (-1)
int inst_vid_carried(int inf, int sys);

/* 1 when name is one of the pair's two names, letters in either case. */
int inst_vid_file_is(const char *name);

#endif
