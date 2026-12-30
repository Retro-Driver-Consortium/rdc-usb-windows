/* test_upg.c - the upgrade from xHCI98, its first stage, as the engine runs
 * it: the pure half src/installer/rdcu_inst_upg.c (design record 0056).
 * What a Setup run does after a take-up, the facts that are rules, the
 * data texts, a key given its copy (stopped part-way and run again), the
 * rollback material's files of an INF, the devices beneath a controller,
 * and stage 1's steps over the journal on a fixture JRN_IO; and, read from
 * the engine's source as it stands (src/installer/rdcu_inst_eng.c), that
 * every use of upg_drv_key takes only its answer 1 for a path, and that an
 * upgrade's line for the USB drivers' box names no switch the upgrade
 * refuses, and that the decision names neither direct boot-path probe.
 * The removal and rollback sweep bodies also run against fake devices,
 * a durable redo list and an in-memory Run key.
 * This project's own suite. */

#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_upg.h"

/* ---- a fixture journal store and targets ------------------------------------ */

#define FS_MAX 48
#define FT_MAX 16

typedef struct FSV {
    int Used;
    char Name[16];
    char Text[JRN_TEXT_CHARS];
} FSV;

typedef struct FTV {
    int Used;
    int Kind;
    char Target[JRN_TARGET_CHARS];
    char Data[JRN_DATA_CHARS];
} FTV;

static FSV fs[FS_MAX];
static FTV ft[FT_MAX];
static int fsExists;
static int applyMode;       /* 0 apply, 1 fail, 2 no effect, 3 restart flag */
static int applyCalls;
static int puts_;

static void fx_reset(void)
{
    memset(fs, 0, sizeof(fs));
    memset(ft, 0, sizeof(ft));
    fsExists = 0;
    applyMode = 0;
    applyCalls = 0;
    puts_ = 0;
}

static FTV *ft_find(int kind, const char *target)
{
    int i;

    for (i = 0; i < FT_MAX; i++) {
        if (ft[i].Used && ft[i].Kind == kind &&
            strcmp(ft[i].Target, target) == 0) {
            return &ft[i];
        }
    }
    return NULL;
}

static void ft_set(int kind, const char *target, const char *data)
{
    FTV *t = ft_find(kind, target);
    int i;

    for (i = 0; t == NULL && i < FT_MAX; i++) {
        if (!ft[i].Used) {
            t = &ft[i];
            t->Used = 1;
            t->Kind = kind;
            strcpy(t->Target, target);
        }
    }
    strcpy(t->Data, data);
}

static int f_exists(void *c)
{
    (void)c;
    return fsExists ? JRN_PRESENT : JRN_ABSENT;
}

static int f_get(void *c, const char *name, char *buf, size_t cap)
{
    int i;

    (void)c;
    for (i = 0; i < FS_MAX; i++) {
        if (fs[i].Used && strcmp(fs[i].Name, name) == 0) {
            if (strlen(fs[i].Text) + 1 > cap) {
                return JRN_UNREADABLE;
            }
            strcpy(buf, fs[i].Text);
            return JRN_PRESENT;
        }
    }
    return JRN_ABSENT;
}

static int f_put(void *c, const char *name, const char *text)
{
    int i;
    int free_ = -1;

    (void)c;
    puts_++;
    fsExists = 1;
    for (i = 0; i < FS_MAX; i++) {
        if (fs[i].Used && strcmp(fs[i].Name, name) == 0) {
            strcpy(fs[i].Text, text);
            return 1;
        }
        if (!fs[i].Used && free_ < 0) {
            free_ = i;
        }
    }
    if (free_ < 0) {
        return 0;
    }
    fs[free_].Used = 1;
    strcpy(fs[free_].Name, name);
    strcpy(fs[free_].Text, text);
    return 1;
}

static int f_ok(void *c)
{
    (void)c;
    return 1;
}

static int f_read(void *c, int kind, const char *target, char *buf,
                  size_t cap)
{
    FTV *t = ft_find(kind, target);

    (void)c;
    if (t == NULL) {
        if (cap < 2) {
            return JRN_UNREADABLE;
        }
        strcpy(buf, "-");
        return JRN_PRESENT;
    }
    if (strlen(t->Data) + 1 > cap) {
        return JRN_UNREADABLE;
    }
    strcpy(buf, t->Data);
    return JRN_PRESENT;
}

static int f_apply(void *c, int kind, const char *target, const char *data)
{
    (void)c;
    applyCalls++;
    if (applyMode == 1) {
        return 0;
    }
    if (applyMode == 2) {
        return 1;
    }
    ft_set(kind, target, data);
    return applyMode == 3 ? 2 : 1;
}

static int f_durable(void *c, int kind, const char *target)
{
    (void)c;
    (void)kind;
    (void)target;
    return 1;
}

static int f_result_get(void *c, char *buf, size_t cap)
{
    (void)c;
    (void)buf;
    (void)cap;
    return JRN_ABSENT;
}

static int f_result_put(void *c, const char *text)
{
    (void)c;
    (void)text;
    return 1;
}

static void f_log(void *c, const char *line)
{
    (void)c;
    (void)line;
}

static JRN_IO fio;
static JRN_OPS fops;
static JRN jr;

static void fx_io(void)
{
    memset(&fio, 0, sizeof(fio));
    fio.Exists = f_exists;
    fio.Get = f_get;
    fio.Put = f_put;
    fio.Flush = f_ok;
    fio.Drop = f_ok;
    fio.Read = f_read;
    fio.Apply = f_apply;
    fio.Durable = f_durable;
    fio.Marker = f_ok;
    fio.MarkerMake = f_ok;
    fio.MarkerDrop = f_ok;
    fio.Trigger = f_ok;
    fio.TriggerSet = f_ok;
    fio.TriggerDel = f_ok;
    fio.ResultGet = f_result_get;
    fio.ResultPut = f_result_put;
    fio.ResultDel = f_ok;
    fio.Log = f_log;
    memset(&fops, 0, sizeof(fops));
}

static int entry(unsigned long n, JRN_ENTRY *e)
{
    static char t[JRN_TEXT_CHARS];
    char name[16];

    sprintf(name, "E%04lu", n);
    return f_get(NULL, name, t, sizeof(t)) == JRN_PRESENT &&
           inst_jrn_decode(t, e);
}

/* ---- the take-up, the facts --------------------------------------------------- */

static void test_take(void)
{
    CHECK_EQ(inst_upg_after_take(JRN_T_NONE), UPG_GO_ON, "no journal: go on");
    CHECK_EQ(inst_upg_after_take(JRN_T_DONE), UPG_GO_ON, "done: go on");
    CHECK_EQ(inst_upg_after_take(JRN_T_ROLLED), UPG_GO_ON, "rolled: go on");
    CHECK_EQ(inst_upg_after_take(JRN_T_CLOSED), UPG_GO_ON, "closed: go on");
    CHECK_EQ(inst_upg_after_take(JRN_T_RESTART), UPG_STOP, "restart: stop");
    CHECK_EQ(inst_upg_after_take(JRN_T_REBOOT), UPG_STOP, "reboot: stop");
    CHECK_EQ(inst_upg_after_take(JRN_T_LEFT), UPG_STOP, "left: stop");
    CHECK_EQ(inst_upg_after_take(JRN_T_RBFAILED), UPG_STOP, "rb failed: stop");
    CHECK_EQ(inst_upg_after_take(JRN_T_UNREAD), UPG_STOP, "unread: stop");
    CHECK_EQ(inst_upg_after_take(JRN_T_SPENT), UPG_OFFER, "spent: offer");
    CHECK_EQ(inst_upg_after_take(JRN_T_DEFER), UPG_STOP,
             "this package's removal left to the next start: stop");
    CHECK_EQ(inst_upg_after_take(99), UPG_STOP, "unknown: stop");

    CHECK(inst_upg_offer_here(0, 0, 0), "console asks");
    CHECK(!inst_upg_offer_here(0, 1, 0), "not under /yes");
    CHECK(!inst_upg_offer_here(0, 0, 1), "not unattended");
    CHECK(!inst_upg_offer_here(1, 0, 0), "not the window");
}

static void test_facts(void)
{
    char id[JRN_ID_CHARS];

    CHECK(inst_upg_rolled("ab;put back: the check failed"), "rolled");
    CHECK(!inst_upg_rolled("ab;done"), "done is not rolled");
    CHECK(!inst_upg_rolled("put back: no id"), "no id");
    CHECK(!inst_upg_rolled(NULL), "no result");

    CHECK(inst_upg_id(0x01D9ABCDUL, 0x12345678UL, 0x1A4UL, id, sizeof(id)),
          "id fits");
    CHECK(strcmp(id, "01d9abcd12345678-1a4") == 0, "id text");
    CHECK(!inst_upg_id(1, 2, 3, id, 8), "id too long for cap");
}

/* ---- the data texts --------------------------------------------------------------- */

static void test_texts(void)
{
    char b[64];
    char c[512];
    char nm[64];
    char hex[128];
    unsigned long t = 0;
    static const unsigned char one[4] = { 1, 0, 0, 0 };
    static const unsigned char sz[3] = { 'a', 'b', 0 };

    CHECK(inst_upg_dword(4, b, sizeof(b)) && strcmp(b, "4:04000000") == 0,
          "dword 4");
    CHECK(inst_upg_dword(0x12345678UL, b, sizeof(b)) &&
          strcmp(b, "4:78563412") == 0, "dword low byte first");
    CHECK(!inst_upg_dword(4, b, 10), "dword too small");

    c[0] = '\0';
    CHECK(inst_upg_copy_add(c, sizeof(c), "Zed", 4, one, 4), "add Zed");
    CHECK(inst_upg_copy_add(c, sizeof(c), "a=b;c", 1, sz, 3), "add a=b;c");
    CHECK(inst_upg_copy_add(c, sizeof(c), "", 1, sz, 3), "add default");
    CHECK(strcmp(c, "3:Zed=4:01000000;5:a=b;c=1:616200;0:=1:616200;") == 0,
          "copy text");
    CHECK(inst_upg_copy_sort(c), "sort");
    CHECK(strcmp(c, "0:=1:616200;5:a=b;c=1:616200;3:Zed=4:01000000;") == 0,
          "sorted by name, any case");
    CHECK_EQ(inst_upg_copy_item(c, 1, nm, sizeof(nm), &t, hex, sizeof(hex)),
             1, "item 1");
    CHECK(strcmp(nm, "a=b;c") == 0 && t == 1 && strcmp(hex, "616200") == 0,
          "item 1 parts");
    CHECK_EQ(inst_upg_copy_item(c, 3, nm, sizeof(nm), &t, hex, sizeof(hex)),
             0, "after the last");
    CHECK_EQ(inst_upg_copy_item("3:abc4:0;", 0, nm, sizeof(nm), &t, hex,
                                sizeof(hex)), -1, "no '=' after the name");
    CHECK(!inst_upg_copy_add(c, 20, "x", 1, sz, 3), "add does not fit");
    strcpy(c, "x:bad");
    CHECK(!inst_upg_copy_sort(c), "sort refuses a bad text");
    c[0] = '\0';
    CHECK(inst_upg_copy_sort(c) && c[0] == '\0', "empty copy sorts");
}

/* Exercise the first backward shift and an insertion that stops before zero. */
static void test_copy_sort(void)
{
    char copy[80];

    strcpy(copy, "1:b=4:02000000;1:A=4:01000000;");
    CHECK(inst_upg_copy_sort(copy) &&
          strcmp(copy, "1:A=4:01000000;1:b=4:02000000;") == 0,
          "insert the second value at index zero");

    strcpy(copy, "1:A=4:01000000;1:C=4:03000000;1:b=4:02000000;");
    CHECK(inst_upg_copy_sort(copy) &&
          strcmp(copy, "1:A=4:01000000;1:b=4:02000000;1:C=4:03000000;") == 0,
          "insert between two sorted values");
}

/* A fixture key for inst_upg_key_put: values by name, writes counted and
 * stopped after a number of them. */
#define FK_MAX 8
static struct { int Used; char Name[32]; unsigned long Type; char Hex[64]; }
    fkv[FK_MAX];
static int fkWrites;
static int fkStopAt;        /* 0 never; n: the n-th write fails          */
static int fkUnread;
static int fkLie;           /* Read gives a value the key does not have */

static int fk_read(void *c, char *buf, size_t cap)
{
    int i;
    unsigned char bytes[32];

    (void)c;
    if (fkUnread) {
        return JRN_UNREADABLE;
    }
    buf[0] = '\0';
    for (i = 0; i < FK_MAX; i++) {
        size_t n = strlen(fkv[i].Hex) / 2;
        size_t k;

        if (!fkv[i].Used) {
            continue;
        }
        for (k = 0; k < n; k++) {
            unsigned v;

            sscanf(fkv[i].Hex + 2 * k, "%2x", &v);
            bytes[k] = (unsigned char)v;
        }
        if (!inst_upg_copy_add(buf, cap, fkv[i].Name, fkv[i].Type, bytes,
                               n)) {
            return JRN_UNREADABLE;
        }
    }
    if (fkLie) {
        inst_upg_copy_add(buf, cap, "Ghost", 4, bytes, 0);
    }
    return JRN_PRESENT;
}

static int fk_write_ok(void)
{
    fkWrites++;
    return fkStopAt == 0 || fkWrites != fkStopAt;
}

static int fk_set(void *c, const char *name, unsigned long type,
                  const char *hex)
{
    int i;

    (void)c;
    if (!fk_write_ok()) {
        return 0;
    }
    for (i = 0; i < FK_MAX; i++) {
        if (fkv[i].Used && strcmp(fkv[i].Name, name) == 0) {
            fkv[i].Type = type;
            strcpy(fkv[i].Hex, hex);
            return 1;
        }
    }
    for (i = 0; i < FK_MAX; i++) {
        if (!fkv[i].Used) {
            fkv[i].Used = 1;
            strcpy(fkv[i].Name, name);
            fkv[i].Type = type;
            strcpy(fkv[i].Hex, hex);
            return 1;
        }
    }
    return 0;
}

static int fk_del(void *c, const char *name)
{
    int i;

    (void)c;
    if (!fk_write_ok()) {
        return 0;
    }
    for (i = 0; i < FK_MAX; i++) {
        if (fkv[i].Used && strcmp(fkv[i].Name, name) == 0) {
            fkv[i].Used = 0;
        }
    }
    return 1;
}

static void fk_start(void)
{
    memset(fkv, 0, sizeof(fkv));
    /* The key as this package's install left it: one of xHCI98's values
     * changed, one gone, one of this package's added. */
    fkv[0].Used = 1;
    strcpy(fkv[0].Name, "DriverDesc");
    fkv[0].Type = 1;
    strcpy(fkv[0].Hex, "5200");
    fkv[1].Used = 1;
    strcpy(fkv[1].Name, "RdcUsbLogVerbosity");
    fkv[1].Type = 4;
    strcpy(fkv[1].Hex, "02000000");
    fkv[2].Used = 1;
    strcpy(fkv[2].Name, "InfPath");
    fkv[2].Type = 1;
    strcpy(fkv[2].Hex, "6f656d3100");
    fkWrites = 0;
    fkStopAt = 0;
    fkUnread = 0;
    fkLie = 0;
}

static void test_key_put(void)
{
    static const char copy[] =
        "10:DriverDesc=1:5800;7:InfPath=1:6f656d3700;"
        "16:XhciLogVerbosity=4:03000000;";
    UPG_KEYIO io;
    char now[1024];
    char want[1024];
    int stop;
    int full = 0;

    io.Ctx = NULL;
    io.Read = fk_read;
    io.Set = fk_set;
    io.Del = fk_del;

    strcpy(want, copy);
    inst_upg_copy_sort(want);
    fk_start();
    CHECK(inst_upg_key_put(&io,
                         "7:InfPath=1:6f656d3700;16:XhciLogVerbosity=4:03000000;"
                         "10:DriverDesc=1:5800;"),
          "restore an older journal ordered differently from the class key");
    fk_start();
    CHECK(inst_upg_key_put(&io, copy), "the key given its copy");
    fk_read(NULL, now, sizeof(now));
    inst_upg_copy_sort(now);
    CHECK(strcmp(now, want) == 0, "the key reads as its copy");
    full = fkWrites;
    CHECK_EQ(full, 4, "three values set, one deleted");
    CHECK(inst_upg_key_put(&io, copy), "again: the same");

    /* Stopped at each write, then run again: it ends as the copy. */
    for (stop = 1; stop <= full; stop++) {
        fk_start();
        fkStopAt = stop;
        CHECK(!inst_upg_key_put(&io, copy), "stopped part-way: not done");
        fkStopAt = 0;
        CHECK(inst_upg_key_put(&io, copy), "run again: done");
        fk_read(NULL, now, sizeof(now));
        inst_upg_copy_sort(now);
        CHECK(strcmp(now, want) == 0, "run again: the key is its copy");
    }
    fk_start();
    fkUnread = 1;
    CHECK(!inst_upg_key_put(&io, copy), "a key not read: not done");
    fk_start();
    fkLie = 1;
    CHECK(!inst_upg_key_put(&io, copy), "a key not reading back: not done");
    fk_start();
    CHECK(!inst_upg_key_put(&io, "x:bad"), "a copy that does not parse");
}

/* A value text of a REG_SZ (or EXPAND_SZ) string, NUL ended. */
static void sz_text(unsigned long type, const char *s, char *out)
{
    size_t i;

    sprintf(out, "%lx:", type);
    for (i = 0; s[i] != '\0'; i++) {
        sprintf(out + strlen(out), "%02x", (unsigned)(unsigned char)s[i]);
    }
    strcat(out, "00");
}

static void test_devicepath(void)
{
    char in[1024];
    char out[1024];
    char want[1024];

    sz_text(2, "C:\\WINDOWS\\INF;c:\\xhci98\\pkg;C:\\WINDOWS\\XHCI98\\ab12\\;"
               "D:\\DRIVERS;C:\\XHCI98X;C:\\Tools\\X98", in);
    sz_text(2, "C:\\WINDOWS\\INF;D:\\DRIVERS;C:\\XHCI98X", want);
    CHECK(inst_upg_devicepath(in, "C:\\WINDOWS", "C:\\Tools\\X98\\", out,
                              sizeof(out)), "devicepath");
    CHECK(strcmp(out, want) == 0,
          "xHCI98's folders out, any case, a folder of a like name kept");
    sz_text(1, "C:\\WINDOWS\\INF;C:\\RDCUSB", in);
    CHECK(inst_upg_devicepath(in, "C:\\WINDOWS", NULL, out, sizeof(out)) &&
          strcmp(out, in) == 0, "none of them: unchanged");
    sz_text(1, "C:\\XHCI98", in);
    sz_text(1, "", want);
    CHECK(inst_upg_devicepath(in, "C:\\WINDOWS", "", out, sizeof(out)) &&
          strcmp(out, want) == 0, "the only entry out: empty, type kept");
    strcpy(in, "4:01000000");
    CHECK(!inst_upg_devicepath(in, "C:\\WINDOWS", NULL, out, sizeof(out)),
          "a DWORD is not a path list");
    CHECK(!inst_upg_devicepath("1:4x", "C:\\WINDOWS", NULL, out,
                               sizeof(out)), "bad hex");
    sz_text(1, "C:\\XHCI98;C:\\A", in);
    CHECK(!inst_upg_devicepath(in, "C:\\WINDOWS", NULL, out, 8),
          "out does not fit");
}

/* ---- an INF's files -------------------------------------------------------------- */

static char gotFiles[2048];

static void got(void *arg, int dirid, const char *path)
{
    (void)arg;
    sprintf(gotFiles + strlen(gotFiles), "%d:%s|", dirid, path);
}

static void test_inf(void)
{
    /* The INF's lines, joined with CR LF (a C90 string literal is held to
     * 509 characters). */
    static const char *const lines[] = {
        "[Version]", "Signature=\"$Windows NT$\"", "",
        "[DestinationDirs]",
        "DefaultDestDir=10",
        "Xhci.CopyFiles=10,System32\\Drivers ; the driver",
        "Xhci.CopyUI = 11",
        "Inf.CopyFiles=17",
        "Odd.CopyFiles=13",
        "Drv.CopyFiles=12", "",
        "[Xhci.Dev.NTx86]",
        "AddReg=Xhci.AddReg.NT",
        "CopyFiles=Xhci.CopyFiles, Xhci.CopyUI",
        "CopyFiles=@readme.txt", "",
        "[Xhci.Dev]", "CopyFiles=Inf.CopyFiles,Drv.CopyFiles", "",
        "[Odd.Dev]", "CopyFiles=Odd.CopyFiles", "",
        "[Gone.Dev]", "CopyFiles=Nowhere.CopyFiles", "",
        "[Xhci.CopyFiles]", "xhci98.sys,,xhci98.tmp", "",
        "[Xhci.CopyUI]", "; comment line", "usbui.dll", "",
        "[Inf.CopyFiles]", "xhci98.inf",
        "[Drv.CopyFiles]", "xhcihlpr.sys,,xhcihlpr.tmp,0x00000020",
        "[Odd.CopyFiles]", "odd.sys"
    };
    static char inf[2048];
    unsigned i;

    inf[0] = '\0';
    for (i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        strcat(inf, lines[i]);
        strcat(inf, "\r\n");
    }
    gotFiles[0] = '\0';
    CHECK_EQ(inst_upg_inf_files(inf, "xhci.dev.ntx86", got, NULL), 1,
             "the NT section");
    CHECK(strcmp(gotFiles, "10:System32\\Drivers\\xhci98.sys|11:usbui.dll|"
                           "10:readme.txt|") == 0,
          "files, their folders and subfolder, @ by the default");
    gotFiles[0] = '\0';
    CHECK_EQ(inst_upg_inf_files(inf, "Xhci.Dev", got, NULL), 1,
             "the 9x section");
    CHECK(strcmp(gotFiles, "17:xhci98.inf|12:xhcihlpr.sys|") == 0,
          "directory ids 17 and 12");
    gotFiles[0] = '\0';
    CHECK_EQ(inst_upg_inf_files(inf, "Odd.Dev", got, NULL), -1,
             "directory id 13 is not read");
    CHECK_EQ(inst_upg_inf_files(inf, "Gone.Dev", got, NULL), -1,
             "a list's section missing");
    CHECK_EQ(inst_upg_inf_files(inf, "None.Dev", got, NULL), 0,
             "the section missing");
    CHECK_EQ(inst_upg_inf_files("[A]\r\nCopyFiles=@x.sys\r\n", "A", got,
                                NULL), -1, "@ with no DefaultDestDir");
    /* A CopyFiles line longer than the reader's line, a file named past
     * where it would be cut: not read, never complete. */
    strcpy(inf, "[DestinationDirs]\r\nDefaultDestDir=12\r\n[L]\r\n"
                "CopyFiles=@a.sys,");
    for (i = 0; i < 640; i++) {
        strcat(inf, " ");
    }
    strcat(inf, "@missing.sys\r\n");
    gotFiles[0] = '\0';
    CHECK_EQ(inst_upg_inf_files(inf, "L", got, NULL), -1,
             "an overlong line: not read");
    CHECK(gotFiles[0] == '\0', "and no file given from it");
}

/* ---- the devices beneath -------------------------------------------------------------- */

static void test_devices(void)
{
    char b[128];
    char kept[512];
    char now[512];
    const char *miss = NULL;

    CHECK(inst_upg_binding("xhci98.sys", b, sizeof(b)) &&
          strcmp(b, "xhci98") == 0, "binding of xhci98.sys");
    CHECK(inst_upg_binding("RDCUXHCI.SYS", b, sizeof(b)) &&
          strcmp(b, "rdcuxhci") == 0, "binding in lower case");
    CHECK(!inst_upg_binding(".sys", b, sizeof(b)), "no name");
    CHECK(!inst_upg_binding("rdcuxhci.sys", b, 4), "too long");

    CHECK(inst_upg_x98_root("USB\\XHCI98_ROOT_HUB\\4&1a2b&0"), "3.x root");
    CHECK(inst_upg_x98_root("usb\\xhci98_root_hub30\\4&1a2b&1"), "root 30");
    CHECK(inst_upg_x98_root("XHCI98\\ROOT_HUB\\1&2"), "2.x root");
    CHECK(!inst_upg_x98_root("USB\\RDCUXHCI_ROOT_HUB\\4&1a2b&0"),
          "this project's root is not xHCI98's");
    CHECK(!inst_upg_x98_root("USB\\XHCI98_ROOT_HUB"), "no instance part");
    CHECK(!inst_upg_x98_root("USB\\ROOT_HUB30\\4&1"), "Windows' root");

    CHECK(inst_upg_dev_part("USB\\VID_046D&PID_C31C\\5&2a&0&1", b,
                            sizeof(b)) &&
          strcmp(b, "USB\\VID_046D&PID_C31C") == 0, "device id");
    CHECK(!inst_upg_dev_part("ROOT", b, sizeof(b)), "no part");
    CHECK(!inst_upg_dev_part("USB\\VID_046D&PID_C31C\\5", b, 8), "too long");

    kept[0] = '\0';
    now[0] = '\0';
    CHECK(inst_upg_list_add(kept, sizeof(kept), "USB\\VID_0409&PID_005A"),
          "kept a hub");
    CHECK(inst_upg_list_add(kept, sizeof(kept), "HID\\VID_046D&PID_C31C"),
          "kept a keyboard");
    CHECK(inst_upg_list_add(kept, sizeof(kept), "HID\\VID_046D&PID_C31C"),
          "kept a second keyboard of the model");
    CHECK(!inst_upg_list_add(kept, sizeof(kept), ""), "no empty id");
    CHECK(!inst_upg_list_add(kept, 8, "USB\\VID_1"), "list full");
    inst_upg_list_add(now, sizeof(now), "hid\\vid_046d&pid_c31c");
    inst_upg_list_add(now, sizeof(now), "USB\\VID_0409&PID_005A");
    CHECK(!inst_upg_below_met(kept, now, &miss), "one keyboard of two");
    CHECK(miss != NULL && strncmp(miss, "HID\\VID_046D", 12) == 0,
          "the missing one named");
    inst_upg_list_add(now, sizeof(now), "HID\\VID_046D&PID_C31C");
    inst_upg_list_add(now, sizeof(now), "USB\\VID_1234&PID_0001");
    CHECK(inst_upg_below_met(kept, now, &miss) && miss == NULL,
          "all found again, any case, more beside them");
    CHECK(inst_upg_below_met("", now, NULL), "nothing kept: met");
}

/* ---- the steps by xHCI98's names ---------------------------------------------------- */

