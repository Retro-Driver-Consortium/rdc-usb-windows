/* rdcu_inst_trkey.h - the USB Tree's per-user settings key: its name, its
 * move from the name an earlier build used, and its removal at the
 * uninstall (design record 0002, section 2: the names of the Tree's data
 * follow its file name RDCUTR32.EXE, the maintainers' decision; questions
 * 1146 to 1148).
 *
 * The Tree keeps the user's own choices in its windows (the view, the
 * splitter, the window's place, the start at login, the notices, the quick
 * save's key and sound) under HKCU\Software\RDC\RDCUTR32. An earlier build
 * kept them under HKCU\Software\RDC\RDCUTREE. At each start the Tree moves
 * what the old key holds into the new one, once: every value the new key
 * does not hold already is copied, a value the new key holds is kept as it
 * is (it is newer), and only when every value was read and written is the
 * old key deleted. Anything short of that leaves the old key for the next
 * start, so no choice is lost to a failure part-way. The uninstall deletes
 * both keys of the user who runs it.
 *
 * This file is the pure half: the names and the two steps over a table of
 * registry operations. Pure C, no Windows header; tests\host\test_trkey.c.
 * rdcu_inst_trkeyw.c gives the operations on HKEY_CURRENT_USER. Both are
 * this project's own, outside the arrival plan; the Tree and the installer
 * link both.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef RDCU_INST_TRKEY_H
#define RDCU_INST_TRKEY_H

#include <stddef.h>

/* The keys, under HKEY_CURRENT_USER. The last part is the Tree's file-name
 * stem, eight characters in both. */
#define INST_TREE_KEY           "Software\\RDC\\RDCUTR32"
#define INST_TREE_KEY_OLD       "Software\\RDC\\RDCUTREE"

#define INST_TREE_KEY_PREVIEW "(/list) (HKCU\\%s) would be removed.\n"

/* The 32-bit Tree's file name in an earlier build, before RDCUTR32.EXE:
 * the uninstall deletes a copy left under it (question 1146). */
#define INST_TREE_EXE_OLD       "RDCUTREE.EXE"

/* The bounds of one move: a value name's characters with its NUL, a
 * value's bytes, and the values read from the old key. The Tree's own
 * values are a few DWORDs and one 16-byte RECT; a value past a bound is
 * not moved, and the old key is then kept. */
#define INST_TRKEY_NAME_CHARS   256
#define INST_TRKEY_DATA_BYTES   2048UL
#define INST_TRKEY_VALUES_MAX   256UL

typedef struct _INST_TRKEY_IO {
    void *Ctx;
    /* The old key opened for reading: 1 open, 0 absent, -1 present but
     * not opened. */
    int (*OpenOld)(void *ctx);
    /* The old key's value number index (from 0): 1 read, with name
     * NUL-terminated within nameCap, *type, and *size bytes at data (at
     * most dataCap); 0 no more values; -1 not read (an error, or a name or
     * data larger than the buffers). */
    int (*EnumOld)(void *ctx, unsigned long index, char *name, size_t nameCap,
                   unsigned long *type, unsigned char *data,
                   unsigned long dataCap, unsigned long *size);
    /* The old key closed (only after OpenOld answered 1). */
    void (*CloseOld)(void *ctx);
    /* A value of the new key: 1 present, 0 absent (the key itself
     * included), -1 not known. */
    int (*HaveNew)(void *ctx, const char *name);
    /* A value written into the new key, the key made when absent: 1
     * written, 0 not. */
    int (*SetNew)(void *ctx, const char *name, unsigned long type,
                  const unsigned char *data, unsigned long size);
    /* A key present: 1 present, 0 absent, -1 not known. */
    int (*HaveKey)(void *ctx, const char *path);
    /* A key deleted: 1 deleted, 0 absent, -1 not deleted (*err, the
     * system's error, set). */
    int (*DeleteKey)(void *ctx, const char *path, unsigned long *err);
} INST_TRKEY_IO;

/* The move's outcome. */
#define INST_TRKEY_NONE         0   /* no old key: nothing to move        */
#define INST_TRKEY_MOVED        1   /* every value moved, old key deleted */
#define INST_TRKEY_KEPT         2   /* not every value moved, or the old
                                       key not deleted: kept for the next
                                       start                              */
#define INST_TRKEY_UNREAD       3   /* the old key could not be opened    */

typedef struct _INST_TRKEY_MOVE {
    unsigned long Copied;       /* values written into the new key        */
    unsigned long Newer;        /* values the new key held already (kept) */
    unsigned long Failed;       /* values not read or not written         */
} INST_TRKEY_MOVE;

/* The move, once (see above). counts may be NULL. Returns
 * INST_TRKEY_NONE, _MOVED, _KEPT or _UNREAD. */
int inst_trkey_move(const INST_TRKEY_IO *io, INST_TRKEY_MOVE *counts);

/* The uninstall's removal: the new key, then the old. */
#define INST_TRKEY_KEYS         2

typedef struct _INST_TRKEY_GONE {
    const char *Path[INST_TRKEY_KEYS];  /* INST_TREE_KEY, INST_TREE_KEY_OLD */
    /* 1 deleted (with listOnly: present, so would be deleted), 0 absent,
     * -1 not deleted (or, with listOnly, not known). */
    int State[INST_TRKEY_KEYS];
    unsigned long Error[INST_TRKEY_KEYS];   /* with State -1, the error  */
} INST_TRKEY_GONE;

/* Both keys deleted, or with listOnly only looked for (nothing changed).
 * Returns 1 when neither is left (or, with listOnly, when each was read),
 * 0 otherwise; gone says which. */
int inst_trkey_remove(const INST_TRKEY_IO *io, int listOnly,
                      INST_TRKEY_GONE *gone);

#endif
