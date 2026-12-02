/* test_trkey.c - the USB Tree's per-user settings key
 * (src/installer/rdcu_inst_trkey.c; design record 0002, section 2: the
 * names of the Tree's data follow its file name RDCUTR32.EXE; questions
 * 1146 to 1148). This project's own suite, not one of xHCI98's.
 *
 * Over an in-memory model of the two keys of HKEY_CURRENT_USER: the move
 * with no old key, with an old key and no new one, with both (the new
 * key's value kept), an empty old key, an old key that does not open, a
 * value not read, a value not written (the old key kept, and moved at the
 * next start without writing a value twice), the old key not deleted (and
 * deleted at the next start), the old key gone by the deletion (another
 * copy of the Tree moved it), more values than the bound, a value of the
 * largest size, a value or a size answered past the buffer and the
 * unnamed value; the uninstall's removal of both keys,
 * of one, of none, a deletion refused, and /list changing nothing. Then
 * the sources as they stand in the suite's stage: the names of the Tree's
 * data under the stem RDCUTR32 and none under RDCUTREE, the Tree's key
 * taken from the installer's name, the move called before the settings
 * are first read, and the uninstall removing the keys after the Tree's
 * copies are closed, and only when every copy is (else keeping the keys
 * and Setup's records), with a copy under the earlier file name that
 * cannot be deleted keeping Setup's records too.
 *
 * Run from the suite's stage folder (tests\run-host-tests.ps1). C89. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_trkey.h"
#include "../installer/rdcu_inst_core.h"
#include "trkey_uninstall_fixture.h"

/* ------------------------------------------------------------------ */
/* The model                                                          */
/* ------------------------------------------------------------------ */

#define M_VALUES 300
#define M_DATA   2100

typedef struct {
    char Name[300];
    unsigned long Type;
    unsigned char Data[M_DATA];
    unsigned long Size;
} MVAL;

typedef struct {
    int Present;
    int Count;
    MVAL V[M_VALUES];
} MKEY;

typedef struct {
    MKEY Old;
    MKEY New;
    int OldOpen;            /* open now                                  */
    int OpenFails;          /* OpenOld answers -1                        */
    int EnumFailAt;         /* EnumOld answers -1 at this index (-1 none) */
    const char *SetFails;   /* SetNew refuses this name (NULL none)      */
    int HaveNewFails;       /* HaveNew answers -1                        */
    int DeleteFails;        /* DeleteKey answers -1 for the old key      */
    int DeleteNewFails;     /* ... for the new key                       */
    int GoneAtDelete;       /* the old key vanishes before the deletion  */
    int HaveKeyFails;       /* HaveKey answers -1                        */
    int SizeOver;           /* EnumOld answers 1 with a size past dataCap */
    int Sets;               /* SetNew calls                              */
    int Deletes;            /* DeleteKey calls                           */
    int Closes;             /* CloseOld calls                            */
} MODEL;

static MODEL m;

static MVAL *find(MKEY *k, const char *name)
{
    int i;

    for (i = 0; i < k->Count; i++) {
        if (strcmp(k->V[i].Name, name) == 0) {
            return &k->V[i];
        }
    }
    return NULL;
}

static void put(MKEY *k, const char *name, unsigned long type,
                const void *data, unsigned long size)
{
    MVAL *v = find(k, name);

    k->Present = 1;
    if (v == NULL) {
        v = &k->V[k->Count++];
        strcpy(v->Name, name);
    }
    v->Type = type;
    memcpy(v->Data, data, size);
    v->Size = size;
}

static void put_dword(MKEY *k, const char *name, unsigned long d)
{
    unsigned char b[4];

    b[0] = (unsigned char)(d & 0xFF);
    b[1] = (unsigned char)((d >> 8) & 0xFF);
    b[2] = (unsigned char)((d >> 16) & 0xFF);
    b[3] = (unsigned char)((d >> 24) & 0xFF);
    put(k, name, 4UL, b, 4UL);
}

static unsigned long get_dword(MKEY *k, const char *name)
{
    MVAL *v = find(k, name);

    if (v == NULL || v->Size != 4) {
        return 0xDEADBEEFUL;
    }
    return (unsigned long)v->Data[0] | ((unsigned long)v->Data[1] << 8) |
           ((unsigned long)v->Data[2] << 16) |
           ((unsigned long)v->Data[3] << 24);
}

static MKEY *key_of(const char *path)
{
    if (strcmp(path, INST_TREE_KEY) == 0) {
        return &m.New;
    }
    if (strcmp(path, INST_TREE_KEY_OLD) == 0) {
        return &m.Old;
    }
    return NULL;
}