static void test_names(void)
{
    UPG_STEP s[UPG_TAIL_MAX];
    const char *keys[UPG_COPY_KEYS_MAX];
    const char *p = NULL;
    unsigned n;

    n = inst_upg_tail_steps(1, s, UPG_TAIL_MAX);
    CHECK_EQ(n, 8, "NT: eight steps");
    CHECK(strcmp(s[0].Target,
                 "SYSTEM\\CurrentControlSet\\Services\\xhcihlpr|Start") == 0 &&
          strcmp(s[0].New, "4:04000000") == 0, "the helper's start first");
    CHECK(strcmp(s[1].Target,
                 "SYSTEM\\CurrentControlSet\\Services\\xhcimsi|Start") == 0,
          "then 2.3.x's helper");
    CHECK(strcmp(s[2].Target,
                 "SYSTEM\\CurrentControlSet\\Services\\xhcipfw|Start") == 0 &&
          strcmp(s[2].New, "4:04000000") == 0 &&
          strcmp(s[3].Target,
                 "SYSTEM\\CurrentControlSet\\Services\\xhcipff|Start") == 0 &&
          strcmp(s[3].New, "4:04000000") == 0,
          "then the PCI-port filters' starts (record 0056, section 8)");
    CHECK(strcmp(s[4].Target, "Software\\Microsoft\\Windows\\CurrentVersion"
                              "\\Run|xHCI98 USB Tree") == 0 &&
          strcmp(s[4].New, "-") == 0 && s[4].Kind == JRN_K_VALUE,
          "the Tree's value deleted");
    CHECK(s[5].Rule == UPG_R_SET && s[5].Kind == JRN_K_VALUE &&
          strcmp(s[5].Target, "Software\\Microsoft\\Windows\\CurrentVersion"
                              "\\Explorer\\StartupApproved\\Run|"
                              "xHCI98 USB Tree") == 0 &&
          strcmp(s[5].New, "-") == 0,
          "then its start-up approval (8 and 10)");
    CHECK(s[6].Rule == UPG_R_TREEOFF && s[6].Kind == JRN_K_OTHER &&
          strcmp(s[6].New, "-") == 0 &&
          inst_upg_key_target(s[6].Target, &p) &&
          strcmp(p, "SOFTWARE\\Microsoft\\Shared Tools\\MSConfig\\"
                    "startupreg\\xHCI98 USB Tree") == 0,
          "then msconfig's copy of it turned off, deleted whole (2000 to 7)");
    CHECK(s[7].Kind == JRN_K_OTHER && strcmp(s[7].New, "-") == 0 &&
          inst_upg_key_target(s[7].Target, &p) &&
          strcmp(p, "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
                    "\\xhci98") == 0, "the uninstall entry deleted whole");
    n = inst_upg_tail_steps(0, s, UPG_TAIL_MAX);
    CHECK_EQ(n, 5, "98 SE and ME: five steps");
    CHECK(strcmp(s[2].Target, "Software\\Microsoft\\Windows\\CurrentVersion"
                              "\\Run|xHCI98 USB Tree") == 0 &&
          s[3].Rule == UPG_R_TREEOFF && s[3].Kind == JRN_K_VALUE &&
          strcmp(s[3].Target, "Software\\Microsoft\\Windows\\CurrentVersion"
                              "\\Run-|xHCI98 USB Tree") == 0 &&
          strcmp(s[3].New, "-") == 0 && s[4].Kind == JRN_K_OTHER,
          "98 SE and ME: the Run value, its copy msconfig turned off in Run-, "
          "then the uninstall entry");
    CHECK(s[0].Rule == UPG_R_DEVICEPATH && strcmp(s[0].Target,
          "Software\\Microsoft\\Windows\\CurrentVersion|DevicePath") == 0,
          "DevicePath first");
    CHECK(s[1].Rule == UPG_R_SET && s[1].Kind == JRN_K_VALUE &&
          strcmp(s[1].Target, "System\\CurrentControlSet\\Services\\VxD\\"
                              "XHCIPFW|StaticVxD") == 0 &&
          strcmp(s[1].New, "-") == 0,
          "then XHCIPFW.VXD's StaticVxD value taken out");
    CHECK_EQ(inst_upg_tail_steps(1, s, 2), 2, "cap kept");
    /* The two parts stage 1 takes apart (record 0056, section 10). */
    n = inst_upg_tail_part(1, 1, s, UPG_TAIL_MAX);
    CHECK(n == 4 && strstr(s[0].Target, "\\Run|xHCI98 USB Tree") != NULL &&
          strstr(s[3].Target, "Uninstall\\xhci98") != NULL,
          "NT: step 9's four registrations, the Run value first");
    n = inst_upg_tail_part(1, 0, s, UPG_TAIL_MAX);
    CHECK(n == 4 && strstr(s[0].Target, "xhcihlpr|Start") != NULL &&
          strstr(s[3].Target, "xhcipff|Start") != NULL,
          "NT: the rest, step 8's four starts");
    n = inst_upg_tail_part(0, 1, s, UPG_TAIL_MAX);
    CHECK_EQ(n, 3, "98 SE and ME: the Run value, Run- and the uninstall entry");
    n = inst_upg_tail_part(0, 0, s, UPG_TAIL_MAX);
    CHECK(n == 2 && s[0].Rule == UPG_R_DEVICEPATH,
          "98 SE and ME: DevicePath and the static VxD");
    CHECK_EQ(inst_upg_tail_part(1, 1, s, 1), 1, "a part's cap kept");
    CHECK(!inst_upg_key_target("Software\\x|y", &p), "a value's target");
    CHECK(!inst_upg_key_target("key|", &p), "an empty key");
    n = inst_upg_copy_keys(keys, UPG_COPY_KEYS_MAX);
    CHECK_EQ(n, 7, "seven keys kept");
    CHECK(strcmp(keys[0], "SYSTEM\\CurrentControlSet\\Services\\USB") == 0 &&
          strcmp(keys[1], "Software\\xhci98") == 0, "Services\\USB, then "
          "xHCI98's record");
    CHECK(strcmp(keys[4], "SYSTEM\\CurrentControlSet\\Services\\xhcimark\\"
                          "Parameters") == 0 &&
          strcmp(keys[5], "SYSTEM\\CurrentControlSet\\Services\\xhcipfw\\"
                          "Parameters") == 0 &&
          strcmp(keys[6], "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW")
              == 0, "the mark service's and the filter's keys kept too");
    CHECK_EQ(inst_upg_copy_keys(keys, 3), 3, "copy keys: cap kept");
}

/* ---- steps 4 to 6 (record 0056, section 8) ---------------------------------------- */

/* "a\0b\0\0" as the journal's value text of a REG_MULTI_SZ. */
static void msz_text(const char *names, char *out)
{
    const char *p;

    strcpy(out, "7:");
    for (p = names; *p != '\0'; p++) {
        sprintf(out + strlen(out), "%02x",
                (unsigned)(*p == '|' ? 0 : (unsigned char)*p));
    }
    strcat(out, "0000");
}

static void test_tb_steps(void)
{
    UPG_STEP s[4];
    unsigned char b[16];
    unsigned long t;
    size_t n;
    char in[256];
    char want[256];
    char out[256];
    char id[64];
    int upper = -1;

    CHECK_EQ(inst_upg_mark_steps(1, s, 4), 1, "NT: one step 4 entry");
    CHECK(s[0].Rule == UPG_R_SET && s[0].Kind == JRN_K_VALUE &&
          strcmp(s[0].Target,
                 "SYSTEM\\CurrentControlSet\\Services\\xhcimark|Start") == 0 &&
          strcmp(s[0].New, "4:04000000") == 0,
          "the mark service's start set to 4");
    CHECK_EQ(inst_upg_mark_steps(0, s, 4), 0, "98 SE and ME: no mark service");
    CHECK_EQ(inst_upg_mark_steps(1, s, 0), 0, "mark steps: cap kept");
    CHECK(strcmp(UPG_MARK_SVC, "xhcimark") == 0, "the service stopped");

    CHECK(inst_upg_filter_name("xhcicm") && inst_upg_filter_name("XHCIPFW") &&
          inst_upg_filter_name("xhcipff") && !inst_upg_filter_name("rdcucm") &&
          !inst_upg_filter_name("rdcupff") && !inst_upg_filter_name("xhci98") &&
          !inst_upg_filter_name("xhcicmf") && !inst_upg_filter_name(NULL),
          "the three filters, any case, and no other name");

    /* A mark: xhcicm alone in a LowerFilters list: the value deleted. */
    msz_text("xhcicm", in);
    CHECK(inst_upg_filters_out(in, out, sizeof(out)) &&
          strcmp(out, "-") == 0, "xhcicm alone: the list deleted");
    /* A root bus: another filter kept in its order. */
    msz_text("acpiex|XhciPff|partmgr", in);
    msz_text("acpiex|partmgr", want);
    CHECK(inst_upg_filters_out(in, out, sizeof(out)) &&
          strcmp(out, want) == 0, "the others kept, in order");
    msz_text("xhcipfw|xhcicm|rdcucm", in);
    msz_text("rdcucm", want);
    CHECK(inst_upg_filters_out(in, out, sizeof(out)) &&
          strcmp(out, want) == 0, "two of them out, this project's kept");
    /* None named: the text as it was, its own form kept. */
    strcpy(in, "7:6100620000");
    CHECK(inst_upg_filters_out(in, out, sizeof(out)) &&
          strcmp(out, in) == 0, "none of them: the same text");
    CHECK(inst_upg_filters_out("-", out, sizeof(out)) &&
          strcmp(out, "-") == 0, "no list: none");
    /* A list without its last NULs is read to its end. */
    CHECK(inst_upg_filters_out("7:78686369636d", out, sizeof(out)) &&
          strcmp(out, "-") == 0, "a list not ended by its NULs");
    CHECK(inst_upg_filters_out("7:6100000078686369636d0000", out,
                               sizeof(out)) &&
          strcmp(out, "7:610000") == 0, "an empty entry left out");
    CHECK(!inst_upg_filters_out("1:78686369636d00", out, sizeof(out)),
          "a REG_SZ: not read");
    CHECK(!inst_upg_filters_out("7:7", out, sizeof(out)), "an odd digit");
    CHECK(!inst_upg_filters_out("7:zz00", out, sizeof(out)), "not hex");
    CHECK(!inst_upg_filters_out("7:6100620000", out, 4),
          "none taken, too long for out");
    msz_text("acpiex|xhcicm", in);
    CHECK(!inst_upg_filters_out(in, out, 8), "too long for out");

    CHECK(inst_upg_prop_target("prop|PCI\\VEN_8086&DEV_15EB\\3&1|U", id,
                               sizeof(id), &upper) &&
          strcmp(id, "PCI\\VEN_8086&DEV_15EB\\3&1") == 0 && upper == 1,
          "a device's UpperFilters");
    CHECK(inst_upg_prop_target("prop|ACPI\\PNP0A08\\0|L", id, sizeof(id),
                               &upper) && upper == 0, "its LowerFilters");
    CHECK(!inst_upg_prop_target("prop||U", id, sizeof(id), &upper) &&
          !inst_upg_prop_target("prop|X\\1|Q", id, sizeof(id), &upper) &&
          !inst_upg_prop_target("key|X|U", id, sizeof(id), &upper) &&
          !inst_upg_prop_target("prop|X\\1|U", id, 3, &upper),
          "no id, another list, another target, an id too long");

    CHECK(inst_upg_value_bytes("7:610000", &t, b, sizeof(b), &n) && t == 7 &&
          n == 3 && b[0] == 'a' && b[1] == 0, "a value's bytes");
    CHECK(inst_upg_value_bytes("4:", &t, b, sizeof(b), &n) && t == 4 && n == 0,
          "no bytes");
    CHECK(!inst_upg_value_bytes("-", &t, b, sizeof(b), &n) &&
          !inst_upg_value_bytes(":00", &t, b, sizeof(b), &n) &&
          !inst_upg_value_bytes("7:0", &t, b, sizeof(b), &n) &&
          !inst_upg_value_bytes("7:00000000", &t, b, 2, &n),
          "none, no type, an odd digit, too many bytes");

    CHECK(inst_upg_theirs("XHCI98") && inst_upg_theirs("xhcicm") &&
          !inst_upg_theirs("rdcucm") && inst_upg_ours("rdcuxhci") &&
          inst_upg_ours("RDCUCM") && !inst_upg_ours("xhcicm") &&
          !inst_upg_ours(NULL), "theirs and ours");
}

/* ---- stage 1's steps ------------------------------------------------------------------ */

#define DEV_A "PCI\\VEN_1B36&DEV_000D\\3&1|oem3.inf"
#define DEV_B "PCI\\VEN_1B36&DEV_000D\\3&2|oem3.inf"
#define HLPR  "SYSTEM\\CurrentControlSet\\Services\\xhcihlpr|Start"
#define MSI   "SYSTEM\\CurrentControlSet\\Services\\xhcimsi|Start"
#define RUNV  "Software\\Microsoft\\Windows\\CurrentVersion\\Run|xHCI98 USB Tree"
#define ARP   "key|Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\xhci98"
#define DPATH "Software\\Microsoft\\Windows\\CurrentVersion|DevicePath"
#define MARKS "SYSTEM\\CurrentControlSet\\Services\\xhcimark|Start"
#define PROP_L "prop|PCI\\VEN_10EC&DEV_8168\\5&9|L"
#define HIF   "PCI\\VEN_8086&DEV_15EB\\3&1|oem7.inf"

static void stage_fixture(void)
{
    fx_reset();
    fx_io();
    ft_set(JRN_K_DEVICE, DEV_A, "xhci98");
    ft_set(JRN_K_DEVICE, DEV_B, "rdcuxhci");
    ft_set(JRN_K_VALUE, HLPR, "4:00000000");
    /* MSI absent: 3.6.0.0 has no xhcimsi. */
    ft_set(JRN_K_VALUE, RUNV, "1:4300");
    ft_set(JRN_K_OTHER, ARP, "11:DisplayName=1:7800;");
}

#define LIVE_UAS "USB\\VID_46F4&PID_0003\\X98UAS01|oem3.inf"
#define ABSENT_UAS "USB\\VID_46F4&PID_0003\\X98UAS02|oem3.inf"

static int uas_finish_calls;

static int uas_check_fixture(void *ctx)
{
    const char *absent = (const char *)ctx;

    return strcmp(ft_find(JRN_K_DEVICE, LIVE_UAS)->Data, "rdcuas") == 0 &&
           strcmp(ft_find(JRN_K_DEVICE, ABSENT_UAS)->Data, absent) == 0;
}

static int uas_remove_fixture(void *ctx)
{
    uas_finish_calls++;
    return uas_check_fixture(ctx);
}

static int uas_failed_check_fixture(void *ctx)
{
    (void)ctx;
    return 0;
}

static int uas_booted_fixture(void *ctx)
{
    (void)ctx;
    return JRN_ABSENT;
}

static void test_uas_upgrade(void)
{
    static const struct {
        const char *Name;
        int Nt;
    } systems[] = {
        { "Windows 98 SE", 0 }, { "Windows ME", 0 },
        { "Windows 2000", 1 }, { "Windows XP x86", 1 },
        { "Windows XP x64", 1 },
        { "Windows Vista x86", 1 }, { "Windows Vista x64", 1 },
        { "Windows 7 x86", 1 }, { "Windows 7 x64", 1 },
        { "Windows 8 x86", 1 }, { "Windows 8 x64", 1 },
        { "Windows 8.1 x86", 1 }, { "Windows 8.1 x64", 1 },
        { "Windows 10 x86", 1 }, { "Windows 10 x64", 1 }
    };
    unsigned i;
    unsigned changed;
    int fail;
    char why[160];
    JRN_ENTRY e;
    UPG_STEP move[2];

    move[0].Rule = move[1].Rule = UPG_R_UAS;
    move[0].Kind = move[1].Kind = JRN_K_DEVICE;
    move[0].Target = LIVE_UAS;
    move[1].Target = ABSENT_UAS;
    move[0].New = NULL;
    for (i = 0; i < sizeof(systems) / sizeof(systems[0]); i++) {
        move[1].New = systems[i].Nt ? NULL : "-";
        for (fail = 0; fail <= 2; fail++) {
            fx_reset();
            fx_io();
            changed = 0;
            uas_finish_calls = 0;
            fio.Marker = uas_booted_fixture;
            fops.Ctx = (void *)(systems[i].Nt ? "rdcuas" : "-");
            fops.Check = fail == 2 ? uas_failed_check_fixture : uas_check_fixture;
            fops.Remove = uas_remove_fixture;
            fops.ReadBack = f_ok;
            fops.FlushAll = f_ok;
            fops.RemoveOurs = f_ok;
            ft_set(JRN_K_DEVICE, LIVE_UAS, "xhciuas");
            ft_set(JRN_K_DEVICE, ABSENT_UAS, "xhciuas");
            CHECK(inst_jrn_begin(&jr, &fio, &fops, "uas-3.6.0.0"),
                  systems[i].Name);
            CHECK(inst_upg_stage1(&jr, move, 1, NULL, &changed, why, sizeof(why)) &&
                  entry(1, &e) && strcmp(e.Former, "xhciuas") == 0 &&
                  strcmp(e.New, "rdcuas") == 0 && e.Mark == JRN_M_DONE,
                  "present UAS parent moved with its former binding journalled");
            applyMode = fail == 1;
            CHECK(inst_upg_stage1(&jr, move + 1, 1, NULL, &changed, why,
                                  sizeof(why)) == (fail != 1),
                  "registry-only parent moved or injected failure reported");
            applyMode = 0;
            if (fail == 1) {
                CHECK_EQ(inst_jrn_rollback(&jr, "injected second move failure"),
                         JRN_T_ROLLED, "roll back the first UAS move");
                CHECK(strcmp(ft_find(JRN_K_DEVICE, LIVE_UAS)->Data, "xhciuas") == 0 &&
                      strcmp(ft_find(JRN_K_DEVICE, ABSENT_UAS)->Data, "xhciuas") == 0 &&
                      uas_finish_calls == 0, "both old bindings survive failure");
            } else {
                CHECK(changed == 1 && entry(2, &e) && e.Mark == JRN_M_DONE &&
                      strcmp(e.Former, "xhciuas") == 0 &&
                      strcmp(e.New, (const char *)fops.Ctx) == 0,
                      "registry-only binding journalled on the OS-specific route");
                CHECK(inst_jrn_commit(&jr), "commit both moves");
                if (fail == 2) {
                    CHECK_EQ(inst_jrn_take_up(&jr, &fio, &fops, JRN_BY_TRIGGER),
                             JRN_T_ROLLED, "injected check failure rolls back both moves");
                    CHECK(strcmp(ft_find(JRN_K_DEVICE, LIVE_UAS)->Data, "xhciuas") == 0 &&
                          strcmp(ft_find(JRN_K_DEVICE, ABSENT_UAS)->Data, "xhciuas") == 0 &&
                          uas_finish_calls == 0, "both old bindings restored before cleanup");
                } else {
                    CHECK_EQ(inst_jrn_take_up(&jr, &fio, &fops, JRN_BY_TRIGGER),
                             JRN_T_DONE, "post-restart check passes without rollback");
                    CHECK(uas_finish_calls == 1 && uas_check_fixture(fops.Ctx),
                          "cleanup runs once with the new bindings");
                }
            }
        }
    }
    CHECK(inst_upg_x98_uas_child("XHCIUAS\\DISK&VEN_QEMU\\X98UAS01&0") &&
          inst_upg_x98_uas_child("xhciuas\\IosDisk\\0000") &&
          !inst_upg_x98_uas_child("RDCUUAS\\IosDisk\\0000") &&
          !inst_upg_x98_uas_child("USB\\VID_46F4&PID_0003\\X98UAS01"),
          "only old UAS disk and IOS child entries qualify for cleanup");
}

static void test_uas_reinstall(void)
{
    static const struct {
        const char *Former;
        const char *New;
    } cases[] = {
        { "-", "3:20000000" },
        { "3:48810203", "3:28810203" },
        { "4:48810203", "4:28810203" },
        { "3:28810203", "3:28810203" },
        { "3:48", NULL },
        { "1:48810203", NULL },
        { "3:4881020304", NULL }
    };
    static const char target[] =
        "Enum\\USB\\VID_46F4&PID_0003\\X98UAS02|ConfigFlags";
    static const UPG_STEP move = { UPG_R_UAS, JRN_K_DEVICE, ABSENT_UAS, "-" };
    char data[24];
    char why[160];
    JRN_ENTRY e;
    unsigned i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        fx_reset();
        fx_io();
        fops.ReadBack = f_ok;
        fops.FlushAll = f_ok;
        fops.RemoveOurs = f_ok;
        ft_set(JRN_K_DEVICE, ABSENT_UAS, "xhciuas");
        if (strcmp(cases[i].Former, "-") != 0) {
            ft_set(JRN_K_VALUE, target, cases[i].Former);
        }
        CHECK(inst_jrn_begin(&jr, &fio, &fops, "uas-reinstall"),
              "begin the late 9x UAS move");
        CHECK(inst_upg_stage1(&jr, &move, 1, NULL, NULL, why, sizeof(why)) ==
              (cases[i].New != NULL), "reject malformed ConfigFlags");
        CHECK(entry(1, &e) && e.Kind == JRN_K_DEVICE && e.Mark == JRN_M_DONE &&
              strcmp(e.New, "-") == 0, "clear the binding before arming rediscovery");
        if (cases[i].New != NULL) {
            CHECK(f_read(NULL, JRN_K_VALUE, target, data, sizeof(data)) ==
                  JRN_PRESENT && strcmp(data, cases[i].New) == 0,
                  "late 9x UAS move sets REINSTALL, clears FAILEDINSTALL and keeps other bits");
            if (strcmp(cases[i].Former, cases[i].New) != 0) {
                CHECK(entry(2, &e) && e.Kind == JRN_K_VALUE &&
                      strcmp(e.Target, target) == 0 && e.Mark == JRN_M_DONE &&
                      strcmp(e.Former, cases[i].Former) == 0 &&
                      strcmp(e.New, cases[i].New) == 0,
                      "journal the exact former ConfigFlags separately from Driver");
            } else {
                CHECK(!entry(2, &e), "an already armed value needs no write");
            }
        }
        CHECK_EQ(inst_jrn_rollback(&jr, "late UAS fixture"), JRN_T_ROLLED,
                 "rollback the late 9x UAS move");
        CHECK(f_read(NULL, JRN_K_VALUE, target, data, sizeof(data)) ==
              JRN_PRESENT && strcmp(data, cases[i].Former) == 0 &&
              strcmp(ft_find(JRN_K_DEVICE, ABSENT_UAS)->Data, "xhciuas") == 0,
              "restore the old flags or their absence and the old binding");
    }
}

/* Stage 1's step 9 with xHCI98's Tree turned off before Setup ran (the
 * Run value gone): msconfig's copy (2000 to 7) and the start-up approval (8
 * and 10) on NT, the Run- value on 98 SE and ME, each deleted under a
 * journal entry and put back as it was by the rollback. */
#define OFFK  "key|SOFTWARE\\Microsoft\\Shared Tools\\MSConfig\\startupreg\\" \
              "xHCI98 USB Tree"
#define APPRV "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\" \
              "StartupApproved\\Run|xHCI98 USB Tree"
#define OFF9X "Software\\Microsoft\\Windows\\CurrentVersion\\Run-|" \
              "xHCI98 USB Tree"
/* msconfig's copy as the journal keeps a key (inst_upg_copy_add): key, item,
 * hkey, command and inimapping as REG_SZ ("4:hkey=1:484b4c4d00;" is
 * "HKLM"), and one of 7's DWORDs of the time it was turned off. */
#define OFFCOPY "7:command=1:22433a5c5848434939385c58484349545236342e45584522" \
                "202f7472617900;4:hkey=1:484b4c4d00;" \
                "10:inimapping=1:3000;4:item=1:585843495452363400;" \
                "3:key=1:534f4654574152455c4d6963726f736f66745c57696e646f" \
                "77735c43757272656e7456657273696f6e5c52756e00;" \
                "6:SECOND=4:00000000;"

/* The finish's check of a moved UAS parent (design record 0056, section
 * 10; the maintainers: "Accept, log, no rollback"), and the entries the
 * rollback puts back last ("Devices first + safety net"). */
/* The UAS drives Windows reinstalls (the maintainers' decision refining
 * Q2258; design record 0056, section 11): the list kept in the journal's
 * store and what the result says of it. */
