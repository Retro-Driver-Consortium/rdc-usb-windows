/* test_jrn.c - the upgrade's journal (src/installer/rdcu_inst_jrn.c; design
 * record 0002, sections 6.6, 6.7 and 6.9): the write-ahead order, the
 * states, the boot marker, the trigger, the attempts and the result, on a
 * fixture that keeps what is visible apart from what is on the disk. A
 * write is visible at once and on the disk only once flushed (the store by
 * its Flush, a target by its Durable); a power loss keeps the disk alone.
 * An interruption can be made before any call of JRN_IO or JRN_OPS, and
 * the sweeps below make one before every call in turn, then start the
 * machine again and let the trigger take the journal up, as section 6.7
 * says the next start does. This project's own suite. */

#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_jrn.h"

#define SLOTS   48
#define SLOTTXT 2048
#define TARGETS 4

typedef struct SLOT {
    char Name[16];
    int Vis, Disk;
    char VisT[SLOTTXT];
    char DiskT[SLOTTXT];
} SLOT;

typedef struct FIXT {
    SLOT S[SLOTS];
    int KeyVis, KeyDisk;            /* the store's key                  */
    char TName[TARGETS][64];
    char TVis[TARGETS][64];
    char TDisk[TARGETS][64];
    int Marker;                     /* made; deleted at the next start  */
    int Trigger;
    int ResultSet;
    char Result[600];
    int OursRemoved;
    /* injections */
    int FailFlush;                  /* the n-th Flush fails (0 none)    */
    int Flushes;
    int FailDurable;
    int FailApplyNew;
    int ClearDeviceOnApply;
    int ReadOther;                  /* Read gives other data            */
    int GetHeadUnread;
    int ExistsUnread;
    int Check;                      /* 1 passes                         */
    int Remove;                     /* 1, 2, or 0 left                  */
    int ReadBack;
    int CrashInCheck;               /* the finishing step faults there  */
    int DevBoot;                    /* a device given its driver works
                                       only after the next start        */
    int TriggerUnread;
    int TriggerSetFails;
    int OpsCalls;                   /* JRN_OPS calls made                */
    int UndoRead;
    int UndoApplied;
    char Log[12000];
    int FailRemovalMarker;          /* removal has already queued a boot */
    int FailUndo0;                  /* putting t0 back fails             */
    int FailUndo1;                  /* putting t1 (the device) back fails */
    int FailAnyAt;                  /* any write to target i - 1 fails   */
    int DevNoBoot;                  /* a device install owes no restart  */
    int Removes;
    int OursDefer;                  /* RemoveOurs answers 3 (a Setup run) */
    long Calls;
    long CrashAt;                   /* the call before which power goes */
} FIXT;

static FIXT fx;
static jmp_buf crash;

static void tick(void)
{
    fx.Calls++;
    if (fx.CrashAt > 0 && fx.Calls == fx.CrashAt) {
        longjmp(crash, 1);
    }
}

static SLOT *slot(const char *name, int make)
{
    int i;

    for (i = 0; i < SLOTS; i++) {
        if ((fx.S[i].Vis || fx.S[i].Disk) && strcmp(fx.S[i].Name, name) == 0) {
            return &fx.S[i];
        }
    }
    if (!make) {
        return NULL;
    }
    for (i = 0; i < SLOTS; i++) {
        if (!fx.S[i].Vis && !fx.S[i].Disk) {
            strcpy(fx.S[i].Name, name);
            return &fx.S[i];
        }
    }
    return NULL;
}

static int f_exists(void *c)
{
    (void)c;
    tick();
    if (fx.ExistsUnread) {
        return JRN_UNREADABLE;
    }
    return fx.KeyVis ? JRN_PRESENT : JRN_ABSENT;
}

static int f_get(void *c, const char *name, char *buf, size_t cap)
{
    SLOT *s;

    (void)c;
    tick();
    if (fx.GetHeadUnread && strcmp(name, "Head") == 0) {
        return JRN_UNREADABLE;
    }
    s = slot(name, 0);
    if (!fx.KeyVis || s == NULL || !s->Vis) {
        return JRN_ABSENT;
    }
    if (strlen(s->VisT) + 1 > cap) {
        return JRN_UNREADABLE;
    }
    strcpy(buf, s->VisT);
    return JRN_PRESENT;
}

static int f_put(void *c, const char *name, const char *text)
{
    SLOT *s;

    (void)c;
    tick();
    s = slot(name, 1);
    if (s == NULL || strlen(text) + 1 > SLOTTXT) {
        return 0;
    }
    fx.KeyVis = 1;
    s->Vis = 1;
    strcpy(s->VisT, text);
    return 1;
}

static int f_flush(void *c)
{
    int i;

    (void)c;
    tick();
    if (fx.FailFlush != 0 && ++fx.Flushes == fx.FailFlush) {
        return 0;
    }
    fx.KeyDisk = fx.KeyVis;
    for (i = 0; i < SLOTS; i++) {
        fx.S[i].Disk = fx.S[i].Vis;
        strcpy(fx.S[i].DiskT, fx.S[i].VisT);
    }
    return 1;
}

static int f_drop(void *c)
{
    (void)c;
    tick();
    memset(fx.S, 0, sizeof(fx.S));
    fx.KeyVis = fx.KeyDisk = 0;
    return 1;
}

static int tidx(const char *t)
{
    int i;

    for (i = 0; i < TARGETS; i++) {
        if (strcmp(fx.TName[i], t) == 0) {
            return i;
        }
    }
    return -1;
}

static int f_read(void *c, int kind, const char *t, char *buf, size_t cap)
{
    int i = tidx(t);

    (void)c;
    (void)kind;
    tick();
    if (i < 0 || strlen(fx.TVis[i]) + 1 > cap) {
        return JRN_UNREADABLE;
    }
    if (fx.UndoApplied && fx.UndoRead == 1) {
        return JRN_UNREADABLE;
    }
    if (fx.UndoApplied && fx.UndoRead == 2) {
        strcpy(buf, "other");
        return JRN_PRESENT;
    }
    strcpy(buf, fx.ReadOther ? "other" : fx.TVis[i]);
    return JRN_PRESENT;
}

/* The new data of the fixture's changes is upper case, the former lower. */
static int isupper_text(const char *s)
{
    return s[0] >= 'A' && s[0] <= 'Z';
}

static int f_apply(void *c, int kind, const char *t, const char *data)
{
    int i = tidx(t);

    (void)c;
    tick();
    if (i < 0 || (fx.FailApplyNew && isupper_text(data)) ||
        (fx.FailAnyAt == i + 1) ||
        (fx.FailUndo0 && i == 0 && !isupper_text(data)) ||
        (fx.FailUndo1 && i == 1 && !isupper_text(data))) {
        return 0;
    }
    if (fx.ClearDeviceOnApply && kind == JRN_K_DEVICE && isupper_text(data)) {
        strcpy(fx.TVis[i], "-");
        return 0;
    }
    if (!isupper_text(data)) {
        fx.UndoApplied = 1;
    }
    strcpy(fx.TVis[i], data);
    if (kind == JRN_K_DEVICE && !fx.DevNoBoot) {
        fx.DevBoot = 1;
        return 2;
    }
    return 1;
}

static int f_durable(void *c, int kind, const char *t)
{
    int i = tidx(t);

    (void)c;
    (void)kind;
    tick();
    if (i < 0 || fx.FailDurable) {
        return 0;
    }
    strcpy(fx.TDisk[i], fx.TVis[i]);
    return 1;
}

static int f_marker(void *c) { (void)c; tick(); return fx.Marker ? JRN_PRESENT : JRN_ABSENT; }
static int f_mmake(void *c)
{
    (void)c;
    tick();
    if (fx.FailRemovalMarker) {
        return 0;
    }
    fx.Marker = 1;
    return 1;
}
static int f_mdrop(void *c) { (void)c; tick(); fx.Marker = 0; return 1; }
static int f_trig(void *c)
{
    (void)c;
    tick();
    if (fx.TriggerUnread) {
        return JRN_UNREADABLE;
    }
    return fx.Trigger ? JRN_PRESENT : JRN_ABSENT;
}

static int f_tset(void *c)
{
    (void)c;
    tick();
    if (fx.TriggerSetFails) {
        return 0;
    }
    fx.Trigger = 1;
    return 1;
}
static int f_tdel(void *c) { (void)c; tick(); fx.Trigger = 0; return 1; }

static int f_rget(void *c, char *buf, size_t cap)
{
    (void)c;
    tick();
    if (!fx.ResultSet) {
        return JRN_ABSENT;
    }
    if (strlen(fx.Result) + 1 > cap) {
        return JRN_UNREADABLE;
    }
    strcpy(buf, fx.Result);
    return JRN_PRESENT;
}

static int f_rput(void *c, const char *t)
{
    (void)c;
    tick();
    fx.ResultSet = 1;
    strcpy(fx.Result, t);
    return 1;
}

static int f_rdel(void *c) { (void)c; tick(); fx.ResultSet = 0; return 1; }
static void f_log(void *c, const char *l)
{
    (void)c;
    if (strlen(fx.Log) + strlen(l) + 2 < sizeof(fx.Log)) {
        strcat(fx.Log, l);
        strcat(fx.Log, "\n");
    }
}

