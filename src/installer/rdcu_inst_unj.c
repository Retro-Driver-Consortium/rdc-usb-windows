/* The write-ahead journal and boot resume (record 0002 section 9.13). */
#include <string.h>

#include "rdcu_inst_unj.h"
#include "rdcu_inst_core.h"

static const char *const states[] = {
    "", "intended", "arming", "pending", "resuming", "done", "spent", "manual"
};

int inst_unj_supported(int nt, int x86, unsigned major, unsigned minor)
{
    return nt && x86 && major == 5 && minor <= 1;
}

int inst_unj_lock(int (*take)(void), void (*wait)(unsigned long))
{
    unsigned long elapsed = 0;

    while (!take()) {
        if (elapsed == 120000UL) {
            return 0;
        }
        wait(5000UL);
        elapsed += 5000UL;
    }
    return 1;
}

static int active(const UNJ *j)
{
    return j->State >= UNJ_ARMING && j->State <= UNJ_DONE;
}

int inst_unj_owns(const UNJ *j, int upgrade)
{
    return upgrade == UNJ_ABSENT && active(j);
}

static int read(const UNJ_IO *io, const char *name, char *buf, size_t cap)
{
    return io->Get(io->Ctx, name, buf, cap) == UNJ_PRESENT;
}

static int matches(const UNJ_IO *io, const char *name, const char *text)
{
    static char echo[UNJ_QUEUE];

    return read(io, name, echo, sizeof(echo)) && strcmp(echo, text) == 0;
}

static int save(const UNJ_IO *io, const char *name, const char *text)
{
    return io->Put(io->Ctx, name, text) && io->Flush(io->Ctx) &&
           matches(io, name, text);
}

static int state(UNJ *j, const UNJ_IO *io, UNJ_STATE s)
{
    if (!save(io, "State", states[s])) {
        return 0;
    }
    j->State = s;
    return 1;
}

