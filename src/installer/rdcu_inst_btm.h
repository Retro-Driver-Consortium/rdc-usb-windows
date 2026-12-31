/* Installer boot operations, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_INST_BTM_H
#define RDCU_INST_BTM_H

#define IDR_BOOT_OEM 260
#define IDR_SILENT_LIST 261     /* rdcusil.reg */

#ifndef RC_INVOKED
#include "rdcu_inst_core.h"
typedef struct {
    void (*Line)(const char *);
    int (*Confirm)(const char *);
} INST_BOOT_FRONT;

int inst_btm_offers(const char *root, unsigned family, int nt);
unsigned inst_btm_targets(const char *root, int medium, int nt);
int inst_btm_full_available(void);
int inst_btm_convert(const char *root, unsigned family, const INST_OPTS *o,
                     int window, const INST_BOOT_FRONT *front);
int inst_btm_disk(const char *root, const INST_OPTS *o, int nt,
                  const INST_BOOT_FRONT *front);
int inst_btm_owned(void);
void inst_btm_selftest(void (*check)(int, const char *));
#endif
#endif
