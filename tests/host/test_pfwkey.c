/*
 * test_pfwkey.c - Setup's writer of RDCUPFW.VXD's static-VxD key (design
 * record 0290, section 3) over a registry of one key: what each run leaves
 * for the next start, the change between the two ways the VxD runs, and a
 * write that fails.
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "test_harness.h"

#define INST_PFW_VXD_KEY    "key"
#define INST_PFW_FILE       "RDCUPFW.VXD"
#define INST_PATH_CHARS     260

typedef struct VAL {
    const char *Name;
    DWORD Type;
    DWORD Len;                  /* 0: not there */
    BYTE Data[32];
} VAL;

static VAL vals[4] = { { "StaticVxD" }, { "Start" }, { "RdcUsbPfwDecodeOnly" },
                       { "Other" } };
static int keyThere, writesLeft, lineRuns;
static int failOnce;            /* one write fails, the later ones hold */
static int pfwOnly, flagChanged, flagRestart, flagFailed;

static VAL *val(const char *name)
{
    int i;

    for (i = 0; i < 4; i++) {
        if (strcmp(vals[i].Name, name) == 0) {
            return &vals[i];
        }
    }
    CHECK(0, name);
    return &vals[3];
}

static int no_write(void)
{
    if (writesLeft > 0) {
        writesLeft--;
        return 0;
    }
    if (failOnce) {
        writesLeft = 100;
    }
    return 1;
}

static LONG open_key(HKEY *k)
{
    *k = (HKEY)1;
    return keyThere ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}

static LONG create_key(HKEY *k, DWORD *made)
{
    *k = (HKEY)1;
    *made = keyThere ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
    keyThere = 1;
    return ERROR_SUCCESS;
}

static LONG query(const char *name, DWORD *type, BYTE *data, DWORD *n)
{
    VAL *v = val(name);

    if (v->Len == 0) {
        return ERROR_FILE_NOT_FOUND;
    }
    *type = v->Type;
    if (*n < v->Len) {
        *n = v->Len;
        return ERROR_MORE_DATA;
    }
    *n = v->Len;
    memcpy(data, v->Data, v->Len);
    return ERROR_SUCCESS;
}

static LONG set(const char *name, DWORD type, const BYTE *data, DWORD n)
{
    VAL *v = val(name);

    if (no_write()) {
        return ERROR_ACCESS_DENIED;
    }
    v->Type = type;
    v->Len = n;
    memcpy(v->Data, data, n);
    return ERROR_SUCCESS;
}

static LONG del(const char *name)
{
    VAL *v = val(name);

    if (v->Len == 0) {
        return ERROR_FILE_NOT_FOUND;
    }
    if (no_write()) {
        return ERROR_ACCESS_DENIED;
    }
    v->Len = 0;
    return ERROR_SUCCESS;
}

static LONG del_key(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        vals[i].Len = 0;
    }
    keyThere = 0;
    return ERROR_SUCCESS;
}

#undef RegOpenKeyExA
#undef RegCreateKeyExA
#undef RegQueryValueExA
#undef RegSetValueExA
#undef RegDeleteValueA
#undef RegDeleteKeyA
#undef RegCloseKey
#define RegOpenKeyExA(root, sub, opt, sam, k)       open_key(k)
#define RegCreateKeyExA(root, sub, res, cls, opt, sam, sec, k, made) \
    create_key(k, made)
#define RegQueryValueExA(k, name, res, type, data, n) query(name, type, data, n)
#define RegSetValueExA(k, name, res, type, data, n)   set(name, type, data, n)
#define RegDeleteValueA(k, name)                    del(name)
#define RegDeleteKeyA(root, sub)                    del_key()
#define RegCloseKey(k)                              ((void)(k))
#define inst_eq(a, b)                               (strcmp((a), (b)) == 0)

static void out(const char *f, ...) { (void)f; }
static void logonly(const char *f, ...) { (void)f; }
static void pfw_line_value(void) { lineRuns++; }

#include "pfw_key_routes.h"

static void start(void)
{
    keyThere = lineRuns = flagChanged = flagRestart = flagFailed = 0;
    writesLeft = 100;
    (void)del_key();
}

static void again(int only)
{
    pfwOnly = only;
    flagChanged = flagRestart = flagFailed = 0;
}

