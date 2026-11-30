/* rdcu_inst_trkey.c - the pure half of the USB Tree's per-user settings
 * key: its move from the old name and its removal. See rdcu_inst_trkey.h.
 * Pure C, no Windows header.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include <stddef.h>

#include "rdcu_inst_trkey.h"

int inst_trkey_move(const INST_TRKEY_IO *io, INST_TRKEY_MOVE *counts)
{
    char name[INST_TRKEY_NAME_CHARS];
    unsigned char data[INST_TRKEY_DATA_BYTES];
    INST_TRKEY_MOVE c;
    unsigned long i;
    unsigned long type;
    unsigned long size;
    unsigned long err;
    int ended = 0;
    int r;

    c.Copied = 0;
    c.Newer = 0;
    c.Failed = 0;
    r = io->OpenOld(io->Ctx);
    if (r <= 0) {
        if (counts != NULL) {
            *counts = c;
        }
        return r == 0 ? INST_TRKEY_NONE : INST_TRKEY_UNREAD;
    }
    /* One read past the bound, which must answer that there are no more. */
    for (i = 0; i <= INST_TRKEY_VALUES_MAX; i++) {
        name[0] = '\0';
        type = 0;
        size = 0;
        r = io->EnumOld(io->Ctx, i, name, sizeof(name), &type, data,
                        sizeof(data), &size);
        if (r == 0) {
            ended = 1;
            break;
        }
        if (i == INST_TRKEY_VALUES_MAX) {
            break;
        }
        if (r < 0 || size > sizeof(data)) {
            /* The enumeration's place is not known past a value it could
             * not read: stop, and keep the old key. */
            c.Failed++;
            break;
        }
        r = io->HaveNew(io->Ctx, name);
        if (r > 0) {
            /* Written by this build since: the user's later choice. */
            c.Newer++;
            continue;
        }
        if (r < 0 || !io->SetNew(io->Ctx, name, type, data, size)) {
            c.Failed++;
            continue;
        }
        c.Copied++;
    }
    io->CloseOld(io->Ctx);
    if (counts != NULL) {
        *counts = c;
    }
    /* More values than the bound, or one not moved: the old key stays,
     * and the next start tries again (values moved by now are then held
     * by the new key, and kept). */
    if (!ended || c.Failed != 0) {
        return INST_TRKEY_KEPT;
    }
    err = 0;
    /* Absent by now is as good as deleted: another copy of the Tree,
     * started at the same time, moved it too. */
    return io->DeleteKey(io->Ctx, INST_TREE_KEY_OLD, &err) >= 0
               ? INST_TRKEY_MOVED : INST_TRKEY_KEPT;
}

int inst_trkey_remove(const INST_TRKEY_IO *io, int listOnly,
                      INST_TRKEY_GONE *gone)
{
    int all = 1;
    int k;

    gone->Path[0] = INST_TREE_KEY;
    gone->Path[1] = INST_TREE_KEY_OLD;
    for (k = 0; k < INST_TRKEY_KEYS; k++) {
        gone->Error[k] = 0;
        if (listOnly) {
            gone->State[k] = io->HaveKey(io->Ctx, gone->Path[k]);
        } else {
            gone->State[k] = io->DeleteKey(io->Ctx, gone->Path[k],
                                           &gone->Error[k]);
        }
        if (gone->State[k] < 0) {
            all = 0;
        }
    }
    return all;
}