static int f_open_old(void *ctx)
{
    (void)ctx;
    if (!m.Old.Present) {
        return 0;
    }
    if (m.OpenFails) {
        return -1;
    }
    m.OldOpen = 1;
    return 1;
}

static int f_enum_old(void *ctx, unsigned long index, char *name,
                      size_t nameCap, unsigned long *type,
                      unsigned char *data, unsigned long dataCap,
                      unsigned long *size)
{
    MVAL *v;

    (void)ctx;
    if (!m.OldOpen) {
        return -1;
    }
    if ((int)index == m.EnumFailAt) {
        return -1;
    }
    if ((int)index >= m.Old.Count) {
        return 0;
    }
    v = &m.Old.V[index];
    if (m.SizeOver) {
        /* A reader that answers the size the value needs, not the size
         * it read. */
        strcpy(name, v->Name);
        *type = v->Type;
        *size = dataCap + 1;
        return 1;
    }
    if (strlen(v->Name) + 1 > nameCap || v->Size > dataCap) {
        return -1;
    }
    strcpy(name, v->Name);
    *type = v->Type;
    memcpy(data, v->Data, v->Size);
    *size = v->Size;
    return 1;
}

static void f_close_old(void *ctx)
{
    (void)ctx;
    m.OldOpen = 0;
    m.Closes++;
}

static int f_have_new(void *ctx, const char *name)
{
    (void)ctx;
    if (m.HaveNewFails) {
        return -1;
    }
    return m.New.Present && find(&m.New, name) != NULL;
}

static int f_set_new(void *ctx, const char *name, unsigned long type,
                     const unsigned char *data, unsigned long size)
{
    (void)ctx;
    m.Sets++;
    if (m.SetFails != NULL && strcmp(m.SetFails, name) == 0) {
        return 0;
    }
    put(&m.New, name, type, data, size);
    return 1;
}

static int f_have_key(void *ctx, const char *path)
{
    MKEY *k = key_of(path);

    (void)ctx;
    if (m.HaveKeyFails) {
        return -1;
    }
    return k != NULL && k->Present;
}

static int f_delete_key(void *ctx, const char *path, unsigned long *err)
{
    MKEY *k = key_of(path);

    (void)ctx;
    m.Deletes++;
    if (k == NULL) {
        return 0;
    }
    if (k == &m.Old && m.OldOpen) {
        /* The move must close the old key before it deletes it. */
        *err = 5UL;
        return -1;
    }
    if (k == &m.Old && m.GoneAtDelete) {
        k->Present = 0;
        k->Count = 0;
    }
    if (!k->Present) {
        return 0;
    }
    if ((k == &m.Old && m.DeleteFails) || (k == &m.New && m.DeleteNewFails)) {
        *err = 5UL;
        return -1;
    }
    k->Present = 0;
    k->Count = 0;
    return 1;
}

static INST_TRKEY_IO io = {
    NULL, f_open_old, f_enum_old, f_close_old, f_have_new, f_set_new,
    f_have_key, f_delete_key
};

static void reset(void)
{
    memset(&m, 0, sizeof(m));
    m.EnumFailAt = -1;
}

/* The Tree's values as an earlier build wrote them. */
static void old_tree_values(void)
{
    unsigned char rect[16];
    int i;

    for (i = 0; i < 16; i++) {
        rect[i] = (unsigned char)(i * 7 + 1);
    }
    put_dword(&m.Old, "View", 0x15UL);
    put_dword(&m.Old, "Splitter", 300UL);
    put(&m.Old, "Window", 3UL, rect, 16UL);
    put_dword(&m.Old, "TrayAtLogin", 0UL);
    put_dword(&m.Old, "WarnRemoved", 0UL);
    put_dword(&m.Old, "QuickSaveKey", 0x0753UL);
}

/* ------------------------------------------------------------------ */
/* The move                                                           */
/* ------------------------------------------------------------------ */