UNJ_STATE inst_unj_load(UNJ *j, const UNJ_IO *io)
{
    static char queue[UNJ_QUEUE];
    char buf[16];
    int i;
    int version;
    int field;
    int charged = 0;
    char armedId[UNJ_ID];
    char uasId[UNJ_ID];
    int uasOnly;
    int exists = io->Exists(io->Ctx);

    memset(j, 0, sizeof(*j));
    if (exists == UNJ_ABSENT) {
        return UNJ_NONE;
    }
    if (exists == UNJ_EMPTY) {
        /* A crash can leave the key created before its first value. */
        j->State = UNJ_INTENDED;
        return j->State;
    }
    j->State = UNJ_MANUAL;
    if (exists != UNJ_PRESENT) {
        j->Version = -1;
        return j->State;
    }
    version = io->Get(io->Ctx, "Version", buf, sizeof(buf));
    if (version != UNJ_ABSENT &&
        (version != UNJ_PRESENT || strcmp(buf, "1") != 0)) {
        j->Version = -1;
        return j->State;
    }
    j->Version = version == UNJ_PRESENT ? 1 : 0;
    if (!read(io, "State", buf, sizeof(buf))) {
        return j->State;
    }
    if (strncmp(buf, "resuming:", 9) == 0 &&
        buf[9] >= '1' && buf[9] <= '0' + UNJ_ATTEMPTS && buf[10] == '\0') {
        charged = buf[9] - '0';
        strcpy(buf, states[UNJ_RESUMING]);
    }
    for (i = UNJ_INTENDED; i < UNJ_MANUAL; i++) {
        if (strcmp(buf, states[i]) == 0) {
            break;
        }
    }
    if (version == UNJ_ABSENT) {
        return j->State;
    }
    if (i == UNJ_INTENDED) {
        field = io->Get(io->Ctx, "RunChanging", buf, sizeof(buf));
        if (field != UNJ_ABSENT &&
            (field != UNJ_PRESENT || strcmp(buf, "1") != 0)) {
            return j->State;
        }
        j->Changing = field == UNJ_PRESENT;
        field = io->Get(io->Ctx, "Owner", j->Owner, sizeof(j->Owner));
        if (field != UNJ_ABSENT && (field != UNJ_PRESENT || !j->Owner[0])) {
            return j->State;
        }
    }
    if (!read(io, "Id", j->Id, sizeof(j->Id)) || !j->Id[0] ||
        !read(io, "Dir", j->Dir, sizeof(j->Dir)) ||
        !read(io, "Command", j->Command, sizeof(j->Command)) ||
        !read(io, "Os", j->Os, sizeof(j->Os)) ||
        !read(io, "Attempts", buf, sizeof(buf)) ||
        buf[0] < '0' || buf[0] > '3' || buf[1] != '\0') {
        return j->State;
    }
    j->Attempts = charged ? charged : buf[0] - '0';
    field = io->Get(io->Ctx, "Armed", armedId, sizeof(armedId));
    if (field != UNJ_ABSENT && field != UNJ_PRESENT) {
        return j->State;
    }
    j->Armed = field == UNJ_PRESENT && strcmp(armedId, j->Id) == 0;
    /* An ownerless intent may predate the first-change checkpoint. */
    if (i == UNJ_INTENDED &&
        (!j->Owner[0] || field != UNJ_PRESENT || (armedId[0] && !j->Armed))) {
        return j->State;
    }
    if (j->Armed && i >= UNJ_ARMING && i <= UNJ_RESUMING &&
        (!read(io, "Gate", buf, sizeof(buf)) ||
         (strcmp(buf, "uas") != 0 && strcmp(buf, "tunnel") != 0 &&
          strcmp(buf, "device") != 0 && strcmp(buf, "record") != 0 &&
          strcmp(buf, "queue") != 0) ||
         !read(io, "Queue", queue, sizeof(queue)))) {
        return j->State;
    }
    if (j->Armed && i >= UNJ_ARMING && i <= UNJ_RESUMING) {
        uasOnly = io->Get(io->Ctx, "UasOnly", uasId, sizeof(uasId));
        if (uasOnly != UNJ_ABSENT && uasOnly != UNJ_PRESENT) {
            return j->State;
        }
        j->UasOnly = uasOnly == UNJ_PRESENT && strcmp(uasId, j->Id) == 0;
    }
    j->State = (UNJ_STATE)i;
    return j->State;
}

/* The marker's queued deletion must go before the journal that owns it. */
static int drop_intent(UNJ *j, const UNJ_IO *io, const char *line)
{
    if (!io->MarkerDrop(io->Ctx) || !io->Drop(io->Ctx)) {
        return 0;
    }
    memset(j, 0, sizeof(*j));
    io->Log(io->Ctx, line);
    return 1;
}

int inst_unj_check_intent(UNJ *j, const UNJ_IO *io)
{
    int alive;

    if (j->State != UNJ_INTENDED) {
        return 0;
    }
    if (j->Owner[0]) {
        alive = io->OwnerAlive(io->Ctx, j->Owner);
        /* A matching process outranks the marker. An unknown process can
         * only be ruled out when the boot marker is gone. */
        if (alive > 0 || (alive < 0 &&
            (!j->Id[0] || io->Marker(io->Ctx, j->Id) != UNJ_ABSENT))) {
            return 1;
        }
    }
    /* Reached with no live owner: either the owner is gone, or its
     * liveness is unknown (alive < 0) and the boot marker is gone. An
     * unknown owner with the marker gone and no first-change checkpoint is
     * cleared, because a live run always holds the marker, and a run
     * that never changed anything leaves nothing to finish. */
    if (j->Changing || j->Armed) {
        return 0;
    }
    return drop_intent(j, io,
        "uninstall journal: cleared stale intent before the first change") ? 0 : -1;
}