static int o_check(void *c)
{
    (void)c;
    tick();
    fx.OpsCalls++;
    if (fx.CrashInCheck) {
        longjmp(crash, 1);
    }
    return fx.Check;
}
static int o_remove(void *c)
{
    (void)c;
    tick();
    fx.OpsCalls++;
    fx.Removes++;
    if (fx.FailRemovalMarker) {
        fx.Marker = 1;
    }
    return fx.Remove;
}

/* A device given back answers with a restart flag, and reads back working
 * only after the next start. */
static int o_readback(void *c)
{
    (void)c;
    tick();
    fx.OpsCalls++;
    return fx.ReadBack && !fx.DevBoot;
}
static int o_flushall(void *c) { (void)c; tick(); return 1; }
static int o_ours(void *c)
{
    (void)c;
    tick();
    if (fx.OursDefer) {
        return 3;
    }
    fx.OursRemoved = 1;
    return 1;
}

static void o_left(void *c, char *buf, size_t cap)
{
    (void)c;
    strncpy(buf, "xhci98.sys", cap - 1);
    buf[cap - 1] = '\0';
}

static JRN_IO io = {
    NULL, f_exists, f_get, f_put, f_flush, f_drop, f_read, f_apply, f_durable,
    f_marker, f_mmake, f_mdrop, f_trig, f_tset, f_tdel, f_rget, f_rput, f_rdel, f_log
};
static JRN_OPS ops = {
    NULL, o_check, o_remove, o_readback, o_flushall, o_ours, o_left, 0
};

static const char *const tnames[3] = { "SYSTEM\\Svc\\xhcihlpr|Start", "PCI\\VEN_1B21&DEV_1142\\4&1",
                                       "Software\\Run|xHCI98 USB Tree" };
static const char *const tformer[3] = { "d:0", "xhci98.inf|Xhci.Dev|3.6.0.0", "s:\"C:\\XHCI98\\XHCITR.EXE\" /tray" };
static const char *const tnew[3] = { "D:4", "Rdcuxhci.inf|Rdcu.Dev|0.1.0.0", "-" };
static const int tkind[3] = { JRN_K_VALUE, JRN_K_DEVICE, JRN_K_VALUE };

static void fresh(void)
{
    memset(&fx, 0, sizeof(fx));
    fx.Check = fx.Remove = fx.ReadBack = 1;
}

/* The fixture's targets: three changes of stage 1 (a service's start, a
 * device, the Run value), their names given to slots of TName. */
static void targets(void)
{
    int i;

    for (i = 0; i < 3; i++) {
        strcpy(fx.TName[i], tnames[i]);
        strcpy(fx.TVis[i], tformer[i]);
        strcpy(fx.TDisk[i], tformer[i]);
    }
}

static void entry(JRN_ENTRY *e, int i)
{
    memset(e, 0, sizeof(*e));
    e->Kind = tkind[i];
    strcpy(e->Target, tnames[i]);
    strcpy(e->Former, tformer[i]);
    strcpy(e->New, tnew[i]);
}

/* Power lost: what was not flushed is gone. The next start deletes the
 * boot marker. */
static void power_loss(void)
{
    int i;

    fx.KeyVis = fx.KeyDisk;
    for (i = 0; i < SLOTS; i++) {
        fx.S[i].Vis = fx.S[i].Disk;
        strcpy(fx.S[i].VisT, fx.S[i].DiskT);
    }
    for (i = 0; i < TARGETS; i++) {
        strcpy(fx.TVis[i], fx.TDisk[i]);
    }
}

static void boot(void)
{
    power_loss();
    fx.Marker = 0;
    fx.DevBoot = 0;
}

static JRN j;

/* Stage 1: begin, three changes, the commit. 1 when it got to the end. */
static int stage1(void)
{
    JRN_ENTRY e;
    int i;

    if (!inst_jrn_begin(&j, &io, &ops, "u1")) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        entry(&e, i);
        if (!inst_jrn_change(&j, &e)) {
            inst_jrn_rollback(&j, "a change failed");
            return 0;
        }
    }
    return inst_jrn_commit(&j);
}

static const char *disk_head(void)
{
    SLOT *s = slot("Head", 0);

    return (s != NULL && s->Disk) ? s->DiskT : "";
}

static int all_targets(const char *const *want)
{
    int i;

    for (i = 0; i < 3; i++) {
        if (strcmp(fx.TVis[i], want[i]) != 0 || strcmp(fx.TDisk[i], want[i]) != 0) {
            return 0;
        }
    }
    return 1;
}

/* The trigger at each start until the journal is closed; the outcomes
 * seen are or'ed into *seen as bits. */
static int recover(int starts, unsigned *seen)
{
    int i;
    int t = JRN_T_NONE;

    for (i = 0; i < starts; i++) {
        boot();
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        *seen |= 1u << t;
        if (t == JRN_T_NONE || t == JRN_T_DONE || t == JRN_T_ROLLED ||
            t == JRN_T_CLOSED || t == JRN_T_SPENT) {
            return t;
        }
    }
    return t;
}

static long stage1_calls(void)
{
    fresh();
    targets();
    stage1();
    return fx.Calls;
}

/* ---- the sweeps ------------------------------------------------------------- */

/* One interruption before every call of stage 1, then the starts. */
static void sweep_stage1(void)
{
    long total = stage1_calls();
    volatile long k;
    char what[160];

    CHECK(total > 30, "stage 1 makes its calls");
    printf("test_jrn: stage 1 interrupted before each of its %ld calls\n", total);
    for (k = 1; k <= total; k++) {
        unsigned seen = 0;
        int committed;
        int any;
        int t;

        fresh();
        targets();
        fx.CrashAt = k;
        if (setjmp(crash) == 0) {
            stage1();
        }
        fx.CrashAt = 0;
        power_loss();
        committed = strncmp(disk_head(), "committed;", 10) == 0;
        any = fx.KeyDisk;
        t = recover(6, &seen);
        sprintf(what, "stage 1 interrupted before call %ld: closed", k);
        CHECK(!fx.KeyVis && !fx.Trigger, what);
        if (committed) {
            sprintf(what, "stage 1 interrupted before call %ld, after its commit: "
                    "finished", k);
            CHECK(t == JRN_T_DONE && all_targets(tnew) && !fx.OursRemoved &&
                  strcmp(fx.Result, "u1;done; the log lists any xHCI98 "
                                    "settings that were changed") == 0, what);
        } else if (any) {
            sprintf(what, "stage 1 interrupted before call %ld: rolled back", k);
            CHECK(t == JRN_T_ROLLED && all_targets(tformer) && fx.OursRemoved &&
                  strncmp(fx.Result, "u1;put back: ", 13) == 0, what);
        } else {
            sprintf(what, "stage 1 interrupted before call %ld, nothing on the "
                    "disk: nothing changed", k);
            CHECK(t == JRN_T_NONE && all_targets(tformer) && !fx.ResultSet &&
                  !fx.OursRemoved, what);
        }
    }
}

/* One interruption before every call of stage 1, then a second before
 * every call of the first start's run; then the starts. */
static void sweep_twice(void)
{
    long total = stage1_calls();
    volatile long k;
    volatile long m;
    long checks0 = 0;
    long bad = 0;
    long said = 0;
    char what[160];

    for (k = 1; k <= total; k++) {
        for (m = 1; m < 400; m++) {
            unsigned seen = 0;
            int t;
            int committed;
            int any;

            fresh();
            targets();
            fx.CrashAt = k;
            if (setjmp(crash) == 0) {
                stage1();
            }
            fx.CrashAt = 0;
            power_loss();
            committed = strncmp(disk_head(), "committed;", 10) == 0;
            any = fx.KeyDisk;
            boot();
            fx.Calls = 0;
            fx.CrashAt = m;
            if (setjmp(crash) == 0) {
                inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
                fx.CrashAt = 0;
                break;      /* the run ended before call m: every m seen */
            }
            fx.CrashAt = 0;
            t = recover(8, &seen);
            checks0++;
            if (fx.KeyVis || fx.Trigger) {
                bad++;
            } else if (committed && !((t == JRN_T_DONE || t == JRN_T_CLOSED) &&
                                      all_targets(tnew))) {
                /* After the commit a run interrupted before its check is
                 * finished; one interrupted during a rollback the check
                 * began cannot arise: the check passes here. */
                bad++;
            } else if (!committed && any &&
                       !((t == JRN_T_ROLLED || t == JRN_T_CLOSED) &&
                         all_targets(tformer) && fx.OursRemoved)) {
                bad++;
            } else if (!any && !(t == JRN_T_NONE && all_targets(tformer))) {
                bad++;
            }
            if (bad > said && said < 5) {
                said = bad;
                printf("FAIL the pair %ld, %ld: outcome %d\n", k, m, t);
            }
        }
    }
    sprintf(what, "two interruptions, every pair tried (%ld): each closed as "
            "section 6.7 says", checks0);
    printf("test_jrn: %ld pairs of interruptions, stage 1 then the first start\n", checks0);
    CHECK(checks0 > 1000 && bad == 0, what);
}

/* After the commit and the restart, one interruption before every call of
 * the finish and its removals. */