static void test_move(void)
{
    INST_TRKEY_MOVE c;
    int r;
    int i;
    char name[16];
    unsigned char big[INST_TRKEY_DATA_BYTES];

    /* No old key: nothing touched. */
    reset();
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_NONE, "no old key: nothing to move");
    CHECK(m.Sets == 0 && m.Deletes == 0 && !m.New.Present,
          "no old key: nothing written, nothing deleted");
    CHECK(c.Copied == 0 && c.Newer == 0 && c.Failed == 0,
          "no old key: the counts are zero");
    CHECK_EQ(m.Closes, 0, "no old key: nothing to close");

    /* No old key, a new one: left as it is. */
    reset();
    put_dword(&m.New, "View", 3UL);
    r = inst_trkey_move(&io, NULL);
    CHECK_EQ(r, INST_TRKEY_NONE, "new key alone: nothing to move");
    CHECK(get_dword(&m.New, "View") == 3UL && m.New.Count == 1,
          "new key alone: kept as it is");

    /* Old key, no new key: every value moved, the old key deleted. */
    reset();
    old_tree_values();
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "old key alone: moved");
    CHECK_EQ(c.Copied, 6UL, "old key alone: six values copied");
    CHECK(c.Newer == 0 && c.Failed == 0, "old key alone: none kept or failed");
    CHECK(!m.Old.Present, "old key alone: the old key deleted");
    CHECK(m.New.Present && m.New.Count == 6, "old key alone: the new key holds six");
    CHECK(get_dword(&m.New, "View") == 0x15UL &&
          get_dword(&m.New, "Splitter") == 300UL &&
          get_dword(&m.New, "TrayAtLogin") == 0UL &&
          get_dword(&m.New, "QuickSaveKey") == 0x0753UL,
          "old key alone: the DWORDs as they were");
    {
        MVAL *w = find(&m.New, "Window");
        CHECK(w != NULL && w->Type == 3UL && w->Size == 16UL &&
              w->Data[0] == 1 && w->Data[15] == (unsigned char)(15 * 7 + 1),
              "old key alone: the window's RECT, binary, byte for byte");
    }
    CHECK_EQ(m.Closes, 1, "old key alone: closed once");

    /* Both keys: the new key's value is kept. */
    reset();
    old_tree_values();
    put_dword(&m.New, "View", 0x01UL);
    put_dword(&m.New, "TrayAtLogin", 1UL);
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "both keys: moved");
    CHECK(c.Copied == 4UL && c.Newer == 2UL && c.Failed == 0,
          "both keys: four copied, two kept");
    CHECK(get_dword(&m.New, "View") == 0x01UL &&
          get_dword(&m.New, "TrayAtLogin") == 1UL,
          "both keys: the new key's values not overwritten");
    CHECK(get_dword(&m.New, "Splitter") == 300UL, "both keys: the others copied");
    CHECK(!m.Old.Present, "both keys: the old key deleted");

    /* An empty old key: deleted. */
    reset();
    m.Old.Present = 1;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "empty old key: moved");
    CHECK(!m.Old.Present && !m.New.Present && m.Sets == 0,
          "empty old key: deleted, no new key made");

    /* An old key that does not open: nothing touched. */
    reset();
    old_tree_values();
    m.OpenFails = 1;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_UNREAD, "old key not opened: unread");
    CHECK(m.Old.Present && m.Old.Count == 6 && m.Sets == 0 && m.Deletes == 0,
          "old key not opened: kept, nothing written");
    CHECK_EQ(m.Closes, 0, "old key not opened: nothing to close");

    /* A value not read: the old key kept. */
    reset();
    old_tree_values();
    m.EnumFailAt = 2;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_KEPT, "a value not read: kept");
    CHECK(m.Old.Present && m.Old.Count == 6 && m.Deletes == 0,
          "a value not read: the old key not deleted");
    CHECK(c.Copied == 2UL && c.Failed == 1UL,
          "a value not read: the two before it copied, the rest left");
    CHECK_EQ(m.Closes, 1, "a value not read: closed");
    m.EnumFailAt = -1;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "a value not read: moved at the next start");
    CHECK(c.Copied == 4UL && c.Newer == 2UL && m.New.Count == 6 && !m.Old.Present,
          "a value not read: the rest copied then, none twice");

    /* A value not written: the old key kept, then moved. */
    reset();
    old_tree_values();
    m.SetFails = "Window";
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_KEPT, "a value not written: kept");
    CHECK(c.Copied == 5UL && c.Failed == 1UL,
          "a value not written: the others copied");
    CHECK(m.Old.Present && m.Deletes == 0 && find(&m.New, "Window") == NULL,
          "a value not written: the old key not deleted");
    m.SetFails = NULL;
    m.Sets = 0;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "a value not written: moved at the next start");
    CHECK(m.Sets == 1 && c.Copied == 1UL && c.Newer == 5UL,
          "a value not written: only it written then");
    CHECK(find(&m.New, "Window") != NULL && !m.Old.Present,
          "a value not written: the new key whole, the old deleted");

    /* The new key not readable: nothing overwritten, the old key kept. */
    reset();
    old_tree_values();
    m.HaveNewFails = 1;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_KEPT, "new key not read: kept");
    CHECK(m.Sets == 0 && m.Old.Present && c.Failed == 6UL,
          "new key not read: nothing written over it");

    /* The old key not deleted: kept, and deleted at the next start. */
    reset();
    old_tree_values();
    m.DeleteFails = 1;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_KEPT, "old key not deleted: kept");
    CHECK(c.Copied == 6UL && m.Old.Present, "old key not deleted: values copied");
    m.DeleteFails = 0;
    m.Sets = 0;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "old key not deleted: deleted at the next start");
    CHECK(m.Sets == 0 && c.Newer == 6UL && !m.Old.Present,
          "old key not deleted: nothing written again");

    /* The old key gone by the deletion: as moved. */
    reset();
    old_tree_values();
    m.GoneAtDelete = 1;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "old key gone at the deletion: moved");

    /* The old key closed before it is deleted (the model refuses an open
     * key's deletion). */
    reset();
    old_tree_values();
    r = inst_trkey_move(&io, &c);
    CHECK(r == INST_TRKEY_MOVED && m.Deletes == 1, "the old key closed first");

    /* More values than the bound: the old key kept. */
    reset();
    for (i = 0; i < (int)INST_TRKEY_VALUES_MAX + 1; i++) {
        sprintf(name, "V%d", i);
        put_dword(&m.Old, name, (unsigned long)i);
    }
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_KEPT, "more values than the bound: kept");
    CHECK_EQ(c.Copied, INST_TRKEY_VALUES_MAX, "more values than the bound: the bound copied");
    CHECK(m.Old.Present && m.Deletes == 0, "more values than the bound: not deleted");

    /* Exactly the bound: moved. */
    reset();
    for (i = 0; i < (int)INST_TRKEY_VALUES_MAX; i++) {
        sprintf(name, "V%d", i);
        put_dword(&m.Old, name, (unsigned long)i);
    }
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "the bound's values: moved");
    CHECK_EQ(c.Copied, INST_TRKEY_VALUES_MAX, "the bound's values: all copied");

    /* A value of the largest size, and the unnamed value. */
    reset();
    for (i = 0; i < (int)sizeof(big); i++) {
        big[i] = (unsigned char)(i & 0xFF);
    }
    put(&m.Old, "Big", 3UL, big, INST_TRKEY_DATA_BYTES);
    put(&m.Old, "", 1UL, "x", 2UL);
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_MOVED, "largest value and unnamed value: moved");
    {
        MVAL *b = find(&m.New, "Big");
        MVAL *u = find(&m.New, "");
        CHECK(b != NULL && b->Size == INST_TRKEY_DATA_BYTES &&
              memcmp(b->Data, big, sizeof(big)) == 0,
              "the largest value whole");
        CHECK(u != NULL && u->Type == 1UL && u->Size == 2UL && strcmp((char *)u->Data, "x") == 0,
              "the unnamed value copied");
    }

    /* A value larger than the buffer: not moved, the old key kept. */
    reset();
    put_dword(&m.Old, "View", 1UL);
    m.Old.V[m.Old.Count].Size = INST_TRKEY_DATA_BYTES + 1;
    strcpy(m.Old.V[m.Old.Count].Name, "Huge");
    m.Old.Count++;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_KEPT, "a value past the buffer: kept");
    CHECK(m.Old.Present, "a value past the buffer: the old key stays");

    /* A size answered past the buffer: nothing written, the old key kept. */
    reset();
    put_dword(&m.Old, "View", 1UL);
    m.SizeOver = 1;
    r = inst_trkey_move(&io, &c);
    CHECK_EQ(r, INST_TRKEY_KEPT, "a size past the buffer: kept");
    CHECK_EQ(m.Sets, 0, "a size past the buffer: nothing written");
    CHECK(m.Old.Present, "a size past the buffer: the old key stays");
}

