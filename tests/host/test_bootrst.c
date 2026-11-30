/*
 * Installed-system boot conversion recovery, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include "../bootconv/rdcubio.h"

static unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; \
    printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static RDCUB_JOURNAL journal, copy;
static RDCUB_SOURCE source;
static RDCUB_OBSERVATION obs;
static RDCUB_ROW binding, rows[2];
static RDCUB_DIAG diag;
static RDCUB_RESTORE restore;
static unsigned char wire[RDCUB_MAX_WIRE];
static unsigned char other[RDCUB_MAX_WIRE];
static const RDCUB_HASH transaction = {0x51};
static const RDCUB_HASH wrongVolume = {0x12};
static unsigned applied, fault, foreign, unread;

#define BOTH (RDCUB_FILE_DURABLE | RDCUB_MIRROR_DURABLE)
#define APPLY (BOTH | RDCUB_BACKUP_DURABLE | RDCUB_PRECONDITIONS)
#define VERIFIED (BOTH | RDCUB_ITEM_VERIFIED)
#define GLOBAL RDCUB_MAX_OPS

static int initial(const void *context, const RDCUB_TARGET *t, RDCUB_STATE *s)
{
    (void)context;
    if (t->Kind == RDCUB_FILE || t->Kind == RDCUB_GIVEBACK) {
        s->Present = 1;
        s->Type = 3;
        s->Size = 750;
        s->Bytes[1] = 0x92;
    } else if (t->Kind == RDCUB_VALUE && !strcmp(t->Name, "ConfigFlags")) {
        s->Present = 1;
        s->Type = 0xf234abcdu;
        s->Size = 3;
        s->Bytes[0] = 0xa6;
        s->Bytes[1] = 0;
        s->Bytes[2] = 0xf6;
    }
    return 1;
}

static int current(const void *context, const RDCUB_TARGET *t, RDCUB_STATE *s)
{
    const RDCUB_JOURNAL *j = (const RDCUB_JOURNAL *)context;
    unsigned i;
    for (i = 0; i < j->Plan.Count; ++i) {
        const RDCUB_OP *o = &j->Plan.Op[i];
        if (o->Target.Kind != t->Kind || strcmp(o->Target.Path, t->Path) ||
            strcmp(o->Target.Name, t->Name)) continue;
        if (i == foreign) return -1;
        if (i == unread) return 0;
        *s = i < applied ? o->New : o->Old;
        if (i == fault) {
            if (t->Kind == RDCUB_FILE || t->Kind == RDCUB_GIVEBACK) s->Bytes[0] ^= 0x4c;
            else if (t->Kind == RDCUB_KEY) return -1;
            else s->Type ^= 1;
        }
        return 1;
    }
    return 0;
}

static int setup(void)
{
    unsigned role;
    memset(&obs, 0, sizeof(obs));
    memset(&source, 0, sizeof(source));
    source.Family = RDCUB_W9X;
    source.Version = RDCUB_VERSION;
    source.Proof = RDCUB_VERIFIED | RDCUB_HANDOFF | RDCUB_OWN_BUILD | RDCUB_BRIDGE;
    for (role = 1; role <= RDCUB_R_KEYS; ++role) {
        char path[RDCUB_PATH];
        RDCUB_INPUT *s;
        if (!RdcubSourcePath(RDCUB_W9X, role, path)) continue;
        s = &source.Input[source.Count++];
        strcpy(s->Path, path);
        s->Role = role;
        s->Expected[0] = s->Actual[0] = (unsigned char)role;
        s->Size = 652;
        if (role == RDCUB_FRONT || role == RDCUB_VXD) s->Machine = RDCUB_X86;
    }
    obs.Os = RDCUB_OS_ME;
    obs.Width = RDCUB_X86;
    obs.W9x = obs.Running = obs.SafeTarget = obs.DiskKnown = obs.ControllerKnown = 1;
    obs.NusbCoherent = obs.StaticLoadKnown = obs.Eligible = obs.OwnershipKnown = 1;
    obs.BootAbsent = 1;
    obs.JournalKnown = obs.BackupAvailable = 1;
    obs.BackupFree = 80000;
    obs.Controller = RDCUB_XHCI;
    obs.Sources = &source;
    obs.SourceCount = 1;
    obs.Read = initial;
    memset(&binding, 0, sizeof(binding));
    binding.Target.Kind = RDCUB_VALUE;
    strcpy(binding.Target.Path, "Enum\\PCI\\VEN_1234&DEV_5678\\0000");
    strcpy(binding.Target.Name, "ConfigFlags");
    binding.New.Present = 1;
    binding.New.Type = RDCUB_DWORD;
    binding.New.Size = 4;
    obs.Rows = &binding;
    obs.RowCount = 1;
    obs.Volume[0] = 1;
    obs.Disk[0] = 2;
    obs.PathIdentity[0] = 3;
    obs.Evidence[0] = 4;
    strcpy(obs.DiskId, "test disk");
    strcpy(obs.ControllerId, "00:02.0");
    applied = 0;
    fault = foreign = unread = GLOBAL;
    return RdcubPlan(&obs, 0, &journal.Plan, &diag) == RDCUB_OK &&
        RdcubJournalBegin(&journal.Plan, transaction, wire, sizeof(wire), &journal);
}

static int resume(const RDCUB_JOURNAL *f, const RDCUB_JOURNAL *m, int alternate)
{
    return RdcubRestorePlan(f, m, obs.Volume, obs.Os, obs.Width, alternate, current,
                            &journal, &restore, &diag);
}

static int step(unsigned event, unsigned item, unsigned evidence)
{
    return RdcubJournalStep(journal.Plan.Count, &journal.Progress, event, item,
                            evidence, &journal.Progress);
}

static void roundtrip(void)
{
    size_t n = RdcubJournalPack(&journal, wire, sizeof(wire)), m;
    const RDCUB_OP *last;
    char name[13];
    CHECK(n > 120 && n < sizeof(wire));
    if (n <= 120 || n >= sizeof(wire)) return;
    CHECK(!memcmp(wire, "RDCUBRST\001\000\000\000", 12));
    CHECK(RdcubJournalUnpack(wire, n, &copy));
    m = RdcubJournalPack(&copy, other, sizeof(other));
    CHECK(m == n && !memcmp(wire, other, n));
    CHECK(copy.Plan.BootAbsent && copy.Plan.Op[0].Backup == 1);
    CHECK(copy.Plan.Op[0].Old.Type == 3 && copy.Plan.Op[0].Old.Size == 750 &&
          copy.Plan.Op[0].Old.Bytes[1] == 0x92);
    last = &copy.Plan.Op[2];
    CHECK(last->Old.Present && last->Old.Type == 0xf234abcdu && last->Old.Size == 3 &&
          last->Old.Bytes[0] == 0xa6 && last->Old.Bytes[1] == 0 && last->Old.Bytes[2] == 0xf6);
    CHECK(!RdcubJournalPack(&journal, other, n - 1));
    CHECK(!RdcubJournalUnpack(wire, n - 1, &copy));
    CHECK(!RdcubJournalUnpack(wire, n + 1, &copy));
    wire[n / 2] ^= 0x10;
    CHECK(!RdcubJournalUnpack(wire, n, &copy));
    wire[n / 2] ^= 0x10;
    wire[8] = 2;
    CHECK(!RdcubJournalUnpack(wire, n, &copy));
    wire[8] = 1;
    CHECK(RdcubJournalUnpack(wire, n, &copy));
    copy.Plan.Op[0].Backup = 0;
    CHECK(!RdcubJournalPack(&copy, other, sizeof(other)));
    copy.Plan.Op[0].Backup = 1;
    strcpy(copy.Plan.Op[0].Target.Path, "..\\SYSTEM\\RDCUMSBV.VXD");
    CHECK(!RdcubJournalPack(&copy, other, sizeof(other)));
    CHECK(RdcubJournalUnpack(wire, n, &copy));
    copy.Plan.Op[copy.Plan.Count - 1] = copy.Plan.Op[0];
    CHECK(!RdcubJournalPack(&copy, other, sizeof(other)));
    CHECK(RdcubJournalUnpack(wire, n, &copy));
    --copy.Plan.Count;
    CHECK(!RdcubJournalPack(&copy, other, sizeof(other)));
    CHECK(RdcubJournalUnpack(wire, n, &copy));
    copy.Plan.Os = RDCUB_OS_NT31;
    CHECK(!RdcubJournalPack(&copy, other, sizeof(other)));
    CHECK(RdcubJournalUnpack(wire, n, &copy));
    copy.PlanHash[0] ^= 1;
    CHECK(!RdcubJournalPack(&copy, other, sizeof(other)));
    CHECK(RdcubBackupName(1, name) && !strcmp(name, "00000001.BAK"));
    CHECK(RdcubBackupName(512, name) && !strcmp(name, "00000512.BAK"));
    CHECK(!RdcubBackupName(0, name) && !RdcubBackupName(513, name));
}

static void boundaries(void)
{
    unsigned i, bit, count = journal.Plan.Count;
    CHECK(resume(&journal, 0, 1) == RDCUB_OK && restore.Count == 0 &&
          restore.Copy == RDCUB_COPY_FILE);
    CHECK(!step(RDCUB_COMMIT, GLOBAL, BOTH));
    CHECK(!step(RDCUB_REMOVE_MIRROR, GLOBAL, RDCUB_FILE_DURABLE));
    for (i = 0; i < count; ++i) {
        const RDCUB_OP *o = &journal.Plan.Op[i];
        int guard = o->Target.Kind == RDCUB_INI;
        CHECK(!step(RDCUB_APPLY_WRITE, i, APPLY));
        CHECK(!step(RDCUB_APPLY_INTENT, i + 1, APPLY));
        for (bit = 1; bit <= RDCUB_PRECONDITIONS; bit <<= 1)
            if (APPLY & bit) CHECK(!step(RDCUB_APPLY_INTENT, i, APPLY & ~bit));
        copy = journal;
        CHECK(step(RDCUB_APPLY_INTENT, i, APPLY));
        CHECK(resume(&journal, &copy, 1) == RDCUB_OK && restore.Count == i &&
              restore.Copy == RDCUB_COPY_MIRROR);
        CHECK(resume(&journal, 0, 1) == RDCUB_OK && restore.Count == i + 1 &&
              restore.Action[i] == RDCUB_UNDO_ALREADY_OLD);
        for (bit = 1; bit <= RDCUB_PRECONDITIONS; bit <<= 1)
            if (APPLY & bit) CHECK(!step(RDCUB_APPLY_WRITE, i, APPLY & ~bit));
        CHECK(step(RDCUB_APPLY_WRITE, i, APPLY));
        ++applied;
        CHECK(resume(0, &journal, 1) == RDCUB_OK && restore.Count == i + 1 &&
              restore.Copy == RDCUB_COPY_MIRROR &&
              restore.Action[i] == (guard ? RDCUB_UNDO_ALREADY_OLD : RDCUB_UNDO_WRITE_OLD));
        CHECK(!step(RDCUB_APPLY_PROGRESS, i, APPLY));
        copy = journal;
        CHECK(step(RDCUB_APPLY_PROGRESS, i, APPLY | RDCUB_ITEM_VERIFIED));
        CHECK(resume(&copy, &journal, 1) == RDCUB_OK && restore.Count == i + 1 &&
              restore.Copy == RDCUB_COPY_FILE);
    }
    CHECK(!step(RDCUB_COMMIT, GLOBAL, RDCUB_FILE_DURABLE));
    CHECK(step(RDCUB_COMMIT, GLOBAL, BOTH));
    CHECK(!step(RDCUB_APPLY_INTENT, 0, APPLY));
    CHECK(resume(&journal, &journal, 0) == RDCUB_REFUSED && diag.Reason == RDCUB_LIVE);
    CHECK(!step(RDCUB_BEGIN_UNDO, GLOBAL, RDCUB_MIRROR_DURABLE));
    CHECK(step(RDCUB_BEGIN_UNDO, GLOBAL, BOTH));
    for (i = count; i != 0;) {
        const RDCUB_OP *o = &journal.Plan.Op[--i];
        int guard = o->Target.Kind == RDCUB_INI;
        CHECK(!step(RDCUB_UNDO_INTENT, i + 1, BOTH));
        CHECK(!step(RDCUB_UNDO_WRITE, i, VERIFIED | RDCUB_BACKUP_DURABLE));
        CHECK(!step(RDCUB_UNDO_INTENT, i, RDCUB_MIRROR_DURABLE));
        CHECK(step(RDCUB_UNDO_INTENT, i, BOTH));
        CHECK(!step(RDCUB_UNDO_PROGRESS, i, BOTH));
        CHECK(!step(RDCUB_UNDO_WRITE, i, VERIFIED));
        CHECK(!step(RDCUB_UNDO_WRITE, i, BOTH | RDCUB_BACKUP_DURABLE));
        CHECK(resume(&journal, 0, 1) == RDCUB_OK && restore.Count == i + 1 &&
              restore.Action[i] == (guard ? RDCUB_UNDO_ALREADY_OLD : RDCUB_UNDO_WRITE_OLD));
        CHECK(step(RDCUB_UNDO_WRITE, i, VERIFIED | RDCUB_BACKUP_DURABLE));
        --applied;
        CHECK(resume(&journal, 0, 1) == RDCUB_OK && restore.Action[i] == RDCUB_UNDO_ALREADY_OLD);
        copy = journal;
        CHECK(step(RDCUB_UNDO_PROGRESS, i, VERIFIED));
        CHECK(resume(&copy, &journal, 1) == RDCUB_OK && restore.Count == i + 1 &&
              restore.Action[i] == RDCUB_UNDO_ALREADY_OLD);
        CHECK(resume(0, &journal, 1) == RDCUB_OK && restore.Count == i);
    }
    CHECK(!step(RDCUB_CLOSE, GLOBAL, RDCUB_FILE_DURABLE));
    CHECK(!step(RDCUB_CLOSE, GLOBAL, BOTH));
    CHECK(step(RDCUB_CLOSE, GLOBAL, VERIFIED));
    CHECK(!step(RDCUB_REMOVE_MIRROR, GLOBAL, RDCUB_MIRROR_DURABLE));
    CHECK(step(RDCUB_REMOVE_MIRROR, GLOBAL, RDCUB_FILE_DURABLE));
    CHECK(resume(&journal, 0, 0) == RDCUB_OK && restore.Count == 0);
}

static void conflicts(void)
{
    unsigned n;
    CHECK(setup());
    CHECK(step(RDCUB_APPLY_INTENT, 0, APPLY));
    CHECK(step(RDCUB_BEGIN_UNDO, GLOBAL, BOTH));
    CHECK(journal.Progress.Remaining == 1 && !journal.Progress.Intent);
    CHECK(resume(&journal, 0, 1) == RDCUB_OK && restore.Action[0] == RDCUB_UNDO_ALREADY_OLD);
    CHECK(setup());
    n = journal.Plan.Count;
    journal.Progress.Phase = RDCUB_COMMITTED;
    applied = journal.Progress.Remaining = n;
    obs.Sources = 0;
    obs.SourceCount = 0;
    CHECK(resume(&journal, 0, 1) == RDCUB_OK && restore.Action[0] == RDCUB_UNDO_WRITE_OLD);
    CHECK(!step(RDCUB_CLOSE, GLOBAL, BOTH));
    CHECK(!step(RDCUB_REMOVE_MIRROR, GLOBAL, BOTH));
    fault = n - 1;
    CHECK(resume(&journal, 0, 1) == RDCUB_RECOVERY && restore.Conflict == n &&
          restore.Action[0] == 0 && restore.Action[n - 1] == RDCUB_UNDO_CONFLICT);
    fault = 0;
    CHECK(resume(&journal, 0, 1) == RDCUB_RECOVERY && restore.Conflict == 1 &&
          restore.Action[n - 1] == RDCUB_UNDO_WRITE_OLD);
    fault = GLOBAL;
    foreign = 3;
    CHECK(journal.Plan.Op[3].Target.Kind == RDCUB_KEY);
    CHECK(resume(&journal, 0, 1) == RDCUB_RECOVERY && restore.Conflict == 4);
    foreign = GLOBAL;
    unread = n - 1;
    CHECK(resume(&journal, 0, 1) == RDCUB_RECOVERY && diag.Reason == RDCUB_OBSERVATION_BAD);
    unread = GLOBAL;
    CHECK(resume(0, 0, 1) == RDCUB_REFUSED && diag.Reason == RDCUB_COPIES);
    CHECK(RdcubRestorePlan(&journal, 0, wrongVolume, obs.Os, obs.Width, 1, current,
                           &journal, &restore, &diag) == RDCUB_REFUSED);
    CHECK(RdcubRestorePlan(&journal, 0, obs.Volume, RDCUB_OS_98SE, obs.Width, 1, current,
                           &journal, &restore, &diag) == RDCUB_REFUSED);
    copy = journal;
    copy.Transaction[0] ^= 1;
    CHECK(resume(&journal, &copy, 1) == RDCUB_REFUSED && diag.Reason == RDCUB_COPIES);
    copy = journal;
    copy.PlanHash[0] ^= 1;
    CHECK(resume(&journal, &copy, 1) == RDCUB_REFUSED && diag.Reason == RDCUB_COPIES);
    copy = journal;
    copy.Progress.Phase = RDCUB_READY;
    copy.Progress.Remaining = 0;
    CHECK(resume(&journal, &copy, 1) == RDCUB_REFUSED && diag.Reason == RDCUB_COPIES);
    copy = journal;
    copy.Plan.Count = 0;
    CHECK(resume(&copy, &journal, 1) == RDCUB_OK && restore.Copy == RDCUB_COPY_MIRROR);
}

static void givebackRestore(void)
{
    unsigned i;
    CHECK(setup());
    rows[0] = binding;
    memset(&rows[1], 0, sizeof(rows[1]));
    rows[1].Target.Kind = RDCUB_GIVEBACK;
    strcpy(rows[1].Target.Path, "INF\\OTHER\\PRIOR.INF");
    obs.Rows = rows;
    obs.RowCount = 2;
    CHECK(RdcubPlan(&obs, 0, &journal.Plan, &diag) == RDCUB_OK);
    CHECK(RdcubJournalBegin(&journal.Plan, transaction, wire, sizeof(wire), &journal));
    for (i = 0; i < journal.Plan.Count; ++i) {
        const RDCUB_OP *o = &journal.Plan.Op[i];
        if (o->Target.Kind != RDCUB_GIVEBACK) continue;
        CHECK(o->Backup == i + 1 && o->Old.Present && o->Old.Type == 3 &&
              !memcmp(&o->Old, &o->New, sizeof(o->Old)));
        journal.Progress.Phase = RDCUB_COMMITTED;
        applied = journal.Progress.Remaining = journal.Plan.Count;
        CHECK(resume(&journal, 0, 1) == RDCUB_OK && restore.Action[i] == RDCUB_UNDO_ALREADY_OLD);
        fault = i;
        CHECK(resume(&journal, 0, 1) == RDCUB_RECOVERY && restore.Conflict == i + 1 &&
              restore.Action[i] == RDCUB_UNDO_CONFLICT);
        break;
    }
    CHECK(i < journal.Plan.Count);
}

static void sha256KnownAnswer(void)
{
    static const RDCUB_HASH expected = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
        0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
        0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
    };
    RDCUB_HASH hash;
    RdcubSha256((const unsigned char *)"abc", 3, hash);
    CHECK(!memcmp(hash, expected, sizeof(hash)));
}

typedef struct {
    unsigned Writes, Saved, Removed, Reserved, FailWrite, ForeignWrite;
    unsigned Checked, ChangedAt, FailMirrorAt, MirrorUnavailable, FailBackup;
    unsigned RecreateKey;
    int ReserveResult;
    unsigned FileSize, MirrorSize;
    unsigned char File[16384], Mirror[16384];
    RDCUB_STATE State[RDCUB_MAX_OPS];
    unsigned char Backup[RDCUB_MAX_OPS];
} SIM_IO;
static SIM_IO sim;
static RDCUB_JOURNAL active, recovered;

static unsigned simIndex(const RDCUB_TARGET *target)
{
    unsigned i;
    for (i = 0; i < journal.Plan.Count; ++i) {
        const RDCUB_TARGET *t = &journal.Plan.Op[i].Target;
        if (t->Kind == target->Kind && !strcmp(t->Path, target->Path) &&
            !strcmp(t->Name, target->Name)) return i;
    }
    return RDCUB_MAX_OPS;
}

static int simRead(const void *ctx, const RDCUB_TARGET *target, RDCUB_STATE *state)
{
    const SIM_IO *s = (const SIM_IO *)ctx;
    unsigned i = simIndex(target);
    if (i == RDCUB_MAX_OPS) return 0;
    *state = s->State[i];
    return 1;
}

static int simFresh(void *ctx, RDCUB_HASH hash)
{
    (void)ctx;
    memcpy(hash, journal.PlanHash, sizeof(RDCUB_HASH));
    return 1;
}

static int simReserve(void *ctx)
{
    SIM_IO *s = (SIM_IO *)ctx;
    ++s->Reserved;
    return s->ReserveResult;
}

static int simSave(void *ctx, unsigned slot, const unsigned char *raw, size_t n)
{
    SIM_IO *s = (SIM_IO *)ctx;
    static RDCUB_JOURNAL checkpoint;
    if (!n || n > sizeof(s->File)) return 0;
    if (slot == RDCUB_COPY_FILE) {
        memcpy(s->File, raw, n);
        s->FileSize = (unsigned)n;
    } else {
        ++s->Saved;
        if (s->FailMirrorAt && s->Saved >= s->FailMirrorAt &&
            (s->Saved == s->FailMirrorAt || s->MirrorUnavailable)) return 0;
        memcpy(s->Mirror, raw, n);
        s->MirrorSize = (unsigned)n;
        if (s->RecreateKey && RdcubJournalUnpack(raw, n, &checkpoint) &&
            checkpoint.Progress.Phase == RDCUB_UNDO && !checkpoint.Progress.Intent &&
            checkpoint.Progress.Remaining == s->RecreateKey - 1) {
            unsigned i = s->RecreateKey - 1;
            s->State[i] = journal.Plan.Op[i].New;
            s->RecreateKey = 0;
        }
    }
    return 1;
}

static int simSaveBackup(void *ctx, const RDCUB_OP *op)
{
    SIM_IO *s = (SIM_IO *)ctx;
    if (s->FailBackup) return 0;
    s->Backup[op->Backup - 1] = 1;
    return 1;
}

static int simBackup(void *ctx, const RDCUB_OP *op)
{
    SIM_IO *s = (SIM_IO *)ctx;
    return s->Backup[op->Backup - 1];
}

static int simSource(void *ctx, const RDCUB_INPUT *input)
{
    SIM_IO *s = (SIM_IO *)ctx;
    (void)input;
    return ++s->Checked != s->ChangedAt;
}

static int simWrite(void *ctx, const RDCUB_OP *op, int undo)
{
    SIM_IO *s = (SIM_IO *)ctx;
    unsigned i = simIndex(&op->Target);
    if (i == RDCUB_MAX_OPS) return 0;
    CHECK(s->FileSize && s->MirrorSize);
    CHECK(!op->Backup || s->Backup[op->Backup - 1]);
    s->State[i] = undo ? op->Old : op->New;
    ++s->Writes;
    if (s->Writes == s->ForeignWrite) s->State[i].Bytes[0] ^= 1;
    return s->Writes != s->FailWrite;
}

static int simRemove(void *ctx, const RDCUB_JOURNAL *j)
{
    SIM_IO *s = (SIM_IO *)ctx;
    CHECK(j->Progress.Phase == RDCUB_CLOSED);
    s->MirrorSize = 0;
    ++s->Removed;
    return 1;
}

static void simReset(void)
{
    unsigned i;
    memset(&sim, 0, sizeof(sim));
    for (i = 0; i < journal.Plan.Count; ++i)
        sim.State[i] = journal.Plan.Op[i].Old;
}

static void simRestored(void)
{
    unsigned i;
    CHECK(sim.Removed == 1 && !sim.MirrorSize);
    CHECK(RdcubJournalUnpack(sim.File, sim.FileSize, &copy));
    CHECK(copy.Progress.Phase == RDCUB_CLOSED);
    for (i = 0; i < journal.Plan.Count; ++i)
        CHECK(!memcmp(&sim.State[i], &journal.Plan.Op[i].Old, sizeof(RDCUB_STATE)));
}

static void transactionIo(void)
{
    static const RDCUB_TRANSACTION_IO io = {
        &sim, simRead, simFresh, simReserve, simSave, simSaveBackup,
        simBackup, simSource, simWrite, simRemove
    };
    RDCUB_TRANSACTION_IO undo = io;
    unsigned i;
    CHECK(setup());
    simReset();
    sim.ChangedAt = 1;
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_REFUSED);
    CHECK(!sim.Reserved && !sim.Writes);

    simReset();
    sim.ReserveResult = RDCUB_REFUSED;
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_REFUSED);
    CHECK(!sim.Writes && !sim.FileSize && !sim.MirrorSize);

    simReset();
    sim.ReserveResult = RDCUB_RECOVERY;
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_RECOVERY);
    CHECK(!sim.Writes && !sim.Removed);
    simReset();
    sim.ChangedAt = journal.Plan.Source.Count + 1;
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_ROLLED_BACK);
    CHECK(!sim.Writes && sim.Reserved == 1 && sim.Backup[0]);
    simRestored();

    simReset();
    sim.FailBackup = 1;
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_ROLLED_BACK);
    CHECK(!sim.Writes);
    simRestored();

    for (i = 1; i <= journal.Plan.Count; ++i) {
        simReset();
        sim.FailWrite = i;
        CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                          wire, sizeof(wire), &active) == RDCUB_ROLLED_BACK);
        simRestored();
    }
    for (i = 1; i <= 2 + 2 * journal.Plan.Count; ++i) {
        simReset();
        sim.FailMirrorAt = i;
        CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                          wire, sizeof(wire), &active) == RDCUB_ROLLED_BACK);
        simRestored();
    }

    simReset();
    sim.FailWrite = sim.ForeignWrite = 1;
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_RECOVERY);
    CHECK(sim.Writes == 1 && !sim.Removed && sim.Backup[0]);

    simReset();
    sim.FailMirrorAt = 3;
    sim.MirrorUnavailable = 1;
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_RECOVERY);
    CHECK(sim.Writes == 1 && !sim.Removed && sim.Backup[0]);
    CHECK(RdcubJournalUnpack(sim.File, sim.FileSize, &copy));
    CHECK(RdcubJournalUnpack(sim.Mirror, sim.MirrorSize, &recovered));
    CHECK(!copy.Progress.Intent && copy.Progress.Remaining == 1);
    CHECK(recovered.Progress.Intent && !recovered.Progress.Remaining);
    sim.MirrorUnavailable = 0;
    undo.CheckSource = 0;
    undo.Fresh = 0;
    CHECK(RdcubUndo(&undo, &copy, &recovered, obs.Volume, obs.Os, obs.Width, 1,
                     wire, sizeof(wire), &active) == RDCUB_OK);
    CHECK(sim.Writes == 2);
    simRestored();
    sim.MirrorUnavailable = 1;
    sim.FailMirrorAt = sim.Saved + 1;
    CHECK(RdcubUndo(&undo, &copy, 0, obs.Volume, obs.Os, obs.Width, 0,
                     wire, sizeof(wire), &active) == RDCUB_OK);
    CHECK(!sim.MirrorSize && sim.Writes == 2);
    sim.FileSize = 0;
    CHECK(RdcubUndo(&undo, 0, &copy, obs.Volume, obs.Os, obs.Width, 0,
                     wire, sizeof(wire), &active) == RDCUB_OK);
    CHECK(sim.FileSize && !sim.MirrorSize && sim.Writes == 2);
    CHECK(RdcubJournalUnpack(sim.File, sim.FileSize, &recovered) &&
          recovered.Progress.Phase == RDCUB_CLOSED);


    simReset();
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_RESTART);
    CHECK(sim.Writes == journal.Plan.Count);
    CHECK(RdcubUndo(&undo, &active, 0, obs.Volume, obs.Os, obs.Width, 0,
                     wire, sizeof(wire), &copy) == RDCUB_REFUSED);
    CHECK(!sim.Removed);
    sim.State[0].Bytes[0] ^= 1;
    CHECK(RdcubUndo(&undo, &active, 0, obs.Volume, obs.Os, obs.Width, 1,
                     wire, sizeof(wire), &copy) == RDCUB_RECOVERY);
    CHECK(!sim.Removed);

    simReset();
    CHECK(RdcubApply(&io, &journal.Plan, journal.PlanHash, transaction,
                      wire, sizeof(wire), &active) == RDCUB_RESTART);
    for (i = journal.Plan.Count; i > 0; --i)
        if (journal.Plan.Op[i - 1].Target.Kind == RDCUB_KEY) break;
    CHECK(i != 0);
    sim.RecreateKey = i;
    CHECK(RdcubUndo(&undo, &active, 0, obs.Volume, obs.Os, obs.Width, 1,
                     wire, sizeof(wire), &copy) == RDCUB_RECOVERY);
    CHECK(!sim.RecreateKey && !sim.Removed);
}

int main(void)
{
    int ready = setup();
    CHECK(ready);
    if (ready) {
        roundtrip();
        boundaries();
        conflicts();
        givebackRestore();
    }
    sha256KnownAnswer();
    transactionIo();
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