int inst_unj_abort_intent(UNJ *j, const UNJ_IO *io)
{
    /* A failed first write may leave the in-memory state at NONE. */
    return !j->OwnIntent || j->Changing ||
           (j->State != UNJ_INTENDED && j->State != UNJ_NONE) ||
           drop_intent(j, io,
               "uninstall journal: cleared this run's intent before the first change");
}

int inst_unj_intent(UNJ *j, const UNJ_IO *io, int upgrade, const char *id,
                    const char *dir, const char *command, const char *os,
                    const char *owner)
{
    int fresh;

    if (upgrade != UNJ_ABSENT || !id[0] || strlen(id) >= sizeof(j->Id) ||
        !owner[0] || strlen(owner) >= sizeof(j->Owner) ||
        strlen(dir) >= sizeof(j->Dir) || strlen(command) >= sizeof(j->Command) ||
        strlen(os) >= sizeof(j->Os)) {
        return 0;
    }
    inst_unj_load(j, io);
    if (j->Version < 0 || inst_unj_check_intent(j, io) != 0) {
        return 0;
    }
    fresh = j->State == UNJ_NONE;
    if (fresh) {
        /* A queue we cannot read must not strand a new journal. */
        if (!io->MarkerMake(io->Ctx, id)) {
            return 0;
        }
        j->OwnIntent = 1;
        if (io->Marker(io->Ctx, id) != UNJ_PRESENT) {
            return 0;
        }
    } else {
        /* Keep the earlier removal recoverable before retiring its trigger
         * or replacing any of its identity. */
        if (!save(io, "RunChanging", "1")) {
            return 0;
        }
        j->Changing = 1;
    }
    /* Publish Owner last, after the marker it uses to prove a reboot. */
    if (!state(j, io, UNJ_INTENDED) || !save(io, "Version", "1") ||
        (!fresh && (!io->TriggerDel(io->Ctx) || !io->MarkerDrop(io->Ctx))) ||
        !save(io, "Armed", "") || !save(io, "Id", id) ||
        !save(io, "Dir", dir) || !save(io, "Command", command) ||
        !save(io, "Os", os) || !save(io, "Attempts", "0") ||
        !io->ResultDel(io->Ctx) ||
        (!fresh && (!io->MarkerMake(io->Ctx, id) ||
                    io->Marker(io->Ctx, id) != UNJ_PRESENT)) ||
        !save(io, "Owner", owner)) {
        return 0;
    }
    j->Version = 1;
    j->Attempts = j->Armed = j->UasOnly = 0;
    strcpy(j->Id, id);
    strcpy(j->Owner, owner);
    strcpy(j->Dir, dir);
    strcpy(j->Command, command);
    strcpy(j->Os, os);
    return 1;
}

int inst_unj_changing(UNJ *j, const UNJ_IO *io)
{
    if (!j->Changing && !save(io, "RunChanging", "1")) {
        return 0;
    }
    j->Changing = 1;
    if (!io->CommentClear(io->Ctx)) {
        io->Log(io->Ctx, "uninstall journal: the old ARP comment was kept");
    }
    return 1;
}

int inst_unj_manual(UNJ *j, const UNJ_IO *io)
{
    state(j, io, UNJ_MANUAL);
    io->TriggerDel(io->Ctx);
    io->CommentPut(io->Ctx, UNJ_MANUAL_COMMENT);
    io->Log(io->Ctx, "uninstall journal: run INSTALL.BAT /uninstall again");
    return INST_EXIT_STEPS;
}

static int save_attempts(const UNJ *j, const UNJ_IO *io)
{
    char count[2];

    count[0] = (char)('0' + j->Attempts);
    count[1] = '\0';
    return save(io, "Attempts", count);
}

