/* test_fnplan.c - independent driver transactions with failing durable IO. */
#include <stdio.h>
#include <string.h>
#include "test_harness.h"
#include "../installer/rdcu_inst_cls.h"

typedef struct FAKE {
    int Fail;
    int UndoFail;
    int Pending;
    int File;
    int Old;
    int Staged;
    int Complete;
    int Notify;
    int Foreign;
    int Used;
    int Unread;
} FAKE;

static int recover(void *v)
{
    FAKE *f = (FAKE *)v;
    if (f->Unread || f->Fail == INST_FN_TX_RECOVER) {
        return 0;
    }
    if (f->Pending) {
        if (f->UndoFail || f->Used) {
            return 0;
        }
        f->File = f->Old;
        f->Staged = 0;
        f->Pending = 0;
    }
    return 1;
}
static int begin(void *v)
{
    FAKE *f = (FAKE *)v;
    if (f->Foreign) {
        return 0;
    }
    f->Old = f->File;
    f->Pending = 1;
    return f->Fail != INST_FN_TX_BEGIN;
}
static int copy(void *v)
{
    FAKE *f = (FAKE *)v;
    f->File = 2;
    return f->Fail != INST_FN_TX_COPY;
}
static int stage(void *v)
{
    FAKE *f = (FAKE *)v;
    f->Staged = 1;
    return f->Fail != INST_FN_TX_STAGE;
}
static int readback(void *v)
{
    FAKE *f = (FAKE *)v;
    return f->File == 2 && f->Staged && f->Fail != INST_FN_TX_READ;
}
static int complete(void *v)
{
    FAKE *f = (FAKE *)v;
    if (f->Fail == INST_FN_TX_COMMIT) {
        return 0;
    }
    f->Complete = 1;
    f->Pending = 0;
    return 1;
}
static int remove_owned(void *v)
{
    FAKE *f = (FAKE *)v;
    if (f->Used || f->Unread || f->Foreign) {
        return 0;
    }
    f->Staged = 0;
    f->File = 0;
    f->Complete = 0;
    return 1;
}
static void notify(void *v)
{
    FAKE *f = (FAKE *)v;
    CHECK(f->Complete && !f->Pending, "enumeration follows durable completion");
    f->Notify++;
}
static void init(INST_FN_IO *io, FAKE *f)
{
    memset(f, 0, sizeof(*f));
    memset(io, 0, sizeof(*io));
    io->Ctx = f;
    io->Recover = recover;
    io->Begin = begin;
    io->Copy = copy;
    io->Stage = stage;
    io->Read = readback;
    io->Complete = complete;
    io->Undo = recover;
    io->Remove = remove_owned;
    io->Notify = notify;
}

