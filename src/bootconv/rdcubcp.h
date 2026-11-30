/*
 * Installed-system USB boot conversion, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCUBCP_H
#define RDCUBCP_H

#include <stddef.h>

#define RDCUB_VERSION 1u
#define RDCUB_PATH 256
#define RDCUB_NAME 80
#define RDCUB_DATA 4096
#define RDCUB_MAX_OPS 512u
#define RDCUB_MAX_INPUTS 16u
#define RDCUB_MAX_ROWS 384u
#define RDCUB_MAX_IMAGE (16u * 1024u * 1024u)
#define RDCUB_MAX_WIRE (5u * 1024u * 1024u)
#define RDCUB_RESTORE_PATH "RDCUBAK\\BOOT.RST"
#define RDCUB_MIRROR_KEY "Software\\RdcUsb\\Boot"
#define RDCUB_RESTORE_FILES "RDCUBAK\\FILES"

typedef unsigned int RDCUB_U32;
typedef unsigned char RDCUB_HASH[32];

enum {
    RDCUB_OS_NT31 = 1, RDCUB_OS_NT35, RDCUB_OS_NT351, RDCUB_OS_NT4,
    RDCUB_OS_W2K, RDCUB_OS_XP, RDCUB_OS_2003, RDCUB_OS_98SE, RDCUB_OS_ME
};
enum { RDCUB_X86 = 1, RDCUB_AMD64 };
enum { RDCUB_NT31 = 1, RDCUB_NT35, RDCUB_NT4, RDCUB_NTX86, RDCUB_NTX64, RDCUB_W9X };
enum { RDCUB_XHCI = 1, RDCUB_EHCI, RDCUB_UHCI, RDCUB_OHCI };
enum {
    RDCUB_OK, RDCUB_SYNTAX, RDCUB_ROLLED_BACK, RDCUB_RESTART,
    RDCUB_DECLINED, RDCUB_REFUSED, RDCUB_RECOVERY
};
enum {
    RDCUB_REASON_NONE, RDCUB_FAMILY, RDCUB_TARGET_UNSAFE, RDCUB_DISK,
    RDCUB_CONTROLLER, RDCUB_ROUTE, RDCUB_OWNERSHIP, RDCUB_PRIVILEGE,
    RDCUB_SOURCE_BAD, RDCUB_DEPENDENCY, RDCUB_SELECT, RDCUB_OBSERVATION_BAD,
    RDCUB_SPACE, RDCUB_LIMIT, RDCUB_DUPLICATE, RDCUB_TRANSACTION,
    RDCUB_CHANGED, RDCUB_LIVE, RDCUB_COPIES
};
enum {
    RDCUB_PROVIDER = 1, RDCUB_HOST, RDCUB_TAG, RDCUB_OEM, RDCUB_CAT,
    RDCUB_XHC, RDCUB_HELPER, RDCUB_INF, RDCUB_VXD, RDCUB_MANIFEST,
    RDCUB_FRONT, RDCUB_WORKER, RDCUB_R_XHC, RDCUB_R_EHC, RDCUB_R_HDU,
    RDCUB_R_HID, RDCUB_R_MSC, RDCUB_R_SER, RDCUB_R_KEYS
};
/* Installed dependencies for both native NT conversion widths. */
#define RDCUB_NT_DEPENDENCIES(prefix) \
    prefix "USBD.SYS", prefix "HIDCLASS.SYS", prefix "HIDPARSE.SYS", prefix "USBSTOR.SYS"

enum { RDCUB_FILE = 1, RDCUB_KEY, RDCUB_VALUE, RDCUB_INI, RDCUB_KEEP_FILE, RDCUB_GIVEBACK };
enum { RDCUB_ABSENT, RDCUB_PRESENT };
enum { RDCUB_SZ = 1, RDCUB_EXPAND, RDCUB_BINARY, RDCUB_DWORD, RDCUB_MULTI = 7 };
enum { RDCUB_CD_CONTROLLER = 1, RDCUB_CD_ROOT, RDCUB_CD_HUB, RDCUB_CD_DISK };
enum {
    RDCUB_VERIFIED = 1, RDCUB_CATALOG = 2, RDCUB_OWN_BUILD = 4,
    RDCUB_HOST_CONTRACT = 8, RDCUB_BRIDGE = 16, RDCUB_HANDOFF = 32,
    RDCUB_RETENTION = 64, RDCUB_DEPENDENCIES = 128
};

typedef struct {
    unsigned Role;
    char Path[RDCUB_PATH]; /* Exact slash-separated package path, or RCDATA name. */
    RDCUB_U32 Size;
    RDCUB_HASH Expected, Actual;
    unsigned Machine;     /* Zero for data, else native image width. */
} RDCUB_INPUT;