int inst_unj_arm(UNJ *j, const UNJ_IO *io, const char *gate, int first)
{
    static char queue[UNJ_QUEUE];

    /* The first intent already cleared Armed. Invalidate the old boot
     * boundary before publishing a second gate with the same Id. */
    if ((!first && !save(io, "Armed", "")) ||
        !save_attempts(j, io) || !state(j, io, UNJ_ARMING) ||
        !save(io, "Gate", gate) ||
        !io->Queue(io->Ctx, j->Dir, queue, sizeof(queue)) ||
        !save(io, "Queue", queue) ||
        (j->UasOnly && !save(io, "UasOnly", j->Id)) ||
        !io->MarkerMake(io->Ctx, j->Id) ||
        io->Marker(io->Ctx, j->Id) != UNJ_PRESENT ||
        !save(io, "Armed", j->Id) ||
        !io->TriggerSet(io->Ctx, j->Id) ||
        io->Trigger(io->Ctx, j->Id) != UNJ_PRESENT ||
        !state(j, io, UNJ_PENDING)) {
        inst_unj_manual(j, io);
        return 0;
    }
    j->Armed = 1;
    if (first && !io->UserClean(io->Ctx)) {
        io->Log(io->Ctx, "uninstall journal: some Tree settings for the invoking user were kept");
    }
    if (!io->CommentPut(io->Ctx, UNJ_PENDING_COMMENT)) {
        inst_unj_manual(j, io);
        return 0;
    }
    return 1;
}

int inst_unj_arm_exit(UNJ *j, const UNJ_IO *io, const char *gate)
{
    return inst_unj_arm(j, io, gate, 1) ? INST_EXIT_RESTART : INST_EXIT_STEPS;
}

static int outcome(UNJ *j, const UNJ_IO *io, UNJ_STATE s, const char *text)
{
    char echo[256];

    /* Both values are in Software. Publish the state with the result in
     * the same flush. Until then replay can safely publish both again. */
    return io->ResultPut(io->Ctx, text) &&
           state(j, io, s) &&
           io->ResultGet(io->Ctx, echo, sizeof(echo)) == UNJ_PRESENT &&
           strcmp(echo, text) == 0;
}

int inst_unj_close(UNJ *j, const UNJ_IO *io, const UNJ_OPS *ops)
{
    static const char result[] = "No part of this package was found. Removal complete.";
    char echo[256];
    int code;

    if (j->State != UNJ_DONE && !ops->Verify(ops->Ctx, j)) {
        return INST_EXIT_STEPS;
    }
    /* Older done journals may still have machine cleanup to replay. */
    code = ops->Close(ops->Ctx, j);
    if (code != INST_EXIT_DONE) {
        if (code == INST_EXIT_RESTART && j->State == UNJ_DONE &&
            !io->ResultDel(io->Ctx)) {
            return INST_EXIT_STEPS;
        }
        return code;
    }
    if ((j->State != UNJ_DONE ||
         io->ResultGet(io->Ctx, echo, sizeof(echo)) != UNJ_PRESENT ||
         strcmp(echo, result) != 0) &&
        (!save_attempts(j, io) || !outcome(j, io, UNJ_DONE, result))) {
        return INST_EXIT_STEPS;
    }
    /* Windows consumes the file queue before starting the service, so
     * neither the service nor its image can go while done needs replay.
     * After the journal is gone, the trigger retires before its image. */
    if (!io->MarkerDrop(io->Ctx) || !io->Drop(io->Ctx)) {
        return INST_EXIT_STEPS;
    }
    j->State = UNJ_NONE;
    if (!io->TriggerDel(io->Ctx)) {
        return INST_EXIT_STEPS;
    }
    io->Log(io->Ctx, result);
    return INST_EXIT_DONE;
}

