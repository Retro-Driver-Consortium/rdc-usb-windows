/*
 * Converter I/O boundary, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCUBIO_H
#define RDCUBIO_H

#include "rdcubcp.h"

typedef struct {
    const unsigned char *Data;
    size_t Size;
} RDCUB_VIEW;

typedef struct {
    void *Context;
    /* Views remain valid until Release; required inputs must be regular,
     * unaliased files below the package root or resources of the given PE. */
    int (*Open)(void *, const char *, RDCUB_VIEW *);
    int (*Resource)(void *, RDCUB_VIEW, const char *, RDCUB_VIEW *);
    void (*Release)(void *, RDCUB_VIEW);
    int (*Machine)(void *, unsigned, RDCUB_VIEW);
    /* Check OEM/INF references and complete catalog membership. */
    int (*Catalog)(void *, const RDCUB_SOURCE *, const RDCUB_VIEW *);
} RDCUB_PACKAGE_IO;

int RdcubSourceMachine(void *, unsigned role, RDCUB_VIEW);
int RdcubSourceResource(void *, RDCUB_VIEW, const char *, RDCUB_VIEW *);
int RdcubCatalogDigests(RDCUB_VIEW, const RDCUB_SOURCE *);
typedef int (*RDCUB_SIP_CHECK)(void *, const RDCUB_INPUT *, RDCUB_VIEW tag);
int RdcubCatalogMembers(RDCUB_VIEW, const RDCUB_SOURCE *, RDCUB_SIP_CHECK, void *);
int RdcubCatalogReference(RDCUB_VIEW, unsigned family, unsigned role);
unsigned RdcubCheckedWidth(unsigned reported, int requireNative, int nativeKnown,
                           int wowKnown, int emulated);
/* Parse the first DOS mapping. Partition zero denotes the whole disk. */
int RdcubNtDiskLink(const char *, size_t, unsigned *disk, unsigned *partition);
int RdcubHostedRows(RDCUB_VIEW, RDCUB_ROW *, unsigned capacity, unsigned *count);
int RdcubReadSources(const RDCUB_PACKAGE_IO *, unsigned family, unsigned controller,
                     RDCUB_SOURCE *);

/* The caller holds the shared lock. Fresh also proves rollback cannot
 * withdraw drivers serving the live boot path. CheckSource pins or
 * rechecks the bytes used by Write. Successful writes include flush and
 * exact read-back. Undo may delete a created key only when it is empty.
 * Reserve returns RDCUB_OK only for fresh recovery paths, RDCUB_REFUSED
 * for a clean refusal and RDCUB_RECOVERY if partial reservation remains.
 * It never replaces a prior backup. */
typedef struct {
    void *Context;
    RDCUB_READ Read;
    int (*Fresh)(void *, RDCUB_HASH);
    int (*Reserve)(void *);
    int (*Save)(void *, unsigned, const unsigned char *, size_t);
    int (*SaveBackup)(void *, const RDCUB_OP *);
    int (*CheckBackup)(void *, const RDCUB_OP *);
    int (*CheckSource)(void *, const RDCUB_INPUT *);
    int (*Write)(void *, const RDCUB_OP *, int undo);
    int (*RemoveMirror)(void *, const RDCUB_JOURNAL *);
} RDCUB_TRANSACTION_IO;

int RdcubApply(const RDCUB_TRANSACTION_IO *, const RDCUB_PLAN *,
               const RDCUB_HASH confirmed, const RDCUB_HASH transaction,
               unsigned char *wire, size_t cap, RDCUB_JOURNAL *);
int RdcubUndo(const RDCUB_TRANSACTION_IO *, const RDCUB_JOURNAL *,
              const RDCUB_JOURNAL *, const RDCUB_HASH volume, unsigned os,
              unsigned width, int alternateBoot, unsigned char *wire,
              size_t cap, RDCUB_JOURNAL *);

#endif
