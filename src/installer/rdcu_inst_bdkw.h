/* Read-only Windows 9x Configuration Manager adapter.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_INST_BDKW_H
#define RDCU_INST_BDKW_H
#include <windows.h>
#include "rdcu_inst_bdk.h"
int inst_bdk_letters(const char *id, char *buf, size_t cap);
typedef int (*BDKW_VISIT)(void *, const char *, const char *,
                          unsigned long, unsigned long);
int inst_bdk_walk_ancestor(const char *, const char *);
int inst_bdk_walk_module(HMODULE, BDKW_VISIT, void *);
void inst_bdk_read_module(HMODULE, char, BDK_PATH *, void (*)(const char *));
#endif
