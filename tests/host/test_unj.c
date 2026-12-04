/* Faults on both sides of each uninstall journal call, including replay. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_unj.h"

#define DIR "C:\\RDCUSB"
#define COMMAND "C:\\RDCUSB\\RDCUINST.EXE /uninstall"
#define ID "first"
#define OS "5.0"
#define OWNER "0000002A-01DB0102-12131415"
#define NEW_OWNER "0000002A-01DB0102-12131416"

static const char *const names[] = {
    "Version", "State", "Id", "Dir", "Command", "Os",
    "Attempts", "Armed", "Gate", "Queue", "UasOnly", "Owner", "RunChanging"
};
#define SLOTS (sizeof(names) / sizeof(names[0]))

typedef struct STORE {
    int Exists;
    char Values[SLOTS][UNJ_COMMAND];
    unsigned int ValuesSet;
    char Result[256];
} STORE;

typedef struct FIXTURE {
    STORE Visible;
    STORE Disk;
    char Marker[UNJ_ID];
    char TriggerId[UNJ_ID];
    int MarkerQueued;
    int MarkerQueueUnreadable;
    const char *UnreadableValue;
    int Trigger;
    int UserCleaned;
    char Comment[128];
    int CloseCalls;
    int CloseCode;
    int FailWrite;
    int FailReadback;
    int FailRestore;
    int RetirementFailure;
    int ProgramQueued;
    int Program;
    int RunCalls;
    int VerifyCalls;
    int RunCode;
    int UasStillThere;
    int Queue;
    int Verify;
    int Unreadable;
    int TriggerFailure;
    int UserFailure;
    int CommentFailure;
    int Events;
    int Fault;
    int LockCalls;
    int WaitCalls;
    int Busy;
    int OwnerAlive;
    int StaleCleared;
} FIXTURE;

static FIXTURE f;
static FIXTURE before;
static UNJ j;
static jmp_buf fault;

static void tick(void)
{
    if (++f.Events == f.Fault) {
        longjmp(fault, 1);
    }
}

static unsigned int slot(const char *name)
{
    unsigned int i;

    for (i = 0; i < SLOTS; i++) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    abort();
    return 0;
}

static int exists(void *ctx)
{
    int r = f.Unreadable ? UNJ_UNREADABLE : f.Visible.Exists;

    (void)ctx;
    tick();
    tick();
    return r;
}

static int get(void *ctx, const char *name, char *buf, size_t cap)
{
    unsigned int i = slot(name);
    int r = UNJ_ABSENT;

    (void)ctx;
    tick();
    if (f.UnreadableValue && strcmp(name, f.UnreadableValue) == 0) {
        return UNJ_UNREADABLE;
    }
    if (strcmp(name, "State") == 0 && f.FailReadback &&
        strncmp(f.Visible.Values[i], "resuming", 8) == 0) {
        f.FailReadback = 0;
        return UNJ_UNREADABLE;
    }
    if (f.Visible.ValuesSet & (1U << i)) {
        if (strlen(f.Visible.Values[i]) >= cap) {
            r = UNJ_UNREADABLE;
        } else {
            strcpy(buf, f.Visible.Values[i]);
            r = UNJ_PRESENT;
        }
    }
    tick();
    return r;
}

static int put(void *ctx, const char *name, const char *value)
{
    unsigned int i = slot(name);

    (void)ctx;
    tick();
    if (strcmp(name, "State") == 0 && f.FailWrite &&
        strncmp(value, "resuming", 8) == 0) {
        f.FailWrite = 0;
        return 0;
    }
    if (strcmp(name, "State") == 0 && f.FailRestore &&
        strcmp(value, "pending") == 0) {
        return 0;
    }
    f.Visible.Exists = 1;
    f.Visible.ValuesSet |= 1U << i;
    strcpy(f.Visible.Values[i], value);
    tick();
    return 1;
}

static int flush(void *ctx)
{
    (void)ctx;
    tick();
    f.Disk = f.Visible;
    tick();
    return 1;
}

static int drop(void *ctx)
{
    (void)ctx;
    tick();
    memset(f.Visible.Values, 0, sizeof(f.Visible.Values));
    f.Visible.ValuesSet = 0;
    f.Visible.Exists = 0;
    f.Disk = f.Visible;
    tick();
    return 1;
}

static int marker_drop(void *ctx)
{
    (void)ctx;
    tick();
    if (f.MarkerQueueUnreadable) {
        return 0;
    }
    f.MarkerQueued = 0;
    tick();
    f.Marker[0] = '\0';
    tick();
    return 1;
}

static int marker_make(void *ctx, const char *id)
{
    if (!marker_drop(ctx)) {
        return 0;
    }
    tick();
    strcpy(f.Marker, id);
    tick();
    f.MarkerQueued = 1;
    tick();
    return 1;
}

static int marker(void *ctx, const char *id)
{
    int r = !f.Marker[0] ? UNJ_ABSENT :
            strcmp(f.Marker, id) == 0 ? UNJ_PRESENT : UNJ_FOREIGN;

    (void)ctx;
    tick();
    tick();
    return r;
}

static int trigger_set(void *ctx, const char *id)
{
    (void)ctx;
    tick();
    if (f.TriggerFailure) {
        return 0;
    }
    f.Program = f.Trigger = 1;
    f.ProgramQueued = 0;
    tick();
    strcpy(f.TriggerId, id);
    tick();
    return 1;
}

static int trigger_del(void *ctx)
{
    (void)ctx;
    tick();
    if (f.RetirementFailure) {
        return 0;
    }
    f.Trigger = 0;
    f.TriggerId[0] = '\0';
    tick();
    f.ProgramQueued = f.Program;
    tick();
    return 1;
}

static int trigger(void *ctx, const char *id)
{
    int r = !f.Trigger ? UNJ_ABSENT : !f.TriggerId[0] ? UNJ_NO_ID :
            strcmp(f.TriggerId, id) == 0 ? UNJ_PRESENT : UNJ_FOREIGN;

    (void)ctx;
    tick();
    tick();
    return r;
}

static int result_get(void *ctx, char *buf, size_t cap)
{
    int r = UNJ_ABSENT;

    (void)ctx;
    tick();
    if (f.Visible.Result[0] && strlen(f.Visible.Result) < cap) {
        strcpy(buf, f.Visible.Result);
        r = UNJ_PRESENT;
    }
    tick();
    return r;
}

static int result_put(void *ctx, const char *value)
{
    (void)ctx;
    tick();
    strcpy(f.Visible.Result, value);
    tick();
    return 1;
}

static int result_del(void *ctx)
{
    (void)ctx;
    tick();
    f.Visible.Result[0] = f.Disk.Result[0] = '\0';
    tick();
    return 1;
}

static int comment_put(void *ctx, const char *value)
{
    (void)ctx;
    tick();
    if (f.CommentFailure) {
        return 0;
    }
    strcpy(f.Comment, value);
    tick();
    return 1;
}

static int comment_clear(void *ctx)
{
    return comment_put(ctx, "");
}

static int user_clean(void *ctx)
{
    (void)ctx;
    tick();
    if (!f.UserFailure) {
        f.UserCleaned++;
    }
    tick();
    return !f.UserFailure;
}

static int queue_read(void *ctx, const char *dir, char *buf, size_t cap)
{
    (void)ctx;
    (void)dir;
    (void)cap;
    tick();
    strcpy(buf, f.Queue > 0 ? DIR "\\rdcuas.sys" : "");
    tick();
    return f.Queue >= 0;
}

static void say(void *ctx, const char *line)
{
    (void)ctx;
    if (strstr(line, "cleared stale intent before the first change")) {
        f.StaleCleared++;
    }
    tick();
    tick();
}

static int owner_alive(void *ctx, const char *owner)
{
    (void)ctx;
    return strcmp(owner, OWNER) == 0 ? f.OwnerAlive : 0;
}

static int run(void *ctx, const UNJ *record, const char **gate)
{
    (void)ctx;
    tick();
    CHECK(record->State == UNJ_RESUMING &&
          (strcmp(f.Disk.Values[slot("State")], "resuming") == 0 ?
           f.Disk.Values[slot("Attempts")][0] :
           f.Disk.Values[slot("State")][9]) == '0' + record->Attempts,
          "a durable attempt precedes the phases");
    f.RunCalls++;
    *gate = record->UasOnly ? "uas" : "device";
    if (record->UasOnly && f.UasStillThere) {
        tick();
        return INST_EXIT_RESTART;
    }
    tick();
    return f.RunCode;
}

static int verify(void *ctx, const UNJ *record)
{
    (void)ctx;
    (void)record;
    tick();
    f.VerifyCalls++;
    tick();
    return f.Verify;
}

static int machine_close(void *ctx, const UNJ *record)
{
    (void)ctx;
    tick();
    (void)record;
    f.CloseCalls++;
    tick();
    return f.CloseCode;
}

static const UNJ_IO io = {
    NULL, exists, get, put, flush, drop, marker_make, marker_drop, marker,
    trigger_set, trigger_del, trigger, result_get, result_put, result_del,
    comment_put, comment_clear, user_clean, queue_read, say, owner_alive
};
static const UNJ_OPS ops = { NULL, run, verify, machine_close };

static void reset(void)
{
    memset(&f, 0, sizeof(f));
    f.Verify = 1;
    f.RunCode = f.CloseCode = INST_EXIT_DONE;
}

static int intent(const char *id)
{
    return inst_unj_intent(&j, &io, UNJ_ABSENT, id, DIR, COMMAND, OS, OWNER);
}

static int resume(const char *dir, const char *cmd)
{
    inst_unj_load(&j, &io);
    return inst_unj_resume(&j, &io, &ops, OS, dir, cmd);
}

static void power_on(void)
{
    f.Fault = 0;
    f.Visible = f.Disk;
    f.OwnerAlive = 0;
    if (f.ProgramQueued) {
        f.Program = 0;
        f.ProgramQueued = 0;
    }
    if (f.MarkerQueued) {
        f.Marker[0] = '\0';
        f.MarkerQueued = 0;
    }
}

static void pending(void)
{
    CHECK(intent(ID), "intent is saved");
    CHECK(inst_unj_arm_exit(&j, &io, "uas") == INST_EXIT_RESTART,
          "arming returns exit 3");
}

static void intended_recovery(void)
{
    reset();
    f.Visible.Exists = UNJ_EMPTY;
    CHECK(inst_unj_load(&j, &io) == UNJ_INTENDED &&
          inst_unj_check_intent(&j, &io) == 0 && !f.Visible.Exists &&
          f.StaleCleared == 1, "Setup clears a key left before the first intent value");

    reset();
    CHECK(intent(ID) && j.OwnIntent && !j.Changing &&
          !strcmp(j.Owner, OWNER) && !strcmp(f.Marker, ID),
          "intent records owner identity and a boot marker before changes");
    CHECK(inst_unj_abort_intent(&j, &io) && !f.Visible.Exists &&
          !f.Marker[0] && !f.MarkerQueued, "a pre-change exit cleans its own intent");

    reset();
    CHECK(intent(ID), "intent before a same-boot crash");
    f.OwnerAlive = 1;
    inst_unj_load(&j, &io);
    CHECK(inst_unj_check_intent(&j, &io) == 1 && !intent("blocked") &&
          inst_unj_abort_intent(&j, &io) && f.Visible.Exists &&
          !strcmp(j.Id, ID) && !f.StaleCleared,
          "Setup and uninstall refuse a live owner without removing its intent");
    f.OwnerAlive = -1;
    CHECK(inst_unj_check_intent(&j, &io) == 1,
          "same-boot marker keeps an intent whose owner cannot be queried");
    marker_drop(NULL);
    f.OwnerAlive = 1;
    CHECK(inst_unj_check_intent(&j, &io) == 1,
          "a matching live owner is recognized even without its marker");
    f.OwnerAlive = 0;
    CHECK(inst_unj_check_intent(&j, &io) == 0 && j.State == UNJ_NONE &&
          !f.Visible.Exists && f.StaleCleared == 1 &&
          inst_unj_setup(&j, &io, DIR, 0) == 0,
          "Setup logs and clears a dead owner's uncheckpointed intent");
    f.Queue = 1;
    CHECK(inst_unj_setup(&j, &io, DIR, 0) == 2,
          "Setup still refuses an owned queued deletion after clearing intent");

    reset();
    CHECK(intent(ID) && intent("fresh") && !j.Changing && j.OwnIntent &&
          f.StaleCleared == 1 && !strcmp(f.Marker, "fresh"),
          "uninstall clears the stale intent and starts a fresh one");

    reset();
    CHECK(intent(ID), "intent before reboot");
    power_on();
    f.OwnerAlive = -1;
    inst_unj_load(&j, &io);
    CHECK(inst_unj_check_intent(&j, &io) == 0 && !f.Visible.Exists &&
          f.StaleCleared == 1, "a reboot clears an uncheckpointed intent");

    reset();
    CHECK(intent(ID) && inst_unj_changing(&j, &io) &&
          !strcmp(f.Disk.Values[slot("RunChanging")], "1") &&
          inst_unj_abort_intent(&j, &io) && f.Visible.Exists,
          "the first-change checkpoint is durable and prevents exit cleanup");
    f.OwnerAlive = 1;
    CHECK(inst_unj_check_intent(&j, &io) == 1 && !intent("blocked"),
          "a checkpointed intent with a live owner is still in flight");
    power_on();
    inst_unj_load(&j, &io);
    CHECK(inst_unj_check_intent(&j, &io) == 0 && j.Changing &&
          inst_unj_setup(&j, &io, DIR, 0) == 2 && !f.StaleCleared,
          "Setup directs a crashed, checkpointed removal to uninstall");
    CHECK(inst_unj_intent(&j, &io, UNJ_ABSENT, "adopted", DIR, COMMAND, OS,
                          NEW_OWNER) &&
          j.Changing && !j.OwnIntent && !strcmp(j.Owner, NEW_OWNER) &&
          !strcmp(j.Id, "adopted") && inst_unj_abort_intent(&j, &io) &&
          f.Visible.Exists && !f.Trigger,
          "uninstall adopts the checkpoint across owner replacement and cancellation");

    reset();
    CHECK(intent(ID), "intent for a legacy record");
    f.Visible.ValuesSet &= ~(1U << slot("Owner"));
    marker_drop(NULL);
    inst_unj_load(&j, &io);
    CHECK(inst_unj_check_intent(&j, &io) == 0 && f.Visible.Exists &&
          inst_unj_setup(&j, &io, DIR, 0) == 2 && !f.StaleCleared,
          "ownerless intent is kept for explicit uninstall");

    reset();
    pending();
    put(NULL, "State", "intended");
    f.Visible.ValuesSet &= ~(1U << slot("Owner"));
    inst_unj_load(&j, &io);
    CHECK(inst_unj_check_intent(&j, &io) == 0 &&
          inst_unj_setup(&j, &io, DIR, 0) == 2 && f.Trigger && !f.StaleCleared,
          "legacy intent still carrying an armed recovery stays protected");
}

static void intent_io_failures(void)
{
    static const char *const fields[] = { "Armed", "Dir", "Command" };
    unsigned int i;

    reset();
    f.MarkerQueueUnreadable = 1;
    CHECK(!intent(ID) && inst_unj_abort_intent(&j, &io) &&
          !f.Visible.Exists && !f.Disk.Exists && !f.Marker[0],
          "unreadable marker queue leaves no fresh journal");

    for (i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
        reset();
        pending();
        put(NULL, "State", "intended");
        f.UnreadableValue = fields[i];
        CHECK(inst_unj_load(&j, &io) == UNJ_MANUAL &&
              inst_unj_check_intent(&j, &io) == 0 && f.Visible.Exists &&
              inst_unj_setup(&j, &io, DIR, 0) == 2 && f.Trigger && !f.StaleCleared,
              fields[i]);
    }
}

static void behavior(void)
{
    int i;

    reset();
    CHECK(inst_unj_setup(&j, &io, DIR, 0) == 0, "no journal or queued delete");
    f.Queue = 1;
    CHECK(inst_unj_setup(&j, &io, DIR, 0) == 2, "owned queued delete blocks Setup");
    f.Queue = -1;
    CHECK(inst_unj_setup(&j, &io, DIR, 0) == 2, "unreadable queue blocks Setup");
    CHECK(!inst_unj_intent(&j, &io, UNJ_PRESENT, ID, DIR, COMMAND, OS, OWNER) &&
          !f.Visible.Exists, "upgrade owns the trigger and prevents intent");
    f.Unreadable = 1;
    CHECK(inst_unj_load(&j, &io) == UNJ_MANUAL && !intent(ID),
          "unreadable journal blocks uninstall and Setup");
    f.Unreadable = 0;
    put(NULL, "Version", "2");
    CHECK(inst_unj_load(&j, &io) == UNJ_MANUAL && !intent(ID) &&
          strcmp(f.Visible.Values[slot("Version")], "2") == 0,
          "another version reads manual and is preserved");

    reset();
    pending();
    CHECK(!inst_unj_owns(&j, UNJ_PRESENT) && !inst_unj_owns(&j, UNJ_UNREADABLE) &&
          inst_unj_owns(&j, UNJ_ABSENT), "upgrade dispatch has priority");
    CHECK(f.UserCleaned == 1 && strcmp(f.Comment, UNJ_PENDING_COMMENT) == 0,
          "arming cleans only the invoking user's settings and saves Comments");
    CHECK(inst_unj_setup(&j, &io, DIR, 0) == 1 &&
          resume(DIR, COMMAND) == INST_EXIT_DONE && !f.RunCalls && !j.Attempts,
          "same-boot Setup and finisher never charge or run");
    CHECK(intent("second") && j.Attempts == 0 && !f.Trigger &&
          strcmp(f.Marker, "second") == 0 && j.Changing,
          "uninstall can adopt in the same boot with a new Id and marker");
    f.UserFailure = 1;
    CHECK(inst_unj_arm_exit(&j, &io, "record") == INST_EXIT_RESTART,
          "cosmetic per-user failure leaves the resume armed");
    power_on();
    f.RunCode = INST_EXIT_RESTART;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_RESTART && j.State == UNJ_PENDING &&
          j.Attempts == 1 && f.Marker[0] && f.Trigger && f.UserCleaned == 1,
          "resume can rearm with a new marker, keeping the attempt and HKCU");
    power_on();
    f.RunCode = INST_EXIT_DONE;
    CHECK(resume(NULL, NULL) == INST_EXIT_DONE && j.State == UNJ_NONE &&
          !f.Trigger && !f.Visible.Exists && f.Disk.Result[0],
          "the recorded directory permits completion after the installer records are gone");

    reset();
    CHECK(intent(ID), "intent for arming failure");
    f.TriggerFailure = 1;
    CHECK(inst_unj_arm_exit(&j, &io, "tunnel") == INST_EXIT_STEPS &&
          j.State == UNJ_MANUAL && strcmp(f.Comment, UNJ_MANUAL_COMMENT) == 0,
          "failed trigger falls back to exit 4 and manual Comments");

    reset();
    CHECK(intent(ID), "intent for ARP comment failure");
    f.CommentFailure = 1;
    CHECK(inst_unj_arm_exit(&j, &io, "queue") == INST_EXIT_STEPS &&
          j.State == UNJ_MANUAL && !f.Trigger,
          "a failed pending comment leaves manual recovery");

    for (i = 0; i < 4; i++) {
        reset();
        pending();
        power_on();
        if (i == 0) {
            f.Trigger = 0;
            CHECK(inst_unj_setup(&j, &io, DIR, 0) == 2,
                  "Setup offers manual recovery if the trigger is missing");
        } else if (i == 1) {
            strcpy(f.TriggerId, "foreign");
        }
        CHECK(resume(i == 2 ? "C:\\NEW" : DIR, i == 3 ? "foreign" : COMMAND) ==
              INST_EXIT_STEPS && !f.Trigger && !f.RunCalls && !j.Attempts,
              "missing trigger or stale Id, Dir or command cannot start removal");
    }

    reset();
    pending();
    power_on();
    put(NULL, "State", "arming");
    put(NULL, "Armed", "");
    flush(NULL);
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS &&
          !f.RunCalls && !j.Attempts && j.State == UNJ_MANUAL,
          "an arming journal without a committed marker cannot run");

    reset();
    pending();
    power_on();
    f.RunCode = INST_EXIT_REFUSED;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_REFUSED && j.State == UNJ_RESUMING,
          "refused phases retry on the next start");
    f.RunCode = INST_EXIT_FAILED;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_FAILED && j.State == UNJ_RESUMING,
          "failed phases retry on the next start");
    f.RunCode = INST_EXIT_STEPS;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && j.Attempts == 3 && f.Trigger,
          "unfinished phases use the third attempt");
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && j.State == UNJ_SPENT &&
          !f.Trigger && f.RunCalls == 3 && f.Disk.Result[0] &&
          strcmp(f.Comment, UNJ_MANUAL_COMMENT) == 0,
          "spent journal keeps the result and removes the trigger");
    reset();
    pending();
    power_on();
    f.Verify = 0;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && j.State == UNJ_RESUMING &&
          !f.CloseCalls && f.Trigger && !f.Disk.Result[0],
          "exit 0 cannot close until verification passes");
}

static void close_replays_before_retirement(void)
{
    reset();
    pending();
    power_on();
    f.RetirementFailure = 1;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS &&
          !f.Disk.Exists && f.Trigger && f.Program && !f.ProgramQueued,
          "a failed retirement leaves only the trigger, after the journal is gone");
}

static void machine_cleanup_rearms(void)
{
    int attempt;

    reset();
    pending();
    f.CloseCode = INST_EXIT_RESTART;
    for (attempt = 1; attempt <= UNJ_ATTEMPTS; attempt++) {
        power_on();
        CHECK(resume(DIR, COMMAND) == INST_EXIT_RESTART &&
              j.State == UNJ_PENDING && j.Attempts == attempt &&
              f.Trigger && f.MarkerQueued && !f.Disk.Result[0],
              "restart from machine cleanup rearms without publishing completion");
    }
    power_on();
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && j.State == UNJ_SPENT &&
          f.CloseCalls == UNJ_ATTEMPTS, "machine cleanup shares the attempt bound");
}

static void arming_without_service_id(void)
{
    reset();
    pending();
    put(NULL, "State", "arming");
    flush(NULL);
    f.TriggerId[0] = '\0';
    power_on();
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && j.State == UNJ_ARMING &&
          f.Trigger && !f.RunCalls && !j.Attempts,
          "a boot before service identity is written leaves arming for Setup");
    CHECK(intent("adopted"), "Setup can adopt arming after an interrupted registration");
}

static void failed_charge_preserves_attempt(void)
{
    int faultKind;

    for (faultKind = 0; faultKind < 2; faultKind++) {
        reset();
        pending();
        power_on();
        f.FailWrite = faultKind == 0;
        f.FailReadback = faultKind == 1;
        CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && !f.RunCalls,
              "a failed charge never runs the phases");
        power_on();
        CHECK(inst_unj_load(&j, &io) == UNJ_PENDING && j.Attempts == 0,
              "a failed write or readback preserves the attempt budget");
        CHECK(resume(DIR, COMMAND) == INST_EXIT_DONE && f.RunCalls == 1,
              "the first charged attempt can still complete");
    }
}

static void failed_charge_restore_residual(void)
{
    reset();
    pending();
    power_on();
    f.FailReadback = f.FailRestore = 1;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && !f.RunCalls,
          "unverified charge never enters the removal phases");
    power_on();
    CHECK(inst_unj_load(&j, &io) == UNJ_RESUMING && j.Attempts == 1,
          "a durable charge with failed restoration counts within the bound");
    f.FailRestore = 0;
    CHECK(resume(DIR, COMMAND) == INST_EXIT_DONE && j.Attempts == 2 &&
          f.RunCalls == 1, "the double fault leaves recovery available");
}

static int lock(void)
{
    return ++f.LockCalls > f.Busy;
}

static void wait_lock(unsigned long ms)
{
    CHECK(ms == 5000UL, "lock poll interval is five seconds");
    f.WaitCalls++;
}

static void busy_lock(void)
{
    reset();
    f.Busy = 25;
    CHECK(!inst_unj_lock(lock, wait_lock) && f.LockCalls == 25 &&
          f.WaitCalls == 24 && !f.Events, "busy for 120 seconds leaves the journal alone");
    f.Busy = 26;
    CHECK(inst_unj_lock(lock, wait_lock) && f.LockCalls == 27 &&
          f.WaitCalls == 25 && !f.Events, "a free lock can then be taken");
}

enum SCENARIO { INTENT, ADOPT, ARM, REARM, CLOSE, REPLAY, SPEND };

static void action(enum SCENARIO scenario)
{
    switch (scenario) {
    case INTENT: intent(ID); break;
    case ADOPT: intent("second"); break;
    case ARM:
        inst_unj_load(&j, &io);
        j.UasOnly = 1;
        inst_unj_arm_exit(&j, &io, "uas");
        break;
    default: resume(DIR, COMMAND); break;
    }
}

static void sweep(enum SCENARIO scenario)
{
    volatile int i;
    int limit;

    reset();
    if (scenario == ARM) {
        intent(ID);
    } else if (scenario != INTENT) {
        if (scenario == REARM) {
            intent(ID);
            j.UasOnly = 1;
            inst_unj_arm_exit(&j, &io, "uas");
        } else {
            pending();
        }
        if (scenario != ADOPT) {
            power_on();
        }
    }
    if (scenario == REARM) {
        f.RunCode = INST_EXIT_RESTART;
    }
    if (scenario == REPLAY || scenario == SPEND) {
        put(NULL, "State", scenario == REPLAY ? "done" : "resuming");
        if (scenario == REPLAY) {
            result_put(NULL, "No part of this package was found. Removal complete.");
        } else {
            put(NULL, "Attempts", "3");
        }
        flush(NULL);
    }
    before = f;
    f.Events = 0;
    action(scenario);
    limit = f.Events;
    CHECK(limit > 0, "fault sweep captured I/O events");
    for (i = 1; i <= limit; i++) {
        f = before;
        f.Events = 0;
        f.Fault = i;
        if (setjmp(fault) == 0) {
            action(scenario);
            CHECK(0, "fault was reached");
        }
        power_on();
        f.RunCode = INST_EXIT_DONE;
        inst_unj_load(&j, &io);
        if ((scenario == ARM || scenario == REARM) &&
            j.Armed && inst_unj_owns(&j, UNJ_ABSENT)) {
            CHECK(j.UasOnly, "an armed continuation retains its proof across power loss");
        }
        if ((scenario == CLOSE || scenario == REPLAY) && j.State == UNJ_DONE) {
            CHECK(f.Trigger && f.Program, "service and image survive every durable done boundary");
        }
        if (inst_unj_owns(&j, UNJ_ABSENT)) {
            resume(DIR, COMMAND);
        } else if (f.Trigger) {
            CHECK(f.Program, "a surviving service can start to retire itself");
            trigger_del(NULL);
        }
        inst_unj_load(&j, &io);
        CHECK(!f.Trigger || (j.State != UNJ_NONE && j.Armed),
              "every surviving trigger has an owned recovery path");
        if (j.State == UNJ_INTENDED && !j.Armed && !j.Changing) {
            CHECK(inst_unj_check_intent(&j, &io) == 0 && j.State == UNJ_NONE,
                  "an interrupted fresh intent is clearable before any change");
        }
        if (j.State != UNJ_NONE) {
            CHECK(inst_unj_setup(&j, &io, DIR, 0) != 0,
                  "a leftover journal is visible to Setup");
            CHECK(intent("adopted") && j.State == UNJ_INTENDED && !f.Trigger,
                  "an interrupted run is closed or can be adopted");
        } else {
            CHECK(!f.Trigger, "close left no service");
        }
    }
    printf("scenario %d: %d fault boundaries\n", scenario, limit);
}

static void uas_only_resume(void)
{
    int attempt;

    reset();
    CHECK(intent(ID), "intent precedes the continuing run");
    j.UasOnly = 1;
    CHECK(inst_unj_arm_exit(&j, &io, "uas") == INST_EXIT_RESTART &&
          j.State == UNJ_PENDING && f.UserCleaned == 1,
          "the continuing run arms at the UAS gate");
    f.UasStillThere = 1;
    for (attempt = 1; attempt <= UNJ_ATTEMPTS; attempt++) {
        power_on();
        CHECK(resume(DIR, COMMAND) == INST_EXIT_RESTART && j.State == UNJ_PENDING &&
              j.UasOnly && j.Attempts == attempt && f.CloseCalls == 0,
              "a residual UAS service rearms within the attempts bound");
    }
    power_on();
    CHECK(resume(DIR, COMMAND) == INST_EXIT_STEPS && j.State == UNJ_SPENT &&
          !f.Trigger && !f.CloseCalls, "spent UAS attempts cannot close the journal");

    reset();
    CHECK(intent(ID), "intent for the verifying run");
    j.UasOnly = 1;
    CHECK(inst_unj_arm_exit(&j, &io, "uas") == INST_EXIT_RESTART,
          "the verified run has one boot marker");
    power_on();
    CHECK(resume(DIR, COMMAND) == INST_EXIT_DONE && f.RunCalls == 1 &&
          f.VerifyCalls == 1 && f.CloseCalls == 1 && !f.MarkerQueued && !f.Trigger,
          "verified absence closes on the first resume");

    reset();
    CHECK(intent(ID), "intent for adoption");
    j.UasOnly = 1;
    CHECK(inst_unj_arm_exit(&j, &io, "uas") == INST_EXIT_RESTART &&
          intent("adopted") &&
          inst_unj_arm_exit(&j, &io, "uas") == INST_EXIT_RESTART &&
          inst_unj_load(&j, &io) == UNJ_PENDING && !j.UasOnly,
          "a new intent ignores proof recorded for the previous Id");
}

static void retirement_wiring(void)
{
    FILE *in = fopen("../installer/rdcu_inst_jrnw.c", "rb");
    char line[256];
    int inside = 0;
    int retired = 0;
    int queuedAfter = 0;
    int nodeAfter = 0;

    CHECK(in != NULL, "staged Windows journal source is present");
    if (in == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), in) != NULL) {
        if (strstr(line, "static int trigger_del(")) {
            inside = 1;
        } else if (inside && strstr(line, "static int w_trigger_del(")) {
            break;
        } else if (inside && strstr(line, "ok = ok && flush_path(")) {
            retired = 1;
        } else if (inside && strstr(line, "inst_unj_remove_fin_node(")) {
            nodeAfter = retired;
        } else if (inside && strstr(line, "delete_at_start(")) {
            queuedAfter = retired;
            break;
        }
    }
    fclose(in);
    CHECK(queuedAfter, "uninstall queues the image only after durably retiring the service");
    CHECK(nodeAfter, "uninstall removes the legacy instance after retiring the service");
}

static void engine_wiring(void)
{
    FILE *in = fopen("../installer/rdcu_inst_eng.c", "rb");
    char *text;
    long size;
    char *phase;
    char *hold;
    char *restart;
    char *stop;
    char *end;
    char *first;

    CHECK(inst_unj_supported(1, 1, 5, 0) && inst_unj_supported(1, 1, 5, 1) &&
          !inst_unj_supported(0, 1, 4, 90) && !inst_unj_supported(1, 0, 5, 1) &&
          !inst_unj_supported(1, 1, 5, 2) && !inst_unj_supported(1, 1, 6, 0),
          "only x86 Windows 2000 and XP are admitted");
    CHECK(in != NULL, "staged engine source is present");
    if (in == NULL) {
        return;
    }
    fseek(in, 0, SEEK_END);
    size = ftell(in);
    rewind(in);
    text = (char *)malloc(size + 1);
    if (text == NULL || fread(text, 1, size, in) != (size_t)size) {
        CHECK(0, "staged engine source was read whole");
        free(text);
        fclose(in);
        return;
    }
    text[size] = '\0';
    fclose(in);
    phase = strstr(text, "static int run_uninstall_nt(void)");
    first = phase != NULL ? strstr(phase, "if (uasResult == 2)") : NULL;
    end = first != NULL ? strstr(first, "uasFailed =") : NULL;
    restart = first != NULL ? strstr(first, "flagRestart = 1;") : NULL;
    stop = first != NULL ? strstr(first, "return stop_uninstall(") : NULL;
    CHECK(restart && stop && end && restart < stop && stop < end,
          "the UAS gate requests restart and retains its stop when the proof fails");
    first = strstr(text, "unjManaged = inst_unj_fin_supported() && !opts.List");
    CHECK(first != NULL && strstr(first, "unj_record_stop()") != NULL &&
          strstr(text, "inst_unj_arm_exit(&unj") != NULL,
          "only the scoped interactive runs arm a restart");
    first = strstr(text, "static int unj_setup_guard(int checkQueue)\n{");
    if (!first) {
        first = strstr(text, "static int unj_setup_guard(int checkQueue)\r\n{");
    }
    stop = first != NULL ? strstr(first, "inst_unj_check_intent(&unj") : NULL;
    end = first != NULL ? strstr(first, "if (initial == UNJ_NONE)") : NULL;
    CHECK(stop && end && stop < end, "Setup reconciles intent before choosing its queue path");
    first = strstr(text, "if (!envNow.Nt || inst_unj_fin_supported())");
    CHECK(first != NULL && strstr(first, "names[n++] = JRNW_PROGRAM;") != NULL,
          "installed Setup retains a finisher for an ARP uninstall without media");
    first = phase != NULL ? strstr(phase, "!unj_begin()") : NULL;
    end = phase != NULL ? strstr(phase, "runChanging = 1;") : NULL;
    CHECK(first && end && first < end, "intent precedes engine mutation");
    hold = strstr(text, "static int uninstall_phases(void)");
    end = hold != NULL ? strstr(hold, "int inst_unj_fin_supported(void)") : NULL;
    if (end != NULL) {
        char saved = *end;

        *end = '\0';
        CHECK(!strstr(hold, "mk_hold_end(") && !strstr(hold, "run_guard_give("),
              "shared phases leave the run guard owned");
        *end = saved;
    } else {
        CHECK(0, "the shared uninstall phases are present");
    }
    first = strstr(text, "static int vid_nodes_remove(const char *name, int *gone)\r\n{");
    if (!first) {
        first = strstr(text, "static int vid_nodes_remove(const char *name, int *gone)\n{");
    }
    if (first) {
        char *quiet = strstr(first, "!unj_quiet_remove(set, &data)");
        char *remove = strstr(first, "!api.CallCi(DIF_REMOVE, set, &data)");

        CHECK(quiet && remove && quiet < remove,
              "staged camera removal requires quiet SetupAPI mode in the service");
    } else {
        CHECK(0, "the staged camera removal function is present");
    }
    free(text);
}

void test_unjw_adapter(int *checks, int *failures);

int main(void)
{
    enum SCENARIO scenario;

    behavior();
    intended_recovery();
    intent_io_failures();
    close_replays_before_retirement();
    machine_cleanup_rearms();
    arming_without_service_id();
    failed_charge_preserves_attempt();
    failed_charge_restore_residual();
    busy_lock();
    uas_only_resume();
    for (scenario = INTENT; scenario <= SPEND; scenario++) {
        sweep(scenario);
    }
    engine_wiring();
    retirement_wiring();
    test_unjw_adapter(&checks, &failures);
    printf("test_unj: %d checks, %d failures\n", checks, failures);
    return failures;
}
