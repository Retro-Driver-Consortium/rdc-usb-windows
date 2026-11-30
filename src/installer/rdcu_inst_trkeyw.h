/* rdcu_inst_trkeyw.h - the USB Tree's per-user settings key on
 * HKEY_CURRENT_USER: the move at the Tree's start and the removal at the
 * uninstall. See rdcu_inst_trkey.h.
 *
 * On Windows 98 SE and ME without user profiles HKEY_CURRENT_USER is the
 * one .DEFAULT key every user shares: the first start of the Tree moves
 * the settings for all of them, and the uninstall removes them for all.
 * With profiles, and on NT, each user's key is that user's own: each moves
 * at that user's first start, and the uninstall removes the keys of the
 * user who runs it; another user's keys stay in that user's profile.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef RDCU_INST_TRKEYW_H
#define RDCU_INST_TRKEYW_H

#include "rdcu_inst_trkey.h"

/* The move, on this user's keys (inst_trkey_move). counts may be NULL. */
int inst_trkey_move_user(INST_TRKEY_MOVE *counts);

/* The removal, on this user's keys (inst_trkey_remove). */
int inst_trkey_remove_user(int listOnly, INST_TRKEY_GONE *gone);

#endif