/* ------------------------------------------------------------------ */
/* The uninstall's removal                                            */
/* ------------------------------------------------------------------ */

static void test_remove(void)
{
    INST_TRKEY_GONE g;
    int r;

    reset();
    old_tree_values();
    put_dword(&m.New, "View", 1UL);
    r = inst_trkey_remove(&io, 0, &g);
    CHECK_EQ(r, 1, "both keys: removed");
    CHECK(strcmp(g.Path[0], INST_TREE_KEY) == 0 &&
          strcmp(g.Path[1], INST_TREE_KEY_OLD) == 0,
          "the new key, then the old");
    CHECK(g.State[0] == 1 && g.State[1] == 1, "both keys: each deleted");
    CHECK(!m.New.Present && !m.Old.Present, "both keys: neither left");

    reset();
    put_dword(&m.New, "View", 1UL);
    r = inst_trkey_remove(&io, 0, &g);
    CHECK(r == 1 && g.State[0] == 1 && g.State[1] == 0,
          "the new key alone: deleted, the old absent");

    reset();
    old_tree_values();
    r = inst_trkey_remove(&io, 0, &g);
    CHECK(r == 1 && g.State[0] == 0 && g.State[1] == 1 && !m.Old.Present,
          "the old key alone: deleted");

    reset();
    r = inst_trkey_remove(&io, 0, &g);
    CHECK(r == 1 && g.State[0] == 0 && g.State[1] == 0,
          "no key: nothing to remove");

    reset();
    old_tree_values();
    put_dword(&m.New, "View", 1UL);
    m.DeleteNewFails = 1;
    r = inst_trkey_remove(&io, 0, &g);
    CHECK_EQ(r, 0, "a deletion refused: not all removed");
    CHECK(g.State[0] == -1 && g.Error[0] == 5UL, "a deletion refused: said, with its error");
    CHECK(g.State[1] == 1 && !m.Old.Present, "a deletion refused: the other still deleted");

    reset();
    old_tree_values();
    put_dword(&m.New, "View", 1UL);
    m.Deletes = 0;
    r = inst_trkey_remove(&io, 1, &g);
    CHECK(r == 1 && g.State[0] == 1 && g.State[1] == 1,
          "/list: both keys found");
    CHECK(m.Deletes == 0 && m.New.Present && m.Old.Present,
          "/list: nothing deleted");

    reset();
    put_dword(&m.New, "View", 1UL);
    m.HaveKeyFails = 1;
    r = inst_trkey_remove(&io, 1, &g);
    CHECK(r == 0 && g.State[0] == -1, "/list: a key not read is said");
}