static void sweep_finish(void)
{
    volatile long k;
    long total;
    unsigned seen;
    char what[160];

    fresh();
    targets();
    stage1();
    boot();
    fx.Calls = 0;
    inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    total = fx.Calls;
    printf("test_jrn: the finish interrupted before each of its %ld calls\n", total);
    for (k = 1; k <= total; k++) {
        int t;

        fresh();
        targets();
        stage1();
        boot();
        fx.Calls = 0;
        fx.CrashAt = k;
        if (setjmp(crash) == 0) {
            inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        }
        fx.CrashAt = 0;
        seen = 0;
        t = recover(6, &seen);
        sprintf(what, "the finish interrupted before call %ld: done, closed", k);
        CHECK((t == JRN_T_DONE || t == JRN_T_CLOSED) && !fx.KeyVis &&
              !fx.Trigger && all_targets(tnew) &&
              strcmp(fx.Result, "u1;done; the log lists any xHCI98 settings "
                                "that were changed") == 0, what);
    }
}

/* A check that fails, the rollback interrupted before every call. */
static void sweep_rollback(void)
{
    volatile long k;
    long total;
    long total2;
    char what[160];

    fresh();
    targets();
    stage1();
    boot();
    fx.Check = 0;
    fx.Calls = 0;
    inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    total = fx.Calls;
    printf("test_jrn: the rollback interrupted before each of its %ld calls\n", total);
    CHECK(fx.Marker && fx.Trigger && !fx.OursRemoved &&
          strncmp(disk_head(), "rolling back;", 13) == 0,
          "a failed check: the device put back owes a restart, this package kept");
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP) == JRN_T_RESTART &&
          !fx.OursRemoved, "before that restart: restart owed, nothing changed");
    boot();
    fx.Calls = 0;
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER) == JRN_T_ROLLED &&
          all_targets(tformer) && fx.OursRemoved,
          "after it: read back, this package removed, closed");
    total2 = fx.Calls;
    printf("test_jrn: the rollback's read-back after the restart interrupted "
           "before each of its %ld calls\n", total2);
    for (k = 1; k <= total2; k++) {
        unsigned seen = 0;
        int t;

        fresh();
        targets();
        stage1();
        boot();
        fx.Check = 0;
        inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        boot();
        fx.Calls = 0;
        fx.CrashAt = k;
        if (setjmp(crash) == 0) {
            inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        }
        fx.CrashAt = 0;
        t = recover(6, &seen);
        sprintf(what, "the read-back after the restart interrupted before call "
                "%ld: put back, closed", k);
        CHECK(!fx.KeyVis && !fx.Trigger && (t == JRN_T_ROLLED || t == JRN_T_CLOSED) &&
              all_targets(tformer) && fx.OursRemoved, what);
    }
    for (k = 1; k <= total; k++) {
        unsigned seen = 0;
        int t;

        fresh();
        targets();
        stage1();
        boot();
        fx.Check = 0;
        fx.Calls = 0;
        fx.CrashAt = k;
        if (setjmp(crash) == 0) {
            inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        }
        fx.CrashAt = 0;
        t = recover(6, &seen);
        sprintf(what, "the rollback interrupted before call %ld: put back, "
                "closed", k);
        CHECK(!fx.KeyVis && !fx.Trigger &&
              (t == JRN_T_ROLLED || t == JRN_T_CLOSED ||
               (t == JRN_T_DONE && all_targets(tnew))) &&
              (t == JRN_T_DONE || (all_targets(tformer) && fx.OursRemoved)), what);
    }
}

/* ---- cases ------------------------------------------------------------------- */

static unsigned head_attempts(void)
{
    const char *h = disk_head();
    const char *p = strchr(h, ';');
    unsigned a = 0;

    if (p == NULL) {
        return 999;
    }
    for (p++; *p >= '0' && *p <= '9'; p++) {
        a = a * 10 + (unsigned)(*p - '0');
    }
    return a;
}

