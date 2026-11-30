/* rdcu_inst_bdk.h - the Windows disk's device path for the 98 SE and ME
 * boot converter (design record 0002, section 6.12, Q45).
 *
 * This reading takes the present device node whose Enum key's
 * CurrentDriveLetterAssignment holds the Windows folder's drive letter and
 * follows its parents up to the root. The disk is behind a controller
 * when that controller is on the chain.
 *
 * The pure half. The reading is behind BDK_IO: rdcu_inst_bdkw.c reads the
 * configuration manager's tree (CFGMGR32) and HKLM\Enum, tests\host\
 * test_bdk.c reads fixtures. Pure C, no Windows header. */

#ifndef RDCU_INST_BDK_H
#define RDCU_INST_BDK_H

#include <stddef.h>

#define BDK_ABSENT      0
#define BDK_PRESENT     1
#define BDK_UNREADABLE  (-1)

#define BDK_ID_CHARS    400
#define BDK_DEPTH       32      /* parents followed; more is unread      */
#define BDK_NODES_MAX   8192UL  /* device nodes read; more is unread     */

typedef struct BDK_IO {
    void *Ctx;
    /* The drive letter of the Windows folder ('C'), or 0 when the folder
     * is not on a lettered drive. */
    char Letter;
    /* The index-th present device node's instance id: BDK_PRESENT, then
     * BDK_ABSENT after the last, or BDK_UNREADABLE. */
    int (*Node)(void *ctx, unsigned long index, char *id, size_t cap);
    /* Its Enum key's CurrentDriveLetterAssignment, as text: BDK_PRESENT,
     * BDK_ABSENT (no such value) or BDK_UNREADABLE. */
    int (*Letters)(void *ctx, const char *id, char *buf, size_t cap);
    /* Its parent's instance id: BDK_PRESENT, BDK_ABSENT at the root, or
     * BDK_UNREADABLE. */
    int (*Parent)(void *ctx, const char *id, char *buf, size_t cap);
    /* 1 the node is started with no problem code; 0 not; BDK_UNREADABLE. */
    int (*Started)(void *ctx, const char *id);
    /* One line for the log (may be NULL). */
    void (*Log)(void *ctx, const char *line);
} BDK_IO;

/* The chain read once per run: the disk's node first, the tree's root
 * last. State 1 read, -1 not read (Why says what). */
typedef struct BDK_PATH {
    int State;
    unsigned Count;
    char Ids[BDK_DEPTH][BDK_ID_CHARS];
    char Why[160];
} BDK_PATH;

/* Reads the chain. Unread (State -1) when: the letter is not a drive's;
 * no present node holds the letter (a drive in MS-DOS compatibility mode,
 * served through the BIOS, has none, inferred: not read on a system); more
 * than one does; the node holding it is not started or has a problem code;
 * a read answers unreadable; the tree or the chain is longer than its
 * bound. */
void inst_bdk_read(const BDK_IO *io, BDK_PATH *p);

/* As inst_boot_path_has on NT: 1 when instanceId is on the chain (the
 * Windows disk is behind it, or is it), 0 when it is not, -1 when the chain
 * was not read. Ids compared without regard to case. */
int inst_bdk_has(const BDK_PATH *p, const char *instanceId);

#endif