/* ------------------------------------------------------------------ */
/* The sources                                                        */
/* ------------------------------------------------------------------ */

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *b;

    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    b = (char *)malloc((size_t)n + 1);
    if (b == NULL) {
        fclose(f);
        return NULL;
    }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        fclose(f);
        return NULL;
    }
    b[n] = '\0';
    fclose(f);
    return b;
}

/* Occurrences of s in b. */
static int count(const char *b, const char *s)
{
    int n = 0;
    const char *p = b;
    size_t len = strlen(s);

    while ((p = strstr(p, s)) != NULL) {
        n++;
        p += len;
    }
    return n;
}

static int in_function(const char *source, const char *signature, const char *s)
{
    const char *body = strstr(source, signature);
    const char *end;
    const char *hit;

    if (body == NULL) {
        return 0;
    }
    end = strstr(body, "\r\n}");
    hit = strstr(body, s);
    return end != NULL && hit != NULL && hit < end;
}

static void test_eject_sources(const char *b)
{
    static const char *const usb[] = {
        "static const char *usb_why(int d)\r\n{",
        "static int usb_run(const USBREQ *q,",
        "static void usb_eject_ui(HWND owner,",
        "static int usb_run_eject(int d)\r\n{"
    };
    const char *reason = "it is not behind a Thunderbolt port";
    const char *cli = "static int run_eject(void)\r\n{";
    const char *details = "static void details_of(TR_TEXT *t, int i, int fetch)\r\n{";
    const char *render = "static void details_eject(TR_TEXT *t, int d)\r\n{";
    size_t i;

    CHECK(in_function(b, "static int unit_of_node(int i)\r\n{",
                      "\r\n        return tr_eject_target(d, usb_port_device(d), usb_listed(d),\r\n"
                      "                               gw.N[d].UsbOf, gw.N[d].UnitOf);"),
          "the window returns the common eject target for a selected devnode");
    CHECK(in_function(b, cli,
                      "\r\n        u = tr_eject_target(d, usb_port_device(d), usb_listed(d),\r\n"
                      "                            gw.N[d].UsbOf, gw.N[d].UnitOf);\r\n"
                      "        if (usb_port_device(u)) {\r\n"
                      "            free(q);\r\n"
                      "            return usb_run_eject(u);"),
          "the command line dispatches the common eject target");
    CHECK(in_function(b, details,
                      "\r\n    case K_DEV: {\r\n"
                      "        int d = n->Dn;\r\n"
                      "        tr_printf(t, \"\\001%s\\n\", dn_name(&gw.N[d]));\r\n"
                      "        details_eject(t, tr_eject_target(d, usb_port_device(d), usb_listed(d),\r\n"
                      "                                         gw.N[d].UsbOf, gw.N[d].UnitOf));"),
          "device details render the common eject target");
    CHECK(in_function(b, "static void details_uport(TR_TEXT *t, int i, int fetch)\r\n{",
                      "\r\n    if (p->Dn >= 0) {\r\n"
                      "        int d = p->Dn;\r\n"
                      "        details_eject(t, tr_eject_target(d, usb_port_device(d), usb_listed(d),\r\n"
                      "                                         gw.N[d].UsbOf, gw.N[d].UnitOf));"),
          "USB port details render the common eject target");
    CHECK(in_function(b, render,
                      "\r\n    if (!usb_port_device(d)) {\r\n"
                      "        details_unit(t, d);\r\n"
                      "        return;\r\n"
                      "    }\r\n"
                      "    if (gw.N[d].UsbRule == TR_UE_OFFER) {"),
          "details render unit or USB wording according to the target");
    CHECK(strstr(b, "usb_port_device(d) && !usb_listed(u)") == NULL &&
          !in_function(b, details, "usb_port_device(n->Dn) || gw.N[n->Dn].UsbOf >= 0") &&
          strstr(b, "tr_eject_pick(") == NULL,
          "the former eject target overrides are gone");
    CHECK(in_function(b, "static void ej_unit_run(HWND owner, int u, int fromTray)\r\n{",
                      "if (usb_port_device(u))"),
          "window and tray send USB targets to the USB refusal path");
    CHECK(count(b, reason) == 2 &&
          in_function(b, "static const char *ej_why_not(int u)\r\n{", reason),
          "the Thunderbolt port refusal belongs to the Thunderbolt reason");
    for (i = 0; i < sizeof(usb) / sizeof(usb[0]); i++) {
        CHECK(strstr(b, usb[i]) != NULL &&
              !in_function(b, usb[i], reason) &&
              !in_function(b, usb[i], "ej_first(") &&
              !in_function(b, usb[i], "ej_why_not("),
              "USB details and refusals do not use the Thunderbolt reason");
    }
}

