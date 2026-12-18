/* Locked storage view of the 32-bit mailbox (record 0267 section 3.3).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_PFW_MBOX_H
#define RDCU_PFW_MBOX_H

#include "rdcu_pfw_vmm.h"
#include "rdcu_pfw_stubs.h"

#define PFW_MBOX_MAGIC       0x3158424DU
#define PFW_MBOX_VERSION     1U
#define PFW_MBOX_SLOTS       4U
#define PFW_MBOX_BYTES       464U

/* test_n3mbox checks these offsets and the allocation against RDCU_MBOX.
 * The VxD has no slot operations and needs no WDM interface declarations. */
typedef struct {
    unsigned int Magic;
    unsigned int Version;
    unsigned int Size;
    unsigned int Slots;
    unsigned char Slot[PFW_MBOX_BYTES - 4 * sizeof(unsigned int)];
} PFW_MBOX;

/* Slot words use 32-bit interlocked operations. The image check also
 * checks the address where the linker places the allocation itself. */
typedef char PFW_MBOX_WORD_LAYOUT[
    sizeof(unsigned int) == 4 && offsetof(PFW_MBOX, Slot) % 4 == 0 &&
    ((PFW_MBOX_BYTES - offsetof(PFW_MBOX, Slot)) / PFW_MBOX_SLOTS) % 4 == 0
    ? 1 : -1];

typedef struct {
    PFW_MBOX Mailbox;
    PFW_STUBS Stubs;
} PFW_MAILBOX_STORAGE;

typedef char PFW_STUB_LAYOUT[
    offsetof(PFW_MAILBOX_STORAGE, Stubs) == PFW_MBOX_BYTES &&
    PFW_STUB_SLOTS == PFW_MBOX_SLOTS &&
    sizeof(PFW_STUBS) == 140 && sizeof(PFW_STUB_SLOT) == 28 &&
    offsetof(PFW_STUBS, Slot) % 4 == 0 && offsetof(PFW_STUB_SLOT, Active) % 4 == 0
    ? 1 : -1];

extern PFW_MAILBOX_STORAGE PfwMailbox;
void PfwMboxInit(PFW_MAILBOX_STORAGE *storage);
void PfwMboxPublish(PFW_DDB *ddb, PFW_MAILBOX_STORAGE *storage);

/* Host interleaver runs between the increment and second attachment read. */
#ifdef RDCU95_HOST_TEST
void PfwStubInterleave(PFW_STUB_SLOT *slot);
#endif

#endif