static void test_uas_redo(void)
{
    static const char d1[] = "USB\\VID_0781&PID_55A9\\0101";
    static const char d2[] = "USB\\VID_174C&PID_5106\\X98UAS01";
    static const char hub[] = "USB\\ROOT_HUB30\\4&1&0";
    char list[UPG_REDO_CHARS];
    char small[16];
    char id[128];
    char parent[128];
    char said[300];
    char m;

    list[0] = '\0';
    CHECK(inst_upg_redo_add(list, sizeof(list), d1), "a drive noted");
    CHECK(inst_upg_redo_add(list, sizeof(list), d1) &&
          strcmp(list, "n|USB\\VID_0781&PID_55A9\\0101|;") == 0,
          "noted once, whatever the number of checks");
    CHECK(inst_upg_redo_add(list, sizeof(list), d2), "a second drive noted");
    CHECK(!inst_upg_redo_add(list, sizeof(list), "") &&
          !inst_upg_redo_add(list, sizeof(list), "A|B") &&
          !inst_upg_redo_add(list, sizeof(list), "A;B"),
          "an id that is empty or holds a separator refused");
    {
        static char longId[600];

        memset(longId, 'A', 512);
        longId[512] = '\0';
        CHECK(!inst_upg_redo_add(list, sizeof(list), longId) &&
              strstr(list, "AAAA") == NULL,
              "an id of 512 characters or more refused");
    }
    small[0] = '\0';
    CHECK(!inst_upg_redo_add(small, sizeof(small), d1) && small[0] == '\0',
          "no room: refused, the list unchanged");
    CHECK(inst_upg_redo_get(list, 1, &m, id, sizeof(id), parent,
                            sizeof(parent)) == 1 &&
          m == UPG_REDO_NOTED && strcmp(id, d2) == 0 && parent[0] == '\0',
          "the second entry read back");
    CHECK(inst_upg_redo_get(list, 2, &m, id, sizeof(id), parent,
                            sizeof(parent)) == 0, "no third entry");
    CHECK(inst_upg_redo_get(list, 0, &m, id, 4, parent, sizeof(parent)) == -1,
          "an id too long for its buffer: not read");
    CHECK(inst_upg_redo_get("n|x;", 0, &m, id, sizeof(id), parent,
                            sizeof(parent)) == -1 &&
          inst_upg_redo_get("n||p;", 0, &m, id, sizeof(id), parent,
                            sizeof(parent)) == -1 &&
          inst_upg_redo_get("n|x|p", 0, &m, id, sizeof(id), parent,
                            sizeof(parent)) == -1,
          "an entry not well formed: not read");
    CHECK(inst_upg_redo_set(list, sizeof(list), d2, UPG_REDO_REMOVED, hub) &&
          inst_upg_redo_get(list, 1, &m, id, sizeof(id), parent,
                            sizeof(parent)) == 1 &&
          m == UPG_REDO_REMOVED && strcmp(parent, hub) == 0,
          "removed, with its parent kept");
    CHECK(inst_upg_redo_get(list, 0, &m, id, sizeof(id), parent,
                            sizeof(parent)) == 1 &&
          m == UPG_REDO_NOTED && strcmp(id, d1) == 0,
          "the other entry kept as it was");
    CHECK(inst_upg_redo_set(list, sizeof(list), d2, UPG_REDO_WORKS, NULL) &&
          inst_upg_redo_get(list, 1, &m, id, sizeof(id), parent,
                            sizeof(parent)) == 1 &&
          m == UPG_REDO_WORKS && strcmp(parent, hub) == 0,
          "a mark set with the parent kept");
    CHECK(!inst_upg_redo_set(list, sizeof(list), "USB\\OTHER", UPG_REDO_WORKS,
                             NULL), "an id not listed: not set");
    CHECK(!inst_upg_redo_set(list, sizeof(list), d1, UPG_REDO_REMOVED, "a;b"),
          "a parent holding a separator: not set");
    CHECK(inst_upg_redo_said(list, said, sizeof(said)) &&
          strcmp(said, "UAS drive USB\\VID_174C&PID_5106\\X98UAS01 "
                       "reinstalled by Windows") == 0,
          "a drive that works said; one only noted says nothing");
    CHECK(inst_upg_redo_set(list, sizeof(list), d1, UPG_REDO_REPLUG, NULL) &&
          inst_upg_redo_said(list, said, sizeof(said)) &&
          strcmp(said, "UAS drive USB\\VID_0781&PID_55A9\\0101 has no working "
                       "driver: unplug it and plug it in again; UAS drive "
                       "USB\\VID_174C&PID_5106\\X98UAS01 reinstalled by "
                       "Windows") == 0,
          "both said, in the list's order");
    CHECK(inst_upg_redo_said(list, said, 70) &&
          strcmp(said, "UAS drive USB\\VID_174C&PID_5106\\X98UAS01 "
                       "reinstalled by Windows") == 0,
          "an entry that does not fit left out whole");
    CHECK(!inst_upg_redo_said("", said, sizeof(said)) && said[0] == '\0',
          "an empty list says nothing");
    {
        char longList[UPG_REDO_CHARS];
        char longId[200];
        char shortSaid[200];

        memset(longId, 'A', sizeof(longId) - 1);
        memcpy(longId, "USB\\", 4);
        longId[sizeof(longId) - 1] = '\0';
        longList[0] = '\0';
        CHECK(inst_upg_redo_add(longList, sizeof(longList), longId) &&
              inst_upg_redo_set(longList, sizeof(longList), longId,
                                UPG_REDO_REPLUG, NULL) &&
              inst_upg_redo_said(longList, shortSaid, sizeof(shortSaid)) &&
              strstr(shortSaid, "a UAS drive has no working driver: unplug it and "
                           "plug it in again (see the log)") != NULL,
              "the per-drive result exceeds the output buffer: the short notice");
    }
}

static void test_uas_check_and_late(void)
{
    static const char *const late[] = {
        "Software\\Microsoft\\Windows\\CurrentVersion\\Run|xHCI98 USB Tree",
        APPRV, OFF9X, OFFK, ARP
    };
    unsigned i;

    CHECK_EQ(inst_upg_uas_sample("rdcuas", UPG_DEV_STARTED, 0), UPG_UAS_PASSED,
             "on rdcuas and started: passed");
    CHECK_EQ(inst_upg_uas_sample("RDCUAS", UPG_DEV_ABSENT, 0), UPG_UAS_PASSED,
             "absent: passed");
    CHECK_EQ(inst_upg_uas_sample(NULL, UPG_DEV_ABSENT, 1), UPG_UAS_PASSED,
             "absent with its Enum key not read: passed");
    CHECK_EQ(inst_upg_uas_sample("rdcuas", UPG_DEV_NOT_STARTED, 0), UPG_UAS_WAIT,
             "on rdcuas, still enumerating: sampled again");
    CHECK_EQ(inst_upg_uas_sample("rdcuas", UPG_DEV_NOT_STARTED, 1),
             UPG_UAS_REINSTALL,
             "on rdcuas, not started at the bound (a problem code): "
             "reinstalled by Windows, no rollback");
    CHECK_EQ(inst_upg_uas_sample("USBSTOR", UPG_DEV_STARTED, 1),
             UPG_UAS_ACCEPTED, "started on Bulk-Only: accepted");
    CHECK_EQ(inst_upg_uas_sample("USBSTOR", UPG_DEV_STARTED, 0), UPG_UAS_WAIT,
             "started on Bulk-Only before the bound: sampled again");
    CHECK_EQ(inst_upg_uas_sample("-", UPG_DEV_NOT_STARTED, 1), UPG_UAS_ACCEPTED,
             "no driver, no longer on xhciuas: accepted");
    CHECK_EQ(inst_upg_uas_sample("xhciuas", UPG_DEV_STARTED, 1),
             UPG_UAS_REINSTALL,
             "still on xHCI98's xhciuas: reinstalled by Windows, no rollback");
    CHECK_EQ(inst_upg_uas_sample("XHCIUAS", UPG_DEV_NOT_STARTED, 1),
             UPG_UAS_REINSTALL, "on xhciuas and not started: the same");
    CHECK_EQ(inst_upg_uas_sample("xhciuas", UPG_DEV_STARTED, 0), UPG_UAS_WAIT,
             "on xhciuas before the bound: sampled again");
    CHECK_EQ(inst_upg_uas_sample(NULL, UPG_DEV_STARTED, 1), UPG_UAS_REINSTALL,
             "the binding not read: reinstalled, no rollback");
    CHECK_EQ(inst_upg_uas_sample("rdcuas", UPG_DEV_UNREAD, 1),
             UPG_UAS_REINSTALL, "the state not read: reinstalled, no rollback");

    for (i = 0; i < sizeof(late) / sizeof(late[0]); i++) {
        CHECK(inst_upg_late_target(strncmp(late[i], "key|", 4) == 0 ?
                                   JRN_K_OTHER : JRN_K_VALUE, late[i]),
              "step 9's registration put back last");
    }
    CHECK(!inst_upg_late_target(JRN_K_VALUE, HLPR) &&
          !inst_upg_late_target(JRN_K_VALUE, DPATH) &&
          !inst_upg_late_target(JRN_K_DEVICE, DEV_A) &&
          !inst_upg_late_target(JRN_K_VALUE, ARP) &&
          !inst_upg_late_target(JRN_K_VALUE, NULL),
          "the devices and the other settings are not");
}

static void test_stage1_tree_off(void)
{
    UPG_STEP s[UPG_TAIL_MAX];
    UPG_CTX ctx;
    JRN_ENTRY e;
    char why[200];
    unsigned changed = 99;
    unsigned n;
    int nt;

    ctx.Windir = "C:\\WINDOWS";
    ctx.X98Dir = NULL;
    for (nt = 1; nt >= 0; nt--) {
        stage_fixture();
        ft_set(JRN_K_VALUE, RUNV, "-");
        ft_set(JRN_K_OTHER, ARP, "-");
        if (nt) {
            ft_set(JRN_K_OTHER, OFFK, OFFCOPY);
            ft_set(JRN_K_VALUE, APPRV, "3:030000000000000000000000");
        } else {
            ft_set(JRN_K_VALUE, OFF9X, "1:433a5c5848434939385c5848434954522e455845202f7472617900");
        }
        fops.ReadBack = f_ok;
        fops.FlushAll = f_ok;
        fops.RemoveOurs = f_ok;
        n = inst_upg_tail_steps(nt, s, UPG_TAIL_MAX);
        CHECK(inst_jrn_begin(&jr, &fio, &fops, nt ? "off-nt" : "off-9x"),
              "opened");
        CHECK(inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)),
              "step 9 with the Run value gone");
        if (nt) {
            CHECK_EQ(changed, 3, "NT: the helper, the approval, the copy");
            CHECK(entry(2, &e) && strcmp(e.Target, APPRV) == 0 &&
                  e.Kind == JRN_K_VALUE &&
                  strcmp(e.Former, "3:030000000000000000000000") == 0 &&
                  strcmp(e.New, "-") == 0 && e.Mark == JRN_M_DONE,
                  "E2: the start-up approval deleted, its bytes kept");
            CHECK(entry(3, &e) && strcmp(e.Target, OFFK) == 0 &&
                  e.Kind == JRN_K_OTHER && strcmp(e.Former, OFFCOPY) == 0 &&
                  strcmp(e.New, "-") == 0 && e.Mark == JRN_M_DONE,
                  "E3: msconfig's copy deleted, kept whole");
            CHECK(strcmp(ft_find(JRN_K_OTHER, OFFK)->Data, "-") == 0 &&
                  strcmp(ft_find(JRN_K_VALUE, APPRV)->Data, "-") == 0,
                  "both gone after stage 1");
        } else {
            CHECK_EQ(changed, 1, "98 SE and ME: the Run- value");
            CHECK(entry(1, &e) && strcmp(e.Target, OFF9X) == 0 &&
                  strcmp(e.Former, "1:433a5c5848434939385c5848434954522e455845202f7472617900") == 0 &&
                  strcmp(e.New, "-") == 0, "E1: the Run- value deleted");
            CHECK(strcmp(ft_find(JRN_K_VALUE, OFF9X)->Data, "-") == 0,
                  "gone after stage 1");
        }
        CHECK_EQ(inst_jrn_rollback(&jr, "turned-off Tree fixture"),
                 JRN_T_ROLLED, "rolled back");
        if (nt) {
            CHECK(strcmp(ft_find(JRN_K_OTHER, OFFK)->Data, OFFCOPY) == 0 &&
                  strcmp(ft_find(JRN_K_VALUE, APPRV)->Data,
                         "3:030000000000000000000000") == 0,
                  "the rollback put both back as they were");
        } else {
            CHECK(strcmp(ft_find(JRN_K_VALUE, OFF9X)->Data,
                         "1:433a5c5848434939385c5848434954522e455845202f7472617900") == 0,
                  "the rollback put the Run- value back");
        }
        CHECK(strcmp(ft_find(JRN_K_VALUE, RUNV)->Data, "-") == 0,
              "and made no Run value");
    }

    /* A copy under xHCI98's name that starts this project's Tree, or a
     * copy with no command, is not xHCI98's: left, no entry. */
    for (nt = 1; nt >= 0; nt--) {
        stage_fixture();
        ft_set(JRN_K_VALUE, RUNV, "-");
        ft_set(JRN_K_OTHER, ARP, "-");
        if (nt) {
            ft_set(JRN_K_OTHER, OFFK, "4:hkey=1:484b4c4d00;");
        } else {
            ft_set(JRN_K_VALUE, OFF9X,
                   "1:433a5c5244435553425c52444355545236342e455845202f7472617900");
        }
        n = inst_upg_tail_steps(nt, s, UPG_TAIL_MAX);
        CHECK(inst_jrn_begin(&jr, &fio, &fops, nt ? "own-nt" : "own-9x"),
              "opened");
        CHECK(inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)),
              "step 9 with a copy that is not xHCI98's");
        CHECK_EQ(changed, nt ? 1 : 0, nt ? "NT: the helper's start alone"
                                         : "98 SE and ME: no entry");
        CHECK(nt ? strcmp(ft_find(JRN_K_OTHER, OFFK)->Data,
                          "4:hkey=1:484b4c4d00;") == 0
                 : strcmp(ft_find(JRN_K_VALUE, OFF9X)->Data,
                          "1:433a5c5244435553425c52444355545236342e455845202f7472617900")
                       == 0,
              "the copy left as it was");
    }
}

static void test_stage1(void)
{
    UPG_STEP s[12];
    UPG_CTX ctx;
    JRN_ENTRY e;
    char why[200];
    char dp[256];
    unsigned changed = 99;
    unsigned n = 0;
    int r;

    ctx.Windir = "C:\\WINDOWS";
    ctx.X98Dir = NULL;
    s[n].Rule = UPG_R_DEVICE;
    s[n].Kind = JRN_K_DEVICE;
    s[n].Target = DEV_A;
    s[n++].New = NULL;
    s[n].Rule = UPG_R_DEVICE;
    s[n].Kind = JRN_K_DEVICE;
    s[n].Target = DEV_B;
    s[n++].New = NULL;
    n += inst_upg_tail_steps(1, s + n, 12 - n);
    CHECK_EQ(n, 10, "ten steps");

    /* Nothing is written before the journal is open. */
    stage_fixture();
    memset(&jr, 0, sizeof(jr));
    jr.Io = &fio;
    jr.Ops = &fops;
    CHECK(!inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)),
          "a journal not open: stopped");
    CHECK_EQ(changed, 0, "no entry");
    CHECK_EQ(applyCalls + puts_, 0, "nothing applied or written");
    CHECK(strstr(why, "not open") != NULL,
          "stopped before any step is read, saying the journal is not open");

    stage_fixture();
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id1"), "journal opened");
    r = inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why));
    CHECK(r, "stage 1's steps done");
    CHECK_EQ(changed, 4, "four entries: A, the helper, the Run value, ARP");
    CHECK(entry(1, &e) && strcmp(e.Target, DEV_A) == 0 &&
          strcmp(e.Former, "xhci98") == 0 &&
          strcmp(e.New, "rdcuxhci") == 0 && e.Mark == JRN_M_DONE,
          "E1: controller A moved, done");
    CHECK(entry(2, &e) && strcmp(e.Target, HLPR) == 0 &&
          strcmp(e.Former, "4:00000000") == 0 &&
          strcmp(e.New, "4:04000000") == 0, "E2: the helper's start");
    CHECK(entry(3, &e) && strcmp(e.Target, RUNV) == 0 &&
          strcmp(e.New, "-") == 0, "E3: the Run value");
    CHECK(entry(4, &e) && e.Kind == JRN_K_OTHER &&
          strcmp(e.Former, "11:DisplayName=1:7800;") == 0 &&
          strcmp(e.New, "-") == 0, "E4: the uninstall entry, kept whole");
    CHECK(!entry(5, &e), "no fifth entry: B moved already, MSI absent");
    CHECK(strcmp(ft_find(JRN_K_VALUE, HLPR)->Data, "4:04000000") == 0,
          "the helper's start now 4");

    /* Run again over the same targets: everything is done. */
    memset(&jr, 0, sizeof(jr));
    fsExists = 0;
    memset(fs, 0, sizeof(fs));
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id2"), "journal opened again");
    CHECK(inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)) &&
          changed == 0, "a second pass changes nothing");

    /* A controller on a third driver stops the stage. */
    stage_fixture();
    ft_set(JRN_K_DEVICE, DEV_A, "usbxhci");
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id3"), "opened");
    CHECK(!inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)),
          "a third driver: stopped");
    CHECK(strstr(why, "another driver") != NULL && strstr(why, DEV_A) != NULL,
          "why names it");
    CHECK_EQ(changed, 0, "no entry made");

    /* A change that fails, and one that does not read back. */
    stage_fixture();
    applyMode = 1;
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id4"), "opened");
    CHECK(!inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)),
          "a change failed: stopped");
    CHECK(entry(1, &e) && e.Mark == JRN_M_INTENDED,
          "its entry written intended before the change");
    stage_fixture();
    applyMode = 2;
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id5"), "opened");
    CHECK(!inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)),
          "a change not reading back: stopped");
    CHECK(strstr(why, "a change failed") != NULL, "why says so");

    /* A restart flag: done-pending. */
    stage_fixture();
    applyMode = 3;
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id6"), "opened");
    CHECK(inst_upg_stage1(&jr, s, 1, &ctx, &changed, why, sizeof(why)),
          "the move with a restart flag");
    CHECK(entry(1, &e) && e.Mark == JRN_M_PENDING && jr.Restart,
          "done-pending, a restart owed");

    /* DevicePath on 98 SE and ME. */
    stage_fixture();
    sz_text(2, "C:\\WINDOWS\\INF;C:\\XHCI98", dp);
    ft_set(JRN_K_VALUE, DPATH, dp);
    n = inst_upg_tail_steps(0, s, 8);
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id7"), "opened");
    CHECK(inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)) &&
          changed == 3, "DevicePath, the Run value, ARP");
    sz_text(2, "C:\\WINDOWS\\INF", dp);
    CHECK(entry(1, &e) && strcmp(e.New, dp) == 0,
          "DevicePath with xHCI98's folder out");
    stage_fixture();
    sz_text(2, "C:\\WINDOWS\\INF", dp);
    ft_set(JRN_K_VALUE, DPATH, dp);
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id8"), "opened");
    CHECK(inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)) &&
          changed == 2, "DevicePath with none of them: no entry");
    ctx.Windir = NULL;
    stage_fixture();
    sz_text(2, "C:\\XHCI98", dp);
    ft_set(JRN_K_VALUE, DPATH, dp);
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id9"), "opened");
    CHECK(!inst_upg_stage1(&jr, s, n, &ctx, &changed, why, sizeof(why)),
          "DevicePath without the Windows folder: stopped");

    /* Steps 4 to 6 (record 0056, section 8): the mark service's start, a
     * filter list without xHCI98's filter, a host interface moved. */
    stage_fixture();
    ft_set(JRN_K_VALUE, MARKS, "4:02000000");
    msz_text("xhcicm", dp);
    ft_set(JRN_K_OTHER, PROP_L, dp);
    ft_set(JRN_K_DEVICE, HIF, "xhcicm");
    n = inst_upg_mark_steps(1, s, 8);
    s[n].Rule = UPG_R_FILTERS;
    s[n].Kind = JRN_K_OTHER;
    s[n].Target = PROP_L;
    s[n++].New = NULL;
    s[n].Rule = UPG_R_HOSTIF;
    s[n].Kind = JRN_K_DEVICE;
    s[n].Target = HIF;
    s[n++].New = NULL;
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id10"), "opened");
    CHECK(inst_upg_stage1(&jr, s, n, NULL, &changed, why, sizeof(why)) &&
          changed == 3, "the mark service, a mark, a host interface");
    CHECK(entry(1, &e) && strcmp(e.Target, MARKS) == 0 &&
          strcmp(e.Former, "4:02000000") == 0 &&
          strcmp(e.New, "4:04000000") == 0, "E1: the mark service's start");
    CHECK(entry(2, &e) && e.Kind == JRN_K_OTHER && strcmp(e.Former, dp) == 0 &&
          strcmp(e.New, "-") == 0, "E2: the mark taken out, its list kept");
    CHECK(entry(3, &e) && strcmp(e.Former, "xhcicm") == 0 &&
          strcmp(e.New, "rdcucm") == 0, "E3: the host interface to rdcucm");
    memset(&jr, 0, sizeof(jr));
    fsExists = 0;
    memset(fs, 0, sizeof(fs));
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id11") &&
          inst_upg_stage1(&jr, s, n, NULL, &changed, why, sizeof(why)) &&
          changed == 0, "again: every step done already");
    /* A name another program added to the list after the sweep read it
     * is kept: the list is taken as read at the step. */
    stage_fixture();
    msz_text("xhcicm|lower2", dp);
    ft_set(JRN_K_OTHER, PROP_L, dp);
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id14"), "opened");
    CHECK(inst_upg_stage1(&jr, s + 1, 1, NULL, &changed, why, sizeof(why)) &&
          changed == 1, "the list as read at the step");
    msz_text("lower2", why);
    CHECK(entry(1, &e) && strcmp(e.Former, dp) == 0 &&
          strcmp(e.New, why) == 0, "the other name kept, its former whole");
    stage_fixture();
    ft_set(JRN_K_OTHER, PROP_L, "1:7800");
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id15"), "opened");
    CHECK(!inst_upg_stage1(&jr, s + 1, 1, NULL, &changed, why, sizeof(why)) &&
          strstr(why, "a filter list not read") != NULL && changed == 0,
          "a list not a REG_MULTI_SZ: stopped, nothing changed");
    stage_fixture();
    ft_set(JRN_K_DEVICE, HIF, "xhci98");
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id12"), "opened");
    CHECK(!inst_upg_stage1(&jr, s + n - 1, 1, NULL, &changed, why,
                           sizeof(why)) &&
          strstr(why, "host interface is on another driver") != NULL &&
          strstr(why, HIF) != NULL,
          "a host interface on another driver, xHCI98's USB one too: stopped");
    stage_fixture();
    ft_set(JRN_K_DEVICE, DEV_A, "xhcicm");
    CHECK(inst_jrn_begin(&jr, &fio, &fops, "id13"), "opened");
    s[0].Rule = UPG_R_DEVICE;
    s[0].Kind = JRN_K_DEVICE;
    s[0].Target = DEV_A;
    s[0].New = NULL;
    CHECK(!inst_upg_stage1(&jr, s, 1, NULL, &changed, why, sizeof(why)) &&
          strstr(why, "a controller is on another driver") != NULL,
          "a controller on xhcicm is not one the controllers' rule moves");
}

static void test_stop_texts(void)
{
    static const int rows[] = {
        X98_D_UNREAD, X98_D_NEWER, X98_D_RESTART, X98_D_PART,
        X98_D_SWITCH, X98_D_MATERIAL, X98_D_ROLLED
    };
    char t[1024];
    X98_REL rel;
    unsigned i;
    const char *p;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        CHECK(inst_upg_stop_text(rows[i], 0xFFFFUL, t, sizeof(t)),
              "a stop row has a text");
        p = strstr(t, "Nothing was changed.");
        CHECK(p != NULL && p[strlen("Nothing was changed.")] == '\0',
              "each ends saying nothing was changed");
        for (p = t; *p != '\0';) {
            const char *e = strchr(p, '\n');
            size_t n = e != NULL ? (size_t)(e - p) : strlen(p);

            CHECK(n <= 79, "each line within 79 columns");
            if (e == NULL) {
                break;
            }
            p = e + 1;
        }
    }
    CHECK(!inst_upg_stop_text(X98_D_UPGRADE, 0, t, sizeof(t)) && t[0] == '\0',
          "the upgrade row stops nothing");
    CHECK(!inst_upg_stop_text(X98_D_INSTALL, 0, t, sizeof(t)),
          "the install row stops nothing");
    CHECK(inst_upg_stop_text(X98_D_PART, X98_P_UAS | X98_P_MARK, t,
                             sizeof(t)) &&
          strstr(t, "its UAS disk driver, its mark service.") != NULL,
          "the parts named in order");
    CHECK(inst_upg_stop_text(X98_D_PART, 0, t, sizeof(t)) &&
          strstr(t, "a part of it") != NULL, "no part bit: still a text");
    CHECK(!inst_upg_stop_text(X98_D_NEWER, 0, t, 20), "does not fit");

    memset(&rel, 0, sizeof(rel));
    rel.Read = 2;
    rel.Top[0] = 3;
    rel.Top[1] = 6;
    CHECK(inst_upg_plan_text(&rel, "service xhci98", t, sizeof(t)) &&
          strncmp(t, "xHCI98 3.6.0.0 is installed (service xhci98).\n",
                  46) == 0, "the release and the parts");
    CHECK(strstr(t, "restarted") != NULL && strstr(t, "keyboards") != NULL,
          "the restart and the keyboard's pause");
    CHECK(strstr(t, "files are\nkept until the restart") != NULL &&
          strstr(t, "and\nremoves xHCI98;") != NULL &&
          strstr(t, "puts xHCI98 back and removes this\npackage.") != NULL,
          "xHCI98's files kept until the restart, then removed; the rollback "
          "removes this package (record 0056, section 7)");
    rel.Read = 0;
    CHECK(inst_upg_plan_text(&rel, "", t, sizeof(t)) &&
          strstr(t, "(its version was not read)") != NULL,
          "no version read");
    CHECK(!inst_upg_plan_text(&rel, "", t, 40), "does not fit");
}

/* ---- the finish and the rollback (record 0056, section 7) ------------------ */