static void cases(void)
{
    JRN_ENTRY e;
    JRN_ENTRY d;
    char buf[2048];
    char text[300];
    unsigned seen = 0;
    unsigned before;
    int i;
    int t;

    /* The boot marker: Setup opened five times before the restart. */
    fresh();
    targets();
    CHECK(stage1() == 1, "stage 1 commits");
    CHECK(fx.Marker && fx.Trigger && strncmp(disk_head(), "committed;0;", 12) == 0,
          "the commit: the marker, the trigger, committed with no attempt");
    CHECK(j.Restart == 1 && inst_jrn_exit(&j, JRN_T_DONE) == 3,
          "a device install's restart flag recorded as pending");
    for (i = 0; i < 5; i++) {
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP);
        CHECK(t == JRN_T_RESTART, "before the restart: restart owed");
    }
    CHECK(head_attempts() == 0 && fx.Removes == 0,
          "five runs before the restart charged nothing, changed nothing");
    CHECK(inst_jrn_exit(&j, JRN_T_RESTART) == 3, "restart owed: exit 3");
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_DONE && all_targets(tnew) && !fx.Trigger && !fx.KeyVis &&
          strcmp(fx.Result, "u1;done; the log lists any xHCI98 settings that "
                            "were changed") == 0,
          "after the restart: the finish, closed");
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP) == JRN_T_NONE,
          "then no journal");

    /* A change that fails each way stops the stage; the rollback. */
    for (i = 0; i < 4; i++) {
        fresh();
        targets();
        if (i == 0) {
            fx.FailApplyNew = 1;
        } else if (i == 1) {
            fx.FailDurable = 1;
        } else if (i == 2) {
            fx.FailFlush = 3;   /* begin's head, then the first entry's
                                   intended mark, then its done mark */
        }
        if (i == 3) {
            CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begin");
            fx.ReadOther = 1;
            entry(&e, 0);
            CHECK(inst_jrn_change(&j, &e) == 0, "a change that reads back other stops");
            fx.ReadOther = 0;
            t = inst_jrn_rollback(&j, "a change failed");
        } else {
            CHECK(stage1() == 0, "a failed change stops stage 1");
            t = -1;
        }
        if (i == 1) {
            /* The undo cannot be made durable either: both kept. */
            CHECK(fx.Trigger && fx.KeyVis &&
                  strncmp(disk_head(), "rollback failed;", 16) == 0 && !fx.OursRemoved,
                  "a change not made durable, its undo neither: rollback failed");
        } else {
            CHECK((t == -1 || t == JRN_T_ROLLED) && !fx.Trigger && !fx.KeyVis &&
                  all_targets(tformer) &&
                  strcmp(fx.Result, "u1;put back: a change failed") == 0,
                  "the failed change rolled back at once");
        }
    }
    CHECK(inst_jrn_exit(&j, JRN_T_ROLLED) == 2, "a rollback: exit 2");

    /* An entry found intended: the target holding the former data, the
     * new, and neither. */
    for (i = 0; i < 3; i++) {
        fresh();
        targets();
        CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begin");
        entry(&e, 0);
        fx.Calls = 0;
        fx.CrashAt = 5;     /* Put, Flush, Get; then Apply; crash before Read */
        if (setjmp(crash) == 0) {
            inst_jrn_change(&j, &e);
        }
        fx.CrashAt = 0;
        if (i == 0) {
            strcpy(fx.TVis[0], tformer[0]);
        } else if (i == 1) {
            strcpy(fx.TVis[0], tnew[0]);
        } else {
            strcpy(fx.TVis[0], "d:7");
        }
        strcpy(fx.TDisk[0], fx.TVis[0]);
        CHECK(strncmp(slot("E0001", 0)->DiskT, "vi", 2) == 0, "the entry is intended");
        fx.Marker = 0;
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        if (i < 2) {
            CHECK(t == JRN_T_ROLLED && strcmp(fx.TDisk[0], tformer[0]) == 0,
                  "intended, the target former or new: put back");
        } else {
            CHECK(t == JRN_T_RBFAILED && strcmp(fx.TDisk[0], "d:7") == 0 &&
                  fx.Trigger && !fx.OursRemoved,
                  "intended, the target neither: rollback failed, both kept");
        }
    }

    fresh();
    targets();
    stage1();
    fx.Remove = JRN_REMOVE_RESTART;
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_RESTART && j.State == JRN_S_CHECKED &&
          fx.Marker && fx.Trigger && !fx.ResultSet && fx.Removes == 1,
          "deferred removal preserves the checked journal and marks the boot");
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP);
    CHECK(t == JRN_T_RESTART && fx.Removes == 1 && head_attempts() == 0,
          "the same boot neither reruns deferred removal nor charges it");
    boot();
    fx.Remove = 1;
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_DONE && fx.Removes == 2 && !fx.Trigger && !fx.KeyVis,
          "restart resumes deferred removal and closes the journal");

    fresh();
    targets();
    stage1();
    boot();
    fx.Remove = JRN_REMOVE_RESTART;
    fx.FailRemovalMarker = 1;
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_UNREAD && fx.Marker && fx.Trigger,
          "failed marker creation preserves the already queued boot");
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP) == JRN_T_RESTART &&
          fx.Removes == 1, "removals wait until the queued boot");

    /* Removals that always fail: tried, then the attempts spent. */
    fresh();
    targets();
    stage1();
    fx.Remove = 0;
    for (i = 0; i < 4; i++) {
        boot();
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        CHECK(t == JRN_T_LEFT && fx.Trigger, "removals left: tried again");
    }
    CHECK(head_attempts() == 3, "the check's advance reset the counter once");
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_SPENT && !fx.Trigger && fx.KeyVis &&
          strcmp(fx.Result, "u1;stopped after 3 attempts; state checked; left: xhci98.sys") == 0,
          "spent: the result, the trigger gone, the journal kept");
    CHECK(inst_jrn_exit(&j, t) == 4, "spent: exit 4");
    fx.Removes = 0;
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP);
    CHECK(t == JRN_T_SPENT && fx.Removes == 0 && !fx.Trigger,
          "a Setup run over a spent journal changes nothing");
    CHECK(inst_jrn_offer(&j, 0) && fx.Trigger && !fx.ResultSet && head_attempts() == 0,
          "the offer accepted: one more budget, the trigger again");
    fx.Remove = 1;
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_DONE && !fx.KeyVis && !fx.Trigger, "then the removals end");

    /* A rollback whose read-back always fails: three attempts in all. */
    fresh();
    targets();
    stage1();
    fx.Check = 0;
    fx.ReadBack = 0;
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_REBOOT && head_attempts() == 0 && fx.Trigger && !fx.OursRemoved,
          "the rollback's first run: put back, the counter reset on the first "
          "entry, a restart owed before the read-back");
    CHECK(inst_jrn_exit(&j, t) == 3, "a restart the rollback asks for: exit 3");
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_RBFAILED && head_attempts() == 1 && fx.Trigger && !fx.OursRemoved,
          "after it, the read-back fails: rollback failed, both packages kept");
    for (i = 2; i <= 3; i++) {
        boot();
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        CHECK(t == JRN_T_RBFAILED && head_attempts() == (unsigned)i,
              "re-entering rolling back never resets the counter");
    }
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_SPENT && !fx.Trigger && !fx.OursRemoved &&
          strncmp(fx.Result, "u1;stopped after 3 attempts; state rollback failed", 50) == 0,
          "the failed rollback stopped after three attempts");

    /* A finishing step that faults at every start, in committed. */
    fresh();
    targets();
    stage1();
    for (i = 0; i < 4; i++) {
        boot();
        fx.CrashInCheck = 1;
        if (setjmp(crash) == 0) {
            inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        }
        fx.CrashInCheck = 0;
    }
    CHECK(strncmp(disk_head(), "committed;3;", 12) == 0,
          "three faulting finishes, each charged before its change");
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_SPENT && strncmp(fx.Result, "u1;stopped after 3 attempts; state committed", 44) == 0,
          "then spent, state committed");
    CHECK(inst_jrn_offer(&j, 1) && fx.Trigger, "the offer of the rollback instead");
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_REBOOT && !fx.OursRemoved, "then put back, a restart owed");
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_ROLLED && all_targets(tformer) && fx.OursRemoved,
          "then read back and rolled back");

    /* A device put back with a restart owed, then a later undo fails: the
     * restart stays owed; runs before it charge nothing and read nothing
     * back; after it the rollback goes on. */
    fresh();
    targets();
    stage1();
    boot();
    fx.Check = 0;
    fx.FailUndo0 = 1;
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_RBFAILED && fx.Marker && strstr(disk_head(), "b;") != NULL,
          "a device put back, a later undo failed: the restart still owed");
    fx.OpsCalls = 0;
    before = head_attempts();
    for (i = 0; i < 3; i++) {
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP);
        CHECK(t == JRN_T_RESTART, "a run before that restart: restart owed");
    }
    CHECK(fx.OpsCalls == 0 && head_attempts() == before && !fx.OursRemoved,
          "nothing read back, nothing charged before the restart");
    fx.FailUndo0 = 0;
    boot();
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_ROLLED && all_targets(tformer) && fx.OursRemoved,
          "after it: the rest put back, read back, rolled back");

    /* A device's reinstall that owes no restart: the marker taken back,
     * the read-back at once. */
    fresh();
    targets();
    stage1();
    boot();
    fx.Check = 0;
    fx.DevNoBoot = 1;
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_ROLLED && !fx.Marker && fx.OursRemoved && all_targets(tformer),
          "no restart owed by the reinstall: the marker taken back, rolled back at once");

    /* The rollback stopped part-way and taken up again before any restart
     * (the program ended, the machine still running): never read back
     * before the restart a device's reinstall may owe. */
    {
        volatile long k;
        volatile long bad = 0;
        volatile long tries = 0;

        for (k = 1; k < 200; k++) {
            int u;

            fresh();
            targets();
            stage1();
            boot();
            fx.Check = 0;
            fx.Calls = 0;
            fx.CrashAt = k;
            if (setjmp(crash) == 0) {
                inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
                fx.CrashAt = 0;
                break;
            }
            fx.CrashAt = 0;
            tries++;
            u = inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP);
            if (u != JRN_T_REBOOT && u != JRN_T_RESTART && u != JRN_T_UNREAD) {
                bad++;
            }
            if (fx.OursRemoved) {
                bad++;
            }
            boot();
            u = recover(6, &seen);
            if (!(u == JRN_T_ROLLED || u == JRN_T_CLOSED) || !all_targets(tformer) ||
                !fx.OursRemoved || fx.KeyVis || fx.Trigger) {
                bad++;
            }
        }
        sprintf(text, "the rollback stopped before each of its calls (%ld) and taken up "
                "before a restart: no read-back before it, closed after it", tries);
        printf("test_jrn: the rollback stopped before each of its %ld calls, taken "
               "up before the restart\n", tries);
        CHECK(tries > 20 && bad == 0, text);
    }

    /* The trigger not read, or not registered again: nothing changed. */
    for (i = 0; i < 2; i++) {
        fresh();
        targets();
        stage1();
        boot();
        if (i == 0) {
            fx.TriggerUnread = 1;
        } else {
            fx.Trigger = 0;
            fx.TriggerSetFails = 1;
        }
        fx.OpsCalls = 0;
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        CHECK(t == JRN_T_UNREAD && fx.OpsCalls == 0 && head_attempts() == 0 &&
              all_targets(tnew),
              i == 0 ? "the trigger not read: unread, nothing charged or done"
                     : "the trigger lost and not registered again: unread, "
                       "nothing charged or done");
    }

    /* Interrupted after the result's write, before the trigger's removal. */
    fresh();
    targets();
    stage1();
    boot();
    fx.Calls = 0;
    inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    {
        long total = fx.Calls;
        volatile long k;
        volatile int found = 0;

        for (k = 1; k <= total && !found; k++) {
            fresh();
            targets();
            stage1();
            boot();
            fx.Calls = 0;
            fx.CrashAt = k;
            if (setjmp(crash) == 0) {
                inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
            }
            fx.CrashAt = 0;
            if (fx.ResultSet && fx.Trigger) {
                found = 1;
                fx.Removes = 0;
                t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
                CHECK(t == JRN_T_CLOSED && !fx.Trigger && !fx.KeyVis && fx.Removes == 0,
                      "the result written, the trigger left: only the closing");
            }
        }
        CHECK(found, "the interruption between the result and the trigger made");
    }

    /* A result of another journal is not this one's. */
    fresh();
    targets();
    stage1();
    fx.ResultSet = 1;
    strcpy(fx.Result, "u0;done");
    boot();
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER) == JRN_T_DONE,
          "a result of another id: the finish runs");

    /* No head, a head of no known state: open, rolled back. */
    for (i = 0; i < 2; i++) {
        fresh();
        targets();
        stage1();
        if (i == 0) {
            memset(slot("Head", 0), 0, sizeof(SLOT));
        } else {
            strcpy(slot("Head", 0)->VisT, "sideways;0;;u1");
            strcpy(slot("Head", 0)->DiskT, "sideways;0;;u1");
        }
        boot();
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        if (t == JRN_T_REBOOT) {
            boot();
            t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        }
        CHECK(t == JRN_T_ROLLED && all_targets(tformer),
              i == 0 ? "no state: read as open, rolled back"
                     : "an unknown state: read as open, rolled back");
    }

    /* Not read: nothing changed. */
    fresh();
    targets();
    stage1();
    boot();
    fx.GetHeadUnread = 1;
    t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_UNREAD && strncmp(disk_head(), "committed;0;", 12) == 0 &&
          inst_jrn_exit(&j, t) == 5, "the head not read: nothing changed, exit 5");
    fx.GetHeadUnread = 0;
    fx.ExistsUnread = 1;
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER) == JRN_T_UNREAD,
          "the store not read: unread");

    /* No journal: the trigger's run removes its trigger; Setup's does not. */
    fresh();
    fx.Trigger = 1;
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP) == JRN_T_NONE && fx.Trigger,
          "no journal, a Setup run: the trigger not touched");
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER) == JRN_T_NONE && !fx.Trigger,
          "no journal, the trigger's run: its trigger removed");

    /* The trigger lost while the journal is open: registered again. */
    fresh();
    targets();
    stage1();
    fx.Remove = 0;
    boot();
    fx.Trigger = 0;
    CHECK(inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP) == JRN_T_LEFT && fx.Trigger,
          "a journal open, the trigger gone: registered again");

    /* begin over a journal; commit with an entry not done. */
    fresh();
    targets();
    CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begin");
    CHECK(!inst_jrn_begin(&j, &io, &ops, "u2"), "begin refused over a journal");
    fresh();
    targets();
    CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begin");
    entry(&e, 0);
    fx.FailDurable = 1;
    CHECK(!inst_jrn_change(&j, &e), "a change not made durable fails");
    fx.FailDurable = 0;
    CHECK(!inst_jrn_commit(&j), "the commit refused with an entry intended");
    CHECK(!fx.Marker, "and no marker made");

    /* Kept copies. */
    fresh();
    CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begin");
    CHECK(inst_jrn_keep(&j, "Services\\USB|XhciLogLevel|d:2") &&
          inst_jrn_keep(&j, "Services\\USB|XhciIdle|d:0"), "two copies kept");
    CHECK(inst_jrn_kept(&j, 2, buf, sizeof(buf)) == JRN_PRESENT &&
          strcmp(buf, "Services\\USB|XhciIdle|d:0") == 0 &&
          inst_jrn_kept(&j, 3, buf, sizeof(buf)) == JRN_ABSENT, "read back in order");

    /* The entry's text. */
    entry(&e, 2);
    strcpy(e.Former, "12:|a:b|3:x:");
    e.Mark = JRN_M_PENDING;
    CHECK(inst_jrn_encode(&e, buf, sizeof(buf)) && inst_jrn_decode(buf, &d) &&
          d.Kind == e.Kind && d.Mark == e.Mark && strcmp(d.Target, e.Target) == 0 &&
          strcmp(d.Former, e.Former) == 0 && strcmp(d.New, e.New) == 0,
          "an entry's text round trip, separators in its data");
    buf[strlen(buf) - 1] = '\0';
    CHECK(!inst_jrn_decode(buf, &d), "a cut entry does not parse");
    CHECK(!inst_jrn_decode("xd1:a0:0:", &d) && !inst_jrn_decode("vq1:a0:0:", &d) &&
          !inst_jrn_decode("vd1:a0:0:junk", &d), "a bad kind, mark or tail does not parse");
    CHECK(inst_jrn_encode(&e, buf, 8) == 0, "an entry too long for its buffer");

    /* The result's id. */
    CHECK(inst_jrn_result_id("u7;done", buf, sizeof(buf)) && strcmp(buf, "u7") == 0 &&
          !inst_jrn_result_id("done", buf, sizeof(buf)), "the result's id");

    /* The exit codes. */
    j.Restart = 0;
    CHECK(inst_jrn_exit(&j, JRN_T_NONE) == 0 && inst_jrn_exit(&j, JRN_T_DONE) == 0 &&
          inst_jrn_exit(&j, JRN_T_LEFT) == 4 && inst_jrn_exit(&j, JRN_T_RBFAILED) == 4 &&
          inst_jrn_exit(&j, JRN_T_CLOSED) == 0, "the exit codes");
    CHECK(strcmp(inst_jrn_state_name(JRN_S_RBFAILED), "rollback failed") == 0 &&
          strcmp(inst_jrn_state_name(JRN_S_ROLLING), "rolling back") == 0,
          "the states' names");
}