typedef struct {
    unsigned Family, Version, Count, Proof;
    /* VERIFIED covers the exact extracted root, one safe, unaliased
     * SHA256.TXT entry per required package path, and exact bounded
     * provider resources. CATALOG covers references and membership.
     * Signature acceptance and the filesystem/catalog readers belong
     * to the system adapter. */
    RDCUB_INPUT Input[RDCUB_MAX_INPUTS];
} RDCUB_SOURCE;

/* File states hold content hashes and attributes. Registry and INI states
 * hold exact bytes including malformed types/data and empty values. Keys
 * have no data. Size is the actual file size for file states. */
typedef struct {
    unsigned Present;
    RDCUB_U32 Type, Size;
    unsigned char Bytes[RDCUB_DATA];
} RDCUB_STATE;

typedef struct {
    unsigned Kind;
    char Path[RDCUB_PATH], Name[RDCUB_NAME];
} RDCUB_TARGET;

typedef struct {
    RDCUB_TARGET Target;
    RDCUB_STATE Old, New;
    unsigned SourceRole, Backup; /* Backup ordinal, zero when no file saved. */
} RDCUB_OP;

/* Read a previously captured snapshot. Return zero for an unread target
 * or negative for foreign ownership. For oversized registry or INI data,
 * report the actual Size without copying bytes. During restore, created keys may
 * still have children owned by this transaction. Report foreign children
 * separately and recheck emptiness immediately before deleting a key. */
typedef int (*RDCUB_READ)(const void *, const RDCUB_TARGET *, RDCUB_STATE *);

typedef struct {
    unsigned Kind;
    char Id[RDCUB_NAME], Service[RDCUB_NAME], ClassGuid[39];
} RDCUB_CDDB;

typedef struct {
    char Service[RDCUB_NAME];
    /* Desired values from the selected INF/OEM or installed template.
     * Group/Dependencies absent means guard the exact installed state.
     * ErrorControl must be supplied. */
    RDCUB_STATE Group, Dependencies, ErrorControl;
} RDCUB_SERVICE;

typedef struct {
    /* NT hosted values are relative to ControlSetNNN, in Windows registry
     * encoding. HardwareIds and AddReg values come from the generated
     * inventory. If supplied, ImagePath must match the installed image.
     * The planner generates keys and the canonical ImagePath. 9x give-back rows
     * name a prior INF with an absent New field. The snapshot supplies
     * the bytes' hash and attributes for its numbered recovery backup. */
    RDCUB_TARGET Target;
    RDCUB_STATE New;
} RDCUB_ROW;

#define RDCUB_MSBV_KEY "System\\CurrentControlSet\\Services\\VxD\\RDCUMSBV"
unsigned Rdcub9xIniLoads(RDCUB_STATE *, int remove, int *foreign);

typedef struct {
    unsigned Os, Width, W9x;
    unsigned Running, SafeTarget, DiskKnown, ControllerKnown;
    unsigned Eligible, Explicit, Controller, GroupComplete;
    unsigned OwnershipKnown, Foreign, UpgradeGuard, Admin;
    const char *NativeFailure, *NativeFile;
    unsigned SelectKnown, Current, Default, LastKnownGood;
    unsigned NusbCoherent, StaticLoadKnown, ForeignStaticLoad, OwnedIniLoad;
    unsigned JournalKnown, BackupAvailable, BootAbsent;
    RDCUB_U32 BackupFree;
    RDCUB_HASH Volume, Disk, PathIdentity, Evidence;
    char DiskId[RDCUB_NAME], ControllerId[RDCUB_NAME];
    /* Evidence hashes stable non-operation observations, including selected
     * function/INF ownership, boot path, Select snapshot and dependencies. */
    const RDCUB_SOURCE *Sources;
    unsigned SourceCount;
    const RDCUB_SERVICE *Services;
    unsigned ServiceCount;
    const RDCUB_CDDB *Ids;
    unsigned IdCount;
    const RDCUB_ROW *Rows;
    unsigned RowCount;
    RDCUB_READ Read;
    const void *Snapshot;
} RDCUB_OBSERVATION;

typedef struct {
    unsigned Os, Family, Width, Controller, Current, Default, LastKnownGood;
    unsigned Count, BootAbsent, Restart;
    RDCUB_HASH Volume, Disk, PathIdentity, Evidence;
    char DiskId[RDCUB_NAME], ControllerId[RDCUB_NAME];
    RDCUB_SOURCE Source;
    RDCUB_OP Op[RDCUB_MAX_OPS];
} RDCUB_PLAN;

typedef struct { unsigned Reason, Item; } RDCUB_DIAG;

enum { RDCUB_READY = 1, RDCUB_APPLY, RDCUB_COMMITTED, RDCUB_UNDO, RDCUB_CLOSED };
enum {
    RDCUB_APPLY_INTENT = 1, RDCUB_APPLY_WRITE, RDCUB_APPLY_PROGRESS, RDCUB_COMMIT,
    RDCUB_BEGIN_UNDO, RDCUB_UNDO_INTENT, RDCUB_UNDO_WRITE, RDCUB_UNDO_PROGRESS,
    RDCUB_CLOSE, RDCUB_REMOVE_MIRROR
};
enum {
    RDCUB_FILE_DURABLE = 1, RDCUB_MIRROR_DURABLE = 2,
    RDCUB_BACKUP_DURABLE = 4, RDCUB_ITEM_VERIFIED = 8,
    RDCUB_PRECONDITIONS = 16
};

