/*
 * Win32 observations for design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCUBWIN_H
#define RDCUBWIN_H

#include "rdcubio.h"

enum {
    /* One older-NT refusal reason, used by the older-NT message table. */
    RDCUB_OLD_SKIPPED = 1, RDCUB_OLD_UNAVAILABLE, RDCUB_OLD_UNSUPPORTED,
    RDCUB_OLD_INVENTORY, RDCUB_OLD_SELECTION, RDCUB_OLD_TREE,
    RDCUB_OLD_HOSTING, RDCUB_OLD_DISK_PORT, RDCUB_OLD_ANCESTRY
};

/* Independent Windows 9x evidence flags in W9xMissing. */
enum {
    RDCUB9X_PACKAGE = 1, RDCUB9X_OWN = 2, RDCUB9X_STATIC = 4,
    RDCUB9X_NUSB = 8, RDCUB9X_CONTROLLER = 16, RDCUB9X_COMPANIONS = 32,
    RDCUB9X_GIVEBACK = 64, RDCUB9X_IOS = 128, RDCUB9X_BRIDGE = 256,
    RDCUB9X_HANDOFF = 512,
    RDCUB9X_INI_SIZE = 1024, RDCUB9X_NUSB_INF = 2048, RDCUB9X_BINDING = 4096,
    RDCUB9X_FD_RECEIPT = 8192, RDCUB9X_WINDOWS_HANDOFF = 16384,
    RDCUB9X_STORAGE_MULTIPLE = 32768, RDCUB9X_STORAGE_ROUTE = 65536
};

typedef struct {
    unsigned Os, Width, Family;
    char Windows[MAX_PATH], System[MAX_PATH], Source[MAX_PATH];
    RDCUB_HASH Volume;
    const RDCUB_SOURCE *TransactionSource;
    const RDCUB_PLAN *RestorePlan;
    const char *Controller;
    unsigned OlderController;
    int *NativeReadFailed;
    int AlternateBoot, Committed, Archive;
    unsigned W9xMissing;
    char Archived[MAX_PATH];
    RDCUB_OBSERVATION *Observation;
    RDCUB_SOURCE *VerifiedSource;
    RDCUB_PLAN *FreshPlan;
    RDCUB_JOURNAL *File, *Mirror;
    unsigned char *Wire;
    void (*Report)(const char *proof, const char *item, const char *detail,
                   const RDCUB_STATE *observed, int kind);
} RDCUB_WINDOWS;

int RdcubWindowsInit(RDCUB_WINDOWS *, int w9x, const char *source);
HANDLE RdcubRunLock(const RDCUB_WINDOWS *);
unsigned RdcubObserve(RDCUB_WINDOWS *, const char *controller,
                       RDCUB_OBSERVATION *, RDCUB_SOURCE *,
                       RDCUB_JOURNAL *, RDCUB_JOURNAL *);
void RdcubWindowsTransaction(RDCUB_WINDOWS *, RDCUB_TRANSACTION_IO *);
int RdcubReadTarget(const void *, const RDCUB_TARGET *, RDCUB_STATE *);

/* A zero controller inspects package evidence before a route is known. */
int RdcubWindowsSources(const RDCUB_WINDOWS *, unsigned controller, RDCUB_SOURCE *);
unsigned RdcubReadJournals(const RDCUB_WINDOWS *, RDCUB_JOURNAL *, RDCUB_JOURNAL *);

#ifdef RDCUB_FRONT_NT
int RdcubLaunchWorker(const RDCUB_WINDOWS *, const RDCUB_INPUT *, char *command);
#endif

#endif
