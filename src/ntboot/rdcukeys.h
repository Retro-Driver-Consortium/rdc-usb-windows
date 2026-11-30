/*
 * rdcukeys.h - the key list's generator (rdcukeys.c; design record 0068,
 * section 3.1, item 2), its parts for the build host's suite,
 * tests/host/test_ntkeys.c.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCUKEYS_H
#define RDCUKEYS_H

#include <stddef.h>
#include "rdcu_inst_nt.h"

/* The host's wait values (record 0068, section 3.4; roadmap question 1930). */
#define RDCUK_QUIET_MS 4000UL
#define RDCUK_WAIT_MS  10000UL

/* An output: Text[0..Len) with its terminator; Over set where a write did
 * not fit. Last, the key line written last, so that a key is not named
 * twice in a row. */
typedef struct RDCUK_OUT {
    char *Text;
    size_t Len;
    size_t Cap;
    int Over;
    char Last[600];
} RDCUK_OUT;

/* One driver's writes into the key list and the config lines. 1, or 0
 * with the reason in why. */
int rdcuk_driver(RDCUK_OUT *keys, RDCUK_OUT *cfg, const NTI_DRV *d, char *why, size_t cap);
/* The host's two wait values. */
int rdcuk_waits(RDCUK_OUT *keys, RDCUK_OUT *cfg, char *why, size_t cap);
/* The pciType of a kind word (uhci, ohci, xhci, ehci, host, child), or -1. */
int rdcuk_kind(const char *k);

#endif