/* Host fixture, no kernel IRQL or lock. */
static void test_sources(void)
{
    static const char *const tree[] = {
        "../tree/rdcutree.c", "../tree/rdcu_tr_core.c", "../tree/rdcu_tr_set.c",
        "../tree/rdcu_tr_snap.c", "../tree/rdcu_tr_cms.c", "../tree/rdcu_tr_cmsw.c",
        "../tree/rdcu_tr_core.h", "../tree/rdcu_tr_log.h"
    };
    char *b;
    char *s;
    char *e;
    char what[96];
    size_t i;

    CHECK(strlen("RDCUTR32") == strlen("RDCUTREE"),
          "the stems are the same width (the 8.3 names and the help's columns)");
    CHECK(strcmp(INST_TREE_KEY, "Software\\RDC\\RDCUTR32") == 0,
          "the Tree's key is Software\\RDC\\RDCUTR32");
    CHECK(strcmp(INST_TREE_KEY_OLD, "Software\\RDC\\RDCUTREE") == 0,
          "the earlier build's key is Software\\RDC\\RDCUTREE");
    CHECK(strcmp(INST_TREE_EXE_OLD, "RDCUTREE.EXE") == 0,
          "the earlier build's file name is RDCUTREE.EXE");

    /* No name of the Tree's data under the old stem. */
    for (i = 0; i < sizeof(tree) / sizeof(tree[0]); i++) {
        b = slurp(tree[i]);
        sprintf(what, "%s read", tree[i]);
        CHECK(b != NULL, what);
        if (b == NULL) {
            continue;
        }
        sprintf(what, "%s: no RDCUTREE", tree[i]);
        CHECK_EQ(count(b, "RDCUTREE"), 0, what);
        free(b);
    }

    b = slurp("../tree/rdcutree.c");
    if (b != NULL) {
        test_eject_sources(b);
        CHECK(strstr(b, "#define TR_SETTINGS_KEY INST_TREE_KEY") != NULL,
              "the Tree's key is the installer's name");
        CHECK(count(b, "Software\\\\RDC") == 0,
              "no other spelling of the Tree's key in rdcutree.c");
        CHECK(strstr(b, "\"%s\\\\RDCUTR32.DEV\"") != NULL &&
              strstr(b, "\"%s\\\\RDCUTR32.TXT\"") != NULL,
              "the snapshot's report reads RDCUTR32.DEV and .TXT");
        CHECK(strstr(b, "\"/snapshot RDCUTR32 /c %d /nokeys\"") != NULL,
              "the Tree's own snapshot run names the base RDCUTR32");
        CHECK(count(b, "tr_cms_append(f, dir, \"RDCUTR32\")") == 1 &&
              count(b, "tr_cms_remove(dir, \"RDCUTR32\")") == 1,
              "the connection managers' state under the base RDCUTR32");
        CHECK(strstr(b, "\"%s\\\\RDCUTR32%s\"") != NULL &&
              strstr(b, "\"%s\\\\RDCUTR32%s.TMP\"") != NULL,
              "the snapshot's files removed under RDCUTR32");
        CHECK(strstr(b, "\"rdcutr32-report.txt\"") != NULL,
              "the report's default file name rdcutr32-report.txt");
        s = strstr(b, "static void details_uport(TR_TEXT *t, int i, int fetch)\r\n{");
        e = s != NULL ? strstr(s, "\n}") : NULL;
        if (e != NULL) {
            char *call = strstr(s, "tr_speed_declare_text(t, speed, p->HaveV2, p->V2Proto, p->V2Flags,");
            CHECK(call != NULL && call < e,
                  "the USB port details use the tested speed declaration formatter");
        } else {
            CHECK(0, "the USB port details function was found");
        }
        /* The move before the first read of the settings in WinMain. */
        s = strstr(b, "int WINAPI WinMain(");
        CHECK(s != NULL, "WinMain found");
        if (s != NULL) {
            char *mv = strstr(s, "inst_trkey_move_user(");
            char *tray = strstr(s, "login_read(&v)");
            char *load = strstr(s, "settings_load();");
            CHECK(mv != NULL && tray != NULL && load != NULL && mv < tray && mv < load,
                  "the move runs before the tray's and the window's first read");
        }
        free(b);
    }

    b = slurp("../tree/rdcu_tr_snap.c");
    if (b != NULL) {
        CHECK(strstr(b, "base = \"RDCUTR32\";") != NULL,
              "the default snapshot base RDCUTR32");
        CHECK(strstr(b, "(default RDCUTR32)") != NULL &&
              strstr(b, "Default RDCUTR32,") != NULL,
              "the help says the default base RDCUTR32");
        CHECK(in_function(b, "int tr_snap_main(int argc, char **argv)\r\n{",
                          "\"RDC USB Tree\\n(View > Logging level), or run RDCUTR32 \"\r\n"
                          "                   \"/setlevel rdcuxhci=<0-2>, then restart."),
              "legacy snapshot switch message names /setlevel rdcuxhci=<0-2>");
        CHECK(in_function(b, "static int probe_route(HANDLE device)\r\n{",
                          "\"1. an rdcuxhci whose channel was set to level 0 (off). \"\r\n"
                          "                      \"Run RDCUTR32 /setlevel rdcuxhci=1 to restore it, then \""),
              "declined snapshot probe names level 0 and restores level 1");
        free(b);
    }
    b = slurp("../tree/rdcu_tr_core.c");
    if (b != NULL) {
        CHECK(strstr(b, "\"RDCUTR32 ANSWER 1\"") != NULL, "the answer's token RDCUTR32 ANSWER");
        free(b);
    }
    b = slurp("../tree/rdcu_tr_set.c");
    if (b != NULL) {
        CHECK(strstr(b, "\"RDCUTR32-SET 1\\n\"") != NULL, "the request's head RDCUTR32-SET");
        free(b);
    }

    /* The uninstall: both keys, after the Tree's copies are closed, in
     * both the run and /list. */
    b = slurp("../installer/rdcu_inst_eng.c");
    CHECK(b != NULL, "rdcu_inst_eng.c read");
    if (b != NULL) {
        s = strstr(b, "static void tray_remove(void)");
        CHECK(s != NULL, "tray_remove found");
        if (s != NULL) {
            e = strstr(s, "\n}");
            CHECK(e != NULL, "tray_remove's end found");
            if (e != NULL) {
                char *lst = strstr(s, "if (opts.List) {");
                char *ret = lst != NULL ? strstr(lst, "return;") : NULL;
                char *k1 = strstr(s, "tray_keys_remove();");
                char *k2 = k1 != NULL ? strstr(k1 + 1, "tray_keys_remove();") : NULL;
                char *rm = strstr(s, "tray_remove_in(&t[i]);");
                char *un = strstr(s, "maint_unlock();");
                CHECK(lst != NULL && ret != NULL && k1 != NULL && k1 < ret,
                      "/list says which keys would go");
                CHECK(k2 != NULL && rm != NULL && un != NULL && rm < k2 && k2 < un && un < e,
                      "the run removes the keys after the copies are closed, under the lock");
                CHECK(count(s, "tray_old_exe_remove(t[i].Dir);") >= 2,
                      "the earlier file name removed in the run and in /list");
                /* The keys only once every copy is closed: a copy still
                 * running writes its key again when it closes. */
                CHECK(strstr(s, "closed &= tray_remove_in(&t[i]);") != NULL &&
                      strstr(s, "closed &= tray_old_exe_remove(t[i].Dir);") != NULL,
                      "the run gathers whether each copy is closed");
                {
                    char *g = strstr(s, "if (closed) {\r\n        tray_keys_remove();\r\n    } else {");
                    char *st = g != NULL ? strstr(g, "flagSteps = 1;") : NULL;
                    CHECK(g != NULL && g == k2 - strlen("if (closed) {\r\n        ") &&
                          st != NULL && st < un,
                          "the keys removed only when every copy is closed, else kept with Setup's records");
                }
            }
        }
        s = strstr(b, "static int tray_remove_in(const TRAY_PATHS *t)");
        CHECK(s != NULL, "tray_remove_in found");
        if (s != NULL) {
            char *d = strstr(s, "closed = !envNow.Nt || tray_close(t->Del);");
            char *a = strstr(s, "if (!file_exists(t->Exe, NULL)) {\r\n        return closed;");
            char *x = strstr(s, "closed &= tray_close(t->Exe);");
            CHECK(d != NULL && a != NULL && x != NULL && d < a && a < x,
                  "tray_remove_in answers whether its copy is closed, a running .DEL on NT included");
        }
        s = strstr(b, "static int tray_old_exe_remove(const char *dir)");
        CHECK(s != NULL, "tray_old_exe_remove found");
        if (s != NULL) {
            e = strstr(s, "\n}");
            {
                char *c = strstr(s, "closed = tray_close(exe);");
                char *f = strstr(s, "could not be deleted (error %lu)");
                char *st = f != NULL ? strstr(f, "flagSteps = 1;") : NULL;
                CHECK(c != NULL && e != NULL && c < e,
                      "the earlier file name's copy: whether it is closed");
                CHECK(st != NULL && e != NULL && st < e,
                      "the earlier file name not deleted: Setup and its records kept");
            }
        }
        s = strstr(b, "static void tray_keys_remove(void)");
        CHECK(s != NULL && strstr(s, "inst_trkey_remove_user(opts.List, &g);") != NULL,
              "the uninstall removes through inst_trkey_remove_user");
        free(b);
    }
}

