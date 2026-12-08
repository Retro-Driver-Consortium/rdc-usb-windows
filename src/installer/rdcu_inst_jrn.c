/* rdcu_inst_jrn.c - the upgrade's journal (design record 0002, sections 6.6
 * and 6.7). rdcu_inst_jrn.h says what it is for.
 *
 * The store holds one value "Head", "<state>;<attempts>;<flags>;<id>", so
 * that the state, the attempt counter and its marks move in one write (a
 * registry value is set whole); "Why", the rollback's reason; and the
 * entries "E0001" on, written in order, the first absent one ending them;
 * and the copies kept for the rollback, "K0001" on. The flags are 'c'
 * (committed to checked was made), 'r' (rolling back was entered) and 's'
 * (the attempts were spent): each forward advance resets the counter once
 * in the journal's life, and re-entering rolling back never does.
 *
 * Order, at every step: what records a change is durable before the change
 * is made; a change is durable before its mark advances; the result is
 * written before the trigger is removed; the trigger is removed before the
 * journal is deleted. An interruption between any two calls of JRN_IO
 * leaves a journal that the next run takes up as section 6.7 says. */

#include <stdio.h>
#include <string.h>

#include "rdcu_inst_jrn.h"

#define JRN_HEAD            "Head"
#define JRN_WHY             "Why"
#define JRN_ENTRIES_MAX     99999UL

static const char *const jrnStates[] = {
    "none", "open", "committed", "checked", "rolling back", "rolled back",
    "rollback failed"
};

/* One entry and its text at a time: the journal runs on one thread. */
static JRN_ENTRY jrnE;
static char jrnT[JRN_TEXT_CHARS];
static char jrnB[JRN_TEXT_CHARS];
static char jrnCur[JRN_DATA_CHARS];
/* An undo of this run answered with a restart flag; this run made the
 * boot marker before a device's undo. */
static int jrnOwe;
static int jrnMade;

/* ---- small helpers ----------------------------------------------------- */

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int copy(char *buf, size_t cap, const char *s)
{
    size_t n = strlen(s);

    if (n + 1 > cap) {
        if (cap > 0) {
            buf[0] = '\0';
        }
        return 0;
    }
    memcpy(buf, s, n + 1);
    return 1;
}

static void say(const JRN *j, const char *a, const char *b)
{
    char line[JRN_LINE_CHARS];
    size_t na = strlen(a);
    size_t nb = b != NULL ? strlen(b) : 0;

    if (j->Io->Log == NULL) {
        return;
    }
    if (na + nb + 1 > sizeof(line)) {
        nb = sizeof(line) - 1 - na;
    }
    memcpy(line, a, na);
    if (nb != 0) {
        memcpy(line + na, b, nb);
    }
    line[na + nb] = '\0';
    j->Io->Log(j->Io->Ctx, line);
}

const char *inst_jrn_state_name(int state)
{
    if (state < JRN_S_NONE || state > JRN_S_RBFAILED) {
        return "open";
    }
    return jrnStates[state];
}

static void entry_name(char *buf, char letter, unsigned long n)
{
    sprintf(buf, "%c%04lu", letter, n);
}

/* ---- the entry's text --------------------------------------------------- */

static int put_field(char **p, size_t *left, const char *s)
{
    char len[24];
    size_t n = strlen(s);
    size_t m;

    sprintf(len, "%lu:", (unsigned long)n);
    m = strlen(len);
    if (m + n + 1 > *left) {
        return 0;
    }
    memcpy(*p, len, m);
    memcpy(*p + m, s, n);
    *p += m + n;
    *left -= m + n;
    **p = '\0';
    return 1;
}

int inst_jrn_encode(const JRN_ENTRY *e, char *buf, size_t cap)
{
    char *p = buf;
    size_t left = cap;

    if (cap < 3) {
        return 0;
    }
    p[0] = (char)e->Kind;
    p[1] = (char)e->Mark;
    p[2] = '\0';
    p += 2;
    left -= 2;
    return put_field(&p, &left, e->Target) && put_field(&p, &left, e->Former) &&
           put_field(&p, &left, e->New);
}

static int get_field(const char **p, char *out, size_t cap)
{
    unsigned long n = 0;
    const char *s = *p;

    if (*s < '0' || *s > '9') {
        return 0;
    }
    while (*s >= '0' && *s <= '9') {
        n = n * 10 + (unsigned long)(*s - '0');
        if (n > 1000000UL) {
            return 0;
        }
        s++;
    }
    if (*s != ':' || n + 1 > cap) {
        return 0;
    }
    s++;
    if (strlen(s) < n) {
        return 0;
    }
    memcpy(out, s, n);
    out[n] = '\0';
    *p = s + n;
    return 1;
}

int inst_jrn_decode(const char *text, JRN_ENTRY *e)
{
    const char *p = text;

    if (strlen(text) < 2) {
        return 0;
    }
    e->Kind = text[0];
    e->Mark = text[1];
    if ((e->Kind != JRN_K_VALUE && e->Kind != JRN_K_DEVICE &&
         e->Kind != JRN_K_OTHER) ||
        (e->Mark != JRN_M_INTENDED && e->Mark != JRN_M_DONE &&
         e->Mark != JRN_M_PENDING && e->Mark != JRN_M_UNDONE)) {
        return 0;
    }
    p += 2;
    return get_field(&p, e->Target, sizeof(e->Target)) &&
           get_field(&p, e->Former, sizeof(e->Former)) &&
           get_field(&p, e->New, sizeof(e->New)) && *p == '\0';
}

/* ---- the head ------------------------------------------------------------ */

static void head_text(const JRN *j, char *buf)
{
    char flags[8];
    size_t n = 0;

    if (j->Checked) {
        flags[n++] = 'c';
    }
    if (j->Rolled) {
        flags[n++] = 'r';
    }
    if (j->Spent) {
        flags[n++] = 's';
    }
    if (j->Boot) {
        flags[n++] = 'b';
    }
    flags[n] = '\0';
    sprintf(buf, "%s;%u;%s;%s", inst_jrn_state_name(j->State), j->Attempts,
            flags, j->Id);
}