static void test_finish(void)
{
    static const char inf1[] =
        "; xhci98.inf\r\n[Version]\r\nSignature=\"$Windows NT$\"\r\n"
        "Class=USB\r\nDriverVer = 10/01/2025, 3.6.0.0 ; the release\r\n"
        "[Manufacturer]\r\n%M%=Models\r\n[Strings]\r\nDriverVer=1.0\r\n";
    static const char inf2[] = "[Version]\r\nSignature=x\r\n[Other]\r\n"
                               "DriverVer=10/01/2025,3.6.0.0\r\n";
    static const char inf3[] = "[Version]\r\nDriverVer=10/01/2025\r\n";
    static const char inf4[] = "[Version]\r\nDriverVer=10/01/2025,3.6.0.0\r\n"
                               "DriverVer=10/01/2025,3.5.0.0\r\n";
    static const char inf5[] = "[Version]\r\nDriverVer=10/01/2025,3.x.0.0\r\n";
    static const char inf6[] = "[version]\nDRIVERVER=1/1/2020,2.3.1.0\n";
    static const unsigned char ver[8] = { '3', '.', '6', '.', '0', '.', '0', 0 };
    static const unsigned char one[4] = { 1, 0, 0, 0 };
    static const unsigned char two[8] = { 'a', 'b', 0, 'c', 'd', 'e', 'f', 0 };
    UPG_REMOVED r;
    char c[600];
    char v[64];

    memset(&r, 0, sizeof(r));
    CHECK_EQ(inst_upg_removed(&r), 1, "nothing left: ended");
    r.Pending = 2;
    CHECK_EQ(inst_upg_removed(&r), 2, "a file for the next start: 2");
    r.DevLeft = 1;
    CHECK_EQ(inst_upg_removed(&r), 0, "a device entry left: left");
    memset(&r, 0, sizeof(r));
    r.SetLeft = 1;
    CHECK_EQ(inst_upg_removed(&r), 0, "a setting left: left");
    memset(&r, 0, sizeof(r));
    memset(&r, 0, sizeof(r));
    r.PlanUnread = 1;
    CHECK_EQ(inst_upg_removed(&r), 0, "the plan not read whole: left");
    memset(&r, 0, sizeof(r));
    r.PlanFull = 1;
    CHECK_EQ(inst_upg_removed(&r), 0, "the plan too long: left");
    memset(&r, 0, sizeof(r));
    r.Failed = 1;
    r.Pending = 1;
    CHECK_EQ(inst_upg_removed(&r), 0, "an item failed beside a pending one: left");
    memset(&r, 0, sizeof(r));
    r.Unread = 1;
    CHECK_EQ(inst_upg_removed(&r), 0, "an item kept unread: left");

    CHECK_EQ(inst_upg_remove_rank("USB\\XHCI98_COMPOSITE\\5&1&0&1"), 0,
             "a composite device first");
    CHECK_EQ(inst_upg_remove_rank("XHCICM\\TBNET\\1"), 0, "the adapter first");
    CHECK_EQ(inst_upg_remove_rank("USB\\VID_0951&PID_1666\\0001"), 0,
             "a device by its service first");
    CHECK_EQ(inst_upg_remove_rank("USB\\XHCI98_HUB30\\5&2&0&1"), 1, "a hub");
    CHECK_EQ(inst_upg_remove_rank("xhci98\\hub\\1"), 1, "a 2.x hub, any case");
    CHECK_EQ(inst_upg_remove_rank("USB\\XHCI98_ROOT_HUB30\\4&1"), 2,
             "a root hub after the hubs");
    CHECK_EQ(inst_upg_remove_rank("XHCI98\\ROOT_HUB\\0"), 2, "a 2.x root hub");
    CHECK_EQ(inst_upg_remove_rank("PCI\\XHCI98_TUNNEL\\3&1"), 3,
             "the tunnel bridge last");

    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCIHLPR\\0000", "xhcihlpr"),
             1, "the helper's legacy node, any case");
    CHECK_EQ(inst_upg_legacy_node("root\\legacy_xhcipfw\\0001", "XHCIPFW"),
             1, "the filter's legacy node, any case");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCIHLPR\\0000", "xhcipfw"),
             0, "another service's node");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCIHLPRX\\0000", "xhcihlpr"),
             0, "a longer service name is another service's");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCIHLPRX0000", "xhcihlpr"),
             0, "the service's name not followed by its backslash");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACZ_XHCIHLPR\\0000", "xhcihlpr"),
             0, "another prefix of the same length");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCI\\0000", "xhcihlpr"), 0,
             "a shorter name is not the service's");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCIHLPR\\", "xhcihlpr"), 0,
             "no instance part");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCIHLPR", "xhcihlpr"), 0,
             "no instance at all");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_XHCIHLPR\\0000\\1",
                                  "xhcihlpr"), 0, "two instance parts");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\XHCIHLPR\\0000", "xhcihlpr"), 0,
             "a root device that is not a legacy node");
    CHECK_EQ(inst_upg_legacy_node("USB\\XHCI98_ROOT_HUB\\4&1&0&0", "xhci98"),
             0, "a device entry of the bus");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_\\0000", ""), 0,
             "no service name");
    CHECK_EQ(inst_upg_legacy_node("ROOT\\LEGACY_A\\B\\0", "a\\b"), 0,
             "a service name holding a backslash");
    CHECK_EQ(inst_upg_legacy_node(NULL, "xhcihlpr"), 0, "no id");

    c[0] = '\0';
    CHECK(inst_upg_copy_add(c, sizeof(c), "Zed", 4, one, 4) &&
          inst_upg_copy_add(c, sizeof(c), "DriverVersion", 1, ver, 8) &&
          inst_upg_copy_add(c, sizeof(c), "InfPath", 1, ver, 0) &&
          inst_upg_copy_add(c, sizeof(c), "Desc", 1, two, 8), "a copy");
    CHECK(inst_upg_copy_text(c, "Desc", v, 3) == 1 && strcmp(v, "ab") == 0,
          "a text up to its first NUL, what follows not read");
    CHECK(inst_upg_copy_text(c, "driverversion", v, sizeof(v)) == 1 &&
          strcmp(v, "3.6.0.0") == 0, "the DriverVersion recorded, any case");
    CHECK_EQ(inst_upg_copy_text(c, "InfPath", v, sizeof(v)), 1,
             "an empty text found");
    CHECK(v[0] == '\0', "and empty");
    CHECK_EQ(inst_upg_copy_text(c, "DriverDate", v, sizeof(v)), 0,
             "a value not in the copy: absent");
    CHECK_EQ(inst_upg_copy_text(c, "Zed", v, sizeof(v)), -1,
             "a DWORD is not a text");
    CHECK_EQ(inst_upg_copy_text(c, "DriverVersion", v, 4), -1,
             "a text that does not fit");
    CHECK_EQ(inst_upg_copy_text("3:Zed=4", "Zed", v, sizeof(v)), -1,
             "a copy that does not parse");

    CHECK_EQ(inst_upg_version_same("3.6.0.0", "3.6.0.0"), 1, "the same");
    CHECK_EQ(inst_upg_version_same("3.06.00.0", " 3.6.0.0"), 1,
             "leading zeros and spaces");
    CHECK_EQ(inst_upg_version_same("3.6", "3.6.0.0"), 1, "parts missing are 0");
    CHECK_EQ(inst_upg_version_same("3.6.0.0", "3.5.0.0"), 0, "another");
    CHECK_EQ(inst_upg_version_same("3.6.0.1", "3.6.0.0"), 0, "the last part");
    CHECK_EQ(inst_upg_version_same("3.65536.0.0", "3.6.0.0"), -1,
             "a part above 65535");
    CHECK_EQ(inst_upg_version_same("3.6.0.0.1", "3.6.0.0"), -1, "five parts");
    CHECK_EQ(inst_upg_version_same("", "3.6.0.0"), -1, "empty");
    CHECK_EQ(inst_upg_version_same("3..0.0", "3.0.0.0"), -1, "a part empty");
    CHECK_EQ(inst_upg_version_same("3.6.0.0.", "3.6.0.0"), -1,
             "a separator after the fourth part");
    CHECK_EQ(inst_upg_version_same("3.6.", "3.6.0.0"), -1,
             "a separator with no part after it");

    CHECK(inst_upg_inf_version(inf1, v, sizeof(v)) == 1 &&
          strcmp(v, "3.6.0.0") == 0, "DriverVer read, its comment off");
    CHECK_EQ(inst_upg_inf_version(inf2, v, sizeof(v)), 0,
             "a DriverVer in another section: none");
    CHECK_EQ(inst_upg_inf_version("[Strings]\r\nA=b\r\n", v, sizeof(v)), 0,
             "no [Version]: none");
    CHECK_EQ(inst_upg_inf_version(inf3, v, sizeof(v)), -1, "no version: not read");
    CHECK_EQ(inst_upg_inf_version(inf4, v, sizeof(v)), -1, "two: not read");
    CHECK_EQ(inst_upg_inf_version(inf5, v, sizeof(v)), -1,
             "a version that does not parse");
    CHECK(inst_upg_inf_version(inf6, v, sizeof(v)) == 1 &&
          strcmp(v, "2.3.1.0") == 0, "any case, LF lines");
    CHECK_EQ(inst_upg_inf_version("[Version]\r\nDriverVer=1/1/2020,3.6.0.0.\r\n",
                                  v, sizeof(v)), -1,
             "a version ending in a separator does not parse");
}

/* ---- the engine's source, read as it stands --------------------------------- */

/* A file's bytes with every space, tab, CR and LF taken out, NUL-ended, so
 * that the patterns below do not depend on how a line is broken; NULL when
 * it cannot be read. */
static char *slurp_squeezed(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *b;
    int c;
    size_t n = 0;
    size_t cap = 1u << 16;

    if (f == NULL) {
        return NULL;
    }
    b = (char *)malloc(cap);
    while (b != NULL && (c = fgetc(f)) != EOF) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (n + 1 >= cap) {
            char *nb = (char *)realloc(b, cap * 2);

            if (nb == NULL) {
                free(b);
                b = NULL;
                break;
            }
            b = nb;
            cap *= 2;
        }
        b[n++] = (char)c;
    }
    if (b != NULL) {
        b[n] = '\0';
    }
    fclose(f);
    return b;
}

/* upg_drv_key answers 1 and the path, 0 none (the path not filled), -1 not
 * read: a use that takes 0 for a path reads a key never written (the
 * controllers' walk read InfPath from it). Each use is followed by "!= 1"
 * or "== 1", or is the one assignment whose next test is "r > 0". */
static void test_engine_drv_key(const char *eng)
{
    const char *def = strstr(eng, "staticintupg_drv_key(constchar*id");
    const char *p;
    int uses = 0;
    int bad = 0;

    CHECK(strstr(eng, "/*Thedevice'sdriverkey:1anditspath,0none,-1notread.*/"
                      "staticintupg_drv_key(") != NULL,
          "upg_drv_key's answers as this suite reads them");
    CHECK(def != NULL, "upg_drv_key found in the engine");
    if (def == NULL) {
        return;
    }
    for (p = strstr(def + strlen("staticintupg_drv_key("), "upg_drv_key(");
         p != NULL;
         p = strstr(p + 1, "upg_drv_key(")) {
        const char *q = p + strlen("upg_drv_key(");
        int depth = 1;

        while (*q != '\0' && depth > 0) {
            depth += *q == '(' ? 1 : *q == ')' ? -1 : 0;
            q++;
        }
        uses++;
        if (strncmp(q, "!=1", 3) == 0 || strncmp(q, "==1", 3) == 0) {
            continue;
        }
        if (p - eng >= 2 && strncmp(p - 2, "r=", 2) == 0 &&
            strncmp(q, ";if(r>0){", 9) == 0) {
            continue;
        }
        bad++;
    }
    CHECK(uses >= 8, "every use of upg_drv_key read");
    CHECK(bad == 0, "every use of upg_drv_key takes only 1 for a path");
    p = strstr(eng, "staticintupg_ctl_walk(DWORDdn,intdepth)");
    CHECK(p != NULL &&
          strstr(p, "upg_drv_key(id,key,sizeof(key))!=1||"
                    "reg_text3(HKEY_LOCAL_MACHINE,key,\"InfPath\"") != NULL,
          "the controllers' walk stops at a driver key missing or not read");
}

/* The box's line in an upgrade, which refuses /noxhci and /cmonly. */
static void test_engine_box_line(const char *eng)
{
    const char *p = strstr(eng, "staticintstk_read(void)");
    const char *u;
    const char *n;

    CHECK(p != NULL, "stk_read found in the engine");
    if (p == NULL) {
        return;
    }
    u = strstr(p, "out(upgOn?\"TheUSBdriversareinthisrun:theupgradefrom\""
                  "\"xHCI98putsthemon\\nitscontrollers.\\n\\n\""
                  ":first?\"TheUSBdriversareinthisrun(/noxhcileavesthem\"");
    n = strstr(eng, "(/noxhcileavesthem");
    CHECK(u != NULL, "an upgrade has a line of its own for the box");
    CHECK(n != NULL && u != NULL && n > u &&
          strstr(n + 1, "(/noxhcileavesthem") == NULL,
          "the line naming /noxhci is never an upgrade's");
}

/* A function's body in the squeezed source, from its signature's first
 * brace to the brace that closes it, as a copy; NULL when not found. */
static char *body_of(const char *eng, const char *sig)
{
    const char *p = strstr(eng, sig);
    const char *q;
    char *b;
    int depth = 0;

    if (p == NULL || (p = strchr(p, '{')) == NULL) {
        return NULL;
    }
    for (q = p; *q != '\0'; q++) {
        depth += *q == '{' ? 1 : *q == '}' ? -1 : 0;
        if (depth == 0) {
            break;
        }
    }
    if (*q == '\0') {
        return NULL;
    }
    b = (char *)malloc((size_t)(q - p) + 2);
    if (b != NULL) {
        memcpy(b, p, (size_t)(q - p) + 1);
        b[q - p + 1] = '\0';
    }
    return b;
}

/* 1 when a comes before b in text, both found. */
static int before(const char *text, const char *a, const char *b)
{
    const char *x = text != NULL ? strstr(text, a) : NULL;
    const char *y = x != NULL ? strstr(x, b) : NULL;

    return x != NULL && y != NULL;
}

/* Stage 2's removals as the engine wires them (record 0056, section 7.2;
 * Q1346, Q1347): the legacy device nodes of xHCI98's services kept apart
 * from step 1's list and removed after step 4, none counted as left; the
 * removals' counts kept in the journal's store and read back where no
 * removal ran; the removals' lines in the finishing program's log, once. */
static void test_engine_removals(const char *eng)
{
    char *x = body_of(eng, "staticintupg_x98_entry(constchar*id,char*svc,"
                           "size_tcap)");
    char *a = body_of(eng, "staticvoidupg_entry_add(constchar*id)");
    char *s = body_of(eng, "staticintupg_remove_steps(void)");
    char *l = body_of(eng, "staticvoidupg_legacy_remove(void)");
    char *o = body_of(eng, "staticintupg_op_remove(void*ctx)");
    char *f = body_of(eng, "staticvoidupg_op_left_base(char*buf,"
                           "size_tcap)");
    char *g = body_of(eng, "staticvoidupg_log(constchar*line)");
    char *r = body_of(eng, "staticintupg_entries_read(void)");

    char *names = body_of(eng, "staticintupg_name_one(constchar*id,"
                               "constJRN_ENTRY*e)");

    CHECK(s != NULL && before(s, "upg_names();",
                              "inst_left_run(&upgLeftIo,&upgPlan,0,&lr);"),
          "the checked upgrade reconciles names before removing old records");
    CHECK(names != NULL &&
          before(names, "inst_eq(e->Former,UPG_SVC_THEIRS)&&"
                        "inst_eq(e->New,UPG_SVC_OURS)",
                        "is_controller(d)&&names_ours(d)){names_one("),
          "the name migration visits adopted xHCI controllers and skips NHIs");

    CHECK(x != NULL && before(x, "if(envNow.Nt&&",
                                 "inst_upg_legacy_node(id,name)") &&
          strstr(x, "(inst_eq(b,name)||strcmp(b,\"-\")==0)") != NULL,
          "a legacy node on NT is matched by service name and never another binding");
    CHECK(a != NULL && before(a, "if(x==2){", "upgLegacy[upgLegacies++]") &&
          before(a, "upgLegacy[upgLegacies++],id,INST_ID_CHARS);return;}",
                 "upgEntry[upgEntries++]"),
          "a legacy node goes to its own list, not step 1's");
    CHECK(a != NULL && before(a, "if(upgLegacies>=UPG_X98_LEGACY){",
                              "upgEntriesFull=1;return;}inst_copy(upgLegacySvc"),
          "a legacy scan overflow stops cleanup");
    CHECK(r != NULL && strstr(r, "upgEntries=0;upgEntriesFull=0;"
                                 "upgLegacies=0;") != NULL,
          "each reading starts both lists empty");
    CHECK(s != NULL && before(s, "inst_left_run(&upgLeftIo,&upgPlan,0,&lr);",
                              "upg_legacy_remove();") &&
          before(s, "upg_legacy_remove();", "r=inst_upg_removed(&upgRm);"),
          "the legacy nodes removed after step 4, before the answer");
    if (s != NULL) {
        const char *kept = strstr(s, "lr.Kept");
        const char *log_args = strstr(s, "lr.Kept,lr.Failed);");

        CHECK(kept != NULL && kept == log_args &&
              strstr(kept + strlen("lr.Kept"), "lr.Kept") == NULL,
              "the finish logs deliberately kept items without counting them as left");
    }
    CHECK(s != NULL && before(s, "upg_entry_remove(upgEntry[i],0);",
                              "if(!upg_entries_read()||upgEntries>0||"
                              "upgRm.DevLeft>0){"),
          "step 1 read again after its removals");
    CHECK(l != NULL && before(l, "upg_svc_gone(upgLegacySvc[i]);if(g!=1){",
                                 "upg_entry_remove(upgLegacy[i],1)") &&
          strstr(l, "if(!upg_entry_remove(upgLegacy[i],1)){upgRm.DevLeft++;}") != NULL,
          "a legacy node whose service is gone is removed despite its stale status");
    CHECK(s != NULL && before(s, "upg_entry_remove(upgEntry[i],0);",
                              "r=inst_upgw_service_running(envNow.Nt,1);") &&
          before(s, "r>0?JRN_REMOVE_RESTART:0;",
                 "inst_left_run(&upgLeftIo,&upgPlan,0,&lr);"),
          "a running xhciuas service defers file cleanup after old device removal");
    CHECK(o != NULL && before(o, "front.Log=upg_fin_line;",
                              "r=upg_remove_steps();") &&
          before(o, "r=upg_remove_steps();", "front.Log=saved;"),
          "the removals' lines reach the finishing program's log");
    CHECK(o != NULL && before(o, "r=0;}}}upgRmCounted=1;",
                              "upg_ours_put(UPG_RM_LEFT,t)"),
          "the removals' counts kept after every attempt");
    /* A UAS drive to reinstall (record 0056, section 11): its node removed
     * before xHCI98's removals, its parent re-enumerated only once they
     * ended. */
    CHECK(o != NULL && before(o, "r=upg_redo_remove();if(r==1){"
                                 "r=upg_remove_steps();",
                              "if(r!=0&&r!=JRN_REMOVE_RESTART){"
                              "if(upg_redo_ready()){if(!upg_redo_reenum()){"
                              "r=0;}}else{"),
          "a drive's node removed before xHCI98's removals, re-enumerated "
          "after they ended and only once xhciuas and its INFs are gone, "
          "else the removals tried again; an outcome not kept leaves them "
          "left");
    CHECK(f != NULL && before(f, "if(upgRmCounted){upg_rm_text(buf,cap);"
                                 "return;}",
                              "if(upg_ours_get(UPG_RM_LEFT,t,sizeof(t))==1){"
                              "inst_copy(buf,t,cap);return;}"),
          "Left says the kept counts where no removal ran in this run");
    CHECK(f != NULL && strstr(f, "upgRm.") == NULL,
          "Left never reads counts no removal of this run made");
    CHECK(g != NULL && strstr(g, "if(upgFinLog!=NULL&&front.Log!="
                                 "upg_fin_line){upgFinLog(line);}") != NULL,
          "a line said once in the finishing program's log");
    free(names);
    free(x);
    free(a);
    free(s);
    free(l);
    free(o);
    free(f);
    free(g);
    free(r);
}

/* Steps 4 to 6 as the engine wires them (record 0056, section 8): the
 * parts replaced only with the connection manager, the order in stage 1,
 * the check, the Thunderbolt question in an upgrade. */
static void test_engine_tb(const char *eng)
{
    const char *st = strstr(eng, "staticintupg_stage1(void){");
    const char *a = NULL;
    const char *b = NULL;
    const char *c = NULL;
    const char *d = NULL;
    const char *e = NULL;
    const char *late = NULL;
    const char *tc = NULL;
    const char *rep = NULL;
    const char *rret = NULL;
    const char *chk = strstr(eng, "staticintupg_op_check(void*ctx){");

    CHECK(strstr(eng, "f.Replaces=(X98_P_REPLACED&(haveCm?~0UL:~X98_P_TB))|")
              != NULL,
          "the Thunderbolt parts replaced only where the package holds rdcucm");
    CHECK(strstr(eng, "upgTb=(upgFound.Parts&X98_P_TB)!=0;") != NULL,
          "the upgrade marked as replacing them where xHCI98 has them");
    CHECK(st != NULL, "upg_stage1 found");
    if (st != NULL) {
        a = strstr(st, "n=inst_upg_mark_steps(envNow.Nt,steps,");
        b = strstr(st, "!inst_upgw_service_stop(UPG_MARK_SVC,upg_log)");
        c = strstr(st, "if(!upg_filter_sweep()){");
        d = strstr(st, "steps[n].Rule=upgCtlCm[i]?UPG_R_HOSTIF:UPG_R_DEVICE;");
        e = strstr(st, "n=inst_upg_tail_part(envNow.Nt,0,steps,UPG_TAIL_MAX);");
        late = strstr(st, "n=inst_upg_tail_part(envNow.Nt,1,steps,");
        rep = strstr(st, "if(!upg_settings_report()){");
        rret = rep != NULL ? strstr(rep, "return0;}") : NULL;
    }
    CHECK(a != NULL && b != NULL && c != NULL && d != NULL && e != NULL &&
          a < b && b < c && c < d && d < e,
          "stage 1: the mark service's start, its stop, the filter lists, "
          "the devices, then the starts of step 8");
    tc = st != NULL ? strstr(st, "inst_upgw_tree_close(envNow.Nt,envNow.Major,"
                                 "upg_log);") : NULL;
    CHECK(late != NULL && a != NULL && tc != NULL && late < a && tc < late,
          "step 9's registrations, after the Tree is asked to quit, before "
          "any device changes (record 0056, section 10)");
    /* The changed-settings list (record 0002, section 6.5): asked for in
     * stage 1 before step 4's first change, its failure ending the upgrade
     * there, and its answer the log's: the pure gate over the list's
     * completeness and the log's health, the log open and every line
     * written so far in. */
    CHECK(a != NULL && rep != NULL && rret != NULL && rep < a && rret < a &&
          strstr(eng, "returninst_upg_report_kept(shown,complete,"
                      "log_report_ok());") != NULL &&
          strstr(eng, "staticintlog_report_ok(void){if(logFile==NULL){"
                      "return0;}fflush(logFile);returnferror(logFile)==0;}")
              != NULL,
          "the changed-settings list asked before step 4's first change, its "
          "failure returning there, its answer the log's");
    CHECK(chk != NULL &&
          strstr(chk, "if(!upg_filter_sweep()||upgFilts!=0){") != NULL &&
          strstr(chk, "upg_log(\"upgrade:checkpassed\");") >
              strstr(chk, "if(!upg_filter_sweep()||upgFilts!=0){"),
          "the check: no filter list names xHCI98's, before it passes");
    CHECK(strstr(eng, "if(upgTb&&haveCm){/*") != NULL &&
          strstr(eng, "*asked=0;*def=1;return1;}returnhaveCm?include:0;}")
              != NULL,
          "the Thunderbolt question not asked in such an upgrade");
    CHECK(strstr(eng, "if(inst_eng_tb_forced()&&!include){") != NULL &&
          strstr(eng, "intinst_eng_tb_forced(void){returnhaveCm&&(upgTb||opts.TbNet);}")
              != NULL,
          "the window's choice cannot take the support out of such an upgrade");
    CHECK(st != NULL &&
          strstr(st, "filt[k].Rule=UPG_R_FILTERS;") != NULL &&
          strstr(st, "filt[k].New=NULL;") != NULL,
          "each filter list taken as it reads at its step");
}

static void test_wizard_tb(void)
{
    char *wiz = slurp_squeezed("../installer/rdcuwiz.c");

    CHECK(wiz != NULL, "rdcuwiz.c read");
    if (wiz == NULL) {
        return;
    }
    CHECK(strstr(wiz, "if(inst_eng_tb_forced()){/*") != NULL &&
          strstr(wiz, "tbChoice=1;}inst_eng_tb_choose(tbChoice);") != NULL,
          "the wizard's box ticked in such an upgrade");
    CHECK(strstr(wiz, "EnableWindow(GetDlgItem(dlg,IDC_C_TB),tbHave&&"
                      "!inst_eng_tb_forced());") != NULL,
          "and greyed");
    free(wiz);
}

/* ---- the changed-settings list (record 0002, section 6.5; Q1481) ---------- */

/* A key's copy as step 3 keeps it, its INFs' defaults, and the list's
 * entries: a value at its default is skipped, one the INF does not write is
 * listed, and the values worded as their data; then the same copy read
 * against no INF (every setting listed) and the lines, with one entry's
 * text still there after the copy the settings came from is gone, as the
 * upgrade's cleanup leaves them. */
/* The install section a driver key names, put in its copy as Windows
 * keeps it (InfSection, and InfSectionExt where ext is not NULL). */
static int set_section(char *copy, size_t cap, const char *section,
                       const char *ext)
{
    if (inst_upg_copy_add(copy, cap, "InfSection", 1,
                          (const unsigned char *)section,
                          strlen(section) + 1) != 1) {
        return 0;
    }
    return ext == NULL ||
           inst_upg_copy_add(copy, cap, "InfSectionExt", 1,
                             (const unsigned char *)ext, strlen(ext) + 1) == 1;
}

/* An entry's value whole, read back from the copy it was scanned from; ""
 * when it is not there. */
static const char *set_val(const char *copy, const UPG_SET *e)
{
    static char v[UPG_SET_TEXT];

    if (!inst_upg_settings_value(copy, e, v, sizeof(v))) {
        v[0] = '\0';
    }
    return v;
}

/* An entry's lines joined as the log holds them, one a line. 1 when every
 * line was made. */
static int set_lines(const char *copy, const UPG_SET *e, char *out,
                     size_t cap)
{
    static char line[UPG_SET_SCOPE + UPG_SET_NAME + INST_UPG_SET_CHUNK + 300];
    unsigned part;
    int r;

    out[0] = '\0';
    for (part = 0; (r = inst_upg_settings_line(e, set_val(copy, e), part,
                                               line, sizeof(line))) == 1;
         part++) {
        if (strlen(out) + strlen(line) + 2 > cap) {
            return 0;
        }
        strcat(out, line);
        strcat(out, "\n");
    }
    return r == 0;
}

/* The value characters of an entry's lines, joined: the text after
 * "name = " on the first and after "  (continued) " on the others, less
 * the project name after the last. */
static const char *set_joined(const char *lines)
{
    static char v[UPG_SET_TEXT];
    const char *p = lines;
    const char *e;
    const char *rd;
    size_t n;

    v[0] = '\0';
    while (*p != '\0') {
        e = strchr(p, '\n');
        if (e == NULL) {
            break;
        }
        if (strncmp(p, "  (continued) ", 14) == 0) {
            p += 14;
        } else {
            p = strstr(p, " = ");
            if (p == NULL || p > e) {
                v[0] = '\0';
                return v;
            }
            p += 3;
        }
        rd = strstr(p, " (RDC name: ");
        n = (size_t)((rd != NULL && rd < e ? rd : e) - p);
        strncat(v, p, n);
        p = e + 1;
    }
    return v;
}

/* Settings whose value or name is long, beside values that are not
 * settings and are long too: the scan skips what is not a setting whatever
 * its length, and a setting's value is listed whole, over continuation
 * lines, so the log keeps every byte (design record 0002, section 6.5). */