static int only_value(void)
{
    VAL *v = val("RdcUsbPfwDecodeOnly");

    return v->Len == 0 ? -1 : v->Len == 4 && v->Type == REG_DWORD ?
           (int)*(DWORD *)v->Data : -2;
}

int main(void)
{
    int i;

    for (i = 0; i < 2; i++) {
        start();
        again(i);
        CHECK(pfw_key_write() && pfw_key_is_set(), "a first install");
        CHECK_EQ(only_value(), i ? 1 : -1, "its value");
        CHECK(flagChanged && flagRestart && !flagFailed, "a restart asked");
        again(i);
        CHECK(pfw_key_write() && !flagChanged && !flagRestart,
              "the same choice again changes nothing");
        again(!i);
        CHECK(pfw_key_write() && pfw_key_is_set(), "the other choice");
        CHECK_EQ(only_value(), i ? -1 : 1, "its value");
        CHECK(flagChanged && flagRestart && !flagFailed, "and a restart");
        again(i);
        CHECK(pfw_key_write(), "and back");
        CHECK_EQ(only_value(), i ? 1 : -1, "its value");
        CHECK_EQ(lineRuns, 4, "the interrupt lines' value seen to each time");
    }

    /* a value of another shape is put right, or removed */
    for (i = 0; i < 2; i++) {
        val("RdcUsbPfwDecodeOnly")->Type = REG_BINARY;
        val("RdcUsbPfwDecodeOnly")->Len = 1;
        again(i);
        CHECK(pfw_key_write() && !flagFailed, "a value of another type");
        CHECK_EQ(only_value(), i ? 1 : -1, "its value");
    }

    /* the value cannot be written or removed: said, the key left */
    for (i = 0; i < 2; i++) {
        start();
        again(!i);
        (void)pfw_key_write();
        again(i);
        writesLeft = 0;
        CHECK(!pfw_key_write() && flagFailed && pfw_key_is_set(),
              "a value that cannot be changed");
    }

    /* a key half written is taken back */
    for (i = 0; i < 3; i++) {
        start();
        again(1);
        writesLeft = i;
        CHECK(!pfw_key_write(), "a write of the key that fails");
        CHECK(!keyThere && val("StaticVxD")->Len == 0, "no key left behind");
        start();
        keyThere = 1;
        (void)set("Other", REG_DWORD, (const BYTE *)"abcd", 4);
        writesLeft = i;
        failOnce = 1;
        CHECK(!pfw_key_write(), "the same in a key that was there");
        CHECK(keyThere && val("StaticVxD")->Len == 0 && val("Other")->Len == 4,
              "no name left, the rest kept");
        CHECK_EQ(only_value(), -1, "nor which passes run");
        /* a name and a start of another form, there before */
        start();
        keyThere = 1;
        (void)set("StaticVxD", REG_SZ, (const BYTE *)"OTHER.VXD", 10);
        (void)set("Start", REG_DWORD, (const BYTE *)"\3\0\0", 4);
        writesLeft = i;
        failOnce = 1;
        CHECK(!pfw_key_write(), "the same over another entry");
        failOnce = 0;
        CHECK_EQ(only_value(), -1, "and no value of this run's");
        CHECK(val("StaticVxD")->Len == 10 && val("Start")->Len == 4 &&
              val("Start")->Type == REG_DWORD &&
              memcmp(val("StaticVxD")->Data, "OTHER.VXD", 10) == 0,
              "both as they were");
    }
    /* which passes run, as an earlier run left it */
    for (i = 0; i < 3; i++) {
        DWORD one = 1;

        start();
        again(0);
        keyThere = 1;
        (void)set("RdcUsbPfwDecodeOnly", REG_DWORD, (const BYTE *)&one, 4);
        writesLeft = i;
        failOnce = 1;
        CHECK(!pfw_key_write(), "a write that fails over that");
        failOnce = 0;
        CHECK_EQ(only_value(), 1, "is put back");
    }

    /* one too long to keep: nothing is written over it */
    start();
    again(1);
    keyThere = 1;
    val("StaticVxD")->Len = 1000;
    CHECK(!pfw_key_write() && val("StaticVxD")->Len == 1000,
          "a value that cannot be kept is left");
    CHECK(only_value() == -1 && val("Start")->Len == 0, "and nothing is written");
    printf("test_pfwkey: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