static void test_preview_lines(void)
{
    const char *paths[] = {INST_TREE_KEY, INST_TREE_KEY_OLD};
    char text[128];
    char wrapped[128];
    char expected[96];
    int i;

    for (i = 0; i < INST_TRKEY_KEYS; i++) {
        sprintf(text, INST_TREE_KEY_PREVIEW, paths[i]);
        sprintf(expected, "(HKCU\\%s) would be removed.", paths[i]);
        inst_wrap_text(text, wrapped, sizeof(wrapped));
        CHECK(strstr(wrapped, expected) != NULL,
              "the console preview keeps the key and disposition on one line");
    }
}

static void test_guest_uninstall_args(void)
{
    char *w9x[] = {"RDCUINST.EXE", "/uninstall", "/yes", "/nopause",
                   "/notray", "/log", "C:\\E0\\UI.LOG"};
    char *nt[] = {"RDCUINST.EXE", "/uninstall", "/yes", "/nopause",
                  "/notray", "/log", "C:\\E0\\UI.LOG"};
    char *invalid[] = {"RDCUINST.EXE", "/uninstall", "/defaults"};
    char err[128];
    INST_OPTS opts;

    CHECK(inst_parse_args(7, w9x, &opts, err, sizeof(err)) == 0 &&
          opts.Uninstall && opts.Yes && strcmp(opts.Log, w9x[6]) == 0,
          "Windows 98 SE and Me: scripted uninstall with /notray reaches cleanup");
    CHECK(inst_parse_args(7, nt, &opts, err, sizeof(err)) == 0 &&
          opts.Uninstall && opts.Yes && strcmp(opts.Log, nt[6]) == 0,
          "Windows 2000: scripted uninstall with /notray reaches cleanup");
    CHECK(inst_parse_args(3, invalid, &opts, err, sizeof(err)) != 0 &&
          strstr(err, "/defaults") != NULL,
          "a refused uninstall option is named in the diagnostic");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_move();
    test_remove();
    test_guest_uninstall_args();
    test_preview_lines();
    test_sources();
    test_uninstall_routes();
    printf("test_trkey: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