static void test_upgset_whole(void)
{
    static unsigned char bin[3000];
    static unsigned char text[1001];
    static char copy[JRN_DATA_CHARS];
    static char lines[UPG_SET_TEXT * 2];
    static char want[UPG_SET_TEXT];
    static char name[256];
    static char scope[300];
    static const unsigned char v9[] = { 9, 0, 0, 0 };
    static const unsigned char spaced[] = { 'a', 'b', ' ', 0 };
    static const unsigned char tail[] = { 'a', 'b', 0, 'c', 0 };
    static const unsigned char bare[] = { 'a', 'b' };
    static const unsigned char nine[] = { '9', 0 };
    static const unsigned char typed[] = { '3', ':', 'f', 'f', 0 };
    static const unsigned char ff[] = { 0xff };
    static const unsigned char expand[] = { 'a', 'b', 0 };
    static const unsigned char quoted[] = "a\" = \"b";
    static const unsigned char bText[] = "b";
    static char alike[512];
    UPG_SET set[8];
    UPG_SETSCAN scan;
    unsigned n = 0;
    unsigned i;
    size_t k;
    int bounded = 1;
    const char *p;

    for (i = 0; i < sizeof(bin); i++) {
        bin[i] = (unsigned char)(i * 13 + 5);
    }
    for (i = 0; i < 1000; i++) {
        text[i] = (unsigned char)('A' + i % 26);
    }
    text[1000] = 0;
    memset(name, 'n', 255);
    name[255] = '\0';

    /* A long name and a long value that are no settings, beside one. */
    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), name, 4, v9,
                            sizeof(v9)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "Other", 3, bin,
                            sizeof(bin)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciInterruptMode", 4, v9,
                            sizeof(v9)) == 1,
          "the fixture of long values that are no settings");
    scan.Scope = "machine-wide";
    scan.Copy = copy;
    scan.InfTexts = NULL;
    scan.InfCount = 0;
    scan.Notice = 0;
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1 &&
          strcmp(set[0].Name, "XhciInterruptMode") == 0 &&
          strcmp(set_val(copy, &set[0]), "9") == 0,
          "a 255-character name and a 3000-byte value that are no settings "
          "are passed over, and the setting beside them listed");

    /* A setting's long binary value, listed whole over lines. */
    memcpy(name, "Xhci", 4);
    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), name, 3, bin,
                            sizeof(bin)) == 1,
          "the fixture of a long binary setting with a long name");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1 &&
          strcmp(set[0].Name, name) == 0,
          "a setting's 255-character name kept whole");
    strcpy(want, "3:");
    for (i = 0; i < sizeof(bin); i++) {
        sprintf(want + 2 + 2 * i, "%02x", (unsigned)bin[i]);
    }
    CHECK(strcmp(set_val(copy, &set[0]), want) == 0,
          "a 3000-byte value whole: its type and every byte");
    CHECK(set_lines(copy, &set[0], lines, sizeof(lines)) == 1,
          "a long value's lines are made");
    for (p = lines; *p != '\0'; p += k + 1) {
        k = strcspn(p, "\n");
        if (k > UPG_SET_SCOPE + UPG_SET_NAME + INST_UPG_SET_CHUNK + 40) {
            bounded = 0;
        }
    }
    CHECK(bounded, "each line is bounded");
    CHECK(strcmp(set_joined(lines), want) == 0,
          "the lines' value characters joined are the value whole");
    memset(copy, 0, sizeof(copy));
    CHECK(strcmp(set_joined(lines), want) == 0,
          "after the cleanup the log's lines still give every byte");

    /* Strings: a long one as its text, and four that the text alone would
     * not give back, as their bytes. */
    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciLongText", 1, text,
                            sizeof(text)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciSpaced", 1, spaced,
                            sizeof(spaced)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciTail", 1, tail,
                            sizeof(tail)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciBare", 1, bare,
                            sizeof(bare)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciBareExp", 2, bare,
                            sizeof(bare)) == 1,
          "the fixture of strings");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 5,
          "five string settings");
    want[0] = '"';
    memcpy(want + 1, text, 1000);
    want[1001] = '"';
    want[1002] = '\0';
    CHECK(n == 5 && strcmp(set_val(copy, &set[0]), want) == 0,
          "a 1000-character string as its text whole, between quotes");
    CHECK(n == 5 && set_lines(copy, &set[0], lines, sizeof(lines)) == 1 &&
          strcmp(set_joined(lines), want) == 0,
          "its lines give the text whole");
    CHECK(n == 5 && strcmp(set_val(copy, &set[1]), "1:61622000") == 0,
          "a string with a space at its end as its bytes");
    CHECK(n == 5 && strcmp(set_val(copy, &set[2]), "1:6162006300") == 0,
          "a string with data after its NUL as its bytes");
    CHECK(n == 5 && strcmp(set_val(copy, &set[3]), "1:6162") == 0,
          "a string without its NUL as its bytes");
    CHECK(n == 5 && strcmp(set_val(copy, &set[4]), "2:6162") == 0,
          "an expandable string without its NUL as its bytes");

    /* Values whose text would read alike are written apart: a DWORD and a
     * string of its digits, a string that reads as typed bytes and those
     * bytes, an expandable string and a string of its text. */
    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciNine", 4, v9,
                            sizeof(v9)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciNineText", 1, nine,
                            sizeof(nine)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciTyped", 1, typed,
                            sizeof(typed)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciByte", 3, ff,
                            sizeof(ff)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciExp", 2, expand,
                            sizeof(expand)) == 1,
          "the fixture of values that would read alike");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 5,
          "five such settings");
    CHECK(n == 5 && strcmp(set_val(copy, &set[0]), "9") == 0,
          "a DWORD as its digits alone");
    CHECK(n == 5 && strcmp(set_val(copy, &set[1]), "\"9\"") == 0,
          "a string of digits between quotes, apart from the DWORD");
    CHECK(n == 5 && strcmp(set_val(copy, &set[2]), "\"3:ff\"") == 0,
          "a string that reads as typed bytes between quotes");
    CHECK(n == 5 && strcmp(set_val(copy, &set[3]), "3:ff") == 0,
          "those bytes as their type and bytes, apart from the string");
    CHECK(n == 5 && strcmp(set_val(copy, &set[4]), "2:616200") == 0,
          "an expandable string as its type and bytes, apart from a string");

    /* A name or a string that would read as part of the line around it: a
     * string with a quote in it as its bytes, a name of other characters
     * as '#' and its bytes, so the two lines differ. */
    alike[0] = '\0';
    scan.Copy = alike;
    CHECK(inst_upg_copy_add(alike, sizeof(alike), "XhciFoo", 1, quoted,
                            sizeof(quoted)) == 1 &&
          inst_upg_copy_add(alike, sizeof(alike), "XhciFoo = \"a\"", 1, bText,
                            sizeof(bText)) == 1,
          "the fixture of a name and a string that read as the line");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 2,
          "both listed");
    CHECK(n == 2 && set_lines(alike, &set[0], lines, sizeof(lines)) == 1 &&
          strcmp(lines, "machine-wide: XhciFoo = 1:6122203d20226200\n") == 0,
          "a string with a quote in it as its bytes");
    CHECK(n == 2 && set_lines(alike, &set[1], lines, sizeof(lines)) == 1 &&
          strcmp(lines, "machine-wide: #58686369466f6f203d20226122 = "
                        "\"b\"\n") == 0,
          "a name of other characters as '#' and its bytes");
    scan.Copy = copy;

    /* A scope too long for an entry, and a copy that no longer holds the
     * entry, are refused, not cut. */
    memset(scope, 's', 299);
    scope[299] = '\0';
    scan.Scope = scope;
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 0,
          "a scope that does not fit answers 0");
    scan.Scope = "machine-wide";
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 5,
          "the scan once more");
    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciOther", 4, v9,
                            sizeof(v9)) == 1,
          "a copy of another value");
    CHECK(inst_upg_settings_value(copy, &set[0], want, sizeof(want)) == 0,
          "an entry the copy no longer holds is not read back");

    /* At its default only where the INF writes the same type and the same
     * data whole: a string with more after its first NUL, a string where
     * the INF writes a DWORD, and a DWORD where it writes a string are
     * listed; the same string and the same DWORD are not. */
    {
        static const char inf[] =
            "[Xhci.Dev.NTx86]\r\n"
            "AddReg=Xhci.AddReg\r\n"
            "[Xhci.AddReg]\r\n"
            "HKR,,XhciInterruptMode,0x00010003,0\r\n"
            "HKR,,XhciCmTunnelBridge,0x00000002,\"auto\"\r\n"
            "HKR,,XhciCmName,,\"auto\"\r\n";
        static const unsigned char hidden[] = { 'a', 'u', 't', 'o', 0,
                                                'h', 'i', 'd', 0, 0 };
        static const unsigned char same[] = { 'a', 'u', 't', 'o', 0 };
        static const unsigned char zeroText[] = { '0', 0 };
        static const unsigned char zero[] = { 0, 0, 0, 0 };
        const char *infs[1];

        infs[0] = inf;
        copy[0] = '\0';
        CHECK(set_section(copy, sizeof(copy), "Xhci.Dev", ".NTx86") &&
              inst_upg_copy_add(copy, sizeof(copy), "XhciCmTunnelBridge", 1,
                                hidden, sizeof(hidden)) == 1 &&
              inst_upg_copy_add(copy, sizeof(copy), "XhciInterruptMode", 1,
                                zeroText, sizeof(zeroText)) == 1 &&
              inst_upg_copy_add(copy, sizeof(copy), "XhciCmName", 4, zero,
                                sizeof(zero)) == 1,
              "the fixture of values at another type or with more data");
        scan.InfTexts = infs;
        scan.InfCount = 1;
        CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 3,
              "a string with data after its NUL, a string over a DWORD "
              "default and a DWORD over a string default are each listed");
        copy[0] = '\0';
        CHECK(set_section(copy, sizeof(copy), "Xhci.Dev", ".NTx86") &&
              inst_upg_copy_add(copy, sizeof(copy), "XhciCmTunnelBridge", 1,
                                same, sizeof(same)) == 1 &&
              inst_upg_copy_add(copy, sizeof(copy), "XhciInterruptMode", 4,
                                zero, sizeof(zero)) == 1 &&
              inst_upg_copy_add(copy, sizeof(copy), "XhciCmName", 1, same,
                                sizeof(same)) == 1,
              "the fixture of values at their defaults");
        CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 0,
              "the same type and the same data whole are at their default");
    }
}

/* A default is the INF's only where the key's install section names the
 * AddReg section that writes it, by an HKR line with no subkey; one line,
 * or lines that agree. Anything else is listed. */
static void test_upgset_sections(void)
{
    static const char inf[] =
        "[Cm.Dev.NTx86]\r\n"
        "AddReg=Cm.Values, Cm.ValuesNt5 ; the Windows 2000 and XP values\r\n"
        "[Cm.Dev6.NTx86]\r\n"
        "AddReg=Cm.Values\r\n"
        "[Cm.Dev.Other]\r\n"
        "AddReg=Cm.Values,Cm.Other\r\n"
        "[Cm.Values]\r\n"
        "HKR,,XhciCmMode,0x00010003,1 ; the default\r\n"
        "HKR,Parameters,XhciCmSub,0x00010003,1\r\n"
        "HKR,,XhciCmTwice,0x00010003,1\r\n"
        "[Cm.ValuesNt5]\r\n"
        "HKR,,XhciCmBridgeReq,0x00010003,1\r\n"
        "[Cm.Other]\r\n"
        "HKR,,XhciCmTwice,0x00010003,2\r\n"
        "[Cm.Dev.Long]\r\n"
        "AddReg=Cm.Values,\\\r\n"
        "  Cm.Other\r\n"
        "[Cm.Dev.Quoted]\r\n"
        "AddReg=Cm.Quoted\r\n"
        "[Cm.Quoted]\r\n"
        "HKR,,XhciCmText,,\"an \"\"example\"\"\"\r\n";
    static const unsigned char doubled[] = "an \"\"example\"\"";
    static const unsigned char v1[] = { 1, 0, 0, 0 };
    static char copy[2048];
    const char *infs[1];
    UPG_SET set[8];
    UPG_SETSCAN scan;
    unsigned n = 0;

    infs[0] = inf;
    scan.Scope = "the device";
    scan.Copy = copy;
    scan.InfTexts = infs;
    scan.InfCount = 1;
    scan.Notice = 0;

    copy[0] = '\0';
    CHECK(set_section(copy, sizeof(copy), "Cm.Dev", ".NTx86") &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmMode", 4, v1,
                            sizeof(v1)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmBridgeReq", 4, v1,
                            sizeof(v1)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmSub", 4, v1,
                            sizeof(v1)) == 1,
          "the fixture of the 2000 and XP section");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1 &&
          strcmp(set[0].Name, "XhciCmSub") == 0,
          "the install section's AddReg sections give the defaults, a comment "
          "and spaces apart; a subkey's value is no default of the key");

    copy[0] = '\0';
    CHECK(set_section(copy, sizeof(copy), "Cm.Dev6", ".NTx86") &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmMode", 4, v1,
                            sizeof(v1)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmBridgeReq", 4, v1,
                            sizeof(v1)) == 1,
          "the fixture of the Vista and 7 section");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1 &&
          strcmp(set[0].Name, "XhciCmBridgeReq") == 0,
          "a value of a section the install section does not name is listed");

    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciCmMode", 4, v1,
                            sizeof(v1)) == 1,
          "the fixture of a key that names no install section");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1,
          "with no install section no default is known: listed");

    copy[0] = '\0';
    CHECK(set_section(copy, sizeof(copy), "Cm.Dev.Other", NULL) &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmTwice", 4, v1,
                            sizeof(v1)) == 1 &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmMode", 4, v1,
                            sizeof(v1)) == 1,
          "the fixture of sections that disagree");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1 &&
          strcmp(set[0].Name, "XhciCmTwice") == 0,
          "AddReg sections that write a value differently give no default");

    copy[0] = '\0';
    CHECK(set_section(copy, sizeof(copy), "Cm.Dev.Missing", NULL) &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmMode", 4, v1,
                            sizeof(v1)) == 1,
          "the fixture of an install section the INF does not hold");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1,
          "an install section the INF does not hold gives no default");

    copy[0] = '\0';
    CHECK(set_section(copy, sizeof(copy), "Cm.Dev.Long", NULL) &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmTwice", 4, v1,
                            sizeof(v1)) == 1,
          "the fixture of an AddReg line that goes on in the next line");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1,
          "an install section with a continued line gives no default");

    copy[0] = '\0';
    CHECK(set_section(copy, sizeof(copy), "Cm.Dev.Quoted", NULL) &&
          inst_upg_copy_add(copy, sizeof(copy), "XhciCmText", 1, doubled,
                            sizeof(doubled)) == 1,
          "the fixture of a string with the INF's doubled quotes");
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 1,
          "a default with quotes in it is not compared: listed");
}

static void test_upgset_scan(void)
{
    static const char inf[] =
        "[Xhci.Dev]\r\n"
        "AddReg=Xhci.AddReg\r\n"
        "[Xhci.AddReg]\r\n"
        "HKR,,XhciInterruptMode,0x00010003,0\r\n"
        "HKR,,XhciLogVerbosity,0x00010003,2\r\n"
        "HKR,,XhciCmTunnelBridge,0x00000002,\"auto\"\r\n"
        "HKR,,XhciIntelPortSwitchReady,0x00010003,0\r\n";
    static const char desc[] = "xHCI98 USB 3.x eXtensible Host Controller";
    static const unsigned char v4[] = { 4, 0, 0, 0 };
    static const unsigned char v2[] = { 2, 0, 0, 0 };
    static const unsigned char v1[] = { 1, 0, 0, 0 };
    static const unsigned char v7[] = { 7, 0, 0, 0 };
    static const unsigned char autoText[] = { 'a', 'u', 't', 'o', 0 };
    static const unsigned char multi[] = { 'A', 0, 'B', 0, 0, 0 };
    static const unsigned char classes[] = { 'C', 0, 0, 0 };
    static const char dev[] = "the device xHCI98 USB 3.x eXtensible Host "
                               "Controller (PCI\\VEN_8086&DEV_1E31)";
    static char big[4096];
    char copy[2048];
    char line[640];
    char report[2048];
    const char *infTexts[1];
    const char *scope;
    UPG_SET set[8];
    UPG_SETSCAN scan;
    unsigned i;
    unsigned n = 0;
    int notice = 0;

    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "DriverDesc", 1,
                            (const unsigned char *)desc, sizeof(desc)) == 1 &&
          set_section(copy, sizeof(copy), "Xhci.Dev", NULL),
          "the fixture's DriverDesc and install section");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciInterruptMode", 4, v4,
                            sizeof(v4)) == 1,
          "the fixture's changed DWORD");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciLogVerbosity", 4, v2,
                            sizeof(v2)) == 1,
          "the fixture's DWORD at its default");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciCmTunnelBridge", 1,
                            autoText, sizeof(autoText)) == 1,
          "the fixture's string at its default");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciIntelPortSwitchReady", 4,
                            v1, sizeof(v1)) == 1,
          "the fixture's DWORD the Tree writes");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciTreeOnly", 4, v7,
                            sizeof(v7)) == 1,
          "the fixture's value no INF writes");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "XhciMulti", 7, multi,
                            sizeof(multi)) == 1,
          "the fixture's other data");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "SilentClasses", 7, classes,
                            sizeof(classes)) == 1,
          "the fixture's value that is not a setting");
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "TrayFasterNotice", 4, v1,
                            sizeof(v1)) == 1,
          "the fixture's Tree notice");

    /* args: devHas, devVal, mwHas, mwVal, setupDone. xHCI98 reads
     * Services/USB first and a value of any type there stands (xhci98
     * src/hcd_ctl.c hcdReadDwordFrom; src/xhci_regsrc.c XhciRegPick). */
    CHECK(inst_upg_psw_ready(1, 1UL, 0, 0UL, 1) == 1 &&
          inst_upg_psw_ready(0, 0UL, 1, 1UL, 1) == 1 &&
          inst_upg_psw_ready(1, 0UL, 1, 1UL, 1) == 1 &&
          inst_upg_psw_ready(1, 1UL, 1, 0UL, 1) == 0 &&
          inst_upg_psw_ready(1, 1UL, 1, 2UL, 1) == 0 &&
          inst_upg_psw_ready(1, 1UL, -1, 0UL, 1) == 0 &&
          inst_upg_psw_ready(-1, 0UL, 1, 1UL, 1) == 1 &&
          inst_upg_psw_ready(-1, 0UL, 0, 0UL, 1) == 0 &&
          inst_upg_psw_ready(1, 1UL, 0, 0UL, 0) == 0 &&
          inst_upg_psw_ready(0, 0UL, 0, 0UL, 1) == 0 &&
          inst_upg_psw_ready(1, 2UL, 0, 0UL, 1) == 0,
          "xHCI98's port switchover on and Windows Setup done marks the controller ready; the machine-wide value (any type) wins over the driver key");
    CHECK(inst_upg_options_minint("MININT") == 1 &&
          inst_upg_options_minint(" /minint ") == 1 &&
          inst_upg_options_minint("NOEXECUTE=OPTIN\t/MiniNT") == 1 &&
          inst_upg_options_minint("NOEXECUTE=OPTIN") == 0 &&
          inst_upg_options_minint("MININT2") == 0 &&
          inst_upg_options_minint("") == 0 &&
          inst_upg_options_minint(NULL) == 0,
          "the boot options' MININT word, read as the driver reads it");
    CHECK(inst_upg_image_complete("IMAGE_STATE_COMPLETE") == 1 &&
          inst_upg_image_complete("image_state_complete") == 1 &&
          inst_upg_image_complete("IMAGE_STATE_UNDEPLOYABLE") == 0 &&
          inst_upg_image_complete("") == 0 &&
          inst_upg_image_complete(NULL) == 0,
          "ImageState complete");
    CHECK(inst_upg_setting_name("XhciInterruptMode", 0) == 1 &&
          inst_upg_setting_name("xhciinterruptmode", 0) == 1 &&
          inst_upg_setting_name("Xhci", 0) == 0 &&
          inst_upg_setting_name("XhciX", 0) == 1 &&
          inst_upg_setting_name("SilentClasses", 0) == 0 &&
          inst_upg_setting_name("TrayFasterNotice", 0) == 0 &&
          inst_upg_setting_name("TrayFasterNotice", 1) == 1,
          "a setting's name");

    infTexts[0] = inf;
    scan.Scope = dev;
    scan.Copy = copy;
    scan.InfTexts = infTexts;
    scan.InfCount = 1;
    scan.Notice = 0;
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 4,
          "three changed settings and one no INF writes");
    CHECK(n == 4 && strcmp(set[0].Scope, dev) == 0 &&
          strcmp(set[0].Name, "XhciInterruptMode") == 0 &&
          strcmp(set_val(copy, &set[0]), "4") == 0,
          "a DWORD differs from its INF's default: its value in decimal");
    CHECK(n == 4 && strcmp(set[1].Name, "XhciIntelPortSwitchReady") == 0 &&
          strcmp(set_val(copy, &set[1]), "1") == 0,
          "the Tree's DWORD differs from the INF's default");
    CHECK(n == 4 && strcmp(set[2].Name, "XhciTreeOnly") == 0 &&
          strcmp(set_val(copy, &set[2]), "7") == 0,
          "a value no INF writes is listed");
    CHECK(n == 4 && strcmp(set[3].Name, "XhciMulti") == 0 &&
          strcmp(set_val(copy, &set[3]), "7:410042000000") == 0,
          "other data as its type and bytes");
    CHECK(n == 4 && strstr(copy, "XhciLogVerbosity") != NULL &&
          strstr(copy, "XhciCmTunnelBridge") != NULL,
          "a value at its default is skipped, not missing from the copy");

    CHECK(set_lines(copy, &set[0], report, sizeof(report)) == 1 &&
          strcmp(report, "the device xHCI98 USB 3.x eXtensible Host Controller "
                         "(PCI\\VEN_8086&DEV_1E31): XhciInterruptMode = 4 "
                         "(RDC name: RdcUsbInterruptMode)\n") == 0,
          "the entry's line");
    CHECK(inst_upg_settings_line(&set[0], "4", 0, line, 20) == -1,
          "a line that does not fit answers -1");
    CHECK(inst_upg_settings_line(&set[0], "4", 1, line, sizeof(line)) == 0,
          "a short value has one line");

    /* No INF read: every setting the copy holds, its default not known. */
    scan.InfTexts = NULL;
    scan.InfCount = 0;
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 6,
          "with no INF, every setting of the copy");
    scan.Notice = 1;
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1 && n == 7,
          "and the Tree's notice when its key is the one read");
    CHECK(n == 7 && strcmp(set[6].Name, "TrayFasterNotice") == 0 &&
          strcmp(set_val(copy, &set[6]), "1") == 0,
          "the notice at the end, its value in decimal");
    scan.InfCount = 1;
    scan.Notice = 0;
    CHECK(inst_upg_settings_scan(&scan, set, 2, &n) == 0,
          "a list too small for the entries answers 0");

    /* The report as the log holds it, after the cleanup deleted the values:
     * the changed value's text is still there (design record 0002, section
     * 6.5: the record the user needs to set the value again). */
    scan.InfTexts = infTexts;
    big[0] = '\0';
    CHECK(inst_upg_settings_scan(&scan, set, 8, &n) == 1, "the scan again");
    for (i = 0; i < n; i++) {
        CHECK(set_lines(copy, &set[i], report, sizeof(report)) == 1,
              "an entry's lines are made");
        strcat(big, report);
    }
    memset(copy, 0, sizeof(copy));
    CHECK(strstr(big, "XhciInterruptMode = 4 (") != NULL &&
          strstr(big, "RdcUsbInterruptMode") != NULL,
          "after the cleanup, the log's text keeps the value and its name");

    test_upgset_whole();
    test_upgset_sections();

    /* The report's gate (design record 0002, section 6.5): the list is kept
     * in the log alone once the journal's copies of the values are dropped,
     * so a list not made whole, or entries the log did not take, must stop
     * the upgrade before step 4. */
    CHECK(inst_upg_report_kept(0, 1, 0) == 1,
          "nothing listed and every key read: go on however the log stands");
    CHECK(inst_upg_report_kept(3, 1, 1) == 1,
          "entries listed whole and the log took them: go on");
    CHECK(inst_upg_report_kept(3, 1, 0) == 0,
          "entries listed and the log did not take them: stop");
    CHECK(inst_upg_report_kept(0, 0, 1) == 0,
          "a key not read whole, nothing listed: stop");
    CHECK(inst_upg_report_kept(3, 0, 1) == 0,
          "entries listed but not every one whole: stop");

    /* The scope of each key of step 3 (Q1481's wordings). */
    CHECK(inst_upg_setting_scope("SYSTEM\\CurrentControlSet\\Services\\USB",
                                 &scope, &notice) == 1 &&
          strcmp(scope, "machine-wide") == 0 && notice == 0,
          "the machine-wide key");
    CHECK(inst_upg_setting_scope("Software\\xhci98", &scope,
                                 &notice) == 1 &&
          strcmp(scope, "the Tree's notice") == 0 && notice == 1,
          "Software\\xhci98 is the Tree's notice alone");
    CHECK(inst_upg_setting_scope(
              "SYSTEM\\CurrentControlSet\\Services\\xhcimark\\Parameters",
              &scope, &notice) == 1 &&
          strcmp(scope, "the mark service") == 0,
          "the mark service's key");
    CHECK(inst_upg_setting_scope(
              "SYSTEM\\CurrentControlSet\\Services\\xhcipfw\\Parameters",
              &scope, &notice) == 1 &&
          strcmp(scope, "the filter") == 0,
          "the filter's service key");
    CHECK(inst_upg_setting_scope(
              "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW",
              &scope, &notice) == 1 &&
          strcmp(scope, "the filter") == 0,
          "the filter's static VxD key");
    CHECK(inst_upg_setting_scope(
              "SYSTEM\\CurrentControlSet\\Services\\xhci98\\Parameters",
              &scope, &notice) == 0,
          "a key kept for the rollback alone is not listed");

    /* A value's text out of a copy (a device's name). */
    copy[0] = '\0';
    CHECK(inst_upg_copy_add(copy, sizeof(copy), "DriverDesc", 1,
                            (const unsigned char *)desc, sizeof(desc)) == 1 &&
          inst_upg_copy_value(copy, "DriverDesc", line, sizeof(line)) == 1 &&
          strcmp(line, desc) == 0,
          "a string value as its text");
    CHECK(inst_upg_copy_value(copy, "XhciInterruptMode", line,
                              sizeof(line)) == 0,
          "a name that is not there answers 0");
}

/* The same bounded wait and predicates the finish uses. */
typedef struct READY_FIX {
    int Poll;
    int ControllerAt;
    int RootAt;
    int RootStartAt;
    int BelowAt;
    int Wrong;
    int Logs;
    char Line[600];
} READY_FIX;

static void ready_sample(void *ctx, UPG_READY_STATE *s)
{
    READY_FIX *f = (READY_FIX *)ctx;

    strcpy(s->Binding, f->Wrong ? "xhci98" : "rdcuxhci");
    s->BindingRead = 1;
    s->Controller = f->Poll >= f->ControllerAt;
    s->Status = s->Controller ? 0x19886ACEUL : 0x088006A4UL;
    s->Problem = s->Controller ? 0 : 2;
    s->Root = f->Poll >= f->RootAt;
    s->RootStarted = f->Poll >= f->RootStartAt;
    s->Below = f->Poll >= f->BelowAt;
}