/* ---- WININIT.INI -------------------------------------------------------------- */

static void wininit(void)
{
    char out[512];

    CHECK(inst_jrn_wininit_add(NULL, "C:\\RDCUSB\\RDCUUPG.BOT", out, sizeof(out)) &&
          strcmp(out, "[rename]\r\nNUL=C:\\RDCUSB\\RDCUUPG.BOT\r\n") == 0,
          "no WININIT.INI: the section made");
    CHECK(inst_jrn_wininit_add("[x]\r\na=b", "C:\\R.BOT", out, sizeof(out)) &&
          strcmp(out, "[x]\r\na=b\r\n[rename]\r\nNUL=C:\\R.BOT\r\n") == 0,
          "no [rename]: appended after the last line");
    CHECK(inst_jrn_wininit_add("[Rename]\r\nNUL=C:\\OTHER.TMP\r\nC:\\A.SYS=C:\\A.TMP\r\n[z]\r\n",
                               "C:\\R.BOT", out, sizeof(out)) &&
          strcmp(out, "[Rename]\r\nNUL=C:\\R.BOT\r\nNUL=C:\\OTHER.TMP\r\n"
                      "C:\\A.SYS=C:\\A.TMP\r\n[z]\r\n") == 0,
          "an existing [rename]: the line added, another NUL= kept");
    CHECK(inst_jrn_wininit_add(" [rename] \r\nnul=c:\\r.bot\r\n", "C:\\R.BOT", out,
                               sizeof(out)) &&
          strcmp(out, " [rename] \r\nnul=c:\\r.bot\r\n") == 0,
          "the line already there: unchanged");
    CHECK(inst_jrn_wininit_add("[rename]", "C:\\R.BOT", out, sizeof(out)) &&
          strcmp(out, "[rename]\r\nNUL=C:\\R.BOT\r\n") == 0,
          "a [rename] with no line end");
    CHECK(inst_jrn_wininit_add("[rename]\r\n", "C:\\R.BOT", out, 10) == 0,
          "a text that does not fit");

    CHECK(inst_jrn_wininit_add_uas("[Rename]\r\nNUL=C:\\OTHER.TMP\r\n[z]\r\n",
                                 "C:\\RDCUAS.SYS", out, sizeof(out)) &&
          strcmp(out, "[Rename]\r\n;RDCUINST UAS delete C:\\RDCUAS.SYS\r\n"
                      "NUL=C:\\RDCUAS.SYS\r\nNUL=C:\\OTHER.TMP\r\n[z]\r\n") == 0 &&
          inst_jrn_wininit_uas_line(out, "C:\\RDCUAS.SYS") ==
              strstr(out, "NUL=C:\\RDCUAS.SYS"),
          "the owned pair is inserted into the existing section before other entries");
    CHECK(!inst_jrn_wininit_add_uas("[rename]\r\nnul=c:\\rdcuas.sys\r\n",
                                  "C:\\RDCUAS.SYS", out, sizeof(out)),
          "an existing plain NUL line cannot be adopted");
    strcpy(out, " [ReNaMe] \r\n;rDcUiNsT UaS DeLeTe c:\\rdcuas.sys \r\n"
                " \tNuL=c:\\rdcuas.sys \r\n");
    CHECK(inst_jrn_wininit_uas_line(out, "C:\\RDCUAS.SYS") == strstr(out, "NuL="),
          "section, marker and deletion match without regard to case");
    strcpy(out, "[rename]\r\n;RDCUINST UAS delete C:\\RDCUAS.SYS\r\n"
                "C:\\A.SYS=C:\\A.TMP\r\nNUL=C:\\RDCUAS.SYS\r\n");
    CHECK(!inst_jrn_wininit_uas_line(out, "C:\\RDCUAS.SYS"),
          "the marker and deletion must be adjacent");
    strcpy(out, "[other]\r\n;RDCUINST UAS delete C:\\RDCUAS.SYS\r\n"
                "NUL=C:\\RDCUAS.SYS\r\n[rename]\r\nNUL=C:\\RDCUAS.SYS\r\n");
    CHECK(!inst_jrn_wininit_uas_line(out, "C:\\RDCUAS.SYS"),
          "the marker and deletion must be in the rename section");
    strcpy(out, "[rename]\r\n;RDCUINST UAS delete C:\\OTHER.SYS\r\n"
                "NUL=C:\\RDCUAS.SYS\r\n");
    CHECK(!inst_jrn_wininit_uas_line(out, "C:\\RDCUAS.SYS"),
          "a marker cannot establish ownership of another file's deletion");

    /* The line taken out again; another file's line, another section's and
     * other lines kept. */
    CHECK(inst_jrn_wininit_drop("[rename]\r\nNUL=C:\\OTHER.TMP\r\nnul=c:\\windows\\system\\rdcufin.exe\r\n"
                                "C:\\A.SYS=C:\\A.TMP\r\n[x]\r\nNUL=C:\\WINDOWS\\SYSTEM\\RDCUFIN.EXE\r\n",
                                "C:\\WINDOWS\\SYSTEM\\RDCUFIN.EXE", out, sizeof(out)) &&
          strcmp(out, "[rename]\r\nNUL=C:\\OTHER.TMP\r\nC:\\A.SYS=C:\\A.TMP\r\n[x]\r\n"
                      "NUL=C:\\WINDOWS\\SYSTEM\\RDCUFIN.EXE\r\n") == 0,
          "the queued deletion taken out of [rename] alone");
    CHECK(inst_jrn_wininit_drop("[rename]\r\nNUL=C:\\OTHER.TMP\r\n", "C:\\R.EXE", out,
                                sizeof(out)) &&
          strcmp(out, "[rename]\r\nNUL=C:\\OTHER.TMP\r\n") == 0,
          "no line of ours: unchanged");
    CHECK(inst_jrn_wininit_drop("[rename]\r\nNUL=C:\\OTHER.TMP\r\n", "C:\\R.EXE", out, 8) == 0,
          "a text that does not fit");
}

/* ---- PendingFileRenameOperations -------------------------------------------- */