typedef struct { unsigned Phase, Remaining, Intent; } RDCUB_PROGRESS;

typedef struct {
    RDCUB_HASH Transaction, PlanHash;
    RDCUB_PROGRESS Progress;
    RDCUB_PLAN Plan;
} RDCUB_JOURNAL;

enum { RDCUB_COPY_FILE = 1, RDCUB_COPY_MIRROR };
enum { RDCUB_UNDO_WRITE_OLD = 1, RDCUB_UNDO_ALREADY_OLD, RDCUB_UNDO_CONFLICT };
typedef struct {
    unsigned Copy, Count, Conflict;
    unsigned char Action[RDCUB_MAX_OPS]; /* Indexed by forward operation. */
} RDCUB_RESTORE;

unsigned RdcubFamily(unsigned os, unsigned width);
const char *RdcubFamilyFolder(unsigned family);
int RdcubSourcePath(unsigned family, unsigned role, char out[RDCUB_PATH]);
int RdcubCddbId(const char *id, char out[RDCUB_NAME]);
int RdcubBackupName(unsigned ordinal, char out[13]);

/* Failure clears Count. JournalKnown means both locations were checked.
 * Pass a verified existing record when found. BackupAvailable means a new
 * transaction can reserve its own paths without replacing saved material.
 * For a closed record, require verified undo and completed mirror cleanup.
 * Under the shared run lock and after fresh verification and consent, move
 * RDCUBAK to an unused sibling directory on the same volume before reserving
 * fresh paths. Verify the archived BOOT.RST and FILES before proceeding.
 * Keep the archive on interruption and never replace an earlier archive.
 * A committed rerun compares copied files by size and hash. Restore still
 * compares exact recorded attributes. Write the recorded attributes during
 * apply and restore. Successful reruns have Count zero and no restart.
 * Use a separate output plan. */
int RdcubPlan(const RDCUB_OBSERVATION *, const RDCUB_JOURNAL *existing,
              RDCUB_PLAN *, RDCUB_DIAG *);

/* SHA-256 of exactly size bytes, shared by the journal and its adapter. */
void RdcubSha256(const unsigned char *bytes, size_t size, RDCUB_HASH out);

/* BOOT.RST v1 uses canonical little endian. Magic "RDCUBRST", u32 version,
 * transaction[32], phase/remaining/intent (u32 each), then canonical plan,
 * PlanHash[32], SHA-256[32] over all preceding bytes (RestoreHash).
 * The plan layout is wirePlan in rdcubcp.c. Both copies represent the
 * same fields, including full old state and numbered backup ownership.
 * Unpack validates standalone recovery material. Allocate plans, journals
 * and byte buffers outside a small thread stack. */
size_t RdcubJournalPack(const RDCUB_JOURNAL *, unsigned char *, size_t);
int RdcubJournalUnpack(const unsigned char *, size_t, RDCUB_JOURNAL *);
int RdcubPlanHash(const RDCUB_PLAN *, unsigned char *, size_t, RDCUB_HASH);
int RdcubJournalBegin(const RDCUB_PLAN *, const RDCUB_HASH transaction,
                      unsigned char *, size_t, RDCUB_JOURNAL *);

/* Pass whole verified copies or NULL. An adjacent progress transition can
 * tear between copies. Use its earlier state. Undo in reverse index order.
 * A conflict stops at that item and preserves needed material. */
int RdcubRestorePlan(const RDCUB_JOURNAL *file, const RDCUB_JOURNAL *mirror,
                     const RDCUB_HASH volume, unsigned os, unsigned width,
                     int alternateBoot, RDCUB_READ, const void *,
                     RDCUB_RESTORE *, RDCUB_DIAG *);

/* Remaining counts completed apply items and outstanding undo items.
 * State-changing events return the next record to persist and read back.
 * WRITE events authorize mutation and leave progress unchanged. Evidence
 * is of the current record/item. Before undo with a sole surviving copy,
 * reconstruct the other copy from it and verify both. BACKUP_DURABLE
 * includes absence/no backup where applicable. Index is zero-based, or RDCUB_MAX_OPS for
 * transaction-wide events. UNDO_WRITE requires an immediate comparison
 * against recorded new bytes, UNDO_PROGRESS also covers exact old bytes.
 * CLOSE requires verification of the completed undo. REMOVE_MIRROR keeps
 * unrelated contents and removes a transaction-created key only if empty. */
int RdcubJournalStep(unsigned count, const RDCUB_PROGRESS *, unsigned event,
                     unsigned index, unsigned evidence, RDCUB_PROGRESS *);

#endif