static void ready_pause(void *ctx)
{
    ((READY_FIX *)ctx)->Poll++;
}

static void ready_log(void *ctx, const char *line)
{
    READY_FIX *f = (READY_FIX *)ctx;

    f->Logs++;
    strcpy(f->Line, line);
}

static char fileLine[600];
static void file_log(const char *line)
{
    strcpy(fileLine, line);
}

static void test_readiness(void)
{
    READY_FIX f;
    UPG_READY_IO io;

    memset(&f, 0, sizeof(f));
    io.Ctx = &f;
    io.Expected = "rdcuxhci";
    io.Sample = ready_sample;
    io.Pause = ready_pause;
    io.Log = ready_log;
    f.ControllerAt = 3;
    f.RootAt = 5;
    f.RootStartAt = 7;
    f.BelowAt = 9;
    CHECK(inst_upg_ready(&io, 60) && f.Poll == 9 && f.Logs == 0,
          "binding already ours; controller, root, root start, descendants later");
    f.Poll = 0;
    f.ControllerAt = 61;
    CHECK(!inst_upg_ready(&io, 60) && f.Poll == 60 && f.Logs == 1,
          "a controller never started fails at the shared bound");
    CHECK(strstr(f.Line, "binding=rdcuxhci expected=rdcuxhci match=1") &&
          strstr(f.Line, "controller=0 status=088006A4 problem=2") &&
          strstr(f.Line, "root hub=1 started=1 descendants=1"),
          "the final line identifies every component, including status and problem");
    f.Poll = 0;
    f.ControllerAt = 0;
    f.Wrong = 1;
    CHECK(!inst_upg_ready(&io, 60) && f.Poll == 60 && f.Logs == 2 &&
          strstr(f.Line, "binding=xhci98 expected=rdcuxhci match=0"),
          "wrong binding waits to the bound and names both bindings");
    f.Poll = 0;
    f.Wrong = 0;
    f.RootStartAt = 60;
    CHECK(inst_upg_ready(&io, 60) && f.Poll == 60,
          "readiness exactly at the bound succeeds");
    fileLine[0] = '\0';
    CHECK(inst_upg_file_same("C:\\WINDOWS\\SYSTEM32\\xhci98.sys", 1,
                              "abc", "abc", file_log) && !fileLine[0],
          "the installed destination still has the saved bytes");
    CHECK(!inst_upg_file_same("C:\\WINDOWS\\SYSTEM32\\xhci98.sys", 0,
                               "", "abc", file_log) &&
          strstr(fileLine, "material missing: C:\\WINDOWS\\SYSTEM32\\xhci98.sys"),
          "a missing destination stops the no-copy put-back and names the file");
    CHECK(!inst_upg_file_same("C:\\WINDOWS\\SYSTEM32\\xhci98.sys", 1,
                               "def", "abc", file_log) &&
          strstr(fileLine, "material changed: C:\\WINDOWS\\SYSTEM32\\xhci98.sys"),
          "a changed destination stops the no-copy put-back and names the file");
    CHECK(!inst_upg_file_same("old.sys", 1, "abc", NULL, file_log) &&
          strstr(fileLine, "material not kept: old.sys"),
          "an older journal cannot authorize a no-copy reinstall");
}

static int undo_wiring(const char *body)
{
    const char *undo = strstr(body, "if(!inst_upg_theirs(data)&&"
                                    "!inst_eq(data,UPG_UAS_THEIRS))");

    return undo != NULL &&
           before(undo, "if(!upg_material_files(id,inf,0)){return0;}",
                         "helperNoCopy=1;") &&
           before(undo, "intsaved=helperNoCopy;helperNoCopy=1;",
                         "v=helper_job(INST_DI_INSTALL,d,path,1,&r);") &&
           strstr(undo, "helperNoCopy=saved;") != NULL;
}

static void test_finish_wiring(const char *eng)
{
    char *a = body_of(eng, "staticintupg_dev_apply(");
    char *r = body_of(eng, "staticvoidupg_ready_sample(");
    char *f = body_of(eng, "intinst_upg_ops(");
    char *m = body_of(eng, "staticintupg_material_files(");
    char *w = body_of(eng, "staticintupg_material_file(");
    char *l = body_of(eng, "staticvoidupg_fin_line(void*ctx,constchar*text){");
    char *p;

    CHECK(a != NULL && undo_wiring(a), "undo validates bytes before its no-copy job");
    if (a != NULL && (p = strstr(a, "helperNoCopy=1;")) != NULL) {
        p[strlen("helperNoCopy=")] = '0';
        CHECK(!undo_wiring(a), "an altered copy that copies at undo is caught");
    }
    CHECK(r != NULL && strstr(r, "s->Controller=upg_status(") &&
          strstr(r, "s->BindingRead=upg_binding(") &&
          strstr(r, "s->Root=c->Cm||upg_root_state(c->Id,1,0);") &&
          strstr(r, "s->RootStarted=c->Cm||upg_root_below(c->Id,1);") &&
          strstr(r, "inst_upg_below_met(c->Below,upgText2,&miss)"),
          "all readiness components are sampled inside the shared wait");
    CHECK(f != NULL && strstr(f, "front.Line=upg_fin_line;front.Log=upg_fin_line;"),
          "the finish connects both line and helper log output");
    CHECK(m != NULL && strstr(m, "inst_upg_copy_text(copy,\"InfSection\"") &&
          strstr(m, "inst_upgw_material_ex(inf,sec,ext,envNow.Nt,upg_log,upg_material_file,&keep)"),
          "undo uses the saved section and the existing destination reader");
    CHECK(w != NULL && strstr(w, "stor_hash(path,hex)") &&
          strstr(w, "inst_jrn_keep(&upgJ,line)") &&
          strstr(w, "inst_upg_file_same(path,ok,hex,saved,upg_log)"),
          "stage 1 keeps hashes and undo compares them before applying");
    CHECK(l != NULL && strstr(l, "while(*text!=") &&
          strstr(l, "upgFinLog(line);") && strstr(l, "text++"),
          "every helper line is forwarded, including multiline jobs");
    free(a);
    free(r);
    free(f);
    free(m);
    free(w);
    free(l);
}

static void test_dev_room(void)
{
    static const int capacity[] = { 2, 2, 4, 4, 8, 8, 8, 8, 9 };
    void *list = NULL;
    void *full;
    int cap = 0;
    int i;
    int r;

    for (i = 0; i < 9; i++) {
        r = inst_dev_room(&list, &cap, i, 2, 9, sizeof(int));
        CHECK(r == 1 && list != NULL && cap == capacity[i],
              "device list starts at the first capacity and doubles up to max");
        if (r != 1 || list == NULL || cap <= i) {
            free(list);
            return;
        }
        ((int *)list)[i] = i + 1;
    }
    full = list;
    r = inst_dev_room(&list, &cap, 9, 2, 9, sizeof(int));
    CHECK(r == 0 && list == full && cap == 9,
          "a full device list keeps its allocation and capacity");
    if (list != NULL && cap == 9) {
        for (i = 0; i < 9; i++) {
            CHECK(((int *)list)[i] == i + 1, "growth keeps earlier entries");
        }
    }
    free(list);

    list = NULL;
    cap = 0;
    r = inst_dev_room(&list, &cap, 0, 2, 9, (size_t)-1);
    CHECK(r == -1 && list == NULL && cap == 0,
          "an allocation too large to represent leaves the list unchanged");
    free(list);

    /* A list already made that cannot grow: kept as it was. */
    list = malloc(2);
    cap = 2;
    full = list;
    r = inst_dev_room(&list, &cap, 2, 2, 9, (size_t)-1 / 3);
    CHECK(list != NULL && r == -1 && list == full && cap == 2,
          "a made list that cannot grow keeps its allocation and capacity");
    free(list);

    list = NULL;
    cap = 0;
    CHECK(inst_dev_room(&list, &cap, 0, 0, 9, sizeof(int)) == -1 &&
          list == NULL && cap == 0,
          "a first capacity that is not positive is refused");
}

static void test_engine(void)
{
    char *eng = slurp_squeezed("../installer/rdcu_inst_eng.c");
    const char *decide;
    const char *end;
    const char *probe;

    CHECK(eng != NULL, "rdcu_inst_eng.c read");
    if (eng == NULL) {
        return;
    }
    {
        char *walk = body_of(eng, "staticvoidwalk_cm(DWORDdn,intdepth){");
        char *registry = body_of(eng, "staticvoidregistry_controllers_9x(void){");
        char *nt = body_of(eng, "staticintscan_nt(void){");
        char *append = body_of(eng, "staticDEVREC*dev_append(void){");
        char *nine = body_of(eng, "staticintscan_9x(void){");
        const char *slot = strstr(eng, "&devs[devCount]");

        CHECK(walk != NULL && strstr(walk, "d=dev_append();") != NULL,
              "walk_cm reserves a device entry");
        CHECK(registry != NULL && strstr(registry, "d=dev_append();") != NULL,
              "registry_controllers_9x reserves a device entry");
        CHECK(nt != NULL && strstr(nt, "d=dev_append();") != NULL &&
              strstr(nt, "devNoRoom=0;") != NULL &&
              strstr(nt, "if(devTruncated&&devNoRoom&&devCap==0){") != NULL,
              "scan_nt reserves a device entry and says a first list that did not fit");
        CHECK(nine != NULL && strstr(nine, "devNoRoom=0;") != NULL &&
              strstr(nine, "if(devTruncated&&devNoRoom){") != NULL,
              "scan_9x says a list that did not fit in memory apart from a full one");
        CHECK(append != NULL && strstr(append, "&devs[devCount]") != NULL &&
              slot != NULL && strstr(slot + 1, "&devs[devCount]") == NULL,
              "only dev_append addresses the new entry");
        free(append);
        free(nine);
        free(nt);
        free(registry);
        free(walk);
    }
    test_finish_wiring(eng);
    test_engine_drv_key(eng);
    /* The journal's I/O given to the engine before every take-up, the
     * finishing program's included: a UAS drive's removal makes the boot
     * marker through it (design record 0056, section 11). */
    {
        char *fin = slurp_squeezed("../installer/rdcufin.c");

        CHECK(fin != NULL &&
              strstr(fin, "inst_upg_io(&w.Io);t=inst_jrn_take_up(&j,&w.Io,")
                  != NULL,
              "the finishing program gives the engine its journal I/O first");
        CHECK(strstr(eng, "inst_upg_io(&upgW.Io);t=inst_jrn_take_up(&upgJ,"
                          "&upgW.Io,") != NULL &&
              strstr(eng, "upgW.Io.Marker") == NULL,
              "Setup gives it too; the removal uses only what it was given");
        free(fin);
    }
    decide = strstr(eng, "staticintupg_decide(");
    end = decide == NULL ? NULL : strstr(decide, "staticconstchar*upg_plan_text(");
    CHECK(end != NULL, "the upgrade decision found in the engine");
    /* This source check sees direct names, including comments. It cannot
     * exercise a USB-boot system or detect a probe hidden in a helper. */
    if (end != NULL) {
        probe = strstr(decide, "inst_boot_path_has(");
        CHECK(probe == NULL || probe >= end, "NT upgrade skips the boot-path probe");
        probe = strstr(decide, "inst_bdk_has_9x(");
        CHECK(probe == NULL || probe >= end, "98 SE and ME upgrade skips the boot-path probe");
    }
    CHECK(before(eng, "staticvoidprint_plan(void){",
                 "intinf=plan_row_inf(d);if(inf<0){continue;}") &&
          strstr(eng, "inst_plan_row(row,sizeof(row),instInfFile[inf],") != NULL,
          "the printed plan admits the same unclassified upgrade row as Welcome");
    test_engine_box_line(eng);
    test_engine_removals(eng);
    test_engine_tb(eng);
    {
        const char *scan = strstr(eng, "upg_walk_nt(upg_uas_keep,&uas)");
        const char *move = strstr(eng, "inst_upg_stage1(&upgJ,uas.Step,uas.Count,");
        const char *ctrl = strstr(eng, "steps[n].Rule=upgCtlCm[i]?UPG_R_HOSTIF:UPG_R_DEVICE;");
        CHECK(scan != NULL && move != NULL && ctrl != NULL && scan < move && move < ctrl,
              "stage 1 reads all UAS parents and moves them before controllers");
        CHECK(strstr(eng, "walk_enum_9x(upg_uas_keep,&uas)") != NULL &&
              strstr(eng, "if(absent){ip.Flags|=INST_DI_DONOTCALLCONFIGMG;}") != NULL,
              "stage 1 routes registry-only entries through the platform rebind");
        CHECK(strstr(eng, "d->Action=upgUas&&inst_eq(d->Service,UPG_UAS_THEIRS)"
                          "?INST_ACT_UPDATE:") != NULL,
              "upgrade plan lists old UAS parents as updates");
        CHECK(strstr(eng, "returnupg_uas_check(id,strcmp(e->New,\"-\")==0,0);") != NULL &&
              strstr(eng, "returnupg_uas_check(id,0,1);") != NULL &&
              strstr(eng, "||inst_upg_x98_uas_child(id)){return1;}") != NULL,
              "finish checks both directions and includes old disk children");
        CHECK(strstr(eng, "(!unit||scsi_disks_9x(id))&&un9x_remove(id)") != NULL,
              "9x removes the old unit's IOS disks before the unit");
        CHECK(strstr(eng, "if(envNow.Nt){returnupg_restore_nt(id,inf,0);}") != NULL &&
              before(eng, "staticintupg_restore_nt(", "!upg_material_files(id,inf,0)") &&
              before(eng, "!upg_material_files(id,inf,0)",
                     "!selected_install(id,path,0,material,&reboot,&err)"),
              "NT controller rollback verifies material and selects the exact saved INF");
        CHECK(before(eng, "!upg_material_files(upgCtlId[i],upgCtlInf[i],1)",
                     "!inst_jrn_keep(&upgJ,UPG_NT_MATERIAL)") &&
              strstr(eng, "material=material==1||uas;") != NULL,
              "new NT journals record controller hashes and older ones can still reinstall");
    }
    test_wizard_tb();
    free(eng);
}

/* A 98 SE read through the upgrade decision and the sheet's message paths. */
#define RDCU_SCOPE_98UP
#define CALLBACK
typedef void *HWND;
typedef void *HANDLE;
typedef unsigned char BYTE;
typedef struct _OSVERSIONINFOA OSVERSIONINFOA;
typedef unsigned long DWORD;
typedef unsigned long WPARAM;
typedef ptrdiff_t LPARAM;
typedef long LRESULT;
typedef struct {
    HWND hwnd;
    unsigned message;
    WPARAM wParam;
} MSG;

#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcu_inst_stk.h"
#include "../installer/rdcu_inst_parts.h"

enum { P_WELCOME, P_UPGRADE, P_COMP, P_TBT, P_BASIC, P_CLASS, P_MFR,
       P_SUMMARY, P_PROGRESS, P_STEPS, P_FINISH };
enum { IDC_STATUS, IDC_LIST, IDC_TEXT, IDC_U_AGREE, IDC_C_DRIVERS };
#define JOB_READ 1
#define JOB_RUN 2
#define PROG_TIMER 46
#define PSN_QUERYCANCEL 2
#define PSN_WIZNEXT 3
#define IDCANCEL 10
#define PSWIZB_NEXT 1
#define PSWIZB_FINISH 2
#define PSBTN_CANCEL 1
#define PSBTN_NEXT 2
#define WM_APP_FOCUS 1
#define WM_APP_DONE 2
#define WM_NULL 0
#define WM_KEYDOWN 0x100
#define VK_RETURN 13
#define VK_ESCAPE 27
#define HC_ACTION 0
#define PM_REMOVE 1
#define SW_SHOW 1
#define SW_HIDE 0
#define BST_CHECKED 1
#define BST_UNCHECKED 0
#define MB_OK 0
#define MB_ICONINFORMATION 0x40
#define TRUE 1
#define FALSE 0
#define HKEY_LOCAL_MACHINE 0
#define UPG_CTL_MAX 16
#define INST_PATH_CHARS 520

typedef struct {
    const char *Id, *Desc, *Service, *VersionText;
    const char *Provider;
    INST_U32 Version[4];
    int VersionState, Controller;
    unsigned long Problem;
    int Inf, Action, Runs, Refused, Present, RegOnly, TakeCand, Take;
} DEVREC;
typedef struct { const char *Desc, *Id; } STALE9X;

static const char movedId[] = "PCI\\VEN_1234&DEV_0001\\BUS_00";
static DEVREC devs[3];
static int devCount;
static const char *const instInfFile[] = { "rdcuxhci.inf", "rdcuas.inf", "rdcucm.inf" };
static STALE9X stale9x[1];
static int stale9xCount;
static INST_OPTS opts;
static struct { int Nt, Major, Minor; } envNow;
static struct { JRN_IO Io; } upgW;
static X98_RESULT upgFound;
static X98_REL upgRel;
static int upgOn, upgUas, upgTb, upgOpened, upgRolledBefore, upgCtlCount;
static char upgCtlId[UPG_CTL_MAX][INST_ID_CHARS];
static int upgCtlCm[UPG_CTL_MAX];
static char upgCtlInf[UPG_CTL_MAX][INST_PATH_CHARS];
static char upgTarget[UPG_CTL_MAX][JRN_TARGET_CHARS];
static int upgWalked;
#define UPG_WALK_MAX 8192
#define INST_CR_NO_SUCH_DEVINST 0x0000000DUL
static STK_BOX stkBox[STK_TYPES];
static int stkRead, stkGbFirst;
static int haveCm, instUnattended, osKind, usbInclude;
static int tbInclude, tbNhiPresent, instWindow, stScreens;
static int cmBootRefused, driverStartConfirmed, pkgSigned, pkgCmSigned;
static int sbState, hvciState;
static const char *planRefusal;
static char refusalText[8192], signingOutput[1024], planOutput[2048];
static int win7Fixture, secureBootFixture = INST_SB_OFF;
static const char *startOptions;
#define INST_MY_ARCH INST_ARCH_AMD64

static int reg_text(int root, const char *key, const char *name,
                    char *text, size_t cap, void *type)
{
    (void)type;
    if (root != HKEY_LOCAL_MACHINE ||
        !inst_eq(key, "SYSTEM\\CurrentControlSet\\Control") ||
        !inst_eq(name, "SystemStartOptions") || startOptions == NULL) {
        return 0;
    }
    inst_copy(text, startOptions, cap);
    return 1;
}

static int is_controller(const DEVREC *d) { return d->Controller; }
static void sb_read(void) { sbState = secureBootFixture; }
static void sb_say_x64(void) {}
static void tb_apply(int include) { tbInclude = haveCm && include; }
static int usbOffered, usbChoice, usbNotHere, xhciKeeps;
static int w95Route, ntwRan, flagChanged, relaunched, relaunchWaited;
static int hlprInstalled, hlprRestart;
static const char *devLast;
static char logPath[2];
static FILE *logFile;
static void *runGuard;
static int guardClosed;
static int upgNeedsDriver;
static int vmdDone;             /* SYSTEM.INI's mouse line was put right */

static HWND sheet, pageWnd[P_FINISH + 1];
static int sheetWindow, welcomeWindow, upgradeWindow, cancelButton;
static int readHookFailed, cancelEnabled;
static int readPending, readDone, closeWanted, cancelledBeforeInstall;
static int ended, ran, exitCode, finalLine, readCode, planCode, planFirst;
static int busy, bootOffers, fallbackJob, fallbackHosted, helpDone, ntwApplying, w95Applying;
static int startFails, postFailures, posts, sleeps;
static WPARAM postedJob;
static int uninstallMode, cancelAsked, textLock, bootCommand;
static const char *refusal;
typedef struct { const char *Buf; } TEXTBUF;
static TEXTBUF readText, planText;
static int sheetButtons, queryResult, cancelPresses, nextPresses, shownBoxes;
static int shownBeforeGuardRelease, xhciChecked, xhciEnabled, supportedRows;
static const char *statusText, *boxText, *boxTitle;
static int plannedSettings;

static char finalText[512];

static void out(const char *fmt, ...)
{
    va_list args;

    if (strcmp(fmt, "\n%s\n") == 0) {
        va_start(args, fmt);
        inst_copy(finalText, va_arg(args, const char *), sizeof(finalText));
        va_end(args);
    } else if (strcmp(fmt, "%s\n") == 0) {
        va_start(args, fmt);
        inst_copy(signingOutput, va_arg(args, const char *), sizeof(signingOutput));
        va_end(args);
    }
}
static void out_text(const char *text) { out("%s", text); }
static void logonly(const char *fmt, ...) { (void)fmt; }
static int helperNoCopy, copySeen, helperVerdict, usbdState, usbuiState;
static int imageReady, placeCalls, placeInf;
static const char *placeImage;
static char upgLog[1024];

static void upg_log(const char *s)
{
    inst_copy(upgLog, s, sizeof(upgLog));
}
static int stor_first_edition(void) { return 0; }
static int inst_win_path(char *path, size_t cap, const char *name)
{
    inst_copy(path, name, cap);
    return inst_eq(name, "SYSTEM32\\DRIVERS\\usbd.sys");
}
static int inst_sys_path(char *path, size_t cap, const char *name)
{
    inst_copy(path, name, cap);
    return inst_eq(name, "usbui.dll");
}
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 0x80
#define INVALID_HANDLE_VALUE ((HANDLE)-1)

enum { USB_FILE_READABLE, USB_FILE_EMPTY, USB_FILE_READ_FAIL, USB_FILE_MISSING };

static HANDLE CreateFileA(const char *path, DWORD access, DWORD share,
                          void *security, DWORD how, DWORD attr, HANDLE template)
{
    int *state = inst_eq(path, "usbui.dll") ? &usbuiState : &usbdState;

    (void)security;
    (void)attr;
    (void)template;
    CHECK(access == GENERIC_READ && share == FILE_SHARE_READ && how == OPEN_EXISTING,
          "the Windows file probe opens the existing file for reading");
    return *state == USB_FILE_MISSING ? INVALID_HANDLE_VALUE : state;
}

static int ReadFile(HANDLE h, void *buf, DWORD cap, DWORD *got, void *overlapped)
{
    int state = *(int *)h;

    (void)overlapped;
    CHECK(cap == 1, "the Windows file probe requests a byte");
    *got = 0;
    if (state == USB_FILE_READ_FAIL) {
        return 0;
    }
    if (state == USB_FILE_READABLE) {
        *(BYTE *)buf = 'M';
        *got = 1;
    }
    return 1;
}
static int sys_9x(int inf, const char *file, int include, const char *later,
                  int nowOnly)
{
    placeCalls++;
    placeInf = inf;
    placeImage = file;
    return include && later == NULL && nowOnly && imageReady;
}
static int helper_job(int job, const DEVREC *d, const char *inf, int force,
                      INST_DI_RESULT *r)
{
    (void)job;
    (void)d;
    (void)inf;
    (void)force;
    (void)r;
    copySeen = helperNoCopy;
    return helperVerdict;
}
static DWORD fixture_locate(DWORD *dn, const char *id, DWORD flags)
{
    (void)id;
    (void)flags;
    *dn = 0;
    return INST_CR_SUCCESS;
}

static DWORD fixture_child(DWORD *child, DWORD dn, DWORD flags)
{
    (void)flags;
    *child = 1;
    return dn == 0 ? INST_CR_SUCCESS : INST_CR_NO_SUCH_DEVINST;
}

static DWORD fixture_sibling(DWORD *next, DWORD dn, DWORD flags)
{
    (void)flags;
    *next = dn + 1;
    return win7Fixture && dn < 3 ? INST_CR_SUCCESS : INST_CR_NO_SUCH_DEVINST;
}

static DWORD fixture_id(DWORD dn, char *id, DWORD cap, DWORD flags)
{
    (void)flags;
    inst_copy(id, win7Fixture ? devs[dn - 1].Id : movedId, cap);
    return INST_CR_SUCCESS;
}

static struct {
    DWORD (*Locate)(DWORD *, const char *, DWORD);
    DWORD (*Child)(DWORD *, DWORD, DWORD);
    DWORD (*Sibling)(DWORD *, DWORD, DWORD);
    DWORD (*DeviceId)(DWORD, char *, DWORD, DWORD);
    int *Status;
} api = { fixture_locate, fixture_child, fixture_sibling, fixture_id,
          &win7Fixture };

static int upg_binding(const char *id, char *buf, size_t cap)
{
    int i;

    if (!win7Fixture) {
        inst_copy(buf, UPG_SVC_THEIRS, cap);
        return JRN_PRESENT;
    }
    for (i = 0; i < devCount; i++) {
        if (inst_eq(id, devs[i].Id)) {
            inst_copy(buf, devs[i].Service, cap);
            return JRN_PRESENT;
        }
    }
    return JRN_UNREADABLE;
}
static int upg_material(void) { return 1; }
static int upg_drv_key(const char *id, char *path, size_t cap)
{
    (void)id;
    inst_copy(path, "System\\CurrentControlSet\\Services\\Class\\USB\\0000", cap);
    return 1;
}
static int reg_text3(int root, const char *path, const char *name, char *out, size_t cap)
{
    (void)root;
    (void)path;
    (void)name;
    inst_copy(out, win7Fixture ? "oem13.inf" : "xhci98.sys", cap);
    return 1;
}
static void inst_upgw_release(X98_REL *rel, int nt, const char *const *imgs,
                              unsigned n, void (*log)(const char *))
{
    static const unsigned long version[4] = { 3, 6, 0, 0 };

    (void)log;
    memset(rel, 0, sizeof(*rel));
    if ((win7Fixture && nt && n == 2) ||
        (!nt && n == 1 && inst_eq(imgs[0], "xhci98.sys"))) {
        inst_x98_release_add(rel, X98_PRESENT, version);
    }
}
static int inst_upgw_restart_owed(int nt, void (*log)(const char *))
{
    (void)nt;
    (void)log;
    return 0;
}
static int result_absent(void *ctx, char *buf, size_t cap)
{
    (void)ctx;
    (void)buf;
    (void)cap;
    return JRN_ABSENT;
}
int inst_part_carried(int part) { (void)part; return 0; }
static int inbox_boot_left(const DEVREC *d) { (void)d; return 0; }
static int row_stale(const DEVREC *d) { (void)d; return 0; }
static int stale_bus_due(void) { return 0; }
static int ehci_in(void) { return 0; }
static int stage_plan(void) { return 0; }
static int planned_runs(void) { return devs[0].Runs + devs[1].Runs; }
static int values_to_write(void) { return plannedSettings; }
static int tools_only_run(void) { return 0; }
static void inventories_release(void) {}
static void out_flush(void) {}
static void CloseHandle(void *h) { if (h == runGuard) guardClosed++; }
static void usb_apply(int first) { usbInclude = first; }
static void plan(void) {}
static int ehciRestagePlanned;
static int refusalSeen[1];
static void restage_scan_plan(void) {}
static void restage_trap_plan(void) {}
static int ehci_restage_plan(void) { return 0; }
static void print_plan(void)
{
    sprintf(planOutput, "%s\nPlan details", signingOutput);
}
static void stk_print_plan(void) {}
static void note_refusals(int show) { (void)show; }
static void PropSheet_SetWizButtons(HWND h, DWORD flags)
{
    (void)h;
    sheetButtons = (int)flags;
}
static int done_message(WPARAM wp);