static void pending(void)
{
    /* \??\A to be deleted, \??\B renamed to \??\C, \??\D (ours) deleted. */
    static const char list[] = "\\??\\C:\\A.TMP\0\0\\??\\C:\\B.TMP\0!\\??\\C:\\C.SYS\0"
                               "\\??\\c:\\windows\\system32\\rdcufin.exe\0\0";
    static const char want[] = "\\??\\C:\\A.TMP\0\0\\??\\C:\\B.TMP\0!\\??\\C:\\C.SYS\0";
    static const char only[] = "\\??\\C:\\WINDOWS\\SYSTEM32\\RDCUFIN.EXE\0\0";
    static const char ren[] = "\\??\\C:\\WINDOWS\\SYSTEM32\\RDCUFIN.EXE\0!\\??\\C:\\R.EXE\0";
    char out[256];
    size_t n = 0;

    CHECK(inst_jrn_pending_drop(list, sizeof(list), "C:\\WINDOWS\\system32\\RDCUFIN.EXE",
                                out, sizeof(out), &n) &&
          n == sizeof(want) && memcmp(out, want, n) == 0,
          "our queued deletion taken out, the others kept in order");
    CHECK(inst_jrn_pending_drop(want, sizeof(want), "C:\\WINDOWS\\system32\\RDCUFIN.EXE",
                                out, sizeof(out), &n) &&
          n == sizeof(want) && memcmp(out, want, n) == 0,
          "none of ours: unchanged");
    CHECK(inst_jrn_pending_drop(only, sizeof(only), "C:\\WINDOWS\\SYSTEM32\\RDCUFIN.EXE",
                                out, sizeof(out), &n) && n == 0,
          "ours alone: nothing left, the value to be deleted");
    CHECK(inst_jrn_pending_drop(ren, sizeof(ren), "C:\\WINDOWS\\SYSTEM32\\RDCUFIN.EXE",
                                out, sizeof(out), &n) &&
          n == sizeof(ren) && memcmp(out, ren, n) == 0,
          "a rename of our path, not a deletion: kept");
    CHECK(inst_jrn_pending_drop("\\??\\C:\\A.TMP", 12, "C:\\X", out, sizeof(out), &n) == 0,
          "a source with no target: not parsed");
    CHECK(inst_jrn_pending_drop(list, sizeof(list), "C:\\X", out, 8, &n) == 0,
          "a list that does not fit");
}

/* This package's removal left by a Setup run to the finishing step at the
 * next start (design record 0056, section 7.2, Q1236). */
static void deferred(void)
{
    JRN_ENTRY e;
    int i;
    int k;
    int t;

    for (k = 0; k < 2; k++) {
        fresh();
        targets();
        CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begin");
        entry(&e, 0);
        CHECK(inst_jrn_change(&j, &e), "one change");
        fx.OursDefer = 1;
        t = inst_jrn_rollback(&j, "a change failed");
        CHECK(t == JRN_T_DEFER && inst_jrn_exit(&j, t) == 2,
              "a Setup run's rollback leaves this package's removal: exit 2");
        CHECK(strncmp(disk_head(), "rolled back;0;", 14) == 0 && fx.Trigger &&
              fx.KeyDisk && !fx.OursRemoved && !fx.ResultSet &&
              strcmp(fx.TDisk[0], tformer[0]) == 0,
              "rolled back on the disk, the trigger and the journal kept, "
              "this package kept, no result");
        for (i = 0; i < 4; i++) {
            if (i == 2) {
                fx.Trigger = 0;
            }
            t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_SETUP);
            CHECK(t == JRN_T_RESTART && inst_jrn_exit(&j, t) == 3,
                  "a Setup run finding it rolled back: restart, exit 3");
            CHECK(fx.Trigger, "the trigger registered again where missing");
        }
        CHECK(head_attempts() == 0 && !fx.OursRemoved,
              "Setup runs charged nothing and removed nothing");
        fx.OursDefer = 0;
        if (k == 1) {
            /* A controller found on another driver at the next start: not
             * read back, so this package is not removed. */
            fx.ReadBack = 0;
        }
        boot();
        t = inst_jrn_take_up(&j, &io, &ops, JRN_BY_TRIGGER);
        if (k == 0) {
            CHECK(t == JRN_T_ROLLED && fx.OursRemoved && !fx.Trigger &&
                  !fx.KeyVis && strcmp(fx.Result, "u1;put back: a change failed") == 0,
                  "the next start: read back again, this package removed, closed");
        } else {
            CHECK(t == JRN_T_RBFAILED && !fx.OursRemoved && fx.Trigger &&
                  fx.KeyVis && strncmp(disk_head(), "rollback failed;1;", 18) == 0,
                  "the next start: not read back again: rollback failed, both kept");
        }
    }
}

static void undo_lines(void)
{
    int n;

    for (n = 0; n < 3; n++) {
        fresh();
        targets();
        CHECK(stage1(), "stage 1 before the diagnostic undo");
        fx.Log[0] = '\0';
        fx.UndoApplied = 0;
        fx.FailUndo0 = n == 0;
        fx.UndoRead = n;
        CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_RBFAILED,
              "every injected undo failure leaves both packages");
        CHECK(strstr(fx.Log, n == 0 ? "upgrade rollback: apply failed: " :
                            n == 1 ? "upgrade rollback: unreadable: " :
                                     "upgrade rollback: different: ") != NULL,
              "failed Apply, unreadable read-back and different read-back are distinct");
        CHECK(strstr(fx.Log, "upgrade rollback: Apply outcome ") &&
              strstr(fx.Log, "upgrade rollback: expected: "),
              "each put-back says its Apply outcome and expected value");
        if (n == 2) {
            CHECK(strstr(fx.Log, "upgrade rollback: read back: other") != NULL,
                  "different binding says the actual value as well");
        }
    }
}

/* xHCI98's registrations put back last, only once every device reads back
 * on xHCI98, and taken out again when a rollback stops short (design
 * record 0056, section 10; the maintainers: "Devices first + safety net";
 * issue 0089). The fixture's Run value, t2, is the late entry. */
static int late_run(void *c, int kind, const char *target)
{
    (void)c;
    return kind == JRN_K_VALUE && strcmp(target, tnames[2]) == 0;
}

/* The same entry journalled as a key (kind other), as the uninstall entry
 * and msconfig's copy are. */
static int late_key(void *c, int kind, const char *target)
{
    (void)c;
    return kind == JRN_K_OTHER && strcmp(target, tnames[2]) == 0;
}

/* JRN_OPS.Theirs for the fixture: data another program wrote starts
 * "other". */
static int theirs_fx(void *c, int kind, const char *target, const char *data)
{
    (void)c;
    (void)kind;
    (void)target;
    return strncmp(data, "other", 5) != 0;
}

/* JRN_OPS.Sweep for the fixture: counts its calls; fails while
 * sweepFail is set. */
static int sweepCalls;
static int sweepFail;

static int sweep_fx(void *c)
{
    (void)c;
    sweepCalls++;
    return !sweepFail;
}

/* Where the log says what, NULL when it does not. */
static const char *log_at(const char *what)
{
    return strstr(fx.Log, what);
}