int inst_unj_resume(UNJ *j, const UNJ_IO *io, const UNJ_OPS *ops,
                    const char *os, const char *dir, const char *command)
{
    const char *gate = "queue";
    char previous[16];
    char charge[] = "resuming:0";
    int marker;
    int trigger;
    int code;

    if (!active(j)) {
        return INST_EXIT_STEPS;
    }
    if (strcmp(j->Os, os) != 0 ||
        (dir != NULL && strcmp(dir, j->Dir) != 0) ||
        (command != NULL && strcmp(command, j->Command) != 0)) {
        io->Log(io->Ctx, "uninstall journal: the installation's identity changed");
        io->TriggerDel(io->Ctx);
        return INST_EXIT_STEPS;
    }
    if (j->State == UNJ_DONE) {
        if (io->Trigger(io->Ctx, j->Id) == UNJ_FOREIGN) {
            io->TriggerDel(io->Ctx);
            return INST_EXIT_STEPS;
        }
        code = inst_unj_close(j, io, ops);
        if (code == INST_EXIT_RESTART) {
            return inst_unj_arm(j, io, gate, 0) ? INST_EXIT_RESTART : INST_EXIT_STEPS;
        }
        return code;
    }
    if (!j->Armed) {
        if (j->State == UNJ_ARMING && io->Trigger(io->Ctx, j->Id) == UNJ_NO_ID) {
            return INST_EXIT_STEPS;
        }
        return inst_unj_manual(j, io);
    }
    marker = io->Marker(io->Ctx, j->Id);
    if (marker == UNJ_PRESENT) {
        return INST_EXIT_DONE;
    }
    trigger = io->Trigger(io->Ctx, j->Id);
    if (marker == UNJ_FOREIGN || trigger == UNJ_FOREIGN) {
        io->Log(io->Ctx, "uninstall journal: the finisher's identity changed");
        io->TriggerDel(io->Ctx);
        return INST_EXIT_STEPS;
    }
    if (j->State == UNJ_ARMING && trigger == UNJ_NO_ID) {
        return INST_EXIT_STEPS;
    }
    if (marker != UNJ_ABSENT || trigger != UNJ_PRESENT) {
        return inst_unj_manual(j, io);
    }
    if (j->Attempts >= UNJ_ATTEMPTS) {
        if (save_attempts(j, io) && outcome(j, io, UNJ_SPENT,
                    "Removal incomplete after three attempts. See the log for what remains. Run INSTALL.BAT /uninstall.")) {
            io->CommentPut(io->Ctx, UNJ_MANUAL_COMMENT);
            io->TriggerDel(io->Ctx);
        }
        return INST_EXIT_STEPS;
    }
    charge[9] = (char)('1' + j->Attempts);
    if (!read(io, "State", previous, sizeof(previous))) {
        return INST_EXIT_STEPS;
    }
    if (!save(io, "State", charge)) {
        /* A failed flush or readback may follow a successful write. */
        save(io, "State", previous);
        return INST_EXIT_STEPS;
    }
    j->State = UNJ_RESUMING;
    j->Attempts++;
    code = ops->Run(ops->Ctx, j, &gate);
    if (code == INST_EXIT_DONE) {
        code = inst_unj_close(j, io, ops);
        if (code == INST_EXIT_RESTART) {
            gate = "queue";
        } else {
            return code;
        }
    }
    if (code == INST_EXIT_RESTART) {
        return inst_unj_arm(j, io, gate, 0) ? INST_EXIT_RESTART : INST_EXIT_STEPS;
    }
    io->Log(io->Ctx, "uninstall journal: removal incomplete, will retry at the next start");
    return code;
}

int inst_unj_setup(const UNJ *j, const UNJ_IO *io, const char *dir,
                   int serviceRunning)
{
    static char queue[UNJ_QUEUE];

    if (j->Armed && j->State >= UNJ_ARMING && j->State <= UNJ_RESUMING) {
        if (io->Trigger(io->Ctx, j->Id) == UNJ_PRESENT &&
            (serviceRunning || io->Marker(io->Ctx, j->Id) == UNJ_PRESENT)) {
            return 1;
        }
        return 2;
    }
    if (j->State != UNJ_NONE) {
        return 2;
    }
    return !io->Queue(io->Ctx, dir, queue, sizeof(queue)) || queue[0] ? 2 : 0;
}