/* A head that does not parse is read as open, attempts 0, as the record
 * has a journal with no state or an unknown one. */
static void head_parse(JRN *j, const char *t)
{
    char st[32];
    const char *p = strchr(t, ';');
    size_t n;
    int i;
    unsigned a = 0;

    j->State = JRN_S_OPEN;
    j->Attempts = 0;
    j->Checked = j->Rolled = j->Spent = j->Boot = 0;
    j->Id[0] = '\0';
    if (p == NULL || (n = (size_t)(p - t)) >= sizeof(st)) {
        return;
    }
    memcpy(st, t, n);
    st[n] = '\0';
    for (i = JRN_S_OPEN; i <= JRN_S_RBFAILED; i++) {
        if (strcmp(st, jrnStates[i]) == 0) {
            j->State = i;
        }
    }
    p++;
    while (*p >= '0' && *p <= '9' && a < 1000) {
        a = a * 10 + (unsigned)(*p - '0');
        p++;
    }
    if (*p != ';') {
        j->State = JRN_S_OPEN;
        return;
    }
    j->Attempts = a;
    for (p++; *p != '\0' && *p != ';'; p++) {
        j->Checked |= *p == 'c';
        j->Rolled |= *p == 'r';
        j->Spent |= *p == 's';
        j->Boot |= *p == 'b';
    }
    if (*p == ';') {
        copy(j->Id, sizeof(j->Id), p + 1);
    }
}

/* A value written, flushed and read back. */
static int put_sure(const JRN *j, const char *name, const char *text)
{
    const JRN_IO *io = j->Io;

    if (!io->Put(io->Ctx, name, text) || !io->Flush(io->Ctx)) {
        say(j, "upgrade journal: not written: ", name);
        return 0;
    }
    if (io->Get(io->Ctx, name, jrnB, sizeof(jrnB)) != JRN_PRESENT ||
        strcmp(jrnB, text) != 0) {
        say(j, "upgrade journal: not read back: ", name);
        return 0;
    }
    return 1;
}

static int head_put(JRN *j)
{
    char t[JRN_ID_CHARS + 64];

    head_text(j, t);
    if (!put_sure(j, JRN_HEAD, t)) {
        return 0;
    }
    say(j, "upgrade journal: ", t);
    return 1;
}

/* ---- loading -------------------------------------------------------------- */

int inst_jrn_load(JRN *j, const JRN_IO *io, const JRN_OPS *ops)
{
    char name[16];
    char head[JRN_ID_CHARS + 64];
    int r;

    memset(j, 0, sizeof(*j));
    j->Io = io;
    j->Ops = ops;
    r = io->Exists(io->Ctx);
    if (r == JRN_ABSENT) {
        j->State = JRN_S_NONE;
        return JRN_ABSENT;
    }
    if (r != JRN_PRESENT) {
        return JRN_UNREADABLE;
    }
    r = io->Get(io->Ctx, JRN_HEAD, head, sizeof(head));
    if (r == JRN_UNREADABLE) {
        return JRN_UNREADABLE;
    }
    head_parse(j, r == JRN_PRESENT ? head : "");
    for (;;) {
        if (j->Entries >= JRN_ENTRIES_MAX) {
            return JRN_UNREADABLE;
        }
        entry_name(name, 'E', j->Entries + 1);
        r = io->Get(io->Ctx, name, jrnT, sizeof(jrnT));
        if (r == JRN_ABSENT) {
            break;
        }
        if (r != JRN_PRESENT || !inst_jrn_decode(jrnT, &jrnE)) {
            say(j, "upgrade journal: an entry not read: ", name);
            return JRN_UNREADABLE;
        }
        j->Entries++;
    }
    return JRN_PRESENT;
}

/* ---- stage 1 -------------------------------------------------------------- */

int inst_jrn_begin(JRN *j, const JRN_IO *io, const JRN_OPS *ops,
                   const char *id)
{
    memset(j, 0, sizeof(*j));
    j->Io = io;
    j->Ops = ops;
    if (io->Exists(io->Ctx) != JRN_ABSENT) {
        say(j, "upgrade journal: one is already there or not read", NULL);
        return 0;
    }
    j->State = JRN_S_OPEN;
    if (!copy(j->Id, sizeof(j->Id), id) || strchr(id, ';') != NULL ||
        !head_put(j)) {
        return 0;
    }
    if (!io->TriggerSet(io->Ctx)) {
        say(j, "upgrade journal: the trigger not registered", NULL);
        return 0;
    }
    say(j, "upgrade journal: the trigger registered", NULL);
    return 1;
}

static int entry_put(JRN *j, unsigned long n, const JRN_ENTRY *e)
{
    char name[16];

    entry_name(name, 'E', n);
    return inst_jrn_encode(e, jrnT, sizeof(jrnT)) && put_sure(j, name, jrnT);
}

static int entry_get(JRN *j, unsigned long n, JRN_ENTRY *e)
{
    char name[16];

    entry_name(name, 'E', n);
    return j->Io->Get(j->Io->Ctx, name, jrnT, sizeof(jrnT)) == JRN_PRESENT &&
           inst_jrn_decode(jrnT, e);
}

int inst_jrn_change(JRN *j, const JRN_ENTRY *e)
{
    const JRN_IO *io = j->Io;
    unsigned long n = j->Entries + 1;
    int r;

    if (j->State != JRN_S_OPEN || n > JRN_ENTRIES_MAX) {
        return 0;
    }
    if (e != &jrnE) {
        memcpy(&jrnE, e, sizeof(jrnE));
    }
    jrnE.Mark = JRN_M_INTENDED;
    if (!entry_put(j, n, &jrnE)) {
        return 0;
    }
    j->Entries = n;
    r = io->Apply(io->Ctx, jrnE.Kind, jrnE.Target, jrnE.New);
    if (r == 0) {
        say(j, "upgrade: a change failed: ", jrnE.Target);
        return 0;
    }
    if (io->Read(io->Ctx, jrnE.Kind, jrnE.Target, jrnCur, sizeof(jrnCur)) !=
            JRN_PRESENT || strcmp(jrnCur, jrnE.New) != 0) {
        say(j, "upgrade: a change did not read back: ", jrnE.Target);
        return 0;
    }
    if (!io->Durable(io->Ctx, jrnE.Kind, jrnE.Target)) {
        say(j, "upgrade: a change not flushed: ", jrnE.Target);
        return 0;
    }
    if (r == 2) {
        j->Restart = 1;
    }
    jrnE.Mark = r == 2 ? JRN_M_PENDING : JRN_M_DONE;
    if (!entry_put(j, n, &jrnE)) {
        return 0;
    }
    say(j, r == 2 ? "upgrade: changed, a restart owed: "
                  : "upgrade: changed: ", jrnE.Target);
    return 1;
}

