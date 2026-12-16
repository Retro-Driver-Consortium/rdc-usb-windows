/* Windows 95 VMM shims for the native network edge.
 * Based on rdc-winwdm src/ndis/wkn95vmm.asm, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_95_VMM_H
#define RDCU_95_VMM_H

#include "rdcu_95_ndis.h"

#define RDCU95_INTERRUPT_FLAG 0x200UL

/* The host test provides these functions in place of the VMM implementation. */
extern unsigned RDCU95_CDECL Rdcu95VmmVersion(void);
extern const void *RDCU95_CDECL Rdcu95GetDdb(const char *name);
extern void *RDCU95_CDECL Rdcu95Alloc(unsigned bytes);
extern void RDCU95_CDECL Rdcu95Free(void *p, unsigned bytes);
/* Returns the prior word. May be called with interrupts already masked. */
extern unsigned long RDCU95_CDECL Rdcu95Cas(volatile unsigned long *word,
                                            unsigned long expected,
                                            unsigned long value);
extern unsigned long RDCU95_CDECL Rdcu95Lock(void);
extern void RDCU95_CDECL Rdcu95Unlock(unsigned long flags);
extern unsigned long RDCU95_CDECL Rdcu95NowMs(void);
/* PASSIVE, no lock, interrupts enabled. Yield during Halt rundown. */
extern void RDCU95_CDECL Rdcu95Wait(void);

#endif