static void late_registrations(void)
{
    JRN_OPS late = ops;
    int t;

    late.Late = late_run;

    /* A device that is not put back: the Run value stays taken out. */
    fresh();
    targets();
    CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun with the late entry");
    j.Ops = &late;
    {
        JRN_ENTRY e;
        int i;

        for (i = 0; i < 3; i++) {
            entry(&e, i);
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
    }
    CHECK(inst_jrn_commit(&j), "committed");
    fx.Log[0] = '\0';
    fx.FailUndo1 = 1;
    t = inst_jrn_rollback(&j, "the check after the restart failed");
    CHECK(t == JRN_T_RBFAILED, "the device not put back: rollback failed");
    CHECK(strcmp(fx.TVis[2], tnew[2]) == 0 && strcmp(fx.TDisk[2], tnew[2]) == 0,
          "xHCI98's Tree value never put back over this package's drivers");
    CHECK(strstr(fx.Log, "put back: Software\\Run") == NULL,
          "and not put back first, as the reverse order did");

    /* The safety net: a Run value an earlier attempt put back first (the
     * earlier order, no late entry) is taken out again. */
    fresh();
    targets();
    CHECK(stage1(), "stage 1 under the earlier order");
    fx.FailUndo1 = 1;
    CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_RBFAILED &&
          strcmp(fx.TVis[2], tformer[2]) == 0,
          "the earlier order: the Run value put back before the device failed");
    j.Ops = &late;
    fx.Log[0] = '\0';
    t = inst_jrn_rollback(&j, NULL);
    CHECK(t == JRN_T_RBFAILED && strcmp(fx.TVis[2], tnew[2]) == 0 &&
          strcmp(fx.TDisk[2], tnew[2]) == 0 &&
          strstr(fx.Log, "taken out again") != NULL,
          "the next attempt takes it out again, durably, and says so");
    fx.FailUndo1 = 0;
    fx.DevNoBoot = 1;
    fx.DevBoot = 0;
    t = inst_jrn_rollback(&j, NULL);
    CHECK(t == JRN_T_ROLLED && all_targets(tformer) && fx.OursRemoved,
          "once the device is back: everything put back, rolled back");

    /* The safety net cut by a power loss before each of its calls: the
     * next starts still end with everything put back. */
    {
        long k;
        int done = 0;
        int tries;

        for (k = 1; !done && k < 200; k++) {
            fresh();
            targets();
            CHECK(stage1(), "stage 1 under the earlier order");
            fx.FailUndo1 = 1;
            (void)inst_jrn_rollback(&j, "fixture");
            j.Ops = &late;
            fx.Calls = 0;
            fx.CrashAt = k;
            if (setjmp(crash) == 0) {
                (void)inst_jrn_rollback(&j, NULL);
                done = 1;
            }
            fx.CrashAt = 0;
            boot();
            fx.FailUndo1 = 0;
            fx.DevNoBoot = 1;
            t = JRN_T_NONE;
            for (tries = 0; tries < 3 && t != JRN_T_ROLLED; tries++) {
                fx.DevBoot = 0;
                t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
            }
            CHECK(t == JRN_T_ROLLED && all_targets(tformer),
                  "the safety net cut at any call: put back whole later");
        }
        CHECK(done, "the safety net ran to its end within the sweep");
    }

    /* The safety net leaves a registration someone wrote since: only
     * xHCI98's own, as journalled, is taken out again. */
    fresh();
    targets();
    CHECK(stage1(), "stage 1 under the earlier order");
    fx.FailUndo1 = 1;
    CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_RBFAILED &&
          strcmp(fx.TVis[2], tformer[2]) == 0,
          "the earlier order: the Run value put back first");
    strcpy(fx.TVis[2], "other");
    strcpy(fx.TDisk[2], "other");
    j.Ops = &late;
    fx.Log[0] = '\0';
    t = inst_jrn_rollback(&j, NULL);
    CHECK(t == JRN_T_RBFAILED && strcmp(fx.TVis[2], "other") == 0 &&
          strcmp(fx.TDisk[2], "other") == 0 &&
          log_at("not taken out again, changed since: ") != NULL &&
          log_at("taken out again, the drivers") == NULL,
          "a replacement registration is left as it is, and said");
    fx.FailUndo1 = 0;

    /* Rolled back, then the last attempt's read-back fails and is cut at
     * any call: the spent closing still leaves the Run value taken out. */
    {
        long k;
        int done = 0;
        int tries;

        for (k = 1; !done && k < 200; k++) {
            fresh();
            targets();
            fx.DevNoBoot = 1;
            fx.OursDefer = 1;
            CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun");
            {
                JRN_ENTRY e;
                int i;

                for (i = 0; i < 3; i++) {
                    entry(&e, i);
                    CHECK(inst_jrn_change(&j, &e), "stage 1's change");
                }
            }
            CHECK(inst_jrn_commit(&j), "committed");
            CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_DEFER,
                  "rolled back, removal deferred");
            for (tries = 1; tries < JRN_ATTEMPTS; tries++) {
                CHECK(inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER) ==
                          JRN_T_DEFER, "an attempt that defers the removal");
            }
            fx.ReadBack = 0;
            fx.Calls = 0;
            fx.CrashAt = k;
            if (setjmp(crash) == 0) {
                t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
                done = 1;
            }
            fx.CrashAt = 0;
            if (!done) {
                boot();
                t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
                if (t != JRN_T_SPENT) {
                    /* Cut before this attempt was charged: it runs whole. */
                    CHECK(t == JRN_T_RBFAILED, "the last attempt run again");
                    t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
                }
            } else {
                CHECK(t == JRN_T_RBFAILED, "the last attempt's read-back failed");
                t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
            }
            CHECK(t == JRN_T_SPENT && strcmp(fx.TVis[2], tnew[2]) == 0 &&
                  strcmp(fx.TDisk[2], tnew[2]) == 0,
                  "the last attempt cut at any call: spent, the Run value out");
        }
        CHECK(done, "the last attempt ran to its end within the sweep");
    }

    /* The safety net failing at the spent closing: the trigger kept, so
     * the next start tries it again; once it takes the Run value out, the
     * journal closes spent. */
    fresh();
    targets();
    CHECK(stage1(), "stage 1 under the earlier order");
    fx.FailUndo1 = 1;
    CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_RBFAILED &&
          strcmp(fx.TVis[2], tformer[2]) == 0,
          "the earlier order: the Run value put back first");
    fx.FailAnyAt = 3;
    t = JRN_T_NONE;
    {
        int tries;

        for (tries = 0; tries < 6 && t != JRN_T_LEFT; tries++) {
            boot();
            fx.Log[0] = '\0';
            t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
        }
    }
    CHECK(t == JRN_T_LEFT && fx.Trigger &&
          strcmp(fx.TVis[2], tformer[2]) == 0 &&
          log_at("registrations not all taken out") != NULL,
          "spent with the Run value not taken out: the trigger kept");
    CHECK(strstr(fx.Result, "not taken out yet; tried again at the next start")
              != NULL, "and the result says so");
    fx.FailAnyAt = 0;
    boot();
    t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_SPENT && !fx.Trigger &&
          strcmp(fx.TVis[2], tnew[2]) == 0 && strcmp(fx.TDisk[2], tnew[2]) == 0,
          "the next start takes it out, then closes spent");
    CHECK(strstr(fx.Result, "Tree and uninstall entry removed") != NULL &&
          strstr(fx.Result, "not taken out yet") == NULL,
          "the result written again: the registrations removed");
    fx.FailUndo1 = 0;

    /* The safety net's sweep (a Tree value no entry names) failing at
     * the spent closing: the trigger kept and the result says so; once it
     * succeeds, the journal closes spent. */
    {
        JRN_OPS sw = late;
        int tries;

        sw.Sweep = sweep_fx;
        fresh();
        targets();
        CHECK(stage1(), "stage 1 under the earlier order");
        fx.FailUndo1 = 1;
        CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_RBFAILED &&
              strcmp(fx.TVis[2], tformer[2]) == 0,
              "the earlier order: the Run value put back first");
        sweepCalls = 0;
        sweepFail = 1;
        t = JRN_T_NONE;
        for (tries = 0; tries < 6 && t != JRN_T_LEFT; tries++) {
            boot();
            fx.Log[0] = '\0';
            t = inst_jrn_take_up(&j, &io, &sw, JRN_BY_TRIGGER);
        }
        CHECK(t == JRN_T_LEFT && fx.Trigger && sweepCalls > 0 &&
              strcmp(fx.TVis[2], tnew[2]) == 0,
              "the sweep failing: the trigger kept, the Run value out");
        CHECK(strstr(fx.Result, "not taken out yet; tried again at the next "
                                "start") != NULL,
              "and the result says so");
        sweepFail = 0;
        sweepCalls = 0;
        boot();
        t = inst_jrn_take_up(&j, &io, &sw, JRN_BY_TRIGGER);
        CHECK(t == JRN_T_SPENT && !fx.Trigger && sweepCalls == 1 &&
              strstr(fx.Result, "Tree and uninstall entry removed") != NULL,
              "the sweep succeeding: closed spent, the result written again");
        fx.FailUndo1 = 0;
    }

    /* Rolled back, this package's removal deferred, then the Run value
     * written by someone else: the next attempt leaves it. */
    fresh();
    targets();
    fx.DevNoBoot = 1;
    fx.OursDefer = 1;
    CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun");
    {
        JRN_ENTRY e;
        int i;

        for (i = 0; i < 3; i++) {
            entry(&e, i);
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
    }
    CHECK(inst_jrn_commit(&j), "committed");
    CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_DEFER, "rolled back, deferred");
    strcpy(fx.TVis[2], "other");
    strcpy(fx.TDisk[2], "other");
    fx.OursDefer = 0;
    fx.Log[0] = '\0';
    t = inst_jrn_rollback(&j, NULL);
    CHECK(t == JRN_T_ROLLED && strcmp(fx.TVis[2], "other") == 0 &&
          log_at("changed since it was put back; left: ") != NULL,
          "a registration written since the rollback is left as it is");

    /* A key (the uninstall entry) put back only in part by an earlier
     * attempt reads as neither its former nor its new data: the safety net
     * takes it out all the same; a value would be left. */
    {
        JRN_OPS lk = ops;
        JRN_ENTRY e;
        int i;

        lk.Late = late_key;
        fresh();
        targets();
        CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begun under the earlier order");
        for (i = 0; i < 3; i++) {
            entry(&e, i);
            if (i == 2) {
                e.Kind = JRN_K_OTHER;
            }
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
        CHECK(inst_jrn_commit(&j), "committed");
        fx.FailUndo1 = 1;
        CHECK(inst_jrn_rollback(&j, "fixture") == JRN_T_RBFAILED &&
              strcmp(fx.TVis[2], tformer[2]) == 0,
              "the earlier order: the key put back first");
        strcpy(fx.TVis[2], "partial");
        strcpy(fx.TDisk[2], "partial");
        j.Ops = &lk;
        fx.Log[0] = '\0';
        t = inst_jrn_rollback(&j, NULL);
        CHECK(t == JRN_T_RBFAILED && strcmp(fx.TVis[2], tnew[2]) == 0 &&
              strcmp(fx.TDisk[2], tnew[2]) == 0 &&
              log_at("taken out again, the drivers") != NULL,
              "a key put back in part is taken out again whole");

        /* The same key, written since by another program (Theirs says
         * so): left as it is. */
        fresh();
        targets();
        CHECK(inst_jrn_begin(&j, &io, &ops, "u1"), "begun under the earlier order");
        for (i = 0; i < 3; i++) {
            entry(&e, i);
            if (i == 2) {
                e.Kind = JRN_K_OTHER;
            }
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
        CHECK(inst_jrn_commit(&j), "committed");
        fx.FailUndo1 = 1;
        (void)inst_jrn_rollback(&j, "fixture");
        strcpy(fx.TVis[2], "other program");
        strcpy(fx.TDisk[2], "other program");
        lk.Theirs = theirs_fx;
        j.Ops = &lk;
        fx.Log[0] = 0;
        t = inst_jrn_rollback(&j, NULL);
        CHECK(t == JRN_T_RBFAILED && strcmp(fx.TVis[2], "other program") == 0 &&
              log_at("changed since: ") != NULL,
              "a key another program wrote since is left");
        fx.FailUndo1 = 0;

        /* A whole rollback, the key deleted by stage 1 and since written
         * by another program: left as it is. */
        fresh();
        targets();
        fx.DevNoBoot = 1;
        CHECK(inst_jrn_begin(&j, &io, &lk, "u1"), "begun");
        for (i = 0; i < 3; i++) {
            entry(&e, i);
            if (i == 2) {
                e.Kind = JRN_K_OTHER;
            }
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
        CHECK(inst_jrn_commit(&j), "committed");
        strcpy(fx.TVis[2], "other program");
        strcpy(fx.TDisk[2], "other program");
        fx.Log[0] = 0;
        t = inst_jrn_rollback(&j, "fixture");
        CHECK(t == JRN_T_ROLLED && strcmp(fx.TVis[2], "other program") == 0 &&
              strcmp(fx.TVis[1], tformer[1]) == 0,
              "a rollback leaves a key another program wrote, the rest put back");
        j.Ops = &ops;
    }

    /* Devices first, the registration after the read-back. */
    fresh();
    targets();
    fx.DevNoBoot = 1;
    CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun");
    {
        JRN_ENTRY e;
        int i;

        for (i = 0; i < 3; i++) {
            entry(&e, i);
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
    }
    CHECK(inst_jrn_commit(&j), "committed");
    fx.Log[0] = '\0';
    fx.ReadBack = 0;
    t = inst_jrn_rollback(&j, "fixture");
    CHECK(t == JRN_T_RBFAILED && strcmp(fx.TVis[1], tformer[1]) == 0 &&
          strcmp(fx.TVis[2], tnew[2]) == 0,
          "a device not reading back on xHCI98: the Run value stays out");
    fx.ReadBack = 1;
    fx.Log[0] = '\0';
    t = inst_jrn_rollback(&j, NULL);
    CHECK(t == JRN_T_ROLLED && all_targets(tformer),
          "read back: the Run value put back, rolled back");

    /* A device put back with a restart owed: the Run value waits for the
     * read-back after the restart. */
    fresh();
    targets();
    CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun");
    {
        JRN_ENTRY e;
        int i;

        for (i = 0; i < 3; i++) {
            entry(&e, i);
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
    }
    CHECK(inst_jrn_commit(&j), "committed");
    fx.Log[0] = '\0';
    t = inst_jrn_rollback(&j, "fixture");
    CHECK(t == JRN_T_REBOOT && strcmp(fx.TVis[1], tformer[1]) == 0 &&
          strcmp(fx.TVis[2], tnew[2]) == 0,
          "the device back with a restart owed: the Run value still out");
    boot();
    fx.Log[0] = '\0';
    t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_ROLLED && all_targets(tformer) &&
          log_at("put back: Software\\Run") != NULL &&
          log_at("put back: PCI") == NULL,
          "after the restart: read back, then the Run value put back alone");

    /* A late entry put back with its mark not yet written (power lost),
     * then a start whose read-back fails: the safety net takes it out
     * again though its mark still says done. */
    {
        long k;
        int seen = 0;

        for (k = 1; k < 120; k++) {
            fresh();
            targets();
            fx.DevNoBoot = 1;
            CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun");
            {
                JRN_ENTRY e;
                int i;

                for (i = 0; i < 3; i++) {
                    entry(&e, i);
                    CHECK(inst_jrn_change(&j, &e), "stage 1's change");
                }
            }
            CHECK(inst_jrn_commit(&j), "committed");
            fx.Calls = 0;
            fx.CrashAt = k;
            if (setjmp(crash) == 0) {
                (void)inst_jrn_rollback(&j, "fixture");
                fx.CrashAt = 0;
                break;
            }
            fx.CrashAt = 0;
            boot();
            if (strcmp(fx.TDisk[2], tformer[2]) != 0) {
                continue;       /* the Run value not put back before the cut */
            }
            seen = 1;
            fx.ReadBack = 0;
            t = inst_jrn_take_up(&j, &io, &late, JRN_BY_TRIGGER);
            /* A cut after the journal was closed leaves nothing to take
             * up: the rollback had ended whole. */
            CHECK((t == JRN_T_RBFAILED && strcmp(fx.TVis[2], tnew[2]) == 0) ||
                  ((t == JRN_T_CLOSED || t == JRN_T_NONE) &&
                   all_targets(tformer)),
                  "put back, cut, then a read-back that fails: taken out again");
        }
        CHECK(seen, "a cut after the Run value was put back was made");
    }

    /* Rolled back, this package's removal left to the next start, then the
     * Run value found taken out (a cut safety net): the next read-back puts
     * it back before the journal closes. */
    fresh();
    targets();
    fx.DevNoBoot = 1;
    fx.OursDefer = 1;
    CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun");
    {
        JRN_ENTRY e;
        int i;

        for (i = 0; i < 3; i++) {
            entry(&e, i);
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
    }
    CHECK(inst_jrn_commit(&j), "committed");
    t = inst_jrn_rollback(&j, "fixture");
    CHECK(t == JRN_T_DEFER && all_targets(tformer), "rolled back, removal deferred");
    strcpy(fx.TVis[2], tnew[2]);
    strcpy(fx.TDisk[2], tnew[2]);
    fx.OursDefer = 0;
    t = inst_jrn_rollback(&j, NULL);
    CHECK(t == JRN_T_ROLLED && all_targets(tformer),
          "rolled back state: the Run value put back again before closing");

    /* In one run: the device, then the service's start, then the Run
     * value, though the Run value was journalled last and the start
     * first. */
    fresh();
    targets();
    fx.DevNoBoot = 1;
    CHECK(inst_jrn_begin(&j, &io, &late, "u1"), "begun");
    {
        JRN_ENTRY e;
        int i;

        for (i = 0; i < 3; i++) {
            entry(&e, i);
            CHECK(inst_jrn_change(&j, &e), "stage 1's change");
        }
    }
    CHECK(inst_jrn_commit(&j), "committed");
    fx.Log[0] = '\0';
    t = inst_jrn_rollback(&j, "fixture");
    CHECK(t == JRN_T_ROLLED && all_targets(tformer) &&
          log_at("put back: PCI") != NULL &&
          log_at("put back: SYSTEM") != NULL &&
          log_at("put back: Software\\Run") != NULL &&
          log_at("put back: PCI") < log_at("put back: SYSTEM") &&
          log_at("put back: SYSTEM") < log_at("put back: Software\\Run"),
          "one run: every other entry in reverse order, the Run value last");
}

/* The removals' done result names the UAS drives Windows reinstalled
 * (design record 0056, section 11). */
static void said_drives(void *c, char *buf, size_t cap)
{
    (void)c;
    if (cap > 40) {
        strcpy(buf, "UAS drive X reinstalled by Windows");
    }
}

static void said_result(void)
{
    JRN_OPS said = ops;
    int t;

    said.Said = said_drives;
    fresh();
    targets();
    CHECK(stage1(), "stage 1");
    boot();
    t = inst_jrn_take_up(&j, &io, &said, JRN_BY_TRIGGER);
    CHECK(t == JRN_T_DONE &&
          strcmp(fx.Result, "u1;done; the log lists any xHCI98 settings that "
                            "were changed; UAS drive X reinstalled by "
                            "Windows") == 0,
          "the done result names the drive Windows reinstalled");
}

static void unbound_device(void)
{
    JRN_ENTRY e;
    JRN_OPS setupx = ops;
    int scenario;
    int outcome;

    setupx.RestoreUnbound = 1;
    for (scenario = 0; scenario < 4; scenario++) {
        fresh();
        targets();
        fx.DevNoBoot = fx.ClearDeviceOnApply = 1;
        CHECK(inst_jrn_begin(&j, &io, scenario == 3 ? &ops : &setupx, "u1"),
              "begin a device install that will clear the binding");
        entry(&e, 1);
        CHECK(!inst_jrn_change(&j, &e) && strcmp(fx.TVis[1], "-") == 0,
              "a failed device install leaves an intended entry and no binding");
        if (scenario == 1) {
            strcpy(fx.TVis[1], "other");
        }
        fx.UndoRead = scenario == 2 ? 2 : 0;
        outcome = inst_jrn_rollback(&j, "stage 1 did not complete");
        if (scenario == 0) {
            CHECK(outcome == JRN_T_ROLLED && strcmp(fx.TDisk[1], tformer[1]) == 0 &&
                  fx.OursRemoved && strstr(fx.Log, "upgrade rollback: put back:"),
                  "SetupX rollback reinstalls and verifies the former binding");
        } else {
            CHECK(outcome == JRN_T_RBFAILED && !fx.OursRemoved && fx.Trigger &&
                  fx.UndoApplied == (scenario == 2) &&
                  strstr(fx.Log, "upgrade rollback: put back:") == NULL,
                  "a third binding, failed read-back or non-SetupX empty binding stays open");
        }
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    undo_lines();
    late_registrations();
    said_result();
    unbound_device();
    cases();
    deferred();
    wininit();
    pending();
    sweep_stage1();
    sweep_finish();
    sweep_rollback();
    sweep_twice();
    /* The same interruptions with the Run value put back last. */
    ops.Late = late_run;
    sweep_rollback();
    sweep_twice();
    ops.Late = NULL;
    printf("test_jrn: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