int inst_jrn_keep(JRN *j, const char *text)
{
    char name[16];
    unsigned long n;
    int r;

    if (j->State != JRN_S_OPEN) {
        return 0;
    }
    for (n = 1; n <= JRN_ENTRIES_MAX; n++) {
        entry_name(name, 'K', n);
        r = j->Io->Get(j->Io->Ctx, name, jrnB, sizeof(jrnB));
        if (r == JRN_ABSENT) {
            return put_sure(j, name, text);
        }
        if (r != JRN_PRESENT) {
            return 0;
        }
    }
    return 0;
}

int inst_jrn_kept(JRN *j, unsigned long n, char *buf, size_t cap)
{
    char name[16];

    if (n == 0 || n > JRN_ENTRIES_MAX) {
        return JRN_ABSENT;
    }
    entry_name(name, 'K', n);
    return j->Io->Get(j->Io->Ctx, name, buf, cap);
}

int inst_jrn_commit(JRN *j)
{
    unsigned long n;

    if (j->State != JRN_S_OPEN) {
        return 0;
    }
    for (n = 1; n <= j->Entries; n++) {
        if (!entry_get(j, n, &jrnE) ||
            (jrnE.Mark != JRN_M_DONE && jrnE.Mark != JRN_M_PENDING)) {
            say(j, "upgrade journal: an entry not done at the commit", NULL);
            return 0;
        }
    }
    if (!j->Io->MarkerMake(j->Io->Ctx)) {
        say(j, "upgrade journal: the boot marker not made", NULL);
        return 0;
    }
    j->State = JRN_S_COMMITTED;
    if (!head_put(j)) {
        j->State = JRN_S_OPEN;
        return 0;
    }
    return 1;
}

/* ---- closing ---------------------------------------------------------------- */

/* The result written and flushed; the log; the trigger removed; the
 * journal deleted: each before the next (section 6.6, "Closed"). */
static int close_journal(JRN *j, const char *outcome)
{
    const JRN_IO *io = j->Io;
    char t[JRN_LINE_CHARS];
    size_t n = strlen(j->Id);

    copy(t, sizeof(t), j->Id);
    if (n + 1 < sizeof(t)) {
        t[n] = ';';
        copy(t + n + 1, sizeof(t) - n - 1, outcome);
    }
    if (!io->ResultPut(io->Ctx, t)) {
        say(j, "upgrade journal: the result not written", NULL);
        return 0;
    }
    say(j, "upgrade: ", outcome);
    if (!io->TriggerDel(io->Ctx)) {
        say(j, "upgrade journal: the trigger not removed", NULL);
        return 0;
    }
    if (!io->Drop(io->Ctx)) {
        say(j, "upgrade journal: not deleted", NULL);
        return 0;
    }
    j->State = JRN_S_NONE;
    say(j, "upgrade journal: closed", NULL);
    return 1;
}

static int late_remove_again(JRN *j);

/* The spent journal's closing: the result written (once), then the trigger
 * removed; the journal kept. */
static int spent_close(JRN *j)
{
    const JRN_IO *io = j->Io;
    char t[JRN_LINE_CHARS];
    char id[JRN_ID_CHARS];
    char left[JRN_LINE_CHARS / 2];
    int r = io->ResultGet(io->Ctx, t, sizeof(t));
    int out = 1;
    int moved = 0;
    int ran = 0;

    /* Spent short of a rollback that read back whole: xHCI98's
     * registrations stay out while this package may run the hardware
     * (design record 0056, section 10). Rolled back is read back once more:
     * the last attempt may have been cut before its failed read-back was
     * written. */
    if (j->State != JRN_S_ROLLED || j->Ops == NULL ||
        j->Ops->ReadBack == NULL || !j->Ops->ReadBack(j->Ops->Ctx)) {
        if (j->State == JRN_S_ROLLED) {
            /* Written before the net changes anything: a start after a cut
             * inside it finds the journal no longer rolled back, and runs
             * the net again whatever its read-back. */
            j->State = JRN_S_RBFAILED;
            if (!head_put(j)) {
                return JRN_T_UNREAD;
            }
            moved = 1;          /* a result written before is stale */
        }
        out = late_remove_again(j);
        ran = 1;
    }
    if (r == JRN_UNREADABLE) {
        return JRN_T_UNREAD;
    }
    /* Written again when it is not this journal's, or names another state
     * (a run cut after the state changed and before the result did). */
    if (moved || r != JRN_PRESENT || !inst_jrn_result_id(t, id, sizeof(id)) ||
        strcmp(id, j->Id) != 0 ||
        strstr(t, inst_jrn_state_name(j->State)) == NULL ||
        (out && strstr(t, "not taken out yet") != NULL) ||
        (ran && !out && strstr(t, "not taken out yet") == NULL)) {
        left[0] = '\0';
        if (j->Ops != NULL && j->Ops->Left != NULL) {
            j->Ops->Left(j->Ops->Ctx, left, sizeof(left));
        }
        sprintf(t, "%s;stopped after %d attempts; state %s", j->Id,
                JRN_ATTEMPTS, inst_jrn_state_name(j->State));
        /* What the safety net did, said before what is left. */
        if (ran && (!out || j->State == JRN_S_ROLLING ||
                    j->State == JRN_S_RBFAILED)) {
            strcat(t, out ? "; xHCI98's Tree and uninstall entry removed" :
                            "; xHCI98's Tree or uninstall entry not taken "
                            "out yet; tried again at the next start");
        }
        if (left[0] != '\0' && strlen(t) + strlen(left) + 9 < sizeof(t)) {
            strcat(t, "; left: ");
            strcat(t, left);
        }
        if (!io->ResultPut(io->Ctx, t)) {
            return JRN_T_UNREAD;
        }
        say(j, "upgrade: ", strchr(t, ';') + 1);
    }
    if (!out) {
        /* A registration of xHCI98's not taken out: the trigger kept, so
         * that the next start tries the safety net again (the state, no
         * longer rolled back, written above). */
        say(j, "upgrade journal: the attempts are spent; xHCI98's "
               "registrations not all taken out; tried again at the next "
               "start", NULL);
        return JRN_T_LEFT;
    }
    if (!io->TriggerDel(io->Ctx)) {
        return JRN_T_UNREAD;
    }
    say(j, "upgrade journal: the attempts are spent; kept", NULL);
    return JRN_T_SPENT;
}