int main(void)
{
    INST_FN_IO io;
    INST_FN_IO nextio;
    INST_FN_RUN r;
    FAKE f;
    FAKE next;
    int boundary;
    int old;
    INST_FN_RECORD record;
    char v[700];
    char bad[700];
    static const char hash[] =
        "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF";
    sprintf(v, "2 C 00000001 %s C:\\RDCUSB\\CLASS\\fixture.inf", hash);
    CHECK(inst_fn_record_parse(v, &record), "complete copy record decodes");
    CHECK(record.Mode == 'C' && strcmp(record.Token, "00000001") == 0,
          "outcome and transaction identity survive readback");
    CHECK(inst_fn_record_owns(&record, "c:\\rdcusb\\class\\fixture.inf", hash),
          "exact owned path and content authorize work");
    CHECK(!inst_fn_record_owns(&record, "C:\\WINDOWS\\INF\\fixture.inf", hash),
          "Windows path is not authorized by a CLASS record");
    CHECK(!inst_fn_record_owns(&record, record.Path, "foreign"),
          "changed or foreign content is not owned");
    strcpy(bad, v); bad[0] = '1';
    CHECK(!inst_fn_record_parse(bad, &record), "unversioned legacy data is not proof");
    strcpy(bad, v); bad[2] = 'P';
    CHECK(!inst_fn_record_parse(bad, &record), "pending data is not completion");
    strcpy(bad, v); bad[13] = 'Z';
    CHECK(!inst_fn_record_parse(bad, &record), "malformed hash refused");
    strcpy(bad, v); bad[78] = '.';
    CHECK(!inst_fn_record_parse(bad, &record), "relative ownership path refused");
    strcpy(bad, v); strcat(bad, "\rforeign");
    CHECK(!inst_fn_record_parse(bad, &record), "control bytes cannot extend ownership");
    CHECK(!inst_fn_record_parse("2 C", &record), "short record refused safely");
    sprintf(v, "3 C 00000002 %s %s C:\\RDCUSB\\CLASS\\rdcumsc.inf", hash, hash);
    CHECK(inst_fn_record_parse(v, &record) && strcmp(record.ImageHash, hash) == 0,
          "copy-only storage records both the image and INF");
    v[78] = 'Z';
    CHECK(!inst_fn_record_parse(v, &record), "an invalid companion hash proves no selection");
    sprintf(v, "3 S 00000003 %s %s C:\\RDCUSB\\CLASS\\rdcuas.inf", hash, hash);
    CHECK(inst_fn_record_parse(v, &record) && record.Mode == 'S' &&
          strcmp(record.ImageHash, hash) == 0, "UAS stage records both files");
    CHECK(inst_fn_adopt_copy(0, hash, hash, NULL), "identical legacy CLASS bytes can be adopted");
    CHECK(!inst_fn_adopt_copy(0, "foreign", hash, NULL) &&
          !inst_fn_adopt_copy(-1, hash, hash, NULL),
          "changed or unread legacy ownership cannot be adopted");
    CHECK(inst_fn_adopt_copy(1, hash, "new", hash) &&
          !inst_fn_adopt_copy(1, hash, hash, "stale"),
          "owned prior copy is replaceable only when its hash still holds");
    for (old = 0; old < 2; old++) {
        for (boundary = INST_FN_TX_BEGIN; boundary <= INST_FN_TX_COMMIT;
             boundary++) {
            init(&io, &f);
            f.File = old;
            f.Fail = boundary;
            inst_fn_run(&io, 0, &r);
            CHECK(!r.Ok && r.Failed == boundary, "failure boundary retained");
            CHECK(!r.Left && !f.Pending && f.File == old,
                  "failed driver restores its previous files");
            CHECK(!f.Staged && !f.Complete && !f.Notify,
                  "failed transaction cannot enumerate or claim completion");
            init(&nextio, &next);
            inst_fn_run(&nextio, 0, &r);
            CHECK(r.Ok && next.Complete && next.Notify == 1,
                  "an independent driver succeeds after another fails");
            CHECK(f.File == old, "the next driver cannot mutate the first");
        }
    }
    init(&io, &f);
    f.File = 1;
    f.Fail = INST_FN_TX_STAGE;
    f.UndoFail = 1;
    inst_fn_run(&io, 0, &r);
    CHECK(r.Left && f.Pending && !f.Notify, "unresolved work stays journaled");
    f.Fail = 0;
    f.UndoFail = 0;
    inst_fn_run(&io, 0, &r);
    CHECK(r.Ok && !f.Pending && f.Notify == 1, "rerun resolves intent first");
    f.Used = 1;
    inst_fn_run(&io, 1, &r);
    CHECK(!r.Ok && r.Left && f.File == 2 && f.Staged,
          "in-use staging retains its files and ownership");
    f.Used = 0;
    f.Foreign = 1;
    inst_fn_run(&io, 1, &r);
    CHECK(!r.Ok && f.File == 2 && f.Staged, "foreign store entries stay");
    f.Foreign = 0;
    f.Unread = 1;
    inst_fn_run(&io, 1, &r);
    CHECK(!r.Ok && f.File == 2 && f.Staged, "unread ownership stays");
    f.Unread = 0;
    inst_fn_run(&io, 1, &r);
    CHECK(r.Ok && !f.File && !f.Staged && !f.Complete,
          "owned unused selection is removed");
    CHECK_EQ(INST_SET_COUNT, 3, "three distinct optional sets");
    CHECK(strcmp(inst_other_folder(INST_SET_EXT), "EXTDRV") == 0,
          "external directory is not NONFREE");
    CHECK(strcmp(inst_other_prefix(INST_SET_EXT), "external") == 0,
          "external STAGE prefix");
    CHECK(strcmp(inst_other_subkey(INST_SET_EXT), "Ext") == 0,
          "external ownership namespace");
    CHECK(inst_other_9x_stageable(INST_SET_EXT, "serial/fixture"),
          "external packages use the 9x publication gate");
    printf("test_fnplan: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