static int PostMessageA(HWND h, unsigned msg, WPARAM wp, LPARAM lp)
{
    (void)h;
    (void)lp;
    if (msg == WM_APP_DONE) {
        posts++;
        if (postFailures > 0) {
            postFailures--;
            return 0;
        }
        postedJob = wp;
    }
    return 1;
}
static void Sleep(DWORD ms)
{
    CHECK_EQ(ms, 10, "completion retry sleeps briefly");
    sleeps++;
}
static void SendMessageA(HWND h, unsigned msg, WPARAM wp, LPARAM lp)
{
    (void)h;
    (void)lp;
    if (msg == WM_APP_DONE) {
        done_message(wp);
    }
}
static void SetDlgItemTextA(HWND dlg, int item, const char *s)
{
    (void)dlg;
    if (item == IDC_STATUS) statusText = s;
}
static void set_edit(HWND dlg, int item, const char *s)
{
    SetDlgItemTextA(dlg, item, s);
}
static void welcome_texts(HWND dlg) { (void)dlg; }
static void EnterCriticalSection(int *lock) { (void)lock; }
static void LeaveCriticalSection(int *lock) { (void)lock; }
static HWND GetDlgItem(HWND dlg, int id)
{
    return id == IDCANCEL ? &cancelButton : dlg;
}
static void ShowWindow(HWND h, int command) { (void)h; (void)command; }
static int IsDlgButtonChecked(HWND dlg, int item)
{
    (void)dlg;
    (void)item;
    return BST_UNCHECKED;
}
static void CheckDlgButton(HWND dlg, int item, int state)
{
    (void)dlg;
    (void)item;
    xhciChecked = state;
}
static void EnableWindow(HWND h, int enabled)
{
    if (h == &cancelButton) {
        cancelEnabled = enabled;
    } else {
        xhciEnabled = enabled;
    }
}
static int start_job(int job)
{
    busy = job == JOB_READ && !startFails;
    return busy;
}
static int IsChild(HWND h, HWND child) { return h == sheet && child == pageWnd[0]; }
static LRESULT CallNextHookEx(void *hook, int code, WPARAM wp, LPARAM lp)
{
    (void)hook;
    (void)code;
    (void)wp;
    (void)lp;
    return 0;
}
static void MessageBoxA(HWND h, const char *text, const char *title, unsigned flags)
{
    (void)h;
    (void)flags;
    boxTitle = title;
    shownBoxes++;
    shownBeforeGuardRelease |= runGuard != NULL;
    boxText = text;
}
static int InterlockedExchange(int *where, int value)
{
    int before = *where;

    *where = value;
    return before;
}
#define SET_RESULT(dlg, result) ((void)(dlg), queryResult = (result))

static void found_fill(HWND dlg)
{
    INST_FOUND f;

    (void)dlg;
    supportedRows = 0;
    while (inst_eng_found(supportedRows, &f)) supportedRows++;
}

static int notify_page(HWND dlg, INST_OPTS *opts, int code);
static void PropSheet_PressButton(HWND h, int button)
{
    (void)h;
    if (button == PSBTN_CANCEL) {
        cancelPresses++;
        notify_page(pageWnd[P_WELCOME], &opts, PSN_QUERYCANCEL);
    } else if (button == PSBTN_NEXT) {
        nextPresses++;
    }
}
static void KillTimer(HWND h, unsigned timer) { (void)h; (void)timer; }
static void progress_bar(HWND h) { (void)h; }

static int una_run(void);

#include "wizard_upgrade_routes.h"

static void test_upgrade_stk_keeps(void)
{
    STK_BOX *box = &stkBox[STK_T_XHCI];

    memset(box, 0, sizeof(*box));
    box->Type = STK_T_XHCI;
    box->State = STK_B_OTHER;
    box->Count = box->Other = 1;
    stkRead = 1;
    upgOn = 1;
    CHECK(!inst_eng_stk_keeps(), "the upgrade moves the xHCI98 controllers");
    upgOn = 0;
    CHECK(inst_eng_stk_keeps(), "an ordinary tick leaves the other driver");
    stkRead = 0;
    CHECK(!inst_eng_stk_keeps(), "an unread box cannot claim to keep a driver");
    memset(box, 0, sizeof(*box));
}

static int decide_98se_upgrade(void)
{
    X98_RESULT found;

    memset(&found, 0, sizeof(found));
    found.Verdict = X98_INSTALLED;
    found.Parts = X98_P_USB;
    inst_copy(found.Found, "xhci98.sys", sizeof(found.Found));
    return upg_decide(&found);
}

static int una_run(void)
{
    instUnattended = 1;
    return decide_98se_upgrade();
}

static void wizard_read_start(int upgrade, int hookFailed)
{
    fx_reset();
    memset(&opts, 0, sizeof(opts));
    envNow.Nt = 0;
    instUnattended = 0;
    upgOn = upgUas = upgTb = upgCtlCount = 0;
    upgCtlCm[0] = 0;
    upgOpened = 1;
    upgW.Io.ResultGet = result_absent;
    usbInclude = usbChoice = 0;
    usbOffered = 1;
    memset(devs, 0, sizeof(devs));
    devCount = upgrade ? 2 : 1;
    devs[0].Id = upgrade ? "pci\\ven_1234&dev_0001\\bus_00" : "PCI\\OTHER\\0";
    devs[0].Desc = "USB controller";
    devs[0].Service = upgrade ? "xhci98" : "vendor";
    devs[0].VersionText = upgrade ? "3.6.0.0" : "";
    devs[0].Action = INST_ACT_FOREIGN;
    devs[0].Present = 1;
    devs[1] = devs[0];
    devs[1].Id = "PCI\\OTHER\\1";
    devs[1].Service = "vendor";
    devs[1].VersionText = "";

    runGuard = &guardClosed;
    guardClosed = 0;
    sheet = &sheetWindow;
    pageWnd[P_WELCOME] = &welcomeWindow;
    pageWnd[P_UPGRADE] = &upgradeWindow;
    readDone = closeWanted = cancelledBeforeInstall = ended = ran = 0;
    shownBoxes = shownBeforeGuardRelease = cancelPresses = supportedRows = 0;
    boxText = boxTitle = NULL;
    uninstallMode = bootCommand = plannedSettings = 0;
    readCode = planCode = planFirst = -1;
    refusal = NULL;
    readPending = fallbackJob = postedJob = posts = sleeps = postFailures = 0;
    ntwApplying = nextPresses = 0;
    upgLog[0] = '\0';
    readHookFailed = hookFailed;
    cancelEnabled = 1;
    wizard_start_read();
    welcome_state(pageWnd[P_WELCOME]);
}

static void wizard_read_finish(int upgrade)
{
    if (upgrade) {
        readCode = decide_98se_upgrade();
    }
    read_stack_choice(usbInclude);
    usbChoice = inst_eng_usb_state(&usbOffered, &usbNotHere);
    busy = 0;
    done_message(JOB_READ);
}

static void check_wizard_cancel(int upgrade)
{
    const char *expected = upgrade ?
        "The xHCI98 upgrade was cancelled. No changes were made." :
        "Setup was cancelled. No changes were made.";
    int result = wizard_result(&opts);

    CHECK(result == INST_EXIT_REFUSED && shownBoxes == 1 && boxText &&
          inst_eq(boxText, expected) && inst_eq(boxTitle, "RDC USB Setup"),
          "the window acknowledges Cancel and exits 1");
    CHECK(guardClosed == 1 && runGuard == NULL && !shownBeforeGuardRelease,
          "the window returns the guard before acknowledging Cancel");
    CHECK(!applyCalls && !puts_ && !fsExists,
          "Cancel makes no upgrade writes");
}

static void test_upgrade_window(void)
{
    INST_FOUND row;
    MSG key;
    char planRow[256];
    const char *closing;

    wizard_read_start(1, 0);
    CHECK(frontend_route(&opts, 0) == -1 && !bootCommand,
          "normal Setup proceeds into the interactive sheet");
    key.hwnd = pageWnd[P_WELCOME];
    key.message = WM_KEYDOWN;
    key.wParam = VK_RETURN;
    sheet_keys(HC_ACTION, PM_REMOVE, (LPARAM)&key);
    CHECK(key.message == WM_NULL && !sheetButtons && !closeWanted &&
          !cancelPresses && !shownBoxes &&
          inst_eq(statusText, inst_page_text(INST_PT_WAIT)),
          "Return is swallowed during the Welcome read");
    key.message = WM_KEYDOWN;
    key.wParam = VK_ESCAPE;
    sheet_keys(HC_ACTION, PM_REMOVE, (LPARAM)&key);
    CHECK(key.message == WM_KEYDOWN, "Escape is still available for Cancel");
    busy = 0;
    key.message = WM_KEYDOWN;
    key.wParam = VK_RETURN;
    sheet_keys(HC_ACTION, PM_REMOVE, (LPARAM)&key);
    CHECK(key.message == WM_NULL, "the hook still filters Return before completion is delivered");
    devs[0].Inf = -1;
    wizard_read_finish(1);
    CHECK(readDone && !readPending && sheetButtons == PSWIZB_NEXT &&
          supportedRows == 2 && !cancelPresses &&
          installOrder[0] == P_WELCOME && installOrder[1] == P_UPGRADE &&
          !skip_page(installOrder[1]),
          "the completed read enables Next and shows Upgrade first");
    key.message = WM_KEYDOWN;
    key.wParam = VK_RETURN;
    sheet_keys(HC_ACTION, PM_REMOVE, (LPARAM)&key);
    CHECK(key.message == WM_KEYDOWN, "Return works again after the read");
    {
        int inf = plan_row_inf(&devs[0]);

        CHECK(inf == INST_INF_XHCI, "the upgrade supplies the missing plan INF");
        if (inf >= 0) {
            inst_plan_row(planRow, sizeof(planRow), instInfFile[inf],
                          devs[0].Service, devs[0].VersionText, row_text(&devs[0], 1));
            CHECK(strstr(planRow, "rdcuxhci.inf") != NULL &&
                  strstr(planRow, "Upgrade from xHCI98") != NULL &&
                  strstr(planRow, "Skip") == NULL,
                  "the console row names the unclassified upgrade");
        }
    }
    CHECK(inst_eng_found(0, &row) && inst_eq(row.Inf, "rdcuxhci.inf") &&
          inst_eq(row.Action, "Upgrade from xHCI98") && !row.Runs,
          "Welcome lists the unclassified upgrade with zero ordinary installs");
    devs[1].Inf = -1;
    CHECK(plan_row_inf(&devs[1]) < 0 && !inst_eng_found(1, &row),
          "both plans omit unrelated unclassified devices");
    upgCtlCm[0] = 1;
    CHECK(inst_eng_found(0, &row) && inst_eq(row.Inf, "rdcucm.inf") &&
          inst_eq(row.Action, "Upgrade from xHCI98"),
          "an unclassified host interface uses the connection manager INF");
    upgCtlCm[0] = 0;
    devs[1].Inf = INST_INF_XHCI;
    closing = strrchr(inst_eng_confirm_text(), '\n');
    CHECK(closing &&
          strcmp(closing + 1, "Next shows your choices, then the summary. Install then upgrades "
                 "xHCI98 and asks you to restart Windows.") == 0 &&
          strcmp(inst_eng_summary_head(0, 0),
                 "Install upgrades xHCI98 and asks you to restart Windows") == 0,
          "the upgrade page describes Next and the Summary describes Install");
    CHECK(inst_eng_found(1, &row) && inst_eq(row.Action, "Skip (other driver)") &&
          inst_eq(row_text(&devs[1], 1), "Skip (other driver)"),
          "an unrelated foreign controller is left");
    draw_xhci(pageWnd[P_WELCOME]);
    CHECK(xhciChecked == BST_CHECKED && !xhciEnabled,
          "the xHCI box is checked and locked");
    notify_page(pageWnd[installOrder[1]], &opts, PSN_QUERYCANCEL);
    CHECK(!queryResult, "Cancel on the upgrade page may close the sheet");
    check_wizard_cancel(1);
}

static void test_mixed_upgrade_headings(void)
{
    const char *driver = "Copy the drivers and update DevicePath now";
    const char *writes = "Save the changed settings";
    const char *confirm;
    const char *summary;
    int mask;

    wizard_read_start(1, 0);
    wizard_read_finish(1);
    for (mask = 1; mask < 4; mask++) {
        devs[1].Runs = mask & 1;
        plannedSettings = (mask & 2) != 0;
        confirm = inst_eng_confirm_text();
        summary = inst_eng_summary_head(plannedSettings, 0);
        CHECK(inst_upg_text_head(confirm) &&
              strstr(confirm, "Install then upgrades xHCI98 and asks you to restart Windows.") &&
              inst_starts(summary, "Install upgrades xHCI98 and asks you to restart Windows."),
              "mixed plans keep the upgrade paragraph and restart sentences");
        CHECK((strstr(confirm, driver) != NULL) == devs[1].Runs &&
              (strstr(summary, driver) != NULL) == devs[1].Runs &&
              (strstr(confirm, writes) != NULL) == plannedSettings &&
              (strstr(summary, writes) != NULL) == plannedSettings,
              "mixed headings show each ordinary action the plan calls for");
    }
    CHECK(strstr(inst_eng_summary_head(0, 1), writes) == NULL &&
          strstr(inst_eng_summary_head(0, 1), "Make the other changes listed below") != NULL,
          "the upgrade Summary uses its own page choices for settings and other work");
}

static void test_cancel_modes(void)
{
    int operation;

    wizard_read_start(0, 0);
    wizard_read_finish(0);
    uninstallMode = 1;
    notify_page(pageWnd[P_WELCOME], &opts, PSN_QUERYCANCEL);
    CHECK(wizard_result(&opts) == INST_EXIT_REFUSED && shownBoxes == 1 &&
          inst_eq(boxText, "Uninstall was cancelled. No changes were made.") &&
          inst_eq(boxTitle, "RDC USB Uninstall") && guardClosed == 1 &&
          !shownBeforeGuardRelease, "Uninstall acknowledges Cancel in its own words");

    for (operation = INST_BOOT_CONVERT; operation <= INST_BOOT_DISK; operation++) {
        wizard_read_start(0, 0);
        wizard_read_finish(0);
        opts.Boot.Operation = operation;
        if (operation == INST_BOOT_CONVERT) {
            CHECK(frontend_route(&opts, 0) == -1 && bootCommand,
                  "command-line boot conversion enters the boot sheet");
        }
        notify_page(pageWnd[P_WELCOME], &opts, PSN_QUERYCANCEL);
        CHECK(cancelledBeforeInstall && wizard_result(&opts) == INST_EXIT_REFUSED &&
              !shownBoxes && guardClosed == 1 && runGuard == NULL,
              "boot work closes without showing a Cancel acknowledgement");
    }
}

static void test_cancel_during_read(void)
{
    wizard_read_start(1, 0);
    /* The worker may already have posted completion when Cancel arrives. */
    busy = 0;
    notify_page(pageWnd[P_WELCOME], &opts, PSN_QUERYCANCEL);
    CHECK(queryResult && closeWanted && !cancelPresses && !shownBoxes &&
          strstr(statusText, "Setup will close") == statusText,
          "explicit Cancel waits for the read to finish");
    wizard_read_finish(1);
    CHECK(!queryResult && cancelPresses == 1 && !closeWanted,
          "completion closes the window even with Next still disabled");
    check_wizard_cancel(1);
}

static void test_read_hook_fallback(void)
{
    int i;
    HWND welcome;

    wizard_read_start(1, 1);
    welcome = pageWnd[P_WELCOME];
    for (i = 0; i < 2; i++) {
        CHECK(readPending && !cancelEnabled && !sheetButtons,
              "Cancel and Next are disabled while completion is pending");
        notify_page(welcome, &opts, PSN_QUERYCANCEL);
        CHECK(queryResult && !closeWanted && !cancelledBeforeInstall,
              "a fallback Cancel notification cannot queue closing");
        notify_page(welcome, &opts, PSN_WIZNEXT);
        CHECK(queryResult == -1, "a fallback Next notification cannot advance");
        busy = 0;
    }
    wizard_read_finish(1);
    CHECK(cancelEnabled && sheetButtons == PSWIZB_NEXT && !cancelPresses,
          "completion restores the buttons and leaves the sheet open");
    notify_page(welcome, &opts, PSN_WIZNEXT);
    CHECK(!queryResult, "the sheet accepts Next after fallback completion");
    notify_page(welcome, &opts, PSN_QUERYCANCEL);
    CHECK(!queryResult, "the sheet accepts Cancel after fallback completion");
    check_wizard_cancel(1);
}

static void test_optional_cm(void)
{
    int asked, def;
    int alone = inst_tb_alone(0, 0, 0);
    HWND welcome;

    wizard_read_start(0, 0);
    wizard_read_finish(0);
    welcome = pageWnd[P_WELCOME];
    envNow.Nt = 1;
    envNow.Major = 6;
    envNow.Minor = 1;
    osKind = INST_OS_FULL;
    instWindow = stScreens = haveCm = pkgCmSigned = pkgSigned = 1;
    usbInclude = tbNhiPresent = upgTb = 0;

    CHECK(!inst_tb_decide(1, 0, 1, 0, alone, 0, 0, 0, &asked, &def) &&
          !asked && !def &&
          !tb_alone_box(1, 0, 0, 0),
          "Windows 7 without hardware leaves CM out in both front ends");
    inst_eng_tb_choose(0);
    CHECK(cm_plan_signing() < 0 && !inst_eng_plan_refusal() &&
          !inst_eng_comp_refusal(0, 0),
          "Win7 x64 without test signing can proceed with CM and USB out");

    tbNhiPresent = 1;
    CHECK(inst_tb_decide(1, 1, 1, 0, alone, 0, 0, 0, &asked, &def) &&
          !asked && tb_alone_box(1, 0, 1, 0),
          "an NHI supplies the CM default in both front ends");
    inst_eng_tb_choose(1);
    signingOutput[0] = '\0';
    planCode = cm_plan_signing();
    planFirst = first_plan_code(planCode, inst_eng_plan_refusal(), inst_eng_tb_forced());
    planText.Buf = planOutput;
    welcome_state(welcome);
    CHECK(planCode == INST_EXIT_REFUSED && sheetButtons == PSWIZB_NEXT &&
          statusText && strstr(statusText, inst_cm_boot_refuse_text()) ==
          statusText && inst_eng_comp_refusal(0, 1) == inst_cm_boot_refuse_text(),
          "Welcome shows signing information and Next reaches the CM choice");
    inst_eng_tb_choose(0);
    CHECK(!inst_eng_comp_refusal(0, 0) && cm_plan_signing() < 0 &&
          !inst_eng_plan_refusal(),
          "unticking CM clears the refusal and permits replanning");

    tbNhiPresent = 0;
    upgTb = 1;
    inst_eng_tb_choose(0);
    planCode = cm_plan_signing();
    planFirst = first_plan_code(planCode, inst_eng_plan_refusal(), inst_eng_tb_forced());
    welcome_state(welcome);
    CHECK(tbInclude && planCode == INST_EXIT_REFUSED && !sheetButtons &&
          statusText == inst_cm_boot_refuse_text(),
          "forced CM stays in and Welcome puts its reason in the status area");
    planRefusal = NULL;
    refusal_out("Cannot continue: details\nSecond line.\n");
    out("Later diagnostic\n");
    planText.Buf = "Earlier output\nCannot continue: details\nSecond line.\n"
                   "Later diagnostic\n";
    welcome_state(welcome);
    CHECK(!sheetButtons && inst_eq(statusText, "Cannot continue: details\nSecond line.\n"),
          "Welcome keeps the full plan refusal when another diagnostic follows");
    refusalText[0] = '\0';
    welcome_state(welcome);
    CHECK(!sheetButtons && statusText == planText.Buf,
          "Welcome falls back to plan output when no refusal was saved");
    readCode = INST_EXIT_REFUSED;
    refusal_out("Another uninstall may still be running.\nClose it and try again.\n");
    out("Later diagnostic\n");
    readText.Buf = "Earlier diagnostics\nAnother uninstall may still be running.\n"
                   "Close it and try again.\nLater diagnostic\n";
    welcome_state(welcome);
    CHECK(!sheetButtons && inst_eq(statusText, "Another uninstall may still be running.\n"
                                              "Close it and try again.\n"),
          "Welcome keeps the full read refusal without a refusal prefix");
    refusalText[0] = '\0';
    welcome_state(welcome);
    CHECK(!sheetButtons && statusText == readText.Buf,
          "Welcome falls back to read output when no refusal was saved");
    stkRead = stkGbFirst = stkBox[STK_T_XHCI].Ours = 1;
    opts.StkUntick[STK_T_XHCI] = 1;
    CHECK(stk_gb_stop(0), "/noxhci refuses over an RDC-run controller");
    welcome_state(welcome);
    CHECK(!sheetButtons && statusText && statusText == inst_eng_refusal_text() &&
          strstr(statusText, "the xHCI box is unticked") &&
          strstr(statusText, "INSTALL.BAT /uninstall"),
          "Welcome shows the saved xHCI refusal and its uninstall instruction");
    stkRead = stkGbFirst = stkBox[STK_T_XHCI].Ours = 0;
    opts.StkUntick[STK_T_XHCI] = 0;
    readCode = -1;
    readText.Buf = planText.Buf = NULL;
    refusalText[0] = '\0';
    welcome_state(welcome);
    CHECK(!sheetButtons && statusText && statusText[0],
          "Welcome shows status text even when a refusal supplies no output");

    CHECK(inst_tb_decide(1, INST_TB_PORT_FOUND, 1, 0, alone, 0, 0, 0, &asked, &def) &&
          inst_tb_decide(1, 0, 1, 0, alone, 0, 0, 1, &asked, &def) &&
          inst_tb_decide(1, 0, 1, 1, alone, 0, 0, 0, &asked, &def) &&
          inst_tb_decide(1, 0, 1, 0, inst_tb_alone(0, 0, 1), 0, 0, 0, &asked, &def),
          "known ports, installed CM, /thunderbolt and explicit /cmonly retain selection");
    CHECK(!inst_tb_decide(1, 0, 1, 0, inst_tb_alone(1, 0, 0), 0, 0, 0, &asked, &def) &&
          inst_tb_decide(1, INST_TB_PORT_FOUND, 1, 0, inst_tb_alone(1, 0, 0),
                         0, 0, 0, &asked, &def),
          "Windows 8 through 10 keep their hardware-based CM-only default");
    instWindow = stScreens = haveCm = upgTb = tbInclude = 0;
}