/* ---- the rollback ------------------------------------------------------------ */

static int same(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

/* jrnE, read now as jrnCur, a key (kind other) that is still xHCI98's
 * by JRN_OPS.Theirs (none: every key is), late entries only: one this
 * package may have put
 * back only in part, written one value at a time. 1 so; 0 a value, or a
 * key written since by someone else. */
static int is_late(JRN *j)
{
    return j->Ops != NULL && j->Ops->Late != NULL &&
           j->Ops->Late(j->Ops->Ctx, jrnE.Kind, jrnE.Target);
}

static int key_theirs(JRN *j)
{
    if (!is_late(j)) {
        return 0;
    }
    /* No JRN_OPS.Theirs: a key is xHCI98's, a value written since is
     * not. */
    if (j->Ops->Theirs == NULL) {
        return jrnE.Kind == JRN_K_OTHER;
    }
    return j->Ops->Theirs(j->Ops->Ctx, jrnE.Kind, jrnE.Target, jrnCur);
}

/* One entry undone, read back, made durable, then marked undone. 1 done;
 * 0 not. */
/* recheck: an entry marked undone is read again and put back if it does not
 * read as before (a late entry the safety net took out again, the run cut
 * before its mark was written). */
static int undo_one(JRN *j, unsigned long n, int recheck)
{
    const JRN_IO *io = j->Io;

    if (!entry_get(j, n, &jrnE)) {
        say(j, "upgrade rollback: an entry not read", NULL);
        return 0;
    }
    if (jrnE.Mark == JRN_M_UNDONE && !recheck) {
        return 1;
    }
    if (io->Read(io->Ctx, jrnE.Kind, jrnE.Target, jrnCur, sizeof(jrnCur)) !=
            JRN_PRESENT) {
        say(j, "upgrade rollback: not read: ", jrnE.Target);
        return 0;
    }
    if (is_late(j) &&
        (jrnE.Mark == JRN_M_UNDONE || jrnE.Kind == JRN_K_OTHER) &&
        !same(jrnCur, jrnE.Former) && !same(jrnCur, jrnE.New) &&
        !key_theirs(j)) {
        /* A value put back before, and since written by someone else
         * (neither xHCI98's registration nor taken out), or a key another
         * program wrote since (JRN_OPS.Theirs), whatever its mark: left as
         * it is. A key of xHCI98's, put back only in part, is put back
         * whole. */
        say(j, "upgrade rollback: changed since it was put back; left: ",
            jrnE.Target);
        return 1;
    }
    if (jrnE.Mark == JRN_M_INTENDED && !same(jrnCur, jrnE.Former) &&
        !same(jrnCur, jrnE.New) && !key_theirs(j) &&
        !(j->Ops->RestoreUnbound && jrnE.Kind == JRN_K_DEVICE &&
          same(jrnCur, "-"))) {
        /* Neither the former data nor the new: what happened is not
         * known (section 6.6, "Recovery of an entry left intended"). */
        say(j, "upgrade rollback: neither the former data nor the new: ",
            jrnE.Target);
        return 0;
    }
    if (!same(jrnCur, jrnE.Former)) {
        int r;

        if (jrnE.Kind == JRN_K_DEVICE && !jrnMade) {
            /* A device's reinstall may answer with a restart flag, and the
             * run may end before that answer is recorded: the restart is
             * taken as owed, durably, before the reinstall is made, and
             * taken back only where every reinstall of this run answers
             * without one (section 6.7, item 2). */
            if (!io->MarkerMake(io->Ctx)) {
                say(j, "upgrade rollback: the boot marker not made", NULL);
                return 0;
            }
            j->Boot = 1;
            jrnMade = 1;
            if (!head_put(j)) {
                return 0;
            }
        }
        r = io->Apply(io->Ctx, jrnE.Kind, jrnE.Target, jrnE.Former);

        {
            char outcome[64];

            sprintf(outcome, "upgrade rollback: Apply outcome %d: ", r);
            say(j, outcome, jrnE.Target);
        }
        say(j, "upgrade rollback: expected: ", jrnE.Former);
        if (r == 0) {
            say(j, "upgrade rollback: apply failed: ", jrnE.Target);
            return 0;
        }
        if (io->Read(io->Ctx, jrnE.Kind, jrnE.Target, jrnCur,
                     sizeof(jrnCur)) != JRN_PRESENT) {
            say(j, "upgrade rollback: unreadable: ", jrnE.Target);
            return 0;
        }
        say(j, "upgrade rollback: read back: ", jrnCur);
        if (!same(jrnCur, jrnE.Former)) {
            say(j, "upgrade rollback: different: ", jrnE.Target);
            return 0;
        }
        if (r == 2) {
            /* A device given back that owes a restart is read back after
             * it (section 6.7, item 2). */
            jrnOwe = 1;
            j->Restart = 1;
        }
    }
    /* Durable even where it already read as before: a change put back by
     * an interrupted run may be visible and not yet on the disk. */
    if (!io->Durable(io->Ctx, jrnE.Kind, jrnE.Target)) {
        say(j, "upgrade rollback: not flushed: ", jrnE.Target);
        return 0;
    }
    jrnE.Mark = JRN_M_UNDONE;
    if (!entry_put(j, n, &jrnE)) {
        return 0;
    }
    say(j, "upgrade rollback: put back: ", jrnE.Target);
    return 1;
}

/* The flag b stays: a device put back with a restart owed is read back
 * only after that restart, whichever way the run ended. The failed state is
 * written before the safety net runs: a run cut inside the net leaves a
 * journal no longer rolled back, which the next run, or the spent closing,
 * takes up with the net again (design record 0056, section 10). */
static int rb_failed(JRN *j)
{
    int was = j->State;
    int put;

    j->State = JRN_S_RBFAILED;
    put = head_put(j);
    /* A rolled-back journal whose failed state was not written keeps its
     * registrations as they are: on the disk it still says rolled back,
     * and a start that reads it so must find them put back. */
    if (put || was != JRN_S_ROLLED) {
        late_remove_again(j);
    }
    if (!put) {
        return JRN_T_UNREAD;
    }
    return JRN_T_RBFAILED;
}

/* 1 when entry n is one JRN_OPS.Late names, 0 when not, -1 not read. */
static int late_at(JRN *j, unsigned long n)
{
    static JRN_ENTRY e;

    if (j->Ops == NULL || j->Ops->Late == NULL) {
        return 0;
    }
    if (!entry_get(j, n, &e)) {
        return -1;
    }
    return j->Ops->Late(j->Ops->Ctx, e.Kind, e.Target) ? 1 : 0;
}

/* The safety net (design record 0056, section 10; the maintainers: "Devices
 * first + safety net"): a rollback that stops before every device is back
 * on xHCI98 takes out again each registration of xHCI98's it had put back
 * (an earlier attempt's, or an earlier build's, which put them back first),
 * so that xHCI98's Tree and uninstall entry are never registered over this
 * package's drivers. Each entry is marked done again, so the next attempt
 * puts it back at its turn. Every one is tried; a failure is said. 1 every
 * one out, or left as written since by someone else; 0 not. */
static int late_remove_again(JRN *j)
{
    const JRN_IO *io = j->Io;
    unsigned long n;
    int was;
    int ok = 1;
    int l;

    /* Every late entry, whatever its mark: one put back by an attempt cut
     * before its mark was written still reads as done. */
    for (n = 1; n <= j->Entries; n++) {
        l = late_at(j, n);
        if (l == 0) {
            continue;
        }
        if (l < 0 || !entry_get(j, n, &jrnE)) {
            say(j, "upgrade rollback: an entry not read", NULL);
            ok = 0;
            continue;
        }
        if (io->Read(io->Ctx, jrnE.Kind, jrnE.Target, jrnCur,
                     sizeof(jrnCur)) != JRN_PRESENT) {
            say(j, "upgrade rollback: not taken out again: ", jrnE.Target);
            ok = 0;
            continue;
        }
        was = !same(jrnCur, jrnE.New);
        if (was && !same(jrnCur, jrnE.Former) && !key_theirs(j)) {
            /* A value that reads as neither xHCI98's registration as it was
             * nor taken out: written since by someone else, left as it is.
             * A key (xHCI98's uninstall entry, msconfig's copy of its Tree)
             * is taken out whatever it holds: it may be one this package
             * put back only in part, and its name is xHCI98's alone. */
            say(j, "upgrade rollback: not taken out again, changed since: ",
                jrnE.Target);
            continue;
        }
        if (was &&
            (io->Apply(io->Ctx, jrnE.Kind, jrnE.Target, jrnE.New) == 0 ||
             io->Read(io->Ctx, jrnE.Kind, jrnE.Target, jrnCur,
                      sizeof(jrnCur)) != JRN_PRESENT ||
             !same(jrnCur, jrnE.New))) {
            say(j, "upgrade rollback: not taken out again: ", jrnE.Target);
            ok = 0;
            continue;
        }
        /* Durable every time, an entry already out included: an earlier
         * net in this boot may have taken it out and failed to flush. */
        if (!io->Durable(io->Ctx, jrnE.Kind, jrnE.Target)) {
            say(j, "upgrade rollback: not taken out again: ", jrnE.Target);
            ok = 0;
            continue;
        }
        if (jrnE.Mark == JRN_M_DONE) {
            continue;               /* out, and marked so */
        }
        jrnE.Mark = JRN_M_DONE;
        if (!entry_put(j, n, &jrnE)) {
            say(j, "upgrade rollback: not taken out again: ", jrnE.Target);
            ok = 0;
            continue;
        }
        if (was) {
            say(j, "upgrade rollback: taken out again, the drivers not all "
                   "back: ", jrnE.Target);
        }
    }
    /* xHCI98's Tree value at login where no entry names it (absent at
     * stage 1, written again since). */
    if (j->Ops != NULL && j->Ops->Sweep != NULL &&
        !j->Ops->Sweep(j->Ops->Ctx)) {
        ok = 0;
    }
    return ok;
}

/* One pass over the entries, last first: late 0 every entry Late does not
 * name, late 1 those it does. 1 every one put back, 0 not. */
static int undo_pass(JRN *j, int late)
{
    unsigned long n;
    int l;

    for (n = j->Entries; n >= 1; n--) {
        l = late_at(j, n);
        if (l < 0) {
            say(j, "upgrade rollback: an entry not read", NULL);
            return 0;
        }
        if (l == late && !undo_one(j, n, late)) {
            return 0;
        }
    }
    return 1;
}

int inst_jrn_rollback(JRN *j, const char *why)
{
    const JRN_IO *io = j->Io;
    const JRN_OPS *ops = j->Ops;
    char reason[JRN_LINE_CHARS / 2];
    char out[JRN_LINE_CHARS];
    int r;

    if (why != NULL) {
        if (!put_sure(j, JRN_WHY, why)) {
            return JRN_T_UNREAD;
        }
        copy(reason, sizeof(reason), why);
    } else if (io->Get(io->Ctx, JRN_WHY, reason, sizeof(reason)) !=
                   JRN_PRESENT) {
        copy(reason, sizeof(reason), "an interrupted run");
    }
    if (j->State != JRN_S_ROLLED) {
        if (j->State != JRN_S_ROLLING) {
            j->State = JRN_S_ROLLING;
            if (!j->Rolled) {
                /* The first entry into rolling back: the counter reset in
                 * the same write, once in the journal's life. */
                j->Rolled = 1;
                j->Attempts = 0;
            }
            if (!head_put(j)) {
                return JRN_T_UNREAD;
            }
        }
        jrnOwe = 0;
        jrnMade = 0;
        /* The devices and every setting first; xHCI98's registrations
         * after the read-back below. */
        if (!undo_pass(j, 0)) {
            return rb_failed(j);
        }
        if (jrnMade && !jrnOwe) {
            /* Every reinstall of this run answered without a restart flag:
             * the marker taken back; where that fails, the restart stays
             * owed. */
            if (io->MarkerDrop(io->Ctx)) {
                j->Boot = 0;
                if (!head_put(j)) {
                    return JRN_T_UNREAD;
                }
            } else {
                jrnOwe = 1;
            }
        }
        if (jrnOwe) {
            /* The read-back waits for the restart: the marker made, the
             * state kept, this package and the trigger kept; the next
             * run after the restart reads the devices back. */
            say(j, "upgrade rollback: a device reinstall owes a restart; "
                   "read back after it", NULL);
            late_remove_again(j);
            return JRN_T_REBOOT;
        }
    }
    /* Read back and flushed before this package's removal, every time it
     * is tried, rolled back already included: a start between the runs
     * may have changed what a device runs (record 0056, section 7.2). */
    if (!ops->ReadBack(ops->Ctx)) {
        say(j, "upgrade rollback: a device did not read back on xHCI98",
            NULL);
        return rb_failed(j);
    }
    /* Every device back on xHCI98: its registrations now (record 0056,
     * section 10). */
    /* Every time, rolled back already included: a late entry taken out
     * again by a cut attempt that left the state rolled back is put back
     * here (undo_one's recheck). */
    if (!undo_pass(j, 1)) {
        return rb_failed(j);
    }
    if (!ops->FlushAll(ops->Ctx)) {
        say(j, "upgrade rollback: the last flush failed", NULL);
        return rb_failed(j);
    }
    if (j->State != JRN_S_ROLLED) {
        j->State = JRN_S_ROLLED;
        j->Boot = 0;
        if (!head_put(j)) {
            return JRN_T_UNREAD;
        }
    }
    r = ops->RemoveOurs(ops->Ctx);
    if (r == 0) {
        say(j, "upgrade rollback: this package not removed; tried again",
            NULL);
        return JRN_T_LEFT;
    }
    if (r == 3) {
        /* Left to the finishing step at the next start (record 0056,
         * section 7.2): the journal rolled back, its trigger kept. */
        say(j, "upgrade rollback: this package is removed at the next "
               "start", NULL);
        return JRN_T_DEFER;
    }
    if (r == 2) {
        j->Restart = 1;
    }
    copy(out, sizeof(out), "put back: ");
    strcat(out, reason);
    if (!close_journal(j, out)) {
        return JRN_T_UNREAD;
    }
    return JRN_T_ROLLED;
}

/* ---- a run that finds the journal ---------------------------------------------- */

static int removals(JRN *j)
{
    char done[JRN_LINE_CHARS - JRN_ID_CHARS - 2];
    char said[JRN_LINE_CHARS - JRN_ID_CHARS - 2];
    int r = j->Ops->Remove(j->Ops->Ctx);

    if (r == JRN_REMOVE_RESTART) {
        int before = j->Io->Marker(j->Io->Ctx);

        if (!j->Io->MarkerMake(j->Io->Ctx)) {
            if (before == JRN_ABSENT) {
                j->Io->MarkerDrop(j->Io->Ctx);
            }
            return JRN_T_UNREAD;
        }
        say(j, "upgrade: removals pending; restart Windows", NULL);
        return JRN_T_RESTART;
    }
    if (r == 0) {
        say(j, "upgrade: removals left; tried again at the next start", NULL);
        return JRN_T_LEFT;
    }
    if (r == 2) {
        j->Restart = 1;
    }
    /* The result points at the log, where stage 1's changed-settings list is
     * (design record 0002, section 6.5; roadmap question 1483). */
    copy(done, sizeof(done), r == 2 ? "done; a file is left for the next "
                                      "start; the log lists any xHCI98 "
                                      "settings that were changed"
                                    : "done; the log lists any xHCI98 "
                                      "settings that were changed");
    said[0] = '\0';
    if (j->Ops->Said != NULL && strlen(done) + 3 < sizeof(done)) {
        /* Only as much as fits after the done text: what does not fit is
         * left out whole by the caller, the rest said. */
        j->Ops->Said(j->Ops->Ctx, said, sizeof(done) - strlen(done) - 2);
    }
    if (said[0] != '\0' && strlen(done) + strlen(said) + 3 <= sizeof(done)) {
        strcat(done, "; ");
        strcat(done, said);
    }
    if (!close_journal(j, done)) {
        return JRN_T_UNREAD;
    }
    return JRN_T_DONE;
}

int inst_jrn_take_up(JRN *j, const JRN_IO *io, const JRN_OPS *ops, int by)
{
    char t[JRN_LINE_CHARS];
    char id[JRN_ID_CHARS];
    int r = inst_jrn_load(j, io, ops);

    if (r == JRN_UNREADABLE) {
        say(j, "upgrade journal: not read; nothing changed", NULL);
        return JRN_T_UNREAD;
    }
    if (r == JRN_ABSENT) {
        /* The finishing step with no journal open removes its own trigger
         * and ends (section 6.6, "The trigger"). */
        if (by == JRN_BY_TRIGGER && !io->TriggerDel(io->Ctx)) {
            return JRN_T_UNREAD;
        }
        return JRN_T_NONE;
    }
    say(j, "upgrade journal: found, state ", inst_jrn_state_name(j->State));
    if (j->Spent) {
        return spent_close(j);
    }
    r = io->ResultGet(io->Ctx, t, sizeof(t));
    if (r == JRN_UNREADABLE) {
        return JRN_T_UNREAD;
    }
    if (r == JRN_PRESENT && j->Id[0] != '\0' &&
        inst_jrn_result_id(t, id, sizeof(id)) && strcmp(id, j->Id) == 0) {
        /* Interrupted after its result was written: only the closing. */
        if (!io->TriggerDel(io->Ctx) || !io->Drop(io->Ctx)) {
            return JRN_T_UNREAD;
        }
        say(j, "upgrade journal: its closing finished", NULL);
        return JRN_T_CLOSED;
    }
    if (j->State == JRN_S_COMMITTED || j->State == JRN_S_CHECKED ||
        ((j->State == JRN_S_ROLLING || j->State == JRN_S_RBFAILED) &&
         j->Boot)) {
        r = io->Marker(io->Ctx);
        if (r == JRN_PRESENT) {
            say(j, "upgrade: Windows has not restarted since the restart "
                   "was asked for; restart it", NULL);
            return JRN_T_RESTART;
        }
        if (r != JRN_ABSENT) {
            return JRN_T_UNREAD;
        }
    }
    if (j->Attempts >= JRN_ATTEMPTS) {
        j->Spent = 1;
        if (!head_put(j)) {
            return JRN_T_UNREAD;
        }
        return spent_close(j);
    }
    /* The trigger in place before anything is changed: a run that goes on
     * without it could leave the journal with nothing to take it up at
     * the next start (section 6.6, "The trigger"). */
    r = io->Trigger(io->Ctx);
    if (r == JRN_ABSENT) {
        if (!io->TriggerSet(io->Ctx)) {
            say(j, "upgrade journal: the trigger could not be registered "
                   "again; nothing changed", NULL);
            return JRN_T_UNREAD;
        }
        say(j, "upgrade journal: the trigger registered again", NULL);
    } else if (r != JRN_PRESENT) {
        say(j, "upgrade journal: the trigger not read; nothing changed",
            NULL);
        return JRN_T_UNREAD;
    }
    if (by == JRN_BY_SETUP && j->State == JRN_S_ROLLED) {
        /* Rolled back and read back: what is left, this package's own
         * removal, is the finishing step's at the next start (record 0056,
         * section 7.2). Nothing charged, as before a restart owed. */
        say(j, "upgrade: rolled back; this package is removed at the next "
               "start; restart Windows", NULL);
        return JRN_T_RESTART;
    }
    /* Charged, written and flushed before anything is changed. */
    j->Attempts++;
    if (!head_put(j)) {
        return JRN_T_UNREAD;
    }
    switch (j->State) {
    case JRN_S_COMMITTED:
        if (!ops->Check(ops->Ctx)) {
            return inst_jrn_rollback(j, "the check after the restart failed");
        }
        j->State = JRN_S_CHECKED;
        if (!j->Checked) {
            j->Checked = 1;
            j->Attempts = 0;
        }
        if (!head_put(j)) {
            return JRN_T_UNREAD;
        }
        return removals(j);
    case JRN_S_CHECKED:
        return removals(j);
    case JRN_S_OPEN:
        return inst_jrn_rollback(j, "the first stage was interrupted");
    default:
        return inst_jrn_rollback(j, NULL);
    }
}

int inst_jrn_offer(JRN *j, int rollbackInstead)
{
    const JRN_IO *io = j->Io;

    if (!j->Spent) {
        return 0;
    }
    /* The result goes first: a result of this journal's id beside a
     * journal not spent reads as a closing interrupted. */
    if (!io->ResultDel(io->Ctx)) {
        return 0;
    }
    j->Spent = 0;
    j->Attempts = 0;
    if (rollbackInstead && j->State == JRN_S_COMMITTED) {
        j->State = JRN_S_ROLLING;
        j->Rolled = 1;
    }
    if (!head_put(j) || !io->TriggerSet(io->Ctx)) {
        return 0;
    }
    say(j, "upgrade journal: one more budget, the trigger registered again",
        NULL);
    return 1;
}

int inst_jrn_exit(const JRN *j, int outcome)
{
    switch (outcome) {
    case JRN_T_NONE:
    case JRN_T_CLOSED:
        return 0;
    case JRN_T_RESTART:
    case JRN_T_REBOOT:
        return 3;
    case JRN_T_DONE:
        return j->Restart ? 3 : 0;
    case JRN_T_ROLLED:
    case JRN_T_DEFER:
        return 2;
    case JRN_T_LEFT:
    case JRN_T_RBFAILED:
    case JRN_T_SPENT:
        return 4;
    default:
        return 5;
    }
}

int inst_jrn_result_id(const char *text, char *id, size_t cap)
{
    const char *p = strchr(text, ';');
    size_t n;

    if (p == NULL || (n = (size_t)(p - text)) + 1 > cap) {
        return 0;
    }
    memcpy(id, text, n);
    id[n] = '\0';
    return 1;
}

/* ---- WININIT.INI --------------------------------------------------------------- */

/* The line at p, trimmed, compared with s without regard to case. */
static int line_is(const char *p, const char *end, const char *s)
{
    size_t n = strlen(s);

    while (p < end && (*p == ' ' || *p == '\t')) {
        p++;
    }
    while (end > p && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) {
        end--;
    }
    if ((size_t)(end - p) != n) {
        return 0;
    }
    while (n-- > 0) {
        if (lower((unsigned char)*p++) != lower((unsigned char)*s++)) {
            return 0;
        }
    }
    return 1;
}

/* Internal ownership token in WININIT.INI. */
#define JRN_UAS_DELETE ";RDCUINST UAS delete "

static int wininit_add(const char *text, const char *path, char *out,
                       size_t cap, int owned)
{
    char line[JRN_LINE_CHARS];
    char entry[2 * JRN_LINE_CHARS];
    const char *p;
    const char *after = NULL;
    size_t len = text != NULL ? strlen(text) : 0;
    size_t ll;

    if (strlen(path) + 7 > sizeof(line)) {
        return 0;
    }
    strcpy(line, "NUL=");
    strcat(line, path);
    if (owned) {
        if (strlen(path) + sizeof(JRN_UAS_DELETE) > JRN_LINE_CHARS) {
            return 0;
        }
        strcpy(entry, JRN_UAS_DELETE);
        strcat(entry, path);
        strcat(entry, "\r\n");
    } else {
        entry[0] = '\0';
    }
    strcat(entry, line);
    p = text;
    while (p != NULL && *p != '\0') {
        const char *e = strchr(p, '\n');
        const char *next = e != NULL ? e + 1 : p + strlen(p);

        if (e == NULL) {
            e = next;
        }
        if (after == NULL && line_is(p, e, "[rename]")) {
            after = next;
        } else if (after != NULL && *p == '[') {
            break;
        } else if (after != NULL && line_is(p, e, line)) {
            return !owned && copy(out, cap, text);
        }
        p = next;
    }
    ll = strlen(entry);
    if (after != NULL) {
        size_t head = (size_t)(after - text);
        int nl = head > 0 && text[head - 1] != '\n';

        if (len + (size_t)nl * 2 + ll + 3 > cap) {
            return 0;
        }
        memcpy(out, text, head);
        if (nl) {
            memcpy(out + head, "\r\n", 2);
            head += 2;
        }
        memcpy(out + head, entry, ll);
        memcpy(out + head + ll, "\r\n", 2);
        strcpy(out + head + ll + 2, after);
        return 1;
    }
    if (len + 2 + 10 + ll + 3 > cap) {
        return 0;
    }
    if (len != 0) {
        memcpy(out, text, len);
    }
    out[len] = '\0';
    if (len != 0 && text[len - 1] != '\n') {
        strcat(out, "\r\n");
    }
    strcat(out, "[rename]\r\n");
    strcat(out, entry);
    strcat(out, "\r\n");
    return 1;
}

int inst_jrn_wininit_add(const char *text, const char *path, char *out,
                         size_t cap)
{
    return wininit_add(text, path, out, cap, 0);
}

int inst_jrn_wininit_add_uas(const char *text, const char *path, char *out,
                             size_t cap)
{
    return wininit_add(text, path, out, cap, 1);
}

char *inst_jrn_wininit_uas_line(char *text, const char *path)
{
    char marker[JRN_LINE_CHARS], entry[JRN_LINE_CHARS];
    char *p = text;
    int rename = 0;
    int marked = 0;

    if (strlen(path) + sizeof(JRN_UAS_DELETE) > sizeof(marker)) {
        return NULL;
    }
    strcpy(marker, JRN_UAS_DELETE);
    strcat(marker, path);
    strcpy(entry, "NUL=");
    strcat(entry, path);
    while (*p != '\0') {
        char *end = p;
        char *next;

        while (*end != '\0' && *end != '\r' && *end != '\n') {
            end++;
        }
        next = end;
        if (*next == '\r') {
            next++;
        }
        if (*next == '\n') {
            next++;
        }
        while (p < end && (*p == ' ' || *p == '\t')) {
            p++;
        }
        if (*p == '[') {
            rename = line_is(p, end, "[rename]");
        } else if (rename && marked && line_is(p, end, entry)) {
            return p;
        }
        marked = rename && line_is(p, end, marker);
        p = next;
    }
    return NULL;
}

int inst_jrn_wininit_drop(const char *text, const char *path, char *out,
                          size_t cap)
{
    char line[JRN_LINE_CHARS];
    const char *p = text;
    size_t o = 0;
    int in = 0;

    if (strlen(path) + 7 > sizeof(line)) {
        return 0;
    }
    strcpy(line, "NUL=");
    strcat(line, path);
    if (cap == 0) {
        return 0;
    }
    out[0] = '\0';
    while (p != NULL && *p != '\0') {
        const char *e = strchr(p, '\n');
        const char *next = e != NULL ? e + 1 : p + strlen(p);
        size_t n = (size_t)(next - p);

        if (e == NULL) {
            e = next;
        }
        {
            const char *q = p;

            while (q < e && (*q == ' ' || *q == '\t')) {
                q++;
            }
            if (q < e && *q == '[') {
                in = line_is(p, e, "[rename]");
            }
        }
        if (!(in && line_is(p, e, line))) {
            if (o + n + 1 > cap) {
                return 0;
            }
            memcpy(out + o, p, n);
            o += n;
            out[o] = '\0';
        }
        p = next;
    }
    return 1;
}

/* The two strings of "\??\" and path compared without regard to case. */
static int pending_is(const char *s, const char *path)
{
    size_t i;

    if (strncmp(s, "\\??\\", 4) != 0) {
        return 0;
    }
    s += 4;
    for (i = 0; s[i] != '\0' || path[i] != '\0'; i++) {
        if (lower((unsigned char)s[i]) != lower((unsigned char)path[i])) {
            return 0;
        }
    }
    return 1;
}

int inst_jrn_pending_drop(const char *in, size_t inLen, const char *path,
                          char *out, size_t cap, size_t *outLen)
{
    size_t i = 0;
    size_t o = 0;

    *outLen = 0;
    while (i < inLen && in[i] != '\0') {
        const char *src = in + i;
        size_t ns = strlen(src);
        const char *dst;
        size_t nd;

        if (i + ns + 1 >= inLen) {
            return 0;       /* a source with no target after it */
        }
        dst = src + ns + 1;
        nd = strlen(dst);
        if (i + ns + 1 + nd + 1 > inLen) {
            return 0;
        }
        if (!(nd == 0 && pending_is(src, path))) {
            if (o + ns + nd + 2 > cap) {
                return 0;
            }
            memcpy(out + o, src, ns + 1);
            o += ns + 1;
            memcpy(out + o, dst, nd + 1);
            o += nd + 1;
        }
        i += ns + 1 + nd + 1;
    }
    if (o != 0) {
        if (o + 1 > cap) {
            return 0;
        }
        out[o++] = '\0';    /* the list's own end */
    }
    *outLen = o;
    return 1;
}