static void test_win7_x98_signing(void)
{
    static const char *const ids[] = {
        "PCI\\VEN_1022&DEV_149C&SUBSYS_14861022\\0",
        "PCI\\VEN_1022&DEV_149C&SUBSYS_148C1022\\1",
        "PCI\\VEN_1022&DEV_149C&SUBSYS_FFFF1849\\2"
    };
    X98_RESULT found;
    STK_FACTS f;
    STK_ENV env;
    STK_CTRL stack[3];
    const char *note;
    int asked, def;
    int i;

    wizard_read_start(0, 0);
    wizard_read_finish(0);
    memset(devs, 0, sizeof(devs));
    devCount = 3;
    for (i = 0; i < devCount; i++) {
        devs[i].Id = ids[i];
        devs[i].Desc = "USB controller";
        devs[i].VersionText = i < 2 ? "3.6.0.0" : "6.2.9200.22453";
        devs[i].Inf = -1;
        devs[i].Service = i < 2 ? "xhci98" : "USBXHCI";
        devs[i].Problem = i < 2 ? 10 : 0;
        devs[i].Present = devs[i].Controller = 1;
    }
    devs[2].Provider = "Microsoft";
    devs[2].VersionState = INST_VS_HAVE;
    CHECK(inst_ver_parse("6.2.9200.22453", devs[2].Version),
          "reported Microsoft USBXHCI driver version");
    envNow.Nt = 1;
    envNow.Major = 6;
    envNow.Minor = 1;
    osKind = INST_OS_FULL;
    win7Fixture = 1;

    memset(&env, 0, sizeof(env));
    memset(&f, 0, sizeof(f));
    env.Nt = f.Present = f.StatusRead = f.HasDriver = 1;
    f.Type = STK_T_XHCI;
    for (i = 0; i < devCount; i++) {
        env.OwnXhci = win7_usbxhci(&devs[i]);
        f.Service = devs[i].Service;
        f.Problem = devs[i].Problem;
        f.Status = i < 2 ? 0 : STK_DN_STARTED;
        inst_stk_classify(&f, &env, &stack[i]);
    }
    CHECK(stack[0].State == STK_S_FAILED && stack[1].State == STK_S_FAILED &&
          stack[0].Problem == 10 && stack[1].Problem == 10,
          "the two xhci98 bindings are installed but failed to start");
    CHECK(stack[2].State == STK_S_SERVED && stack[2].Owner == STK_O_WINDOWS,
          "the running Windows 8 backport is classified as Windows' own");
    CHECK(!take_candidate(&devs[2]), "Microsoft's backport stays outside takeover");
    devs[2].Provider = "Other";
    CHECK(!win7_usbxhci(&devs[2]) && take_candidate(&devs[2]),
          "USBXHCI alone is insufficient on Windows 7");
    devs[2].Provider = "Microsoft";
    devs[2].VersionState = INST_VS_ABSENT;
    CHECK(!win7_usbxhci(&devs[2]), "Microsoft alone is insufficient on Windows 7");
    devs[2].VersionState = INST_VS_HAVE;

    memset(&found, 0, sizeof(found));
    found.Verdict = X98_INSTALLED;
    found.Parts = X98_P_USB;
    haveCm = 1;
    CHECK(upg_decide(&found) < 0 && upgOn && !upgTb &&
          upgCtlCount == 2 && inst_eq(upgCtlInf[0], "oem13.inf") &&
          upg_move_inf(ids[0]) == INST_INF_XHCI &&
          upg_move_inf(ids[1]) == INST_INF_XHCI && upg_move_inf(ids[2]) < 0,
          "3.6.0.0 upgrade moves both Code 10 bindings and leaves USBXHCI");
    usbInclude = 1;
    CHECK(!inst_tb_decide(1, 0, 1, 0, inst_tb_alone(0, usbInclude, 0), 0, 0, 0,
                         &asked, &def) && !def &&
          !inst_tb_box_default(1, 0, 0, 0, 0) && !inst_eng_tb_forced(),
          "the USB-only upgrade without a host leaves CM unticked");

    instWindow = pkgSigned = pkgCmSigned = 1;
    stScreens = tbInclude = 0;
    startOptions = "NOEXECUTE=OPTIN SOS";
    planCode = cm_plan_signing();
    planFirst = first_plan_code(planCode, inst_eng_plan_refusal(), inst_eng_tb_forced());
    planText.Buf = planOutput;
    welcome_state(pageWnd[P_WELCOME]);
    note = signingOutput;
    CHECK(strstr(statusText, note) == statusText && strstr(note, "Code 10") == NULL &&
          strstr(note, "If signature enforcement is on") &&
          strstr(note, "F8") && strstr(note, "test-signing mode"),
          "Welcome shows conditional signing advice without diagnosing Code 10");
    CHECK(strstr(statusText, "\nPlan details") && sheetButtons == PSWIZB_NEXT,
          "Welcome keeps the plan details below the signing note and allows Next");
    CHECK(inst_eng_comp_refusal(1, 1) == inst_cm_boot_refuse_text(),
          "without a qualifying boot option the signed CM remains gated");
    CHECK(!inst_driver_start_option("DISABLE_INTEGRITY_CHECKS=OFF NOTESTSIGNING") &&
          !inst_driver_start_option("NOINTEGRITYCHECKSX") &&
          !inst_driver_start_option(NULL),
          "only complete boot option words count");

    for (i = 0; i < 4; i++) {
        static const char *const allowed[] = {
            "TESTSIGNING", "DISABLE_INTEGRITY_CHECKS", "/nointegritychecks",
            "DISABLE_INTEGRITY_CHECKS NOEXECUTE=OPTIN HYPERVISORLAUNCHTYPE=OFF SOS"
        };

        startOptions = allowed[i];
        tbInclude = 0;
        signingOutput[0] = '\0';
        CHECK(cm_plan_signing() < 0 && driverStartConfirmed &&
              signingOutput[0] == '\0',
              "each qualifying boot option suppresses the USB signing note");
        CHECK(!inst_eng_comp_refusal(1, 1) && !inst_eng_comp_refusal(0, 1),
              "Components accepts each boot option for the signed CM");
        tbInclude = 1;
        CHECK(cm_plan_signing() < 0 && !inst_eng_plan_refusal() &&
              inst_eq(signingOutput, inst_cm_boot_warn_text()),
              "USB and signed CM are accepted with the boot warning");
        usbInclude = 0;
        CHECK(cm_plan_signing() < 0 && !inst_eng_plan_refusal() &&
              inst_eq(signingOutput, inst_cm_boot_warn_text()),
              "signed CM alone is accepted with the boot warning");
        usbInclude = 1;
    }
    startOptions = "TESTSIGNING";
    tbInclude = 0;
    for (i = -1; i <= 0; i++) {
        pkgSigned = i;
        signingOutput[0] = '\0';
        CHECK(cm_plan_signing() < 0 && !driverStartConfirmed &&
              strstr(signingOutput, "Test-signing mode") &&
              strstr(signingOutput, "is not enough"),
              "TESTSIGNING keeps the warning and result hint for an unconfirmed package");
    }
    pkgSigned = 1;
    startOptions = "DISABLE_INTEGRITY_CHECKS";
    tbInclude = 1;
    pkgCmSigned = 0;
    CHECK(inst_eng_comp_refusal(0, 1) == inst_cm_boot_refuse_text(),
          "disabled enforcement still requires a test-signed CM package");
    pkgCmSigned = 1;
    secureBootFixture = INST_SB_ON;
    osKind = INST_OS_CMONLY;
    usbInclude = 0;
    CHECK(cm_plan_signing() == INST_EXIT_REFUSED && !driverStartConfirmed &&
          inst_eng_comp_refusal(0, 1) == inst_cm_boot_refuse_text(),
          "Secure Boot overrides the enforcement-off boot option for CM");
    tbInclude = 0;
    usbInclude = 1;
    signingOutput[0] = '\0';
    CHECK(cm_plan_signing() < 0 && signingOutput[0] == '\0' &&
          inst_eng_comp_refusal(1, 0) == inst_usb_sb_refuse_text(),
          "USB-only Setup defers to the Secure Boot refusal on Components");

    planText.Buf = startOptions = NULL;
    secureBootFixture = INST_SB_OFF;
    osKind = INST_OS_FULL;
    tbInclude = win7Fixture = instWindow = haveCm = 0;
}

static void test_worker_failures(void)
{
    int fail;

    for (fail = 0; fail <= 4; fail++) {
        wizard_read_start(0, 0);
        postFailures = fail;
        job_post_completion(JOB_READ);
        CHECK_EQ(posts, fail < 4 ? fail + 1 : 4, "completion post attempts");
        CHECK_EQ(sleeps, fail < 4 ? fail : 3, "sleeps between completion attempts");
        if (fail == 4) {
            CHECK(!busy && !readPending && read_in_progress() && !readDone,
                  "the worker saves completion without changing the page");
            notify_page(pageWnd[P_WELCOME], &opts, PSN_QUERYCANCEL);
            CHECK(queryResult && closeWanted, "Cancel waits for saved completion");
            job_poll();
            CHECK(readDone && !read_in_progress() && !closeWanted &&
                  cancelPresses == 1, "saved completion honors Cancel on the sheet");
            check_wizard_cancel(0);
        } else {
            CHECK(postedJob == JOB_READ && !fallbackJob && !readDone,
                  "a successful post leaves the completion for the sheet");
            done_message(postedJob);
            CHECK(readDone && !readPending && sheetButtons == PSWIZB_NEXT,
                  "normal completion enables Next");
        }
    }

    wizard_read_start(0, 0);
    wizard_read_finish(0);
    busy = ntwApplying = 1;
    cancelEnabled = 0;
    postFailures = 4;
    job_post_completion(JOB_RUN);
    CHECK(!busy && !ntwApplying && !cancelEnabled && nextPresses == 0 &&
          runGuard == NULL && guardClosed == 1,
          "a failed hosted apply post clears state and gives back the guard");
    job_poll();
    job_poll();
    CHECK(cancelEnabled && nextPresses == 1 && !fallbackJob && guardClosed == 1,
          "the sheet restores Cancel and advances exactly once after apply");

    startFails = 1;
    wizard_read_start(0, 0);
    startFails = 0;
    CHECK(!busy && !readPending && readCode == INST_EXIT_REFUSED &&
          planCode == INST_EXIT_REFUSED && planFirst == INST_EXIT_REFUSED,
          "a failed worker start refuses the read and both plans");
    CHECK(!sheetButtons && welcome_refused() && statusText != NULL &&
          inst_eq(statusText, "Setup could not start its reading of this computer. "
                              "Close this window and run Setup again."),
          "Welcome shows the startup refusal and keeps Next disabled");
    notify_page(pageWnd[P_WELCOME], &opts, PSN_WIZNEXT);
    CHECK(queryResult == -1, "Next cannot advance after a failed worker start");
    notify_page(pageWnd[P_WELCOME], &opts, PSN_QUERYCANCEL);
    CHECK(!queryResult, "Cancel can close after the worker fails to start");
    check_wizard_cancel(0);
}

static void test_9x_upgrade_copy(void)
{
    static const char *const images[] = { "rdcuxhci.sys", "rdcuas.sys", "rdcucm.sys" };
    int inf;

    for (inf = INST_INF_XHCI; inf <= INST_INF_CM; inf++) {
        usbdState = usbuiState = inf == INST_INF_XHCI ? USB_FILE_READABLE : USB_FILE_MISSING;
        imageReady = 1;
        placeCalls = helperNoCopy = 0;
        helperVerdict = INST_DI_V_INSTALLED;
        upgLog[0] = '\0';
        CHECK(upg_install_9x(&devs[0], instInfFile[inf], inf, images[inf]) == INST_DI_OUT_OK &&
              placeCalls == 1 && placeInf == inf && inst_eq(placeImage, images[inf]) &&
              copySeen && !helperNoCopy && strstr(upgLog, "required files are in place"),
              "each stage 1 job skips copying only for its placed image");

        imageReady = 0;
        helperNoCopy = 1;
        upgLog[0] = '\0';
        CHECK(upg_install_9x(&devs[0], instInfFile[inf], inf, images[inf]) == INST_DI_OUT_OK &&
              !copySeen && helperNoCopy && strstr(upgLog, "final path"),
              "an unavailable final image takes the normal INF path and restores the flag");
    }

    placeCalls = 0;
    imageReady = 1;
    usbdState = USB_FILE_READ_FAIL;
    usbuiState = USB_FILE_READABLE;
    CHECK(upg_install_9x(&devs[0], instInfFile[0], INST_INF_XHCI, images[0]) == INST_DI_OUT_OK &&
          !copySeen && !placeCalls && strstr(upgLog, "usbd.sys is missing or unreadable"),
          "unreadable usbd.sys prevents xHCI placement and nocopy");
    usbdState = USB_FILE_READABLE;
    usbuiState = USB_FILE_MISSING;
    CHECK(upg_install_9x(&devs[0], instInfFile[0], INST_INF_XHCI, images[0]) == INST_DI_OUT_OK &&
          !copySeen && !placeCalls && strstr(upgLog, "usbui.dll is missing or unreadable"),
          "missing usbui.dll prevents xHCI placement and nocopy");
    usbuiState = USB_FILE_EMPTY;
    CHECK(upg_install_9x(&devs[0], instInfFile[0], INST_INF_XHCI, images[0]) == INST_DI_OUT_OK &&
          !copySeen && !placeCalls && strstr(upgLog, "usbui.dll is missing or unreadable"),
          "an empty usbui.dll prevents xHCI placement and nocopy");

    upgLog[0] = '\0';
    usbuiState = USB_FILE_READABLE;
    helperNoCopy = 0;
    helperVerdict = INST_DI_V_FAILED;
    CHECK(upg_install_9x(&devs[0], instInfFile[0], INST_INF_XHCI, images[0]) == INST_DI_OUT_FAILED &&
          copySeen && !helperNoCopy && strstr(upgLog, "stage 1 stops for rollback"),
          "a failed nocopy job returns the failure, logs it and restores the flag");
}

static void test_ordinary_window(void)
{
    INST_FOUND row;

    wizard_read_start(0, 0);
    wizard_read_finish(0);
    CHECK(sheetButtons == PSWIZB_NEXT && skip_page(P_UPGRADE) &&
          inst_eng_found(0, &row) && inst_eq(row.Action, "Skip (other driver)") &&
          strstr(inst_eng_summary_head(0, 0), "All devices are up to date") != NULL,
          "without xHCI98, use the ordinary plan and page order");
    notify_page(pageWnd[P_WELCOME], &opts, PSN_QUERYCANCEL);
    check_wizard_cancel(0);
}

static void test_upgrade_final_message(void)
{
    int line;
    const char *shown;

    memset(&opts, 0, sizeof(opts));
    finalText[0] = '\0';
    upgNeedsDriver = 1;
    CHECK(inst_eng_end(INST_EXIT_FAILED, &line) == INST_EXIT_FAILED &&
          line == INST_FINAL_UPGRADE_DRIVER && !upgNeedsDriver,
          "an unverified rollback reports the manual recovery outcome at Finish");
    shown = inst_final_text_shown(line, 0);
    CHECK(strstr(shown, "controller may be without a driver") &&
          strstr(shown, "In Device Manager, use Update Driver to install xHCI98 or this package") &&
          strstr(finalText, shown),
          "Finish and the console name the same manual recovery step");
    finalText[0] = signingOutput[0] = '\0';
    upgNeedsDriver = vmdDone = 1;
    (void)inst_eng_end(INST_EXIT_FAILED, &line);
    vmdDone = 0;
    CHECK(strstr(finalText, "controller may be without a driver") &&
          strstr(signingOutput, "restart Windows"),
          "with SYSTEM.INI's mouse line put right the restart is asked for too");
}

static void test_unattended_upgrade_window(void)
{
    memset(&opts, 0, sizeof(opts));
    upgOn = shownBoxes = 0;
    CHECK(frontend_route(&opts, 1) == INST_EXIT_XHCI98 && !upgOn && !shownBoxes,
          "unattended window entry refuses xHCI98 without /upgrade or a dialog");
    opts.Upgrade = 1;
    CHECK(frontend_route(&opts, 1) == -1 && upgOn && !shownBoxes,
          "unattended window entry allows /upgrade without a dialog");
}


/* The device tree and durable redo list at the engine boundary. */
#define UPG_ABSENT (-1)
#define UPG_UNREAD (-2)

static const char *const redoIds[] = { "USB\\FIRST", "USB\\SECOND" };
static char redoList[UPG_REDO_CHARS];
static int redoState[2], redoRemoves[2];
static int redoWrites, redoRestart, redoMarker, flagRestart, upgRedoForce;
static int redoRemoveAnswer, redoStatusDrive;
static const JRN_IO *upgRedoIo;

static int upg_redo_read(char *list, size_t cap)
{
    if (strlen(redoList) >= cap) {
        return 0;
    }
    strcpy(list, redoList);
    return 1;
}

static int upg_redo_put(const char *list)
{
    strcpy(redoList, list);
    redoWrites++;
    return 1;
}

static int upg_each_device(int (*scan)(const char *, const JRN_ENTRY *))
{
    static JRN_ENTRY e;

    strcpy(e.Former, UPG_UAS_THEIRS);
    return scan(redoIds[0], &e) && scan(redoIds[1], &e);
}

static int redo_drive_index(const char *id)
{
    unsigned i;

    for (i = 0; id != NULL && i < sizeof(redoIds) / sizeof(redoIds[0]); i++) {
        if (inst_eq(id, redoIds[i])) {
            return (int)i;
        }
    }
    return -1;
}

static int upg_status(const char *id, unsigned long *status,
                      unsigned long *problem)
{
    redoStatusDrive = redo_drive_index(id);
    CHECK(redoStatusDrive >= 0, "redo status receives a known drive ID");
    *status = *problem = 0;
    return redoStatusDrive >= 0 ? redoState[redoStatusDrive] : UPG_UNREAD;
}

static void upg_redo_said(const char *id, const char *when)
{
    (void)id;
    (void)when;
}

static int upg_redo_parent(const char *id, char *parent, size_t cap)
{
    (void)id;
    inst_copy(parent, "USB\\HUB", cap);
    return 1;
}

static int upg_redo_drop_inf(const char *id, const char *binding)
{
    int i = redo_drive_index(id);
    int current = i >= 0 && i == redoStatusDrive;

    CHECK(current, "redo INF drop receives the drive whose status was read");
    return current && binding != NULL && inst_eq(binding, UPG_UAS_THEIRS);
}

static int upg_entry_remove(const char *id, int legacy)
{
    int i = redo_drive_index(id);
    int current = i >= 0 && i == redoStatusDrive;

    CHECK(current, "redo entry removal receives the drive whose status was read");
    CHECK_EQ(legacy, 0, "redo entry removal uses the forced non-legacy path");
    if (!current || legacy != 0 || !upgRedoForce || !redoMarker) {
        return 0;
    }
    redoRemoves[i]++;
    flagRestart = i == 0 && redoRestart;
    if (!flagRestart) {
        redoState[i] = UPG_ABSENT;
    }
    return 1;
}

static int redo_marker_read(void *ctx)
{
    (void)ctx;
    return redoMarker ? JRN_PRESENT : JRN_ABSENT;
}

static int redo_marker_make(void *ctx)
{
    (void)ctx;
    redoMarker = 1;
    return 1;
}

static int redo_marker_drop(void *ctx)
{
    (void)ctx;
    redoMarker = 0;
    return 1;
}

/* Only the in-memory Run value can be opened, read or deleted. */
#define ERROR_SUCCESS 0L
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_NOT_ENOUGH_MEMORY 8L
#define ERROR_MORE_DATA 234L
#define REG_SZ 1UL
#define REG_EXPAND_SZ 2UL
#define REG_BINARY 3UL
#define KEY_READ 0x20019UL
#define KEY_SET_VALUE 2UL
typedef HANDLE HKEY;
typedef unsigned long ULONG;
typedef long LONG;
typedef BYTE *LPBYTE;

static LONG sweepOpenError, sweepSizeError, sweepDataError;
static DWORD sweepType, sweepBytes, sweepBytesRead;
static char sweepCommand[INST_PATH_CHARS * 2];
static int sweepQueries, sweepDeletes, sweepHandles, sweepFlushes;

static LONG RegOpenKeyExA(HKEY root, const char *path, DWORD options,
                          DWORD access, HKEY *key)
{
    (void)options;
    if (root != HKEY_LOCAL_MACHINE ||
        !inst_eq(path, "Software\\Microsoft\\Windows\\CurrentVersion\\Run") ||
        (access != KEY_READ && access != (KEY_READ | KEY_SET_VALUE))) {
        return ERROR_ACCESS_DENIED;
    }
    if (sweepOpenError != ERROR_SUCCESS) {
        return sweepOpenError;
    }
    sweepHandles++;
    *key = &sweepHandles;
    return ERROR_SUCCESS;
}

static LONG RegQueryValueExA(HKEY key, const char *name, DWORD *reserved,
                             DWORD *type, LPBYTE data, DWORD *bytes)
{
    (void)reserved;
    if (key != &sweepHandles || !inst_eq(name, "xHCI98 USB Tree")) {
        return ERROR_ACCESS_DENIED;
    }
    sweepQueries++;
    *type = sweepType;
    if (data == NULL) {
        *bytes = sweepBytes;
        return sweepSizeError;
    }
    if (sweepDataError != ERROR_SUCCESS) {
        return sweepDataError;
    }
    if (*bytes < sweepBytes) {
        *bytes = sweepBytes;
        return ERROR_MORE_DATA;
    }
    memcpy(data, sweepCommand, sweepBytes);
    *bytes = sweepBytesRead = sweepBytes;
    return ERROR_SUCCESS;
}

static LONG RegCloseKey(HKEY key)
{
    if (key != &sweepHandles) {
        return ERROR_ACCESS_DENIED;
    }
    sweepHandles--;
    return ERROR_SUCCESS;
}

static LONG RegFlushKey(HKEY key)
{
    if (key != &sweepHandles) {
        return ERROR_ACCESS_DENIED;
    }
    sweepFlushes++;
    return ERROR_SUCCESS;
}

static LONG RegDeleteValueA(HKEY key, const char *name)
{
    if (key != &sweepHandles || !inst_eq(name, "xHCI98 USB Tree")) {
        return ERROR_ACCESS_DENIED;
    }
    sweepDeletes++;
    sweepSizeError = ERROR_FILE_NOT_FOUND;
    return ERROR_SUCCESS;
}

#include "../installer/rdcu_inst_regstr.h"
#include "upg_removal_routes.inc"

static int redo_remove(void *ctx)
{
    (void)ctx;
    redoRemoveAnswer = upg_redo_remove();
    return redoRemoveAnswer;
}

static void redo_fixture(int restart)
{
    fx_reset();
    fx_io();
    fio.Marker = redo_marker_read;
    fio.MarkerMake = redo_marker_make;
    fio.MarkerDrop = redo_marker_drop;
    fops.Check = f_ok;
    fops.Remove = redo_remove;
    upgRedoIo = &fio;
    redoList[0] = '\0';
    redoWrites = redoMarker = flagRestart = upgRedoForce = 0;
    redoRemoveAnswer = redoStatusDrive = -1;
    redoRestart = restart;
    redoState[0] = redoState[1] = 0;
    redoRemoves[0] = redoRemoves[1] = 0;
    envNow.Nt = 0;
    win7Fixture = 1;
    devCount = 2;
    devs[0].Id = redoIds[0];
    devs[1].Id = redoIds[1];
    devs[0].Service = devs[1].Service = UPG_UAS_THEIRS;
}

static void test_removal_routes(void)
{
    JRN resumed;
    int restart;

    for (restart = 0; restart <= 1; restart++) {
        redo_fixture(restart);
        redoState[1] = UPG_UNREAD;
        CHECK(inst_jrn_begin(&jr, &fio, &fops, "redo-wait") &&
              inst_jrn_commit(&jr), "commit journal before UAS removals");
        redoMarker = 0; /* The boot after stage 1. */
        CHECK_EQ(inst_jrn_take_up(&jr, &fio, &fops, JRN_BY_TRIGGER),
                 restart ? JRN_T_RESTART : JRN_T_LEFT,
                 "later unread drive keeps an earlier restart owed or waits");
        CHECK(redoRemoveAnswer == (restart ? JRN_REMOVE_RESTART : 0) &&
              flagRestart == restart && redoMarker == restart &&
              redoRemoves[0] == 1 && redoRemoves[1] == 0 &&
              jr.State == JRN_S_CHECKED,
              "later failure preserves the restart answer and checked journal");
        if (restart) {
            CHECK(inst_jrn_take_up(&resumed, &fio, &fops, JRN_BY_SETUP) ==
                      JRN_T_RESTART && redoRemoves[0] == 1 &&
                  redoRemoves[1] == 0,
                  "same boot waits with the earlier drive already removed");
        }
        redoMarker = flagRestart = 0; /* Windows starts again. */
        /* On the restart path Windows may have rebound the first drive. */
        redoState[0] = restart ? 0 : UPG_ABSENT;
        redoState[1] = 0;
        CHECK(inst_jrn_take_up(&resumed, &fio, &fops, JRN_BY_TRIGGER) ==
                  JRN_T_DONE && redoRemoveAnswer == 1 && !redoMarker &&
              !flagRestart && redoRemoves[0] == 1 && redoRemoves[1] == 1,
              "next boot resumes at the pending drive without another restart");
    }

    redo_fixture(0);
    strcpy(redoList, "n|USB\\BROKEN;");
    CHECK_EQ(upg_redo_note(redoIds[0]), 0, "a malformed redo entry refuses a note");
    CHECK(upg_redo_remove() == 0 && redoWrites == 0 && !redoMarker &&
          redoRemoves[0] == 0 && redoRemoves[1] == 0 &&
          strcmp(redoList, "n|USB\\BROKEN;") == 0 &&
          strstr(upgLog, "drives not read or not kept") != NULL,
          "a malformed note makes the scan stop before removals");
    win7Fixture = 0;
}

static void test_rollback_sweep(void)
{
    const char tree[] = "\"C:\\Program Files\\XHCITR64.EXE\" ";
    const char other[] = "\"C:\\Program Files\\OtherTree.exe\" /startup";
    static const struct {
        DWORD Type;
        const char *Check;
    } otherCases[] = {
        { REG_SZ, "REG_SZ with another command is read and kept" },
        { REG_EXPAND_SZ, "REG_EXPAND_SZ with another command is read and kept" }
    };
    LONG errors[] = { ERROR_ACCESS_DENIED, ERROR_MORE_DATA };
    unsigned i;

    sweepOpenError = ERROR_FILE_NOT_FOUND;
    CHECK(upg_op_sweep(NULL) == 1 && sweepQueries == 0 && sweepDeletes == 0,
          "absent Run key needs no sweep");
    sweepOpenError = ERROR_SUCCESS;
    sweepSizeError = ERROR_FILE_NOT_FOUND;
    CHECK(upg_op_sweep(NULL) == 1 && sweepQueries == 1 && sweepDeletes == 0 &&
          sweepHandles == 0, "absent Run value needs no sweep");

    /* Deliberately omit the NUL some registry writers leave out. */
    memset(sweepCommand, 'x', sizeof(sweepCommand));
    memcpy(sweepCommand, tree, strlen(tree));
    sweepBytes = sizeof(sweepCommand);
    sweepSizeError = ERROR_SUCCESS;
    sweepType = REG_BINARY;
    sweepQueries = 0;
    CHECK(upg_op_sweep(NULL) == 1 && sweepQueries == 1 && sweepDeletes == 0 &&
          sweepHandles == 0, "non-string Run value is left without a data read");

    sweepType = REG_EXPAND_SZ;
    sweepQueries = 0;
    CHECK(upg_op_sweep(NULL) == 1 && sweepQueries == 2 &&
          sweepBytesRead == sweepBytes && sweepDeletes == 1 &&
          sweepFlushes == 1 && sweepHandles == 0,
          "long Run string is read whole and xHCI98's value removed durably");

    for (i = 0; i < sizeof(errors) / sizeof(errors[0]); i++) {
        sweepType = REG_SZ;
        sweepSizeError = ERROR_SUCCESS;
        sweepDataError = errors[i];
        sweepQueries = sweepDeletes = sweepFlushes = 0;
        CHECK(upg_op_sweep(NULL) == 0 && sweepQueries == 2 &&
              sweepDeletes == 0 && sweepHandles == 0 &&
              sweepSizeError == ERROR_SUCCESS,
              "Run data read error leaves the rollback sweep pending");
    }

    memcpy(sweepCommand, other, sizeof(other));
    sweepBytes = sizeof(other);
    sweepDataError = ERROR_SUCCESS;
    for (i = 0; i < sizeof(otherCases) / sizeof(otherCases[0]); i++) {
        sweepType = otherCases[i].Type;
        sweepSizeError = ERROR_SUCCESS;
        sweepQueries = sweepDeletes = sweepFlushes = 0;
        sweepBytesRead = 0;
        CHECK(upg_op_sweep(NULL) == 1 && sweepQueries == 2 &&
              sweepBytesRead == sweepBytes && sweepDeletes == 0 &&
              sweepFlushes == 0 && sweepHandles == 0 &&
              sweepSizeError == ERROR_SUCCESS, otherCases[i].Check);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_readiness();
    test_stop_texts();
    test_finish();
    test_take();
    test_facts();
    test_texts();
    test_copy_sort();
    test_key_put();
    test_upgset_scan();
    test_devicepath();
    test_inf();
    test_devices();
    test_names();
    test_tb_steps();
    test_stage1();
    test_stage1_tree_off();
    test_uas_check_and_late();
    test_uas_redo();
    test_removal_routes();
    test_rollback_sweep();
    test_uas_upgrade();
    test_uas_reinstall();
    test_dev_room();
    test_engine();
    test_upgrade_stk_keeps();
    test_upgrade_window();
    test_worker_failures();
    test_optional_cm();
    test_win7_x98_signing();
    test_mixed_upgrade_headings();
    test_cancel_modes();
    test_cancel_during_read();
    test_read_hook_fallback();
    test_9x_upgrade_copy();
    test_upgrade_final_message();
    test_ordinary_window();
    test_unattended_upgrade_window();
    printf("test_upg: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
