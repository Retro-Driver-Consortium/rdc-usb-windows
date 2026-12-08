/* test_left.c - the removal of what an uninstalled xHCI98 leaves behind
 * (src/installer/rdcu_inst_left.c; design record 0002, sections 4.4 and
 * 6.4; task 11.18): each kind of leftover planned and removed, and that
 * nothing shared, nothing of Stor98's or NUSB's and nothing of this
 * project's is ever touched. This project's own suite, not one of
 * xHCI98's.
 *
 * The system is a fixture in memory: keys, values, files and folders,
 * each present, absent or made unreadable; every change a call makes is
 * written to a log of its own, so a test asserts both what is left and
 * what was asked for. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_left.h"

#define P X98_PRESENT
#define U X98_UNREADABLE
#define A X98_ABSENT

#define MAXK 400
#define MAXV 600
#define MAXF 400
#define MAXM 1200

typedef struct FV { char Key[LEFT_PATH]; char Name[64]; char Text[2048]; } FV;
typedef struct FF { char Path[300]; int Dir; int InUse; char Text[4096]; } FF;

typedef struct FIX {
    char Keys[MAXK][LEFT_PATH];
    int NKeys;
    FV Vals[MAXV];
    int NVals;
    FF Files[MAXF];
    int NFiles;
    char Bad[40][300];          /* paths that read as unreadable        */
    int NBad;
    char Stuck[20][300];        /* paths whose removal fails            */
    int NStuck;
    char InfUse[8][64];         /* INF names a device's driver names    */
    int NInfUse;
    int InfUseKnown;            /* 0: InfInUse is NULL                  */
    int Bulk;                   /* extra CDDB entries naming xhci98     */
    int BulkOther;              /* extra CDDB entries naming another    */
    char Mut[MAXM][360];        /* every change asked for               */
    int NMut;
    long CddbUnreadIndex;       /* -1 when every index can be read     */
    char Log[16384];
    int Nt;
    char Alias[300];            /* a folder DirSafe answers 0 for       */
    int HaveSafe;
    char RootBus[4][64];        /* services a PCI root bus names        */
    int NRootBus;
    int NoRootBus;              /* 1: RootBusNames is NULL              */
    char RootBusOnDel[64];      /* named by a root bus once its key goes */
} FIX;

static FIX F;

static int lw(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int eq_i(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0' && lw((unsigned char)*a) == lw((unsigned char)*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int has_i(const char *s, const char *w)
{
    size_t n = strlen(w);

    for (; *s != '\0'; s++) {
        size_t i = 0;

        while (i < n && s[i] != '\0' && lw((unsigned char)s[i]) == lw((unsigned char)w[i])) {
            i++;
        }
        if (i == n) {
            return 1;
        }
    }
    return 0;
}

/* The parent of path (text before the last backslash) equals parent, and
 * the leaf goes to name. */
static int child_of(const char *parent, const char *path, char *name, size_t cap)
{
    const char *b = strrchr(path, '\\');
    size_t n;

    if (b == NULL) {
        return 0;
    }
    n = (size_t)(b - path);
    if (strlen(parent) != n) {
        return 0;
    }
    {
        char head[300];

        memcpy(head, path, n);
        head[n] = '\0';
        if (!eq_i(head, parent)) {
            return 0;
        }
    }
    if (strlen(b + 1) + 1 > cap) {
        return 0;
    }
    strcpy(name, b + 1);
    return 1;
}

static void reset(int nt)
{
    memset(&F, 0, sizeof(F));
    F.Nt = nt;
    F.InfUseKnown = 1;
    F.CddbUnreadIndex = -1;
}

static void key(const char *path)
{
    strcpy(F.Keys[F.NKeys++], path);
}

static void val(const char *k, const char *name, const char *text)
{
    FV *v = &F.Vals[F.NVals++];

    strcpy(v->Key, k);
    strcpy(v->Name, name);
    strcpy(v->Text, text);
    {
        int i;
        int have = 0;

        for (i = 0; i < F.NKeys; i++) {
            if (eq_i(F.Keys[i], k)) {
                have = 1;
            }
        }
        if (!have) {
            key(k);
        }
    }
}

static void file(const char *path, const char *text)
{
    FF *f = &F.Files[F.NFiles++];

    strcpy(f->Path, path);
    if (text != NULL) {
        strcpy(f->Text, text);
    }
}

static void dir(const char *path)
{
    FF *f = &F.Files[F.NFiles++];

    strcpy(f->Path, path);
    f->Dir = 1;
}

static void bad(const char *path)
{
    strcpy(F.Bad[F.NBad++], path);
}

static void stuck(const char *path)
{
    strcpy(F.Stuck[F.NStuck++], path);
}

static int is_bad(const char *a, const char *b)
{
    int i;
    char full[400];

    for (i = 0; i < F.NBad; i++) {
        if (eq_i(F.Bad[i], a)) {
            return 1;
        }
        if (b != NULL) {
            sprintf(full, "%s|%s", a, b);
            if (eq_i(F.Bad[i], full)) {
                return 1;
            }
        }
    }
    return 0;
}

static int is_stuck(const char *a)
{
    int i;

    for (i = 0; i < F.NStuck; i++) {
        if (eq_i(F.Stuck[i], a)) {
            return 1;
        }
    }
    return 0;
}

static void mut(const char *what, const char *a, const char *b)
{
    if (F.NMut < MAXM) {
        sprintf(F.Mut[F.NMut++], "%s %s%s%s", what, a, b != NULL ? "|" : "",
                b != NULL ? b : "");
    }
}

static int find_key(const char *path)
{
    int i;

    for (i = 0; i < F.NKeys; i++) {
        if (eq_i(F.Keys[i], path)) {
            return i;
        }
    }
    return -1;
}

static int find_val(const char *k, const char *name)
{
    int i;

    for (i = 0; i < F.NVals; i++) {
        if (eq_i(F.Vals[i].Key, k) && eq_i(F.Vals[i].Name, name)) {
            return i;
        }
    }
    return -1;
}

static int find_file(const char *path)
{
    int i;

    for (i = 0; i < F.NFiles; i++) {
        if (eq_i(F.Files[i].Path, path)) {
            return i;
        }
    }
    return -1;
}

#define CDDB "SYSTEM\\CurrentControlSet\\Control\\CriticalDeviceDatabase"

static int io_key(void *c, const char *path)
{
    (void)c;
    /* "<path>|key": only the key's own read is unreadable, not its lists */
    if (is_bad(path, "key")) {
        return U;
    }
    if (eq_i(path, CDDB) && (F.Bulk > 0 || F.BulkOther > 0)) {
        return P;
    }
    return find_key(path) >= 0 ? P : A;
}

static int io_value(void *c, const char *k, const char *name, char *buf,
                    size_t cap)
{
    int i;

    (void)c;
    if (is_bad(k, name)) {
        return U;
    }
    i = find_val(k, name);
    if (i < 0) {
        /* a bulk CDDB entry */
        if (eq_i(name, "Service") && strlen(k) > strlen(CDDB) + 1 &&
            (has_i(k, "\\bulk") || has_i(k, "\\other"))) {
            strcpy(buf, has_i(k, "\\bulk") ? "xhci98" : "pci");
            return P;
        }
        return A;
    }
    if (strlen(F.Vals[i].Text) + 1 > cap) {
        return U;
    }
    strcpy(buf, F.Vals[i].Text);
    return P;
}

static int io_valuename(void *c, const char *k, unsigned long idx, char *name,
                        size_t cap)
{
    int i;
    unsigned long n = 0;

    (void)c;
    if (is_bad(k, NULL)) {
        return U;
    }
    for (i = 0; i < F.NVals; i++) {
        if (eq_i(F.Vals[i].Key, k)) {
            if (n == idx) {
                strncpy(name, F.Vals[i].Name, cap - 1);
                name[cap - 1] = '\0';
                return P;
            }
            n++;
        }
    }
    return A;
}

static int io_subkey(void *c, const char *k, unsigned long idx, char *name,
                     size_t cap)
{
    int i;
    unsigned long n = 0;

    (void)c;
    if (is_bad(k, NULL)) {
        return U;
    }
    if (eq_i(k, CDDB)) {
        if ((long)idx == F.CddbUnreadIndex) {
            return U;
        }
        /* the bulk entries come first */
        if (idx < (unsigned long)F.Bulk) {
            sprintf(name, "bulk%lu", idx);
            return P;
        }
        if (idx < (unsigned long)(F.Bulk + F.BulkOther)) {
            sprintf(name, "other%lu", idx - (unsigned long)F.Bulk);
            return P;
        }
        idx -= (unsigned long)(F.Bulk + F.BulkOther);
    }
    for (i = 0; i < F.NKeys; i++) {
        char nm[256];

        if (child_of(k, F.Keys[i], nm, sizeof(nm))) {
            if (n == idx) {
                if (strlen(nm) >= cap) {
                    return U;   /* RegEnumKeyExA returns ERROR_MORE_DATA */
                }
                strcpy(name, nm);
                return P;
            }
            n++;
        }
    }
    return A;
}

static int io_file(void *c, const char *path)
{
    (void)c;
    if (is_bad(path, NULL)) {
        return U;
    }
    return find_file(path) >= 0 ? P : A;
}

static int match(const char *pat, const char *name)
{
    if (pat[0] == '*') {
        size_t n = strlen(pat + 1);
        size_t m = strlen(name);

        return m >= n && eq_i(name + m - n, pat + 1);
    }
    if (strncmp(pat, "oem*", 4) == 0) {
        size_t n = strlen(pat + 4);
        size_t m = strlen(name);

        return m >= n + 3 && has_i(name, "oem") && eq_i(name + m - n, pat + 4) &&
               lw((unsigned char)name[0]) == 'o';
    }
    return eq_i(pat, name);
}

static int io_each(void *c, const char *d, const char *pat,
                   void (*fn)(void *arg, const char *name), void *arg)
{
    int i;
    char nm[80];

    (void)c;
    if (is_bad(d, NULL)) {
        return U;
    }
    for (i = 0; i < F.NFiles; i++) {
        if (!F.Files[i].Dir && child_of(d, F.Files[i].Path, nm, sizeof(nm)) &&
            match(pat, nm)) {
            fn(arg, nm);
        }
    }
    return P;
}

static int io_dirs(void *c, const char *d,
                   void (*fn)(void *arg, const char *name), void *arg)
{
    int i;
    char nm[80];

    (void)c;
    for (i = 0; i < F.NFiles; i++) {
        if (F.Files[i].Dir && child_of(d, F.Files[i].Path, nm, sizeof(nm))) {
            fn(arg, nm);
        }
    }
    return P;
}

static int io_text(void *c, const char *path, char *buf, size_t cap)
{
    int i;

    (void)c;
    /* "<path>|text": only its contents read unreadable, the file is there */
    if (is_bad(path, "text")) {
        return U;
    }
    i = find_file(path);
    if (i < 0 || F.Files[i].Dir) {
        return A;
    }
    if (strlen(F.Files[i].Text) + 1 > cap) {
        return U;
    }
    strcpy(buf, F.Files[i].Text);
    return P;
}

static int io_dirsafe(void *c, const char *d)
{
    (void)c;
    return eq_i(d, F.Alias) ? 0 : 1;
}

/* "rootbus|<service>": that read unreadable */
static int io_rootbus(void *c, const char *svc)
{
    int i;

    (void)c;
    if (is_bad("rootbus", svc)) {
        return U;
    }
    for (i = 0; i < F.NRootBus; i++) {
        if (eq_i(F.RootBus[i], svc)) {
            return 1;
        }
    }
    return 0;
}

static int io_infuse(void *c, const char *name)
{
    int i;

    (void)c;
    for (i = 0; i < F.NInfUse; i++) {
        if (eq_i(F.InfUse[i], name)) {
            return 1;
        }
    }
    if (is_bad(name, NULL)) {
        return U;
    }
    return 0;
}

static int io_delvalue(void *c, const char *k, const char *name)
{
    int i = find_val(k, name);

    (void)c;
    mut("delvalue", k, name);
    if (is_stuck(k) || is_stuck(name)) {
        return 0;
    }
    if (i >= 0) {
        F.Vals[i] = F.Vals[--F.NVals];
    }
    return 1;
}

static int io_setvalue(void *c, const char *k, const char *name, const char *text)
{
    int i = find_val(k, name);

    (void)c;
    mut("setvalue", k, name);
    if (is_stuck(name)) {
        return 0;
    }
    if (i >= 0) {
        strcpy(F.Vals[i].Text, text);
    }
    return 1;
}

static int io_setlist(void *c, const char *k, const char *name, const char *text)
{
    int i = find_val(k, name);

    (void)c;
    mut("setlist", k, name);
    if (is_stuck(k)) {
        return 0;
    }
    if (i >= 0) {
        if (text[0] == '\0') {
            F.Vals[i] = F.Vals[--F.NVals];
        } else {
            strcpy(F.Vals[i].Text, text);
        }
    }
    return 1;
}

static int io_delkey(void *c, const char *path)
{
    int i;
    int j;
    char nm[256];

    (void)c;
    mut("delkey", path, NULL);
    /* a key that cannot be read cannot be opened to be deleted either */
    if (is_stuck(path) || is_bad(path, NULL)) {
        return 0;
    }
    for (i = 0; i < F.NKeys; i++) {
        if (child_of(path, F.Keys[i], nm, sizeof(nm))) {
            return 0;   /* has a subkey */
        }
    }
    i = find_key(path);
    if (i < 0) {
        return 1;
    }
    for (j = F.NVals - 1; j >= 0; j--) {
        if (eq_i(F.Vals[j].Key, path)) {
            F.Vals[j] = F.Vals[--F.NVals];
        }
    }
    strcpy(F.Keys[i], F.Keys[--F.NKeys]);
    /* a root bus names the service once its key is gone */
    if (F.RootBusOnDel[0] != '\0' &&
        strlen(path) > strlen("SYSTEM\\CurrentControlSet\\Services\\") &&
        eq_i(path + strlen("SYSTEM\\CurrentControlSet\\Services\\"), F.RootBusOnDel)) {
        strcpy(F.RootBus[F.NRootBus++], F.RootBusOnDel);
    }
    return 1;
}

static int io_delinf(void *c, const char *d, const char *name)
{
    char p[360];
    char pnf[360];
    int i;

    (void)c;
    sprintf(p, "%s\\%s", d, name);
    mut("delinf", p, NULL);
    if (is_stuck(p)) {
        return 0;
    }
    i = find_file(p);
    if (i >= 0) {
        F.Files[i] = F.Files[--F.NFiles];
    }
    strcpy(pnf, p);
    strcpy(pnf + strlen(pnf) - 3, "PNF");
    i = find_file(pnf);
    if (i >= 0) {
        F.Files[i] = F.Files[--F.NFiles];
    }
    return 1;
}

static int io_delfile(void *c, const char *path)
{
    int i = find_file(path);

    (void)c;
    mut("delfile", path, NULL);
    if (is_stuck(path)) {
        return 0;
    }
    if (i < 0) {
        return LEFT_GONE;
    }
    if (F.Files[i].InUse) {
        return LEFT_PENDING;
    }
    F.Files[i] = F.Files[--F.NFiles];
    return LEFT_GONE;
}

static int io_deldir(void *c, const char *path)
{
    int i;
    char nm[80];

    (void)c;
    mut("deldir", path, NULL);
    for (i = 0; i < F.NFiles; i++) {
        if (child_of(path, F.Files[i].Path, nm, sizeof(nm))) {
            return 0;
        }
    }
    i = find_file(path);
    if (i >= 0) {
        F.Files[i] = F.Files[--F.NFiles];
    }
    return 1;
}

static void io_log(void *c, const char *line)
{
    (void)c;
    if (strlen(F.Log) + strlen(line) + 2 < sizeof(F.Log)) {
        strcat(F.Log, line);
        strcat(F.Log, "\n");
    }
}

static LEFT_IO io;
static LEFT_PLAN plan;
static LEFT_RESULT res;

static int io_x98_wizard(void *ctx, const char *path)
{
    int i = find_file(path);

    (void)ctx;
    return i >= 0 && strcmp(F.Files[i].Text, "xHCI98 wizard") == 0;
}

static void setio(void)
{
    memset(&io, 0, sizeof(io));
    io.Nt = F.Nt;
    io.Windir = "C:\\WINDOWS";
    io.SysDrive = "C:";
    io.Key = io_key;
    io.Value = io_value;
    io.ValueName = io_valuename;
    io.Subkey = io_subkey;
    io.File = io_file;
    io.Each = io_each;
    io.Dirs = io_dirs;
    io.Text = io_text;
    io.X98Wizard = io_x98_wizard;
    io.InfInUse = F.InfUseKnown ? io_infuse : NULL;
    io.DirSafe = F.HaveSafe ? io_dirsafe : NULL;
    io.RootBusNames = F.NoRootBus ? NULL : io_rootbus;
    io.DelValue = io_delvalue;
    io.SetValue = io_setvalue;
    io.SetList = io_setlist;
    io.DelKey = io_delkey;
    io.DelInf = io_delinf;
    io.DelFile = io_delfile;
    io.DelDir = io_deldir;
    io.Log = io_log;
}

static void do_plan(int verdict)
{
    setio();
    inst_left_plan(&io, verdict, &plan);
}

static void do_run(int listOnly)
{
    setio();
    inst_left_run(&io, &plan, listOnly, &res);
}

static int mutated(const char *needle)
{
    int i;

    for (i = 0; i < F.NMut; i++) {
        if (has_i(F.Mut[i], needle)) {
            return 1;
        }
    }
    return 0;
}

static int in_plan(int kind, const char *path, const char *name)
{
    unsigned long i;

    for (i = 0; i < plan.Count; i++) {
        if (plan.Item[i].Kind == kind &&
            (path == NULL || eq_i(plan.Item[i].Path, path)) &&
            (name == NULL || eq_i(plan.Item[i].Name, name))) {
            return 1;
        }
    }
    return 0;
}

static int kind_count(int kind)
{
    unsigned long i;
    int n = 0;

    for (i = 0; i < plan.Count; i++) {
        if (plan.Item[i].Kind == kind) {
            n++;
        }
    }
    return n;
}

static int has_key(const char *p)
{
    return find_key(p) >= 0;
}

static int has_val(const char *k, const char *n)
{
    return find_val(k, n) >= 0;
}

static int has_file(const char *p)
{
    return find_file(p) >= 0;
}

#define SVC "SYSTEM\\CurrentControlSet\\Services\\"
#define USBK "System\\CurrentControlSet\\Services\\USB"
#define RECK "Software\\xhci98"
#define ARPK "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\xhci98"
#define RUNK "Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define DEVK "Software\\Microsoft\\Windows\\CurrentVersion"

#define XINF "[Version]\r\nProvider = \"Yeo Kheng Meng\"\r\n[X.Services]\r\nAddService = xhci98, 2, Xhci.AddService\r\n"
#define RINF "[Version]\r\nProvider = \"Retro Driver Consortium\"\r\n[X.Services]\r\nAddService = rdcuxhci, 2, Rdc.AddService\r\n"

/* A system holding every kind of leftover, and every shared or foreign
 * item beside it. */
static void full_nt(void)
{
    reset(1);
    /* xHCI98's */
    key(CDDB);
    val(RUNK, "xHCI98 USB Tree", "\"C:\\XHCI98\\XHCITR.EXE\" /tray");
    key(SVC "xhci98");
    key(SVC "xhci98\\Parameters");
    key(SVC "xhciuas");
    key(SVC "xhcihlpr");
    key(SVC "xhcimark");
    key(SVC "xhcimark\\Parameters");
    key(SVC "xhcimark\\Marks");
    key(SVC "xhcimark\\Stor98");            /* Stor98's: stays */
    key(SVC "xhcipfw");
    val(CDDB "\\pci#cc_0c0340", "Service", "xhcicm");
    val(CDDB "\\pci#cc_0604", "LowerFilters", "xhcicm\nstorflt\n");
    val(CDDB "\\pci#cc_0108", "Service", "stor98");            /* Stor98's */
    val(CDDB "\\pci#cc_0c0320", "Service", "usbehci");          /* Windows' */
    file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
    file("C:\\WINDOWS\\INF\\oem3.PNF", "");
    file("C:\\WINDOWS\\INF\\xhcicm.inf", XINF);
    file("C:\\WINDOWS\\INF\\oem4.inf", RINF);                   /* this project's */
    file("C:\\WINDOWS\\INF\\oem5.inf", "[Version]\r\nProvider = \"Someone\"\r\n");
    file("C:\\WINDOWS\\System32\\Drivers\\xhci98.sys", "");
    file("C:\\WINDOWS\\System32\\Drivers\\xhciuas.sys", "");
    file("C:\\WINDOWS\\System32\\Drivers\\xhcihlpr.sys", "");
    file("C:\\WINDOWS\\System32\\Drivers\\usbd.sys", "");        /* Windows' */
    file("C:\\WINDOWS\\System32\\usbui.dll", "");                /* Windows' */
    file("C:\\WINDOWS\\System32\\Drivers\\stor98.sys", "");      /* Stor98's */
    file("C:\\WINDOWS\\System32\\Drivers\\rdcuxhci.sys", "");    /* this project's */
    file("C:\\WINDOWS\\system32\\XHCIMARK.EXE", "");
    file("C:\\WINDOWS\\system32\\XHCIMK64.EXE", "");
    dir("C:\\WINDOWS\\system32\\LogFiles");
    dir("C:\\WINDOWS\\system32\\LogFiles\\xhci98");
    file("C:\\WINDOWS\\system32\\LogFiles\\xhci98\\XHCIMARK.LOG", "");
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    file("C:\\XHCI98\\XHCITR64.EXE", "");
    file("C:\\XHCI98\\XHCIINST.LOG", "");                        /* kept */
    file("C:\\XHCI98\\notes.txt", "mine");                       /* the user's */
    dir("C:\\WINDOWS\\XHCI98");
    dir("C:\\WINDOWS\\XHCI98\\0A1B2C3D");
    file("C:\\WINDOWS\\XHCI98\\0A1B2C3D\\XHCIINST.LST",
         "#TAG 0A1B2C3D\nxhci98.sys\nxhci98.inf\nxhci98.cat\nUSBSTOR.INF\nEND\n");
    file("C:\\WINDOWS\\XHCI98\\0A1B2C3D\\xhci98.sys", "");
    file("C:\\WINDOWS\\XHCI98\\0A1B2C3D\\xhci98.inf", "");
    file("C:\\WINDOWS\\XHCI98\\0A1B2C3D\\xhci98.cat", "");
    file("C:\\WINDOWS\\XHCI98\\0A1B2C3D\\USBSTOR.INF", "");      /* NUSB's */
    val(USBK, "XhciInterruptMode", "2");
    val(USBK, "XhciSelectiveSuspend", "1");
    val(USBK, "DisableSelectiveSuspend", "1");                   /* Windows' */
    val(USBK, "RdcUsbInterruptMode", "2");                       /* this project's */
    val(USBK "\\SilentClasses", "0", "x");                       /* shared */
    val(USBK "\\SilentClasses", "3", "y");
    val(ARPK, "DisplayName", "xHCI98 USB 3 drivers 3.6.0.0");
    val("Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\USB20U", "DisplayName", "NUSB");
    val(RECK, "InstallDir", "C:\\XHCI98");
    val(RECK, "TrayFasterNotice", "1");
    val(RECK "\\XhciPfw", "Version", "1");
    val(RECK "\\Takeover", "PCI\\VEN_8086", "done;pci;oem9.inf");
    val(RECK "\\Stor98", "Dir", "C:\\STOR98");                   /* Stor98's */
    val(RECK "\\Storage", "File", "x");                          /* NUSB's, Q39 */
    val(RECK "\\Other\\set1", "Dir", "C:\\OTHER");               /* Q42 */
    val("Software\\RdcUsb", "InstallDir", "C:\\RDCUSB");         /* this project's */
}

/* The items that must stand after any run of full_nt. */
static int protected_stand(void)
{
    return has_val(USBK, "DisableSelectiveSuspend") &&
           has_val(USBK, "RdcUsbInterruptMode") &&
           has_val(USBK "\\SilentClasses", "0") &&
           has_val(USBK "\\SilentClasses", "3") &&
           has_file("C:\\WINDOWS\\System32\\Drivers\\usbd.sys") &&
           has_file("C:\\WINDOWS\\System32\\usbui.dll") &&
           has_file("C:\\WINDOWS\\System32\\Drivers\\stor98.sys") &&
           has_file("C:\\WINDOWS\\System32\\Drivers\\rdcuxhci.sys") &&
           has_file("C:\\WINDOWS\\INF\\oem4.inf") &&
           has_file("C:\\WINDOWS\\INF\\oem5.inf") &&
           has_file("C:\\XHCI98\\XHCIINST.LOG") &&
           has_file("C:\\XHCI98\\notes.txt") &&
           has_file("C:\\WINDOWS\\XHCI98\\0A1B2C3D\\USBSTOR.INF") &&
           has_key(SVC "xhcimark\\Stor98") &&
           has_val(CDDB "\\pci#cc_0108", "Service") &&
           has_val(CDDB "\\pci#cc_0c0320", "Service") &&
           has_val(RECK "\\Stor98", "Dir") &&
           has_val(RECK "\\Storage", "File") &&
           has_val(RECK "\\Other\\set1", "Dir") &&
           has_val("Software\\RdcUsb", "InstallDir") &&
           has_val("Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\USB20U", "DisplayName");
}

static void test_verdict(void)
{
    full_nt();
    do_plan(X98_INSTALLED);
    CHECK_EQ(plan.Count, 0, "installed: nothing planned");
    do_plan(X98_UNREAD);
    CHECK_EQ(plan.Count, 0, "evidence not read: nothing planned");
    reset(1);
    do_plan(X98_NONE);
    CHECK_EQ(plan.Count, 0, "an empty system: nothing planned");
    CHECK_EQ(plan.Unread, 0, "an empty system: nothing unread");
    do_run(0);
    CHECK_EQ(res.Removed + res.Failed + res.Kept + res.Pending, 0,
             "an empty plan changes nothing");
    CHECK_EQ(F.NMut, 0, "an empty plan asks for no change");
}

static void test_plan_sort(void)
{
    reset(1);
    key(CDDB);
    val(CDDB "\\pci#cc_0c0340", "Service", "xhcicm");
    val(CDDB "\\pci#cc_0604", "LowerFilters", "xhcicm");
    val(CDDB "\\pci#cc_0604", "UpperFilters", "xhcicm");
    do_plan(X98_NONE);

    CHECK_EQ(plan.Count, 3, "the plan contains the binding and both filters");
    CHECK(plan.Item[0].Kind == LEFT_CDDB_FILT &&
          strcmp(plan.Item[0].Name, "LowerFilters") == 0 &&
          plan.Item[1].Kind == LEFT_CDDB_FILT &&
          strcmp(plan.Item[1].Name, "UpperFilters") == 0 &&
          plan.Item[2].Kind == LEFT_CDDB_KEY &&
          strcmp(plan.Item[2].Path, CDDB "\\pci#cc_0c0340") == 0,
          "insert at index zero and keep equal kinds in discovery order");
}

static void test_cddb_subkeys(void)
{
    char lRead[64];
    char foreign[sizeof(CDDB "\\") + 100] = CDDB "\\";
    char filtered[sizeof(CDDB "\\") + 255] = CDDB "\\";

    reset(1);
    memset(foreign + strlen(foreign), 'a', 100);
    memset(filtered + strlen(filtered), 'b', 255);
    key(CDDB);
    val(foreign, "Service", "usbehci");
    val(CDDB "\\pci#cc_0c0340", "Service", "xhcicm");
    val(filtered, "LowerFilters", "xhcicm\nstorflt\n");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(plan.Unread, 0, "long CDDB names are readable");
    CHECK(in_plan(LEFT_CDDB_KEY, CDDB "\\pci#cc_0c0340", NULL),
          "an owned entry after a 100-character foreign name is planned");
    CHECK(in_plan(LEFT_CDDB_FILT, filtered, "LowerFilters"),
          "a 255-character key's owned filter is planned with its full path");
    do_run(0);
    CHECK_EQ(res.Unread + res.Failed, 0, "the full CDDB path is readable during removal");
    CHECK(has_key(foreign) && !mutated(foreign),
          "the long foreign entry is untouched");
    CHECK(!has_key(CDDB "\\pci#cc_0c0340"), "the later owned entry is removed");
    CHECK(io_value(NULL, filtered, "LowerFilters", lRead, sizeof(lRead)) == P &&
          strcmp(lRead, "storflt\n") == 0, "only the owned filter is removed");

    reset(1);
    key(CDDB);
    val(CDDB "\\pci#cc_0c0320", "Service", "usbehci");
    F.CddbUnreadIndex = 1;
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(plan.Unread, 1, "an unreadable CDDB subkey still counts");
    CHECK(strstr(F.Log, CDDB " (enumerate subkey index 1)") != NULL,
          "a failed enumeration logs its index");

    reset(1);
    key(CDDB);
    bad(CDDB "|key");
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(plan.Unread, 1, "a failed key open still counts");
    CHECK(strstr(F.Log, CDDB " (open key)") != NULL,
          "a failed key open logs the operation");
}

static void test_nt_kinds(void)
{
    full_nt();
    do_plan(X98_NONE);

    CHECK(in_plan(LEFT_RUN, NULL, "xHCI98 USB Tree"), "the Run value planned");
    CHECK(in_plan(LEFT_SVC, SVC "xhci98", "xhci98"), "service xhci98 planned");
    CHECK(in_plan(LEFT_SVC, SVC "xhciuas", NULL), "service xhciuas planned");
    CHECK(in_plan(LEFT_SVC, SVC "xhcimark", NULL), "the mark service planned");
    CHECK(in_plan(LEFT_SVC, SVC "xhcipfw", NULL), "the filter service planned");
    CHECK(!in_plan(LEFT_SVC, SVC "xhci98x", NULL), "no unlisted service");
    CHECK(in_plan(LEFT_CDDB_KEY, CDDB "\\pci#cc_0c0340", NULL),
          "the entry naming xhcicm planned");
    CHECK(!in_plan(LEFT_CDDB_KEY, CDDB "\\pci#cc_0108", NULL),
          "Stor98's entry not planned");
    CHECK(!in_plan(LEFT_CDDB_KEY, CDDB "\\pci#cc_0c0320", NULL),
          "Windows' entry not planned");
    {
        unsigned long k;
        unsigned long last_svc = 0;
        unsigned long last_file = 0;
        unsigned long first_key = plan.Count;

        for (k = 0; k < plan.Count; k++) {
            if (plan.Item[k].Kind == LEFT_SVC) {
                last_svc = k;
            } else if (plan.Item[k].Kind == LEFT_FILE) {
                last_file = k;
            } else if (plan.Item[k].Kind == LEFT_CDDB_KEY && first_key == plan.Count) {
                first_key = k;
            }
        }
        CHECK(first_key < plan.Count && first_key > last_svc &&
              first_key > last_file,
              "the critical device entries come after the services and files");
    }
    CHECK(in_plan(LEFT_CDDB_FILT, CDDB "\\pci#cc_0604", "LowerFilters"),
          "the filter list naming xhcicm planned");
    CHECK(in_plan(LEFT_INF, "C:\\WINDOWS\\INF", "oem3.inf"), "the staged INF planned");
    CHECK(in_plan(LEFT_INF, "C:\\WINDOWS\\INF", "xhcicm.inf"), "the plain INF planned");
    CHECK(!in_plan(LEFT_INF, "C:\\WINDOWS\\INF", "oem4.inf"), "this project's INF not planned");
    CHECK(!in_plan(LEFT_INF, "C:\\WINDOWS\\INF", "oem5.inf"), "another vendor's INF not planned");
    CHECK(in_plan(LEFT_FILE, "C:\\WINDOWS\\System32\\Drivers\\xhci98.sys", NULL), "driver file planned");
    CHECK(in_plan(LEFT_FILE, "C:\\WINDOWS\\system32\\XHCIMARK.EXE", NULL), "mark program planned");
    CHECK(in_plan(LEFT_FILE, "C:\\WINDOWS\\system32\\XHCIMK64.EXE", NULL), "64-bit mark program planned");
    CHECK(!in_plan(LEFT_FILE, "C:\\WINDOWS\\System32\\Drivers\\usbd.sys", NULL), "usbd.sys not planned");
    CHECK(!in_plan(LEFT_FILE, "C:\\WINDOWS\\System32\\usbui.dll", NULL), "usbui.dll not planned");
    CHECK(in_plan(LEFT_FILE, "C:\\WINDOWS\\system32\\LogFiles\\xhci98\\XHCIMARK.LOG", NULL), "the mark log planned");
    CHECK(in_plan(LEFT_DIR, "C:\\WINDOWS\\system32\\LogFiles\\xhci98", NULL), "its folder planned");
    CHECK(!in_plan(LEFT_DIR, "C:\\WINDOWS\\system32\\LogFiles", NULL), "LogFiles not planned");
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCITR.EXE", NULL), "the Tree in its folder planned");
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LOG", NULL), "the log not planned");
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\notes.txt", NULL), "the user's file not planned");
    CHECK(in_plan(LEFT_FFILE, "C:\\WINDOWS\\XHCI98\\0A1B2C3D\\xhci98.sys", NULL), "a local copy's file planned");
    CHECK(in_plan(LEFT_FFILE, "C:\\WINDOWS\\XHCI98\\0A1B2C3D\\xhci98.cat", NULL), "a file its list names planned");
    CHECK(!in_plan(LEFT_FFILE, "C:\\WINDOWS\\XHCI98\\0A1B2C3D\\USBSTOR.INF", NULL), "NUSB's file its list names not planned");
    CHECK(in_plan(LEFT_DIR, "C:\\WINDOWS\\XHCI98\\0A1B2C3D", NULL), "the copy's folder planned");
    CHECK(in_plan(LEFT_VALUE, USBK, "XhciInterruptMode"), "a setting planned");
    CHECK(in_plan(LEFT_VALUE, USBK, "XhciSelectiveSuspend"), "another setting planned");
    CHECK(!in_plan(LEFT_VALUE, USBK, "DisableSelectiveSuspend"), "Windows' value not planned");
    CHECK(!in_plan(LEFT_VALUE, USBK, "RdcUsbInterruptMode"), "this project's value not planned");
    CHECK_EQ(kind_count(LEFT_VALUE), 2, "two settings and no more");
    CHECK(strstr(F.Log, "xhci98:   was set to 2") != NULL, "a setting's value is said before it goes");
    CHECK(in_plan(LEFT_ARP, ARPK, NULL), "the uninstall entry planned");
    CHECK(in_plan(LEFT_RECVAL, RECK, "InstallDir"), "InstallDir planned");
    CHECK(in_plan(LEFT_RECVAL, RECK, "TrayFasterNotice"), "TrayFasterNotice planned");
    CHECK(in_plan(LEFT_RECKEY, RECK "\\XhciPfw", NULL), "XhciPfw record planned");
    CHECK(in_plan(LEFT_RECKEY, RECK "\\Takeover", NULL), "Takeover planned");
    CHECK(!in_plan(LEFT_RECKEY, RECK "\\Stor98", NULL), "Stor98's record not planned");
    CHECK(!in_plan(LEFT_RECKEY, RECK "\\Storage", NULL), "the storage record not planned");
    CHECK(!in_plan(LEFT_RECKEY, RECK "\\Other", NULL), "the other drivers' sets not planned");
    CHECK(in_plan(LEFT_RECROOT, RECK, NULL), "the record planned");
    CHECK_EQ(kind_count(LEFT_DEVPATH), 0, "no DevicePath entry on NT");
    CHECK_EQ(plan.Unread, 0, "nothing unread");
    CHECK_EQ(plan.Full, 0, "the plan is not full");

    {
        unsigned long i;
        int ordered = 1;

        for (i = 1; i < plan.Count; i++) {
            if (plan.Item[i].Kind < plan.Item[i - 1].Kind) {
                ordered = 0;
            }
        }
        CHECK(ordered, "the items are in the order of their kinds");
    }
    {
        char s[200];

        inst_left_summary(&plan, s, sizeof(s));
        CHECK(strstr(s, "leftovers of an uninstalled xHCI98") != NULL, "the summary says so");
    }
}

static void test_nt_run(void)
{
    full_nt();
    do_plan(X98_NONE);
    do_run(0);

    CHECK_EQ(res.Failed, 0, "nothing failed");
    CHECK(protected_stand(), "every shared, foreign and own item stands");
    CHECK(!has_val(RUNK, "xHCI98 USB Tree"), "the Run value gone");
    CHECK(!has_key(SVC "xhci98"), "service xhci98 gone");
    CHECK(!has_key(SVC "xhci98\\Parameters"), "its Parameters gone");
    CHECK(!has_key(SVC "xhciuas"), "service xhciuas gone");
    CHECK(!has_key(SVC "xhcipfw"), "the filter service gone");
    CHECK(has_key(SVC "xhcimark"), "the mark service kept: it holds Stor98's record");
    CHECK(!has_key(SVC "xhcimark\\Parameters"), "the mark service's Parameters gone");
    CHECK(!has_key(SVC "xhcimark\\Marks"), "its Marks gone");
    CHECK(!has_key(CDDB "\\pci#cc_0c0340"), "the entry naming xhcicm gone");
    CHECK(has_val(CDDB "\\pci#cc_0604", "LowerFilters"), "the filter list stays");
    {
        char t[100];

        t[0] = '\0';
        io_value(NULL, CDDB "\\pci#cc_0604", "LowerFilters", t, sizeof(t));
        CHECK(strcmp(t, "storflt\n") == 0, "xhcicm out of the list, the other name kept");
    }
    CHECK(!has_file("C:\\WINDOWS\\INF\\oem3.inf"), "the staged INF gone");
    CHECK(!has_file("C:\\WINDOWS\\INF\\oem3.PNF"), "its .PNF gone");
    CHECK(!has_file("C:\\WINDOWS\\INF\\xhcicm.inf"), "the plain INF gone");
    CHECK(!has_file("C:\\WINDOWS\\System32\\Drivers\\xhci98.sys"), "xhci98.sys gone");
    CHECK(has_file("C:\\WINDOWS\\system32\\XHCIMARK.EXE") &&
              has_file("C:\\WINDOWS\\system32\\XHCIMK64.EXE"),
          "the mark programs kept: their service stays, holding Stor98's record");
    CHECK(!mutated("delfile C:\\WINDOWS\\system32\\XHCIMARK.EXE") &&
              !mutated("delfile C:\\WINDOWS\\system32\\XHCIMK64.EXE"),
          "and their deletion is not asked for");
    CHECK(!has_file("C:\\WINDOWS\\system32\\LogFiles\\xhci98"), "the log folder gone");
    CHECK(has_file("C:\\WINDOWS\\system32\\LogFiles"), "LogFiles stays");
    CHECK(!has_file("C:\\XHCI98\\XHCITR.EXE"), "the Tree gone");
    CHECK(has_file("C:\\XHCI98"), "the folder stays: it holds the log and a user's file");
    CHECK(!has_file("C:\\WINDOWS\\XHCI98\\0A1B2C3D\\xhci98.sys"), "the local copy's file gone");
    CHECK(has_file("C:\\WINDOWS\\XHCI98\\0A1B2C3D"), "the copy's folder stays: NUSB's file is in it");
    CHECK(!has_val(USBK, "XhciInterruptMode"), "the setting gone");
    CHECK(!has_val(USBK, "XhciSelectiveSuspend"), "the other setting gone");
    CHECK(!has_key(ARPK), "the uninstall entry gone");
    CHECK(!has_val(RECK, "TrayFasterNotice"), "TrayFasterNotice gone");
    CHECK(has_val(RECK, "InstallDir"), "InstallDir kept: its folder is still there");
    CHECK(!has_key(RECK "\\XhciPfw"), "XhciPfw gone");
    CHECK(!has_key(RECK "\\Takeover"), "Takeover gone");
    CHECK(has_key(RECK), "the record stays: Stor98, storage and sets are in it");
    CHECK(res.Kept > 0, "what was kept is counted");

    /* the same again: nothing more to remove */
    F.NMut = 0;
    do_plan(X98_NONE);
    {
        unsigned long before = plan.Count;

        do_run(0);
        CHECK(protected_stand(), "a second run leaves them standing too");
        CHECK(before < 12, "a second plan holds little");
    }
    CHECK(!mutated("usbd") && !mutated("silentclasses") && !mutated("stor98") &&
              !mutated("usbui") && !mutated("rdcu") && !mutated("oem4") && !mutated("oem5") &&
              !mutated("USBSTOR") && !mutated("XHCIINST.LOG") && !mutated("notes.txt") &&
              !mutated("DisableSelective") && !mutated("\\Other") && !mutated("\\Storage"),
          "the second run asked for no change to a shared item");
}

static void test_never_asked(void)
{
    int i;
    int bad_ = 0;

    full_nt();
    do_plan(X98_NONE);
    do_run(0);
    for (i = 0; i < F.NMut; i++) {
        const char *m = F.Mut[i];

        if (has_i(m, "usbd") || has_i(m, "silentclasses") || has_i(m, "usbui") ||
            has_i(m, "stor98.sys") || has_i(m, "\\Stor98") || has_i(m, "rdcu") ||
            has_i(m, "oem4") || has_i(m, "oem5") || has_i(m, "USBSTOR") ||
            has_i(m, "XHCIINST.LOG") || has_i(m, "notes.txt") ||
            has_i(m, "DisableSelectiveSuspend") || has_i(m, "\\Other") ||
            has_i(m, "\\Storage") || has_i(m, "pci#cc_0108") ||
            has_i(m, "pci#cc_0c0320") || has_i(m, "USB20U")) {
            bad_ = 1;
            printf("asked: %s\n", m);
        }
        /* nothing deleted from Services\USB but by a listed name */
        if (strncmp(m, "delkey System\\CurrentControlSet\\Services\\USB", 45) == 0) {
            bad_ = 1;
        }
    }
    CHECK(!bad_, "no change was asked for any shared, foreign or own item");
    CHECK(F.NMut > 20, "and many were asked for");
}

static void test_plan_poisoned(void)
{
    /* A plan whose items were tampered with: the run's own checks refuse. */
    full_nt();
    do_plan(X98_NONE);
    plan.Count = 0;
    strcpy(plan.Item[0].Path, "C:\\WINDOWS\\System32\\Drivers\\usbd.sys");
    plan.Item[0].Kind = LEFT_FILE;
    plan.Item[0].Name[0] = '\0';
    strcpy(plan.Item[1].Path, USBK "\\SilentClasses");
    plan.Item[1].Kind = LEFT_SVC;
    strcpy(plan.Item[1].Name, "xhci98");
    strcpy(plan.Item[2].Path, USBK);
    plan.Item[2].Kind = LEFT_VALUE;
    strcpy(plan.Item[2].Name, "DisableSelectiveSuspend");
    strcpy(plan.Item[3].Path, "C:\\WINDOWS\\System32\\Drivers\\stor98.sys");
    plan.Item[3].Kind = LEFT_FFILE;
    strcpy(plan.Item[4].Path, RECK "\\Stor98");
    plan.Item[4].Kind = LEFT_RECKEY;
    strcpy(plan.Item[5].Path, CDDB "\\pci#cc_0108");
    plan.Item[5].Kind = LEFT_CDDB_KEY;
    strcpy(plan.Item[6].Path, "C:\\WINDOWS\\System32\\Drivers\\rdcuxhci.sys");
    plan.Item[6].Kind = LEFT_FILE;
    strcpy(plan.Item[7].Path, USBK);
    plan.Item[7].Kind = LEFT_VALUE;
    strcpy(plan.Item[7].Name, "RdcUsbInterruptMode");
    strcpy(plan.Item[8].Path, RECK);
    plan.Item[8].Kind = LEFT_RECVAL;
    strcpy(plan.Item[8].Name, "Other");
    strcpy(plan.Item[9].Path, "C:\\WINDOWS\\INF\\oem4.inf");
    plan.Item[9].Kind = LEFT_INF;
    strcpy(plan.Item[9].Name, "oem4.inf");
    strcpy(plan.Item[9].Path, "C:\\WINDOWS\\INF");
    plan.Count = 10;
    do_run(0);
    CHECK_EQ(res.Removed, 0, "a tampered plan removes nothing");
    CHECK(protected_stand(), "and every item stands");
    CHECK_EQ(F.NMut, 0, "and no change is even asked for");
}

static void test_9x(void)
{
    reset(0);
    val(RUNK, "xHCI98 USB Tree", "C:\\XHCI98\\XHCITR.EXE /tray");
    key("System\\CurrentControlSet\\Services\\VxD\\XHCIPFW");
    key("System\\CurrentControlSet\\Services\\VxD\\XHCIPFW\\Parameters");
    file("C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD", "");
    file("C:\\WINDOWS\\SYSTEM\\xhcinet.sys", "");
    file("C:\\WINDOWS\\SYSTEM\\USBSTOR.SYS", "");               /* NUSB's, not listed */
    file("C:\\WINDOWS\\SYSTEM32\\DRIVERS\\xhciuas.sys", "");
    file("C:\\WINDOWS\\INF\\OTHER\\oem7.inf", XINF);
    file("C:\\WINDOWS\\INF\\OTHER\\OEM7.PNF", "");
    file("C:\\WINDOWS\\INF\\USBSTOR.INF", "");                  /* NUSB's */
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 11223344\nxhciuas.sys\nxhci98.inf\nUSBSTOR.INF\nUSBSTOR.SYS\nEND\n");
    file("C:\\XHCI98\\xhciuas.sys", "");
    file("C:\\XHCI98\\xhci98.inf", "");
    file("C:\\XHCI98\\USBSTOR.INF", "");                        /* NUSB's: the list names it */
    file("C:\\XHCI98\\USBSTOR.SYS", "");
    val(DEVK, "DevicePath", "%SystemRoot%\\inf;C:\\XHCI98;C:\\OTHER\\DRV");
    val(USBK, "XhciWideMap", "1");
    val(RECK, "InstallDir", "C:\\XHCI98");
    val(RECK "\\Placed9x", "xhcinet.sys", "1");
    val(ARPK, "DisplayName", "xHCI98 USB 3 drivers 3.6.0.0");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_SVC), 0, "no services on 98 SE and ME");
    CHECK_EQ(kind_count(LEFT_CDDB_KEY), 0, "no critical device entries there");
    CHECK(in_plan(LEFT_VXDKEY, NULL, NULL), "the static VxD key planned");
    CHECK(in_plan(LEFT_FILE, "C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD", NULL), "the VxD file planned");
    CHECK(in_plan(LEFT_FILE, "C:\\WINDOWS\\SYSTEM\\xhcinet.sys", NULL), "xhcinet.sys in SYSTEM planned");
    CHECK(!in_plan(LEFT_FILE, "C:\\WINDOWS\\SYSTEM\\USBSTOR.SYS", NULL), "NUSB's file not planned");
    CHECK(in_plan(LEFT_FILE, "C:\\WINDOWS\\SYSTEM32\\DRIVERS\\xhciuas.sys", NULL), "xhciuas.sys planned");
    CHECK(in_plan(LEFT_INF, "C:\\WINDOWS\\INF\\OTHER", "oem7.inf"), "the INF of INF\\OTHER planned");
    CHECK(in_plan(LEFT_DEVPATH, "C:\\XHCI98", NULL), "its DevicePath entry planned");
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\xhciuas.sys", NULL), "a package file planned");
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\USBSTOR.INF", NULL), "the file NUSB has, its list names, not planned");
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\USBSTOR.SYS", NULL), "NUSB's driver not planned");

    do_run(0);
    CHECK_EQ(res.Failed, 0, "nothing failed");
    CHECK(!has_val(RUNK, "xHCI98 USB Tree"), "the Run value gone");
    CHECK(!has_key("System\\CurrentControlSet\\Services\\VxD\\XHCIPFW"), "the VxD key gone");
    CHECK(!has_file("C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD"), "the VxD gone");
    CHECK(!has_file("C:\\WINDOWS\\SYSTEM\\xhcinet.sys"), "xhcinet.sys gone");
    CHECK(has_file("C:\\WINDOWS\\SYSTEM\\USBSTOR.SYS"), "NUSB's file stands");
    CHECK(has_file("C:\\WINDOWS\\INF\\USBSTOR.INF"), "NUSB's INF stands");
    CHECK(has_file("C:\\XHCI98\\USBSTOR.INF") && has_file("C:\\XHCI98\\USBSTOR.SYS"),
          "NUSB's files in the folder stand");
    CHECK(!has_file("C:\\WINDOWS\\INF\\OTHER\\oem7.inf") && !has_file("C:\\WINDOWS\\INF\\OTHER\\OEM7.PNF"),
          "the INF and its .PNF gone");
    {
        char t[600];

        t[0] = '\0';
        io_value(NULL, DEVK, "DevicePath", t, sizeof(t));
        CHECK(strcmp(t, "%SystemRoot%\\inf;C:\\OTHER\\DRV") == 0, "DevicePath loses the one entry and keeps the rest");
    }
    CHECK(!has_val(USBK, "XhciWideMap"), "the setting gone");
    CHECK(has_file("C:\\XHCI98"), "the folder stays: NUSB's files are in it");
    CHECK(has_val(RECK, "InstallDir"), "so the record keeps naming it");
    CHECK(has_key(RECK), "and the record stays");
    CHECK(!has_key(RECK "\\Placed9x"), "Placed9x gone");
    CHECK(!has_key(ARPK), "the uninstall entry gone");
}

static void test_9x_devpath_fails(void)
{
    reset(0);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    val(DEVK, "DevicePath", "C:\\XHCI98;C:\\X");
    val(RECK, "InstallDir", "C:\\XHCI98");
    stuck("DevicePath");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\XHCITR.EXE"), "a folder DevicePath still names keeps its files");
    CHECK(has_file("C:\\XHCI98"), "and itself");
    CHECK(has_val(RECK, "InstallDir"), "and its record");
    CHECK(res.Failed >= 1, "the failure is counted");
}

static void test_whole_folder_removed(void)
{
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR64.EXE", "");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nXHCITR64.EXE\nEND\n");
    val(RECK, "InstallDir", "C:\\XHCI98");
    val(RECK, "MoveFrom", "D:\\OLDTOOLS\\X98");
    dir("D:\\OLDTOOLS");
    dir("D:\\OLDTOOLS\\X98");
    file("D:\\OLDTOOLS\\X98\\XHCITR.EXE", "");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(!has_file("C:\\XHCI98"), "a folder left empty is removed");
    CHECK(!has_file("D:\\OLDTOOLS\\X98"), "the MoveFrom folder too");
    CHECK(has_file("D:\\OLDTOOLS"), "but not its parent");
    CHECK(!has_key(RECK), "and then the record");
    CHECK_EQ(res.Failed, 0, "nothing failed");
}

static void test_folders_refused(void)
{
    static const char *const odd[] = {
        "C:\\", "C:\\WINDOWS", "C:\\WINDOWS\\SYSTEM32", "C:\\WINDOWS\\inf", "C:",
        "relative\\dir", "C:\\a\\..\\b", "C:\\a;b"
    };
    size_t i;

    for (i = 0; i < sizeof(odd) / sizeof(odd[0]); i++) {
        char p[400];

        reset(1);
        val(RECK, "InstallDir", odd[i]);
        sprintf(p, "%s\\XHCITR.EXE", odd[i]);
        file(p, "");
        sprintf(p, "%s\\xhci98.sys", odd[i]);
        file(p, "");
        do_plan(X98_NONE);
        CHECK_EQ(kind_count(LEFT_FFILE), 0, odd[i]);
        CHECK_EQ(kind_count(LEFT_DIR), 0, "no folder planned for an odd record");
    }
}

static void test_unread(void)
{
    full_nt();
    bad(SVC "xhciuas");
    bad(USBK "|XhciSelectiveSuspend");
    bad("C:\\WINDOWS\\System32\\Drivers\\xhcihlpr.sys");
    bad(RECK "\\Takeover");
    do_plan(X98_NONE);
    CHECK(plan.Unread >= 4, "each unreadable item counted");
    CHECK(!in_plan(LEFT_SVC, SVC "xhciuas", NULL), "an unreadable service is not planned");
    CHECK(!in_plan(LEFT_VALUE, USBK, "XhciSelectiveSuspend"), "an unreadable setting is not planned");
    CHECK(!in_plan(LEFT_FILE, "C:\\WINDOWS\\System32\\Drivers\\xhcihlpr.sys", NULL), "an unreadable file is not planned");
    CHECK(!in_plan(LEFT_RECKEY, RECK "\\Takeover", NULL), "an unreadable record is not planned");
    CHECK(in_plan(LEFT_SVC, SVC "xhci98", NULL), "the rest is");
    CHECK(strstr(F.Log, "not read, left alone") != NULL, "said in the log");

    full_nt();
    bad(CDDB);
    do_plan(X98_NONE);
    CHECK(plan.Unread >= 1, "an unreadable CDDB counted");
    CHECK_EQ(kind_count(LEFT_CDDB_KEY), 0, "and none of it planned");

    full_nt();
    bad(RUNK "|xHCI98 USB Tree");
    do_plan(X98_NONE);
    CHECK(plan.Unread >= 1 && !in_plan(LEFT_RUN, NULL, NULL), "an unreadable Run value left");

    full_nt();
    bad("C:\\WINDOWS\\INF");
    do_plan(X98_NONE);
    CHECK(plan.Unread >= 1, "an unreadable INF folder counted");

    /* A removal made after a read that has become unreadable stays undone. */
    full_nt();
    do_plan(X98_NONE);
    bad("C:\\WINDOWS\\System32\\Drivers\\xhci98.sys");
    do_run(0);
    CHECK(has_file("C:\\WINDOWS\\System32\\Drivers\\xhci98.sys"), "a file read as unreadable at the run is kept");
    CHECK(!mutated("Drivers\\xhci98.sys"), "and not asked for");
    CHECK(res.Unread >= 1, "and counted as kept unread (design record 0051)");

    /* Design record 0051: a read that fails at the run is counted as
     * unread in the branches whose other reason is ownership or use. */
    full_nt();
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_RUN, NULL, NULL), "the Run value planned");
    bad(RUNK "|xHCI98 USB Tree");
    do_run(0);
    CHECK(res.Unread >= 1, "the Run value unreadable at the run: unread");

    full_nt();
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_ARP, NULL, NULL), "the uninstall entry planned");
    bad(ARPK "|DisplayName");
    do_run(0);
    CHECK(res.Unread >= 1, "the uninstall entry's name unreadable: unread");
    CHECK(!mutated("Uninstall\\xhci98"), "and the entry not asked to go");
}

/* xHCI98's Tree at login turned off before Setup ran (design record 0002,
 * section 6.4): msconfig's copy of the Run value (2000 to 7), the start-up
 * approval (8 and 10) and the Run- value (98 SE and ME), each planned and
 * removed whether the Tree's program is there or gone, by the upgrade's
 * plan and the leftover offer alike. */
#define OFFK "SOFTWARE\\Microsoft\\Shared Tools\\MSConfig\\startupreg\\" \
             "xHCI98 USB Tree"
#define APPK "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\" \
             "StartupApproved\\Run"
#define OFF9 "Software\\Microsoft\\Windows\\CurrentVersion\\Run-"

static void msconfig_copy(const char *command)
{
    val(OFFK, "key", "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run");
    val(OFFK, "item", "XHCITR64");
    val(OFFK, "hkey", "HKLM");
    val(OFFK, "command", command);
    val(OFFK, "inimapping", "0");
}

static void test_tree_off(void)
{
    int pass;

    for (pass = 0; pass < 4; pass++) {
        /* 0: the program there, the upgrade's plan; 1: gone, the upgrade's
         * plan; 2 and 3: the same, the leftover offer. */
        reset(1);
        msconfig_copy("\"C:\\XHCI98\\XHCITR64.EXE\" /tray");
        if ((pass & 1) == 0) {
            file("C:\\XHCI98\\XHCITR64.EXE", "MZ");
        }
        setio();
        if (pass < 2) {
            inst_left_plan_upgrade(&io, &plan);
        } else {
            inst_left_plan(&io, X98_NONE, &plan);
        }
        CHECK(in_plan(LEFT_RUNOFF, OFFK, ""), "msconfig's copy planned");
        CHECK_EQ(kind_count(LEFT_RUN), 0, "no Run value planned");
        CHECK_EQ(plan.Unread, 0, "everything read");
        do_run(0);
        CHECK(!has_key(OFFK), "msconfig's copy removed, its values with it");
        CHECK_EQ(res.Failed + res.Unread, 0, "nothing failed");
        CHECK(strstr(F.Log, "turned-off Run value") != NULL, "and logged");
    }

    /* 8 and 10: the approval beside xHCI98's Run value goes after it, and
     * alone. */
    reset(1);
    val(RUNK, "xHCI98 USB Tree", "\"C:\\XHCI98\\XHCITR64.EXE\" /tray");
    val(APPK, "xHCI98 USB Tree", "\003\n");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK(in_plan(LEFT_RUN, RUNK, "xHCI98 USB Tree") &&
          in_plan(LEFT_RUN, APPK, "xHCI98 USB Tree"),
          "the Run value and its approval planned");
    do_run(0);
    CHECK(!has_val(RUNK, "xHCI98 USB Tree") &&
          !has_val(APPK, "xHCI98 USB Tree"), "both removed");
    reset(1);
    val(APPK, "xHCI98 USB Tree", "\002\n");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK(in_plan(LEFT_RUN, APPK, "xHCI98 USB Tree"), "an approval alone");
    do_run(0);
    CHECK(!has_val(APPK, "xHCI98 USB Tree"), "removed");

    /* Left: this project's Tree under xHCI98's name, another program, and
     * the approval of a Run value that stays. */
    reset(1);
    msconfig_copy("C:\\RDCUSB\\RDCUTR64.EXE /tray");
    val(RUNK, "xHCI98 USB Tree", "C:\\RDCUSB\\RDCUTR64.EXE /tray");
    val(APPK, "xHCI98 USB Tree", "\002\n");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(kind_count(LEFT_RUNOFF) + kind_count(LEFT_RUN), 0,
             "this project's Tree, turned off or not, and its approval left");
    reset(1);
    msconfig_copy("C:\\Tools\\other.exe");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(kind_count(LEFT_RUNOFF), 0, "another program's copy left");
    /* A copy that changed between the plan and the run is kept. */
    reset(1);
    msconfig_copy("C:\\XHCI98\\XHCITR.EXE /tray");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK(in_plan(LEFT_RUNOFF, OFFK, ""), "planned");
    strcpy(F.Vals[find_val(OFFK, "command")].Text, "C:\\Tools\\other.exe");
    do_run(0);
    CHECK(has_key(OFFK), "a copy no longer xHCI98's at the run is kept");
    /* Unreadable: counted, not planned. */
    reset(1);
    msconfig_copy("C:\\XHCI98\\XHCITR.EXE /tray");
    bad(OFFK "|command");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK(plan.Unread >= 1 && kind_count(LEFT_RUNOFF) == 0,
          "an unreadable copy counted and left");
    /* Not on 98 SE and ME, whose msconfig keeps no such key. */
    reset(0);
    msconfig_copy("C:\\XHCI98\\XHCITR.EXE /tray");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(kind_count(LEFT_RUNOFF), 0, "98 SE and ME: no msconfig key read");

    /* 98 SE and ME: msconfig's Run- value. */
    reset(0);
    val(OFF9, "xHCI98 USB Tree", "C:\\XHCI98\\XHCITR.EXE /tray");
    val(OFF9, "Other", "C:\\Tools\\other.exe");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK(in_plan(LEFT_RUN, OFF9, "xHCI98 USB Tree"), "the Run- value planned");
    do_run(0);
    CHECK(!has_val(OFF9, "xHCI98 USB Tree") && has_val(OFF9, "Other"),
          "removed, the other turned-off value kept");
    reset(1);
    val(OFF9, "xHCI98 USB Tree", "C:\\XHCI98\\XHCITR.EXE /tray");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(kind_count(LEFT_RUN), 0, "NT: no Run- value read");
}

static void test_foreign_values(void)
{
    /* Someone else's Run value under another name, and under xHCI98's name
     * naming this project's Tree or another program. */
    reset(1);
    val(RUNK, "xHCI98 USB Tree", "C:\\RDCUSB\\RDCUTR32.EXE /tray");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_RUN), 0, "this project's Tree under xHCI98's name is not a leftover");
    reset(1);
    val(RUNK, "xHCI98 USB Tree", "C:\\Tools\\other.exe /x");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_RUN), 0, "another program under that name is left");
    reset(1);
    val(RUNK, "xHCI98 USB Tree", "\"C:\\Program Files\\X98\\XHCITR64.EXE\" /tray");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_RUN), 1, "a quoted path to xHCI98's Tree is");
    do_run(0);
    CHECK(!has_val(RUNK, "xHCI98 USB Tree"), "and goes");

    /* An uninstall entry of another name. */
    reset(1);
    val(ARPK, "DisplayName", "Something else");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_ARP), 0, "an uninstall entry not named xHCI98 is left");
}

static void test_services(void)
{
    char foreign[sizeof(SVC "xhcicm\\") + 100] = SVC "xhcicm\\";

    reset(1);
    memset(foreign + strlen(foreign), 'a', 100);
    key(SVC "xhci98");
    val(SVC "xhci98", "DeleteFlag", "1");
    key(SVC "xhcicm");
    key(foreign);
    key(SVC "xhcicm\\Parameters");
    key(SVC "xhcicm\\Enum");
    do_plan(X98_NONE);
    CHECK_EQ(plan.Unread, 0, "the service plan has no unread entries");
    CHECK(!in_plan(LEFT_SVC, SVC "xhci98", NULL), "a service the system deletes at the restart is left");
    CHECK(in_plan(LEFT_SVC, SVC "xhcicm", NULL), "another is planned");
    do_run(0);
    CHECK_EQ(res.Unread, 0, "the long foreign service subkey is readable during removal");
    CHECK(has_key(SVC "xhcicm"), "a service key with a subkey that is not xHCI98's stays");
    CHECK(!has_key(SVC "xhcicm\\Parameters") && !has_key(SVC "xhcicm\\Enum"), "its own subkeys go");
    CHECK(has_key(foreign), "the long foreign key stands");
    CHECK_EQ(res.Failed, 0, "and that is not a failure");
}

static void test_failures_and_pending(void)
{
    full_nt();
    stuck(SVC "xhciuas");
    stuck("C:\\WINDOWS\\System32\\Drivers\\xhci98.sys");
    stuck(USBK "\\x");
    F.Files[find_file("C:\\WINDOWS\\System32\\Drivers\\xhcihlpr.sys")].InUse = 1;
    do_plan(X98_NONE);
    do_run(0);
    CHECK(has_key(SVC "xhciuas"), "a key that cannot be deleted stays");
    CHECK(has_file("C:\\WINDOWS\\System32\\Drivers\\xhci98.sys"), "a file that cannot be deleted stays");
    CHECK(has_file("C:\\WINDOWS\\System32\\Drivers\\xhcihlpr.sys"), "a file in use stays until the restart");
    CHECK(res.Failed >= 2, "failures counted");
    CHECK_EQ(res.Pending, 1, "one deletion left to the restart");
    CHECK(protected_stand(), "the shared items stand");
    CHECK(has_file("C:\\WINDOWS\\System32\\Drivers\\xhciuas.sys") &&
              !mutated("delfile C:\\WINDOWS\\System32\\Drivers\\xhciuas.sys"),
          "the image of a service that could not be deleted is kept, not asked for");
    CHECK(!has_file("C:\\WINDOWS\\system32\\LogFiles\\xhci98\\XHCIMARK.LOG"), "the others go on");

    /* a folder that cannot be emptied keeps its record */
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    stuck("C:\\XHCI98\\XHCITR.EXE");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(has_val(RECK, "InstallDir"), "the record names the folder still there");
    CHECK(has_key(RECK), "and stays");
}

static void test_infs(void)
{
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
    file("C:\\WINDOWS\\INF\\oem6.inf", XINF);
    strcpy(F.InfUse[F.NInfUse++], "oem6.inf");
    bad("C:\\WINDOWS\\INF\\oem8.inf");
    file("C:\\WINDOWS\\INF\\oem8.inf", XINF);
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_INF, NULL, "oem3.inf"), "an INF no device names is planned");
    CHECK(!in_plan(LEFT_INF, NULL, "oem6.inf"), "an INF a device's driver names is kept");
    CHECK(plan.Unread >= 1, "an INF read as unreadable counted");

    reset(1);
    F.InfUseKnown = 0;
    file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_INF), 0, "with no way to know it is unused, no INF is removed");
    CHECK(strstr(F.Log, "not known to be unused") != NULL, "said");

    /* The INF names xhci98 but not by its provider, or is this project's. */
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf", "[Version]\r\nProvider = \"Other\"\r\n[S.Services]\r\nAddService = xhci98, 2, x\r\n");
    file("C:\\WINDOWS\\INF\\oem4.inf", "[Version]\r\nProvider = \"Yeo Kheng Meng\"\r\n[S.Services]\r\nAddService = stor98, 2, x\r\n");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_INF), 0, "provider and service must both be xHCI98's");

    /* Before a UAS drive is re-enumerated (design record 0056, section 11):
     * every INF of xHCI98's counted, the one a device names among them. */
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
    file("C:\\WINDOWS\\INF\\oem6.inf", XINF);
    strcpy(F.InfUse[F.NInfUse++], "oem6.inf");
    setio();
    CHECK_EQ(inst_left_x98_infs(&io), 2, "both of xHCI98's INFs counted, in use or not");
    reset(1);
    file("C:\\WINDOWS\\INF\\oem4.inf", "[Version]\r\nProvider = \"Yeo Kheng Meng\"\r\n[S.Services]\r\nAddService = stor98, 2, x\r\n");
    setio();
    CHECK_EQ(inst_left_x98_infs(&io), 0, "none of xHCI98's: none counted");
    reset(1);
    file("C:\\WINDOWS\\INF\\xhciuas.inf", XINF);
    setio();
    CHECK_EQ(inst_left_x98_infs(&io), 1, "an INF by xHCI98's own name counted too");
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
    file("C:\\WINDOWS\\INF\\oem4.inf", "[Version]\r\nProvider = \"Other\"\r\n[S.Services]\r\nAddService = other, 2, x\r\n");
    setio();
    CHECK(inst_left_inf_is_x98(&io, "C:\\WINDOWS\\INF\\oem3.inf") == 1 &&
          inst_left_inf_is_x98(&io, "C:\\WINDOWS\\INF\\oem4.inf") == 0 &&
          inst_left_inf_is_x98(&io, "C:\\WINDOWS\\INF\\oem9.inf") == 0,
          "an INF read as xHCI98's only when it is; another's or none: not");
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
    bad("C:\\WINDOWS\\INF\\oem8.inf");
    file("C:\\WINDOWS\\INF\\oem8.inf", XINF);
    setio();
    CHECK_EQ(inst_left_x98_infs(&io), -1, "an INF not read: not known");
}

static void test_list_only_and_full(void)
{
    full_nt();
    do_plan(X98_NONE);
    do_run(1);
    CHECK_EQ(F.NMut, 0, "listing changes nothing");
    CHECK(strstr(F.Log, "would remove") != NULL, "and says what it would remove");

    /* more than the list holds */
    reset(1);
    F.Bulk = 800;
    key(CDDB);
    do_plan(X98_NONE);
    CHECK(plan.Full, "a plan past its size says so");
    CHECK_EQ(plan.Count, LEFT_MAX, "and holds as many as it can");
    do_run(0);
    CHECK_EQ(F.NMut, 0, "a full plan removes nothing");

    /* entries past what a tree can hold */
    reset(1);
    F.BulkOther = 25000;
    key(CDDB);
    do_plan(X98_NONE);
    CHECK_EQ(plan.Unread, 1, "an endless list is not read to its end");
    CHECK(strstr(F.Log, CDDB " (too many subkeys)") != NULL,
          "the subkey limit is logged");
}

static void test_predicates(void)
{
    CHECK(inst_left_never_key("System\\CurrentControlSet\\Services\\USB"), "Services\\USB itself");
    CHECK(inst_left_never_key("System\\CurrentControlSet\\Services\\USB\\"), "with a backslash");
    CHECK(inst_left_never_key("System\\CurrentControlSet\\Services\\USB\\SilentClasses"), "SilentClasses");
    CHECK(inst_left_never_key("SYSTEM\\CurrentControlSet\\Services\\silentclasses"), "in any case");
    CHECK(inst_left_never_key("Software\\xhci98\\Stor98"), "Stor98's record");
    CHECK(inst_left_never_key("Software\\xhci98\\Stor98Vxd"), "Stor98Vxd");
    CHECK(inst_left_never_key("Software\\xhci98\\Storage"), "the storage record");
    CHECK(inst_left_never_key("Software\\xhci98\\Other"), "the other drivers' sets");
    CHECK(inst_left_never_key("Software\\xhci98\\Other\\x"), "and below");
    CHECK(inst_left_never_key("SYSTEM\\CurrentControlSet\\Services\\xhcimark\\Stor98"), "Stor98 below the mark service");
    CHECK(inst_left_never_key("Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\USB20U"), "NUSB's entry");
    CHECK(!inst_left_never_key("Software\\xhci98\\Takeover"), "Takeover is not on the list");
    CHECK(!inst_left_never_key(SVC "xhci98"), "nor is xhci98's service");
    CHECK(inst_left_never_file("usbd.sys") && inst_left_never_file("C:\\WINDOWS\\SYSTEM32\\USBUI.DLL"), "Windows' files");
    CHECK(inst_left_never_file("USBSTOR.INF") && inst_left_never_file("usbntmap.sys"), "NUSB's files");
    CHECK(inst_left_never_file("stor98.sys") && inst_left_never_file("S98VSD.VXD") && inst_left_never_file("stor98.inf"), "Stor98's files");
    CHECK(inst_left_never_file("XHCIINST.LOG"), "the log");
    CHECK(inst_left_never_file("rdcuxhci.sys") && inst_left_never_file("RDCUTR32.EXE"), "this project's files");
    CHECK(inst_left_never_file("") && inst_left_never_file("C:\\x\\"), "no name, no file");
    CHECK(!inst_left_never_file("xhci98.sys") && !inst_left_never_file("XHCITR.EXE"), "xHCI98's files are not on it");
    CHECK(inst_left_is_service("XHCI98") && inst_left_is_service("xhcimark"), "xHCI98's services");
    CHECK(!inst_left_is_service("stor98") && !inst_left_is_service("usbhub") && !inst_left_is_service("rdcuxhci"), "no other");
    CHECK(inst_left_is_setting("XhciInterruptMode") && inst_left_is_setting("xhcicmmode"), "settings, any case");
    CHECK(!inst_left_is_setting("DisableSelectiveSuspend") && !inst_left_is_setting("RdcUsbInterruptMode") &&
              !inst_left_is_setting("0") && !inst_left_is_setting("") && !inst_left_is_setting("ReadyAtStart"),
          "not Windows', not this project's, not a SilentClasses name");
}

static void test_review_fixes(void)
{
    static char big[2100];
    char t[2200];
    size_t i;

    /* DevicePath unreadable at the run: the folder keeps its files, and an
     * eight-digit copy under it too. */
    reset(0);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    dir("C:\\XHCI98\\0A1B2C3D");
    file("C:\\XHCI98\\0A1B2C3D\\XHCIINST.LST", "#TAG 1\nxhci98.cat\nEND\n");
    file("C:\\XHCI98\\0A1B2C3D\\xhci98.cat", "");
    val(DEVK, "DevicePath", "C:\\XHCI98");
    val(RECK, "InstallDir", "C:\\XHCI98");
    bad(DEVK "|DevicePath");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\XHCITR.EXE"), "DevicePath unreadable: the Tree stays");
    CHECK(has_file("C:\\XHCI98\\0A1B2C3D\\xhci98.cat"), "and the copy's file");
    CHECK(has_file("C:\\XHCI98\\0A1B2C3D\\XHCIINST.LST"), "and its list");
    CHECK(has_val(RECK, "InstallDir"), "and the record");

    /* a copy folder with no complete list is not taken */
    reset(1);
    dir("C:\\XHCI98");
    dir("C:\\XHCI98\\0A1B2C3D");
    file("C:\\XHCI98\\0A1B2C3D\\xhci98.sys", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\0A1B2C3D\\xhci98.sys", NULL), "an eight-digit folder with no list is left");
    reset(1);
    dir("C:\\XHCI98");
    dir("C:\\XHCI98\\0A1B2C3D");
    file("C:\\XHCI98\\0A1B2C3D\\xhci98.sys", "");
    file("C:\\XHCI98\\0A1B2C3D\\XHCIINST.LST", "#TAG 1\nxhci98.sys\n");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\0A1B2C3D\\xhci98.sys", NULL), "nor one whose list is not complete");

    /* a foreign entry of the longest length stays: no write when xhcicm is
     * not there, and an edit that cannot keep every entry is not made */
    full_nt();
    do_plan(X98_NONE);
    memset(big, 'a', 2046);
    big[2046] = '\n';
    big[2047] = '\0';
    i = (size_t)find_val(CDDB "\\pci#cc_0604", "LowerFilters");
    strcpy(F.Vals[i].Text, big);
    F.NMut = 0;
    do_run(0);
    CHECK(!mutated("setlist"), "no write when xhcicm is already gone from the list");
    CHECK(has_val(CDDB "\\pci#cc_0604", "LowerFilters"), "the foreign entry stands");
    io_value(NULL, CDDB "\\pci#cc_0604", "LowerFilters", t, sizeof(t));
    CHECK(strcmp(t, big) == 0, "unchanged");

    /* DevicePath: no write when it no longer names the folder */
    reset(0);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    val(DEVK, "DevicePath", "C:\\XHCI98;C:\\X");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    {
        int k = find_val(DEVK, "DevicePath");

        strcpy(F.Vals[k].Text, "C:\\X");
    }
    F.NMut = 0;
    do_run(0);
    CHECK(!mutated("setvalue"), "DevicePath not written when it does not name the folder");

    /* the list goes last, and the placement record waits for its file */
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nXHCITR.EXE\nEND\n");
    val(RECK, "InstallDir", "C:\\XHCI98");
    stuck("C:\\XHCI98\\XHCITR.EXE");
    do_plan(X98_NONE);
    {
        unsigned long k;
        int lst = -1;
        int exe = -1;

        for (k = 0; k < plan.Count; k++) {
            if (has_i(plan.Item[k].Path, "XHCIINST.LST")) {
                lst = (int)k;
            }
            if (has_i(plan.Item[k].Path, "XHCITR.EXE")) {
                exe = (int)k;
            }
        }
        CHECK(lst > exe && exe >= 0, "the list is after the files it names in the plan");
    }
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\XHCIINST.LST"), "the list stays while a file is there");
    reset(0);
    file("C:\\WINDOWS\\SYSTEM\\xhcinet.sys", "");
    key(RECK);
    val(RECK "\\Placed9x", "xhcinet.sys", "1");
    stuck("C:\\WINDOWS\\SYSTEM\\xhcinet.sys");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(has_key(RECK "\\Placed9x"), "the placement record stays while its file does");

    /* an unreadable setting is kept, a readable one said as it goes */
    full_nt();
    do_plan(X98_NONE);
    bad(USBK "|XhciInterruptMode");
    F.Log[0] = '\0';
    do_run(0);
    CHECK(has_val(USBK, "XhciInterruptMode"), "a setting that cannot be read at the run stays");
    CHECK(strstr(F.Log, "was set to 1") != NULL, "a setting read at the run is said");
    CHECK(!has_val(USBK, "XhciSelectiveSuspend"), "and goes");

    /* items whose path is not their kind's */
    full_nt();
    val("Software\\RdcUsb", "x", "1");
    key(SVC "rdcuxhci");
    do_plan(X98_NONE);
    plan.Count = 0;
    {
        static const struct { int k; const char *p; const char *n; } bad_[] = {
            { LEFT_SVC, "Software\\RdcUsb", "xhci98" },
            { LEFT_SVC, SVC "rdcuxhci", "xhci98" },
            { LEFT_VXDKEY, "Software\\RdcUsb", "" },
            { LEFT_FFILE, "C:\\RDCUSB\\XHCITR.EXE", "" },
            { LEFT_FFILE, "C:\\WINDOWS\\SYSTEM32\\XHCITR.EXE", "" },
            { LEFT_DIR, "C:\\RDCUSB", "" },
            { LEFT_DIR, "C:\\WINDOWS\\System32", "" },
            { LEFT_FILE, "C:\\RDCUSB\\xhci98.sys", "" },
            { LEFT_FILE, "C:\\WINDOWS\\System32\\Drivers\\rdcuxhci.sys", "" },
            { LEFT_CDDB_KEY, CDDB "\\pci#cc_0c0340\\x", "" },
            { LEFT_CDDB_KEY, "Software\\RdcUsb", "" },
            { LEFT_RUN, "Software\\RdcUsb", "xHCI98 USB Tree" },
            { LEFT_INF, "C:\\RDCUSB", "oem3.inf" },
            { LEFT_RECKEY, "Software\\RdcUsb", "" },
            { LEFT_RECVAL, "Software\\RdcUsb", "InstallDir" },
            { LEFT_ARP, "Software\\RdcUsb", "" },
            { LEFT_VALUE, "Software\\RdcUsb", "x" }
        };

        for (i = 0; i < sizeof(bad_) / sizeof(bad_[0]); i++) {
            plan.Item[i].Kind = bad_[i].k;
            plan.Item[i].Done = 0;
            strcpy(plan.Item[i].Path, bad_[i].p);
            strcpy(plan.Item[i].Name, bad_[i].n);
        }
        plan.Count = sizeof(bad_) / sizeof(bad_[0]);
    }
    F.NMut = 0;
    do_run(0);
    CHECK_EQ(res.Removed, 0, "items out of place remove nothing");
    CHECK_EQ(F.NMut, 0, "and ask for no change");
    CHECK(has_val("Software\\RdcUsb", "x") && has_key(SVC "rdcuxhci"), "this project's records stand");
}

static void test_ownership_rechecks(void)
{
    static const struct { int k; const char *p; const char *n; } alt[] = {
        { LEFT_FFILE, "C:\\XHCI98\\notes.txt", "" },
        { LEFT_INF, "C:\\WINDOWS\\INF", "..\\foreign.inf" },
        { LEFT_INF, "C:\\WINDOWS\\INF", "a/b.inf" },
        { LEFT_INF, "C:\\WINDOWS\\INF", "c:x.inf" }
    };
    size_t i;

    /* a comment that names xHCI98 does not make an INF its own */
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf",
         "[Version]\r\nProvider = \"Other\"\r\n; Provider = \"Yeo Kheng Meng\"\r\n"
         "; AddService = xhci98, 2, x\r\n[S.Services]\r\nAddService = foo, 2, x\r\n");
    file("C:\\WINDOWS\\INF\\oem4.inf",
         "[Version]\r\nProvider = \"Other\"\r\n; Yeo Kheng Meng\r\n"
         "[S.Services]\r\nAddService = xhci98, 2, x\r\n");
    file("C:\\WINDOWS\\INF\\oem6.inf",
         "[Version]\r\nProvider = %Mfg%\r\n[S.Services]\r\nAddService = xhci98, 2, x\r\n"
         "[Strings]\r\nMfg = \"Yeo Kheng Meng\"\r\n");
    file("C:\\WINDOWS\\INF\\oem7.inf",
         "[Version]\r\nProvider = %Mfg%\r\n[S.Services]\r\nAddService = xhci98, 2, x\r\n"
         "[Strings]\r\nMfg = \"Other\"\r\n");
    file("C:\\WINDOWS\\INF\\oem8.inf",
         "[Version]\r\nProvider = \"Yeo Kheng Meng\"\r\n; AddService = xhci98, 2, x\r\n"
         "[S.Services]\r\nAddService = foo, 2, x\r\n");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_INF, NULL, "oem3.inf") && !in_plan(LEFT_INF, NULL, "oem4.inf"),
          "comments do not make an INF xHCI98's");
    CHECK(!in_plan(LEFT_INF, NULL, "oem8.inf"), "a service named in a comment is not a service");
    CHECK(in_plan(LEFT_INF, NULL, "oem6.inf"), "a provider given by a string is read");
    CHECK(!in_plan(LEFT_INF, NULL, "oem7.inf"), "and one given by another string is not xHCI98's");

    /* an altered plan: a file no list or table names, a name that climbs */
    full_nt();
    do_plan(X98_NONE);
    plan.Count = 0;
    for (i = 0; i < sizeof(alt) / sizeof(alt[0]); i++) {
        plan.Item[i].Kind = alt[i].k;
        plan.Item[i].Done = 0;
        strcpy(plan.Item[i].Path, alt[i].p);
        strcpy(plan.Item[i].Name, alt[i].n);
    }
    plan.Count = sizeof(alt) / sizeof(alt[0]);
    F.NMut = 0;
    do_run(0);
    CHECK_EQ(F.NMut, 0, "an altered plan asks for no change");
    CHECK(has_file("C:\\XHCI98\\notes.txt"), "the user's file stands");

    /* a file the list names is removed only while the list names it */
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nextra.dat\nEND\n");
    file("C:\\XHCI98\\extra.dat", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\extra.dat", NULL), "a file its list names is planned");
    {
        int k = find_file("C:\\XHCI98\\XHCIINST.LST");

        strcpy(F.Files[k].Text, "#TAG 1\nEND\n");
    }
    F.NMut = 0;
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\extra.dat"), "and kept when the list no longer names it");

    /* a listed file that cannot be read keeps the list */
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nextra.dat\nEND\n");
    file("C:\\XHCI98\\extra.dat", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    bad("C:\\XHCI98\\extra.dat");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LST", NULL), "an unread listed file keeps the list out of the plan");
    /* and at the run: a listed file planned, then failing its ownership
     * check (the list no longer names it) or its read, keeps the list */
    for (i = 0; i < 2; i++) {
        reset(1);
        dir("C:\\XHCI98");
        file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nextra.dat\nEND\n");
        file("C:\\XHCI98\\extra.dat", "");
        val(RECK, "InstallDir", "C:\\XHCI98");
        do_plan(X98_NONE);
        CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LST", NULL) &&
              in_plan(LEFT_FFILE, "C:\\XHCI98\\extra.dat", NULL), "the list and its file are planned");
        if (i == 0) {
            strcpy(F.Files[find_file("C:\\XHCI98\\XHCIINST.LST")].Text, "#TAG 1\nEND\n");
        } else {
            bad("C:\\XHCI98\\extra.dat");
        }
        F.NMut = 0;
        do_run(0);
        CHECK(has_file("C:\\XHCI98\\extra.dat"), i == 0 ? "a file its list no longer names stays" : "a listed file read as unreadable stays");
        CHECK(has_file("C:\\XHCI98\\XHCIINST.LST") && !mutated("delfile C:\\XHCI98\\XHCIINST.LST"),
              i == 0 ? "and the list is kept, not asked for" : "and so is the list, not asked for");
        CHECK(has_val(RECK, "InstallDir"), "and the record that finds the folder again");
    }
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nextra.dat\n");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LST", NULL), "an incomplete list is kept");
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCITR.EXE", NULL), "the known files go");

    /* the placement record waits for a file that could not be read */
    reset(0);
    file("C:\\WINDOWS\\SYSTEM\\xhcinet.sys", "");
    key(RECK);
    val(RECK "\\Placed9x", "xhcinet.sys", "1");
    bad("C:\\WINDOWS\\SYSTEM\\xhcinet.sys");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(has_key(RECK "\\Placed9x"), "the placement record stays when its file was not read");

    /* an eight-digit copy that DevicePath names gets its entry removed */
    reset(0);
    dir("C:\\XHCI98");
    dir("C:\\XHCI98\\0A1B2C3D");
    file("C:\\XHCI98\\0A1B2C3D\\XHCIINST.LST", "#TAG 1\nxhci98.cat\nEND\n");
    file("C:\\XHCI98\\0A1B2C3D\\xhci98.cat", "");
    val(DEVK, "DevicePath", "C:\\XHCI98\\0A1B2C3D;C:\\KEEP");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_DEVPATH, "C:\\XHCI98\\0A1B2C3D", NULL), "the copy's search path entry planned");
    do_run(0);
    CHECK(!has_file("C:\\XHCI98\\0A1B2C3D"), "the copy folder is removed");
    {
        char t[200];

        io_value(NULL, DEVK, "DevicePath", t, sizeof(t));
        CHECK(strcmp(t, "C:\\KEEP") == 0, "and only its entry went");
    }

    /* an INF's .PNF beside a package INF goes with it */
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\xhci98.inf", XINF);
    file("C:\\XHCI98\\xhci98.PNF", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(!has_file("C:\\XHCI98\\xhci98.PNF") && !has_file("C:\\XHCI98\\xhci98.inf"), "the .PNF goes with its INF");
    CHECK(!has_file("C:\\XHCI98"), "and the folder");

    /* a record key that cannot be read at the run stays */
    reset(1);
    val(RECK, "TrayFasterNotice", "1");
    key(RECK "\\Takeover");
    do_plan(X98_NONE);
    bad(RECK "\\Takeover");
    do_run(0);
    CHECK(has_key(RECK "\\Takeover"), "an unreadable record key stays");
    CHECK(!mutated("delkey Software\\xhci98\\Takeover"), "and is not asked for");

    /* a folder the system says is an alias of a protected one */
    reset(1);
    F.HaveSafe = 1;
    strcpy(F.Alias, "D:\\Link");
    val(RECK, "InstallDir", "D:\\Link");
    dir("D:\\Link");
    file("D:\\Link\\XHCITR.EXE", "");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_FFILE), 0, "a folder DirSafe refuses is not planned");
    F.HaveSafe = 0;
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_FFILE), 1, "and planned without that answer");
    F.HaveSafe = 1;
    do_run(0);
    CHECK(has_file("D:\\Link\\XHCITR.EXE"), "and refused again at the run");
}

static void test_inf_folder_list_rechecks(void)
{
    static const char *const listText[] = {
        "#TAG 1\nEND\n", "#TAG 1\nextra.dat\nEND\n"
    };
    size_t i;

    /* ids and provider only where they count */
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf",
         "[Version]\r\nProvider=\"Other\"\r\n[Strings]\r\nProvider=\"Yeo Kheng Meng\"\r\n"
         "Description=\"USB\\XHCI98_ROOT_HUB\"\r\n");
    file("C:\\WINDOWS\\INF\\oem4.inf",
         "[Version]\r\nProvider=\"Yeo Kheng Meng and others\"\r\n[S.Services]\r\nAddService = xhci98, 2, x\r\n");
    file("C:\\WINDOWS\\INF\\oem5.inf",
         "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[S.Services]\r\nAddService = xhci98, 2, x\r\n"
         "AddService = stor98, 2, y\r\n");
    file("C:\\WINDOWS\\INF\\oem6.inf",
         "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[Strings]\r\nMfg=\"x\"\r\n"
         "[Manufacturer]\r\n%Mfg%=M,NTx86\r\n[M.NTx86]\r\n%D%=X,USB\\XHCI98_HUB\r\n[Strings.0409]\r\nD=\"hub\"\r\n");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_INF), 1, "only the INF whose provider and ids count is planned");
    CHECK(in_plan(LEFT_INF, NULL, "oem6.inf"), "that is the one with the real id");

    /* the copy folder itself must pass DirSafe, before and after the plan */
    reset(1);
    dir("C:\\XHCI98");
    dir("C:\\XHCI98\\0A1B2C3D");
    file("C:\\XHCI98\\0A1B2C3D\\XHCIINST.LST", "#TAG 1\nxhci98.cat\nEND\n");
    file("C:\\XHCI98\\0A1B2C3D\\xhci98.cat", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    F.HaveSafe = 1;
    strcpy(F.Alias, "C:\\XHCI98\\0A1B2C3D");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\0A1B2C3D\\xhci98.cat", NULL), "a copy folder DirSafe refuses is not planned");
    F.HaveSafe = 0;
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\0A1B2C3D\\xhci98.cat", NULL), "and is without that answer");
    F.HaveSafe = 1;
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\0A1B2C3D\\xhci98.cat"), "refused again at the run, though its parent is fine");

    /* the list stays when it can no longer be read whole */
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nextra.dat\nEND\n");
    file("C:\\XHCI98\\extra.dat", "");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LST", NULL), "the list is planned");
    bad("C:\\XHCI98\\XHCIINST.LST");
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\XHCIINST.LST") && has_file("C:\\XHCI98\\extra.dat"),
          "a list read as unreadable at the run stays, and so does the file it names");

    /* the list's text unreadable at the run while the file reads present:
     * with only known files beside it, and with a file it names */
    for (i = 0; i < 2; i++) {
        reset(1);
        dir("C:\\XHCI98");
        file("C:\\XHCI98\\XHCIINST.LST", listText[i]);
        file("C:\\XHCI98\\extra.dat", "");
        file("C:\\XHCI98\\XHCITR.EXE", "");
        val(RECK, "InstallDir", "C:\\XHCI98");
        do_plan(X98_NONE);
        CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LST", NULL), "the list is planned");
        bad("C:\\XHCI98\\XHCIINST.LST|text");
        CHECK_EQ(io_file(NULL, "C:\\XHCI98\\XHCIINST.LST"), P, "the list's file still reads present");
        F.NMut = 0;
        do_run(0);
        CHECK(has_file("C:\\XHCI98\\XHCIINST.LST") && !mutated("delfile C:\\XHCI98\\XHCIINST.LST"),
              i == 0 ? "a list whose text cannot be read stays, not asked for" :
                       "a list whose text cannot be read stays, beside a file it names");
        CHECK(has_file("C:\\XHCI98\\extra.dat"), "a file only the list names stays");
        CHECK(has_val(RECK, "InstallDir"), "and so does the record that finds the folder");
    }

    /* the list replaced by an incomplete one after the plan */
    reset(1);
    dir("C:\\XHCI98");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nextra.dat\nEND\n");
    file("C:\\XHCI98\\extra.dat", "");
    file("C:\\XHCI98\\XHCITR.EXE", "");
    val(RECK, "InstallDir", "C:\\XHCI98");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LST", NULL), "the list is planned");
    strcpy(F.Files[find_file("C:\\XHCI98\\XHCIINST.LST")].Text, "#TAG 1\nextra.dat\n");
    F.NMut = 0;
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\XHCIINST.LST") && !mutated("delfile C:\\XHCI98\\XHCIINST.LST"),
          "a list no longer complete at the run stays, not asked for");
    CHECK(has_file("C:\\XHCI98\\extra.dat") && !mutated("delfile C:\\XHCI98\\extra.dat"),
          "and the file it names stays");

    /* a list that names itself still goes last: all of it when every file
     * goes, and it stays when a file it names does not */
    for (i = 0; i < 2; i++) {
        reset(1);
        dir("C:\\XHCI98");
        file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\nXHCIINST.LST\nextra.dat\nEND\n");
        file("C:\\XHCI98\\extra.dat", "");
        val(RECK, "InstallDir", "C:\\XHCI98");
        do_plan(X98_NONE);
        if (i == 1) {
            bad("C:\\XHCI98\\extra.dat");
        }
        F.NMut = 0;
        do_run(0);
        if (i == 0) {
            CHECK(!has_file("C:\\XHCI98\\extra.dat") && !has_file("C:\\XHCI98\\XHCIINST.LST") &&
                  !has_file("C:\\XHCI98"), "a self-naming list goes with its files and the folder");
        } else {
            CHECK(has_file("C:\\XHCI98\\XHCIINST.LST") && !mutated("delfile C:\\XHCI98\\XHCIINST.LST"),
                  "a self-naming list stays while a file it names does, not asked for");
        }
    }
}

/* An INF is xHCI98's only by its directives: the provider of [Version], and
 * an AddService of a .Services section or a model line's id. Each text
 * below has the exact provider and no such directive. */
static const char *const notOurs[] = {
    /* a description quoting an id: a string, a value, a model's description */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[Strings]\r\nDesc=\"USB\\XHCI98_ROOT_HUB\"\r\n",
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.Dev]\r\nDriverDesc=\"USB\\XHCI98_ROOT_HUB\"\r\n",
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[Manufacturer]\r\n%Mfg%=M\r\n[M]\r\n"
        "\"USB\\XHCI98_ROOT_HUB\"=X.Dev,PCI\\VEN_1234&DEV_5678\r\n",
    /* an id as a registry entry's data */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.AddReg]\r\nHKR,,HubId,,\"USB\\XHCI98_ROOT_HUB\"\r\n",
    /* an AddService as a data string, in any section */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.AddReg]\r\nHKR,,Note,,\"AddService=xhci98,2,x\"\r\n",
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.Services]\r\nHKR,,Note,,\"AddService=xhci98,2,x\"\r\n",
    /* an AddService outside a .Services section, or as a string's name */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.AddReg]\r\nAddService=xhci98,2,x\r\n",
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[Strings]\r\nAddService=xhci98\r\n",
    /* an id outside a model section, or a model's install section */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[M]\r\n%D%=X.Dev,USB\\XHCI98_HUB\r\n",
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[Manufacturer]\r\n%Mfg%=M\r\n[M]\r\n"
        "%D%=USB\\XHCI98_HUB,PCI\\VEN_1234&DEV_5678\r\n",
    /* a line that goes on from one ended in a backslash */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.Services]\r\nHKR,,Note,,\"a\" \\\r\nAddService=xhci98,2,x\r\n",
    /* a service whose name only begins as xHCI98's does */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.Services]\r\nAddService=xhci98x,2,x\r\n"
};

/* And texts with xHCI98's directives that are still not its: a line not
 * read whole that may hide another provider, or Stor98 or this project
 * named in a comment. */
static const char *const notWhole[] = {
    /* a continued line before a localized provider that differs */
    "[Version]\r\nProvider=%P%\r\n[X.Services]\r\nAddService=xhci98,2,X\r\n"
        "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\nD=\"base\"\r\n"
        "[Strings.0407]\r\nD=other\\\r\n text\r\nP=\"Other\"\r\n",
    /* the differing provider itself continued */
    "[Version]\r\nProvider=%P%\r\n[X.Services]\r\nAddService=xhci98,2,X\r\n"
        "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\n[Strings.0407]\r\nP=\"Oth\\\r\ner\"\r\n",
    /* a header not closed before it */
    "[Version]\r\nProvider=%P%\r\n[X.Services]\r\nAddService=xhci98,2,X\r\n"
        "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\n[Strings.0407\r\nP=\"Other\"\r\n",
    /* Stor98 and this project, each in a comment only */
    XINF "; Stor98\r\n",
    XINF "; Retro Driver Consortium\r\n",
    /* lines ended by a carriage return alone, hiding a differing provider */
    "[Version]\r\nProvider=%P%\r\n[X.Services]\r\nAddService=xhci98,2,X\r\n"
        "[Strings]\nP=\"Yeo Kheng Meng\"\nD=ignored\r[Strings.0407]\rP=\"Other\"\n",
    /* the directive after an end-of-file mark */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.Services]\r\n\032\r\nAddService=xhci98,2,x\r\n",
    /* the mark inside a comment, on a line of its own and after a directive */
    "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n;\032\r\n[X.Services]\r\nAddService=xhci98,2,x\r\n",
    "[Version]\r\nProvider=\"Yeo Kheng Meng\" ; v\032\r\n[X.Services]\r\nAddService=xhci98,2,x\r\n"
};

/* A provider other than xHCI98's, with its directive. */
#define FOREIGN_INF "[Version]\r\nProvider=\"Other\"\r\n[X.Services]\r\nAddService=xhci98,2,x\r\n"

#define N_NOT_OURS (sizeof(notOurs) / sizeof(notOurs[0]))
#define N_INF_CASES (N_NOT_OURS + sizeof(notWhole) / sizeof(notWhole[0]))

static const char *inf_case(size_t i)
{
    return i < N_NOT_OURS ? notOurs[i] : notWhole[i - N_NOT_OURS];
}

static void test_inf_directives(void)
{
    char what[120];
    size_t i;

    for (i = 0; i < N_INF_CASES; i++) {
        reset(1);
        file("C:\\WINDOWS\\INF\\oem3.inf", inf_case(i));
        do_plan(X98_NONE);
        sprintf(what, "a text that is not xHCI98's INF is not planned (%u)", (unsigned)i);
        CHECK_EQ(kind_count(LEFT_INF), 0, what);
    }

    /* the directives that count: an AddService, a model line's hardware or
     * compatible id under a decorated model section, a provider by string */
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
    file("C:\\WINDOWS\\INF\\oem4.inf",
         "[Version]\r\nProvider=%P%\r\n[Manufacturer]\r\n%Mfg%=M,NTx86.6.0\r\n"
         "[M.NTx86.6.0]\r\n%D%=X.Dev,PCI\\VEN_1234&DEV_5678,USB\\XHCI98_ROOT_HUB\r\n"
         "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\nMfg=\"m\"\r\nD=\"d\"\r\n");
    file("C:\\WINDOWS\\INF\\oem5.inf",
         "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\n[X.Dev.NTx86.Services]\r\n"
         "AddService=xhcicm,,Cm.AddService ; the filter\r\n");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_INF, NULL, "oem3.inf"), "an AddService of xhci98 is xHCI98's");
    CHECK(in_plan(LEFT_INF, NULL, "oem4.inf"), "a model's compatible id is xHCI98's");
    CHECK(in_plan(LEFT_INF, NULL, "oem5.inf"), "an AddService of a decorated .Services section is");

    /* a provider line of a [Strings] token defined twice, once otherwise */
    reset(1);
    file("C:\\WINDOWS\\INF\\oem3.inf",
         "[Version]\r\nProvider=%P%\r\n[X.Services]\r\nAddService=xhci98,2,x\r\n"
         "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\n[Strings.0407]\r\nP=\"Other\"\r\n");
    file("C:\\WINDOWS\\INF\\oem4.inf",
         "[Version]\r\nProvider=\"Yeo Kheng Meng\"\r\nProvider=\"Other\"\r\n"
         "[X.Services]\r\nAddService=xhci98,2,x\r\n");
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_INF), 0, "a provider that may read otherwise is not xHCI98's");

    /* a genuine INF planned, its text then replaced: nothing is deleted */
    for (i = 0; i < N_INF_CASES; i++) {
        reset(1);
        file("C:\\WINDOWS\\INF\\oem3.inf", XINF);
        do_plan(X98_NONE);
        CHECK(in_plan(LEFT_INF, NULL, "oem3.inf"), "the genuine INF is planned");
        strcpy(F.Files[find_file("C:\\WINDOWS\\INF\\oem3.inf")].Text, inf_case(i));
        F.NMut = 0;
        do_run(0);
        sprintf(what, "an INF whose text is no longer xHCI98's stays, not asked for (%u)", (unsigned)i);
        CHECK(has_file("C:\\WINDOWS\\INF\\oem3.inf") && !mutated("delinf"), what);
    }
}

/* The names never removed hold for INFs too, at the plan and at the run. */
static void test_inf_never_names(void)
{
    static const char *const nm[] = {
        "usbstor.inf", "usbextra.inf", "stor98.inf", "s98vsd.inf", "rdcuxhci.inf"
    };
    char p[300];
    char what[120];
    size_t i;
    int nt;

    reset(0);
    for (i = 0; i < sizeof(nm) / sizeof(nm[0]); i++) {
        sprintf(p, "C:\\WINDOWS\\INF\\OTHER\\%s", nm[i]);
        file(p, XINF);
    }
    do_plan(X98_NONE);
    CHECK_EQ(kind_count(LEFT_INF), 0, "no INF of a name never removed is planned from INF\\OTHER");
    F.NMut = 0;
    do_run(0);
    CHECK(!mutated("delinf"), "and none is asked for");
    for (i = 0; i < sizeof(nm) / sizeof(nm[0]); i++) {
        sprintf(p, "C:\\WINDOWS\\INF\\OTHER\\%s", nm[i]);
        CHECK(has_file(p), nm[i]);
    }

    /* the same names put into a planned item */
    for (nt = 0; nt < 2; nt++) {
        const char *d = nt ? "C:\\WINDOWS\\INF" : "C:\\WINDOWS\\INF\\OTHER";

        for (i = 0; i < sizeof(nm) / sizeof(nm[0]); i++) {
            unsigned long k;

            reset(nt);
            sprintf(p, "%s\\oem7.inf", d);
            file(p, XINF);
            sprintf(p, "%s\\%s", d, nm[i]);
            file(p, XINF);
            do_plan(X98_NONE);
            CHECK(in_plan(LEFT_INF, d, "oem7.inf"), "a genuine INF is planned");
            for (k = 0; k < plan.Count; k++) {
                if (plan.Item[k].Kind == LEFT_INF) {
                    strcpy(plan.Item[k].Name, nm[i]);
                }
            }
            F.NMut = 0;
            do_run(0);
            sprintf(what, "a planned item renamed %s stays, not asked for (%s)", nm[i], nt ? "NT" : "98");
            CHECK(has_file(p) && !mutated("delinf"), what);
        }
    }
}

/* A service's subkey is read again right before it goes. */
static void test_service_subkey_reread(void)
{
    reset(1);
    key(SVC "xhci98");
    key(SVC "xhci98\\Parameters");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_SVC, SVC "xhci98", NULL), "the service is planned");
    bad(SVC "xhci98\\Parameters");
    F.NMut = 0;
    do_run(0);
    CHECK(has_key(SVC "xhci98\\Parameters"), "a subkey unreadable at the run stays");
    CHECK(!mutated("delkey " SVC "xhci98\\Parameters"), "and its deletion is not asked for");
    CHECK(has_key(SVC "xhci98"), "and its service stays");

    /* the record itself: its key read unreadable while its lists read
     * empty, it stays and is not asked for */
    reset(1);
    key(RECK);
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_RECROOT, RECK, NULL), "the empty record is planned");
    bad(RECK "|key");
    F.NMut = 0;
    do_run(0);
    CHECK(has_key(RECK) && !mutated("delkey " RECK), "a record whose key reads unreadable stays, not asked for");
    reset(1);
    key(RECK);
    do_plan(X98_NONE);
    do_run(0);
    CHECK(!has_key(RECK), "and read present and empty, it goes");

    reset(1);
    key(RECK);
    key(RECK "\\Other");
    do_plan(X98_NONE);
    CHECK_EQ(plan.Unread, 0, "the nonempty record root can be read");
    do_run(0);
    CHECK(has_key(RECK) && !mutated("delkey " RECK), "the nonempty record root stays");
    CHECK_EQ(res.Kept, 1, "the record root is deliberately kept");
    CHECK_EQ(res.Unread + res.Failed + res.Pending, 0,
             "keeping the record root leaves no blocking result");

    /* a critical device entry: its key read unreadable while its Service
     * value still reads xHCI98's, it stays and is not asked for */
    reset(1);
    key(CDDB);
    val(CDDB "\\pci#cc_0c0330", "Service", "xhci98");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_CDDB_KEY, CDDB "\\pci#cc_0c0330", NULL), "the entry is planned");
    bad(CDDB "\\pci#cc_0c0330|key");
    F.NMut = 0;
    do_run(0);
    CHECK(has_key(CDDB "\\pci#cc_0c0330") && !mutated("delkey " CDDB "\\pci#cc_0c0330"),
          "an entry whose key reads unreadable stays, not asked for");
    reset(1);
    key(CDDB);
    val(CDDB "\\pci#cc_0c0330", "Service", "xhci98");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(!has_key(CDDB "\\pci#cc_0c0330"), "and read present, it goes");

    /* read present, it goes with its service */
    reset(1);
    key(SVC "xhci98");
    key(SVC "xhci98\\Parameters");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(!has_key(SVC "xhci98\\Parameters") && !has_key(SVC "xhci98"), "a readable subkey goes, then its service");
}

/* A package folder's INF is xHCI98's only by its text, at the plan and at
 * the run, and its .PNF only with it: by its known name (xhci98.inf) and
 * by a name its complete list gives (pkg.inf). */
static const char *ffile_case(size_t i)
{
    return i < N_INF_CASES ? inf_case(i) : FOREIGN_INF;
}

static void ffile_setup(int listed, const char *text)
{
    reset(1);
    dir("C:\\XHCI98");
    val(RECK, "InstallDir", "C:\\XHCI98");
    if (listed) {
        file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\npkg.inf\nEND\n");
        file("C:\\XHCI98\\pkg.inf", text);
        file("C:\\XHCI98\\pkg.PNF", "");
    } else {
        file("C:\\XHCI98\\xhci98.inf", text);
        file("C:\\XHCI98\\xhci98.PNF", "");
    }
}

static void test_ffile_infs(void)
{
    char what[160];
    size_t i;
    int listed;

    for (listed = 0; listed < 2; listed++) {
        const char *inf = listed ? "C:\\XHCI98\\pkg.inf" : "C:\\XHCI98\\xhci98.inf";
        const char *pnf = listed ? "C:\\XHCI98\\pkg.PNF" : "C:\\XHCI98\\xhci98.PNF";

        /* the genuine one goes, with its .PNF, the list and the folder */
        ffile_setup(listed, XINF);
        do_plan(X98_NONE);
        CHECK(in_plan(LEFT_FFILE, inf, NULL) && in_plan(LEFT_FFILE, pnf, NULL),
              "a package INF whose text is xHCI98's is planned, with its .PNF");
        do_run(0);
        CHECK(!has_file(inf) && !has_file(pnf) && !has_file("C:\\XHCI98"),
              "and goes with its .PNF and the folder");

        for (i = 0; i < N_INF_CASES + 1; i++) {
            /* at the plan */
            ffile_setup(listed, ffile_case(i));
            do_plan(X98_NONE);
            sprintf(what, "a package INF not xHCI98's by its text is not planned, nor its .PNF (%s %u)",
                    listed ? "listed" : "known", (unsigned)i);
            CHECK(!in_plan(LEFT_FFILE, inf, NULL) && !in_plan(LEFT_FFILE, pnf, NULL), what);
            F.NMut = 0;
            do_run(0);
            sprintf(what, "and both stay, not asked for, with the record (%s %u)",
                    listed ? "listed" : "known", (unsigned)i);
            CHECK(has_file(inf) && has_file(pnf) && !mutated("delfile") &&
                  has_val(RECK, "InstallDir"), what);

            /* swapped in after the plan */
            ffile_setup(listed, XINF);
            do_plan(X98_NONE);
            strcpy(F.Files[find_file(inf)].Text, ffile_case(i));
            F.NMut = 0;
            do_run(0);
            sprintf(what, "a package INF whose text is no longer xHCI98's stays with its .PNF, not asked for (%s %u)",
                    listed ? "listed" : "known", (unsigned)i);
            CHECK(has_file(inf) && has_file(pnf) && !mutated("delfile") &&
                  has_val(RECK, "InstallDir"), what);
        }

        /* its text unreadable, at the plan and at the run */
        ffile_setup(listed, XINF);
        sprintf(what, "%s|text", inf);
        bad(what);
        do_plan(X98_NONE);
        CHECK(!in_plan(LEFT_FFILE, inf, NULL) && !in_plan(LEFT_FFILE, pnf, NULL) &&
              plan.Unread >= 1, "a package INF whose text cannot be read is not planned, and counted");
        ffile_setup(listed, XINF);
        do_plan(X98_NONE);
        sprintf(what, "%s|text", inf);
        bad(what);
        F.NMut = 0;
        do_run(0);
        CHECK(has_file(inf) && has_file(pnf) && !mutated("delfile"),
              "a package INF whose text cannot be read at the run stays, with its .PNF");

        /* the INF gone by another hand before the run: its .PNF stays */
        ffile_setup(listed, XINF);
        do_plan(X98_NONE);
        F.Files[find_file(inf)] = F.Files[--F.NFiles];
        F.NMut = 0;
        do_run(0);
        CHECK(has_file(pnf) && !mutated("delfile"),
              "a .PNF whose INF this run did not read as xHCI98's stays, not asked for");
    }

    /* a .PNF the list names, beside a foreign INF */
    reset(1);
    dir("C:\\XHCI98");
    val(RECK, "InstallDir", "C:\\XHCI98");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\npkg.PNF\nEND\n");
    file("C:\\XHCI98\\pkg.inf", FOREIGN_INF);
    file("C:\\XHCI98\\pkg.PNF", "");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_FFILE, "C:\\XHCI98\\pkg.PNF", NULL), "a listed .PNF of a foreign INF is not planned");
    F.NMut = 0;
    do_run(0);
    CHECK(has_file("C:\\XHCI98\\pkg.PNF") && !mutated("delfile"), "and stays");
}

/* An image goes only once nothing registered loads it. */
static void test_images_follow_registration(void)
{
    static const char *const sys = "C:\\WINDOWS\\System32\\Drivers\\xhciuas.sys";
    int i;

    /* a service marked for deletion: its image goes */
    reset(1);
    key(SVC "xhciuas");
    val(SVC "xhciuas", "DeleteFlag", "1");
    file(sys, "");
    do_plan(X98_NONE);
    CHECK(!in_plan(LEFT_SVC, SVC "xhciuas", NULL) && in_plan(LEFT_FILE, sys, NULL),
          "a service marked for deletion is left, its image planned");
    do_run(0);
    CHECK(!has_file(sys), "and the image of a marked service goes");

    /* the service: put back after the plan, its key unreadable at the run,
     * its deletion failing */
    for (i = 0; i < 3; i++) {
        reset(1);
        if (i != 0) {
            key(SVC "xhciuas");
        }
        file(sys, "");
        do_plan(X98_NONE);
        CHECK(in_plan(LEFT_FILE, sys, NULL), "the image is planned");
        if (i == 0) {
            key(SVC "xhciuas");
        } else if (i == 1) {
            bad(SVC "xhciuas|key");
        } else {
            stuck(SVC "xhciuas");
        }
        F.NMut = 0;
        do_run(0);
        CHECK(has_file(sys) && !mutated("delfile"),
              i == 0 ? "the image of a service put back after the plan stays, not asked for" :
              i == 1 ? "the image of a service whose key cannot be read stays, not asked for" :
                       "the image of a service that could not be deleted stays, not asked for");
    }

    /* 98 SE and ME: XHCIPFW's VxD follows its key */
    for (i = 0; i < 3; i++) {
        reset(0);
        if (i != 0) {
            key("System\\CurrentControlSet\\Services\\VxD\\XHCIPFW");
        }
        file("C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD", "");
        do_plan(X98_NONE);
        if (i == 0) {
            key("System\\CurrentControlSet\\Services\\VxD\\XHCIPFW");
        } else if (i == 1) {
            stuck("System\\CurrentControlSet\\Services\\VxD\\XHCIPFW");
        }
        F.NMut = 0;
        do_run(0);
        if (i < 2) {
            CHECK(has_file("C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD") && !mutated("delfile"),
                  i == 0 ? "a VxD whose key was put back after the plan stays" :
                           "a VxD whose key could not be deleted stays");
        } else {
            CHECK(!has_file("C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD"), "and goes once its key is gone");
        }
    }

    /* the filter's service and image, while a PCI root bus names it, may,
     * or that cannot be read; and once none does */
    for (i = 0; i < 5; i++) {
        reset(1);
        key(SVC "xhcipfw");
        file("C:\\WINDOWS\\System32\\Drivers\\xhcipfw.sys", "");
        if (i == 0) {
            strcpy(F.RootBus[F.NRootBus++], "xhcipfw");
        } else if (i == 1) {
            F.NoRootBus = 1;
        } else if (i == 2) {
            bad("rootbus|xhcipfw");
        }
        do_plan(X98_NONE);
        if (i < 3) {
            CHECK(!in_plan(LEFT_SVC, SVC "xhcipfw", NULL),
                  "the filter's service is not planned while a root bus names it, may, or is not read");
        } else {
            CHECK(in_plan(LEFT_SVC, SVC "xhcipfw", NULL), "and is once none does");
        }
        if (i == 3) {
            strcpy(F.RootBus[F.NRootBus++], "xhcipfw");    /* named after the plan */
        }
        F.NMut = 0;
        do_run(0);
        if (i < 4) {
            CHECK(has_key(SVC "xhcipfw") && has_file("C:\\WINDOWS\\System32\\Drivers\\xhcipfw.sys") &&
                  !mutated("delkey") && !mutated("delfile"),
                  "the filter's service and image stay, not asked for");
        } else {
            CHECK(!has_key(SVC "xhcipfw") && !has_file("C:\\WINDOWS\\System32\\Drivers\\xhcipfw.sys"),
                  "the filter's service and image go once no root bus names it");
        }
    }
}

/* The filter's images wait for the root buses too, whatever their
 * service's key reads; a PNF its list names goes with a genuine INF; and
 * more INF and .PNF pairs than one run once held each go. */
static void test_filter_images_and_pairs(void)
{
    static const char *const fsvc[] = { "xhcipfw", "xhcipff" };
    char p[300];
    char lst[4000];
    char what[160];
    int s;
    int i;

    for (s = 0; s < 2; s++) {
        char sysf[300];

        sprintf(sysf, "C:\\WINDOWS\\System32\\Drivers\\%s.sys", fsvc[s]);
        /* 0 key absent, 1 key marked; each with a root bus naming it, no
         * RootBusNames, its read unreadable; 3 key deleted by the run and
         * named once it went */
        for (i = 0; i < 7; i++) {
            int mode = i < 6 ? i % 3 : 3;

            reset(1);
            if (i >= 3) {
                sprintf(p, SVC "%s", fsvc[s]);
                key(p);
                if (i < 6) {
                    val(p, "DeleteFlag", "1");
                }
            }
            file(sysf, "");
            if (mode == 3) {
                strcpy(F.RootBusOnDel, fsvc[s]);
            }
            do_plan(X98_NONE);
            CHECK(in_plan(LEFT_FILE, sysf, NULL), "the filter's image is planned");
            if (mode == 0) {
                strcpy(F.RootBus[F.NRootBus++], fsvc[s]);
            } else if (mode == 1) {
                F.NoRootBus = 1;
            } else if (mode == 2) {
                sprintf(p, "rootbus|%s", fsvc[s]);
                bad(p);
            }
            F.NMut = 0;
            do_run(0);
            sprintf(what, "the filter's image stays while a root bus names it, may, or is not read, not asked for (%s %d)",
                    fsvc[s], i);
            CHECK(has_file(sysf) && !mutated("delfile"), what);
        }
        /* and goes once none does, its key absent */
        reset(1);
        file(sysf, "");
        do_plan(X98_NONE);
        do_run(0);
        CHECK(!has_file(sysf), "the filter's image goes once no root bus names it");
    }

    /* a list naming only the .PNF, beside a genuine INF it does not name */
    reset(1);
    dir("C:\\XHCI98");
    val(RECK, "InstallDir", "C:\\XHCI98");
    file("C:\\XHCI98\\XHCIINST.LST", "#TAG 1\npkg.PNF\nEND\n");
    file("C:\\XHCI98\\pkg.inf", XINF);
    file("C:\\XHCI98\\pkg.PNF", "");
    do_plan(X98_NONE);
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\pkg.PNF", NULL), "a listed .PNF of a genuine INF is planned");
    do_run(0);
    CHECK(!has_file("C:\\XHCI98\\pkg.PNF") && has_file("C:\\XHCI98\\pkg.inf"),
          "and goes, the INF its list does not name staying");

    /* forty INF and .PNF pairs in one folder, by its list */
    reset(1);
    dir("C:\\XHCI98");
    val(RECK, "InstallDir", "C:\\XHCI98");
    strcpy(lst, "#TAG 1\n");
    for (i = 0; i < 40; i++) {
        sprintf(p, "C:\\XHCI98\\p%02d.inf", i);
        file(p, XINF);
        sprintf(p, "C:\\XHCI98\\p%02d.PNF", i);
        file(p, "");
        sprintf(lst + strlen(lst), "p%02d.inf\n", i);
    }
    strcat(lst, "END\n");
    file("C:\\XHCI98\\XHCIINST.LST", lst);
    do_plan(X98_NONE);
    do_run(0);
    {
        int left = 0;

        for (i = 0; i < 40; i++) {
            sprintf(p, "C:\\XHCI98\\p%02d.PNF", i);
            left += has_file(p);
            sprintf(p, "C:\\XHCI98\\p%02d.inf", i);
            left += has_file(p);
        }
        CHECK_EQ(left, 0, "every one of forty INFs and their .PNFs goes");
    }
    CHECK(!has_file("C:\\XHCI98") && !has_val(RECK, "InstallDir"), "and the folder and its record");
}

/* The list is read again, whole, before it goes. */
static void test_list_reread_before_delete(void)
{
    int i;

    for (i = 0; i < 3; i++) {
        reset(1);
        dir("C:\\XHCI98");
        file("C:\\XHCI98\\XHCITR.EXE", "");
        val(RECK, "InstallDir", "C:\\XHCI98");
        file("C:\\XHCI98\\XHCIINST.LST",
             i == 0 ? "#TAG 1\nXHCITR.EXE\nEND\n" : "#TAG 1\nXHCITR.EXE\nextra.dat\nEND\n");
        do_plan(X98_NONE);
        CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.LST", NULL), "the list is planned");
        if (i == 0) {
            /* a complete list that gained an entry after the plan */
            strcpy(F.Files[find_file("C:\\XHCI98\\XHCIINST.LST")].Text,
                   "#TAG 1\nXHCITR.EXE\nextra.dat\nEND\n");
            file("C:\\XHCI98\\extra.dat", "");
        } else if (i == 1) {
            /* a file it names, gone at the plan, put back before the run */
            file("C:\\XHCI98\\extra.dat", "");
        } else {
            /* a file it names, gone at the plan, unreadable at the run */
            bad("C:\\XHCI98\\extra.dat");
        }
        F.NMut = 0;
        do_run(0);
        CHECK(!has_file("C:\\XHCI98\\XHCITR.EXE"), "the planned file goes");
        CHECK(has_file("C:\\XHCI98\\XHCIINST.LST") && !mutated("delfile C:\\XHCI98\\XHCIINST.LST"),
              i == 0 ? "a list that gained an entry stays, not asked for" :
              i == 1 ? "a list naming a file put back stays, not asked for" :
                       "a list naming a file that cannot be read stays, not asked for");
        CHECK(has_val(RECK, "InstallDir"), "and the record that finds the folder");
        CHECK(!mutated("delfile C:\\XHCI98\\extra.dat"), "the file not planned is not asked for");
    }

    /* the record values that find a folder: the folder unreadable at the
     * plan, or made again before the run, keeps the value */
    for (i = 0; i < 2; i++) {
        reset(1);
        val(RECK, "InstallDir", "D:\\X98");
        val(RECK, "MoveFrom", "D:\\OLD98");
        if (i == 0) {
            dir("D:\\X98");
            dir("D:\\OLD98");
            bad("D:\\X98");
            bad("D:\\OLD98");
        }
        do_plan(X98_NONE);
        CHECK(in_plan(LEFT_RECVAL, RECK, "InstallDir") && in_plan(LEFT_RECVAL, RECK, "MoveFrom"),
              "the record values are planned");
        if (i == 0) {
            F.NBad = 0;
        } else {
            dir("D:\\X98");
            dir("D:\\OLD98");
        }
        F.NMut = 0;
        do_run(0);
        CHECK(has_val(RECK, "InstallDir") && has_val(RECK, "MoveFrom") && !mutated("delvalue"),
              i == 0 ? "a value whose folder the plan could not read stays, not asked for" :
                       "a value whose folder is there at the run stays, not asked for");
    }
    /* and with the folder gone, it goes */
    reset(1);
    val(RECK, "InstallDir", "D:\\X98");
    do_plan(X98_NONE);
    do_run(0);
    CHECK(!has_val(RECK, "InstallDir"), "a value whose folder reads gone goes");
}

static void test_folder_forms(void)
{
    static const char *const odd[] = {
        "C:\\.", "C:\\.\\WINDOWS\\SYSTEM32", "C:/XHCI98", "C:\\a:b", "C:\\x.",
        "C:\\x \\y", "C:\\WINDOW~1\\SYSTEM32", "C:\\\\x", "C:\\WINDOWS\\.\\x"
    };
    size_t i;

    for (i = 0; i < sizeof(odd) / sizeof(odd[0]); i++) {
        char p[400];

        reset(1);
        val(RECK, "InstallDir", odd[i]);
        dir((char *)odd[i]);
        sprintf(p, "%s\\XHCITR.EXE", odd[i]);
        file(p, "");
        do_plan(X98_NONE);
        CHECK_EQ(kind_count(LEFT_FFILE) + kind_count(LEFT_DIR), 0, odd[i]);
    }
}

/* The offer (design record 0051, Q1): every front end and switch. */
static void test_offer(void)
{
    int list;
    int window;
    int yes;
    int sw;

    for (list = 0; list < 2; list++) {
        for (window = 0; window < 2; window++) {
            for (yes = 0; yes < 2; yes++) {
                for (sw = 0; sw < 2; sw++) {
                    CHECK_EQ(inst_left_offer(0, 0, list, window, yes, sw),
                             LEFT_O_NONE, "nothing found: no offer");
                    CHECK_EQ(inst_left_offer(1, 1, list, window, yes, sw),
                             LEFT_O_NONE, "the uninstall: no offer");
                    if (list) {
                        CHECK_EQ(inst_left_offer(1, 0, 1, window, yes, sw),
                                 LEFT_O_LIST, "/list: listed only");
                    }
                }
            }
        }
    }
    CHECK_EQ(inst_left_offer(1, 0, 0, 0, 0, 0), LEFT_O_ASK,
             "the console asks");
    CHECK_EQ(inst_left_offer(1, 0, 0, 0, 0, 1), LEFT_O_REMOVE,
             "the console under /leftovers: removed without the question");
    CHECK_EQ(inst_left_offer(1, 0, 0, 1, 0, 0), LEFT_O_BOX,
             "the window's box");
    CHECK_EQ(inst_left_offer(1, 0, 0, 1, 0, 1), LEFT_O_BOX,
             "the window's box under /leftovers");
    CHECK_EQ(inst_left_offer(1, 0, 0, 0, 1, 0), LEFT_O_KEEP,
             "/yes without /leftovers: left");
    CHECK_EQ(inst_left_offer(1, 0, 0, 1, 1, 0), LEFT_O_KEEP,
             "the unattended window without /leftovers: left");
    CHECK_EQ(inst_left_offer(1, 0, 0, 0, 1, 1), LEFT_O_REMOVE,
             "/yes with /leftovers: removed");
    CHECK_EQ(inst_left_offer(1, 0, 0, 1, 1, 1), LEFT_O_REMOVE,
             "the unattended window with /leftovers: removed");
}

/* The upgrade's stage 2 (design record 0056, section 7.2): the same list
 * planned without the guard's verdict, which reads xHCI98 installed after
 * stage 1, and removed as the offer removes it. */
static LEFT_PLAN planNone;

static void test_upgrade_plan(void)
{
    unsigned long i;
    int same = 1;

    full_nt();
    do_plan(X98_NONE);
    planNone = plan;
    do_plan(X98_INSTALLED);
    CHECK_EQ(plan.Count, 0, "the offer: installed, nothing planned");
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK(plan.Count > 0 && plan.Count == planNone.Count &&
          plan.Unread == planNone.Unread && plan.Full == planNone.Full,
          "the upgrade's plan: as the offer's under X98_NONE");
    for (i = 0; i < plan.Count && i < planNone.Count; i++) {
        if (plan.Item[i].Kind != planNone.Item[i].Kind ||
            strcmp(plan.Item[i].Path, planNone.Item[i].Path) != 0 ||
            strcmp(plan.Item[i].Name, planNone.Item[i].Name) != 0) {
            same = 0;
        }
    }
    CHECK(same, "item by item, in the same order");
    CHECK(!in_plan(LEFT_FILE, "C:\\WINDOWS\\System32\\Drivers\\usbd.sys", NULL) &&
          !in_plan(LEFT_FILE, "C:\\WINDOWS\\System32\\Drivers\\stor98.sys", NULL),
          "the never-touched files not planned");
    do_run(0);
    CHECK(res.Removed > 0 && res.Failed == 0, "the upgrade's plan removed");
    CHECK(protected_stand(), "what is never touched stands after it");
    CHECK(!has_key(SVC "xhci98") && !has_key(SVC "xhcihlpr"),
          "xHCI98's services gone");

    reset(0);
    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK_EQ(plan.Count, 0, "an empty 98 SE system: nothing planned");
}

/* 98 SE and ME share the 9x file path. XP uses the NT plan. */
static void test_upgrade_installer_files(void)
{
    static const char folder[] = "C:\\XHCI98";
    static const char wiz[] = "C:\\XHCI98\\XHCIWIZ.EXE";
    static const char console[] = "C:\\XHCI98\\XHCIINST.EXE";
    static const char helper[] = "C:\\XHCI98\\XHCIDI.EXE";
    static const char job[] = "C:\\XHCI98\\DIJOB.TXT";
    static const char result[] = "C:\\XHCI98\\XHCIDI.RES";
    static const char retired[] = "C:\\XHCI98\\XHCIPERF.EXE";
    static const char elsewhere[] = "C:\\RDCUSB\\DIJOB.TXT";
    static const char rec[] = "Software\\xhci98";
    int os;
    int keep;

    for (os = 0; os < 3; os++) {
        for (keep = 0; keep < 2; keep++) {
            reset(os == 2);
            val(rec, "InstallDir", folder);
            dir(folder);
            file(wiz, "xHCI98 wizard");
            file(console, NULL);
            file(helper, NULL);
            file(job, "XHCIDI-JOB 1\r\nJOB remove\r\n");
            file(result, "XHCIDI 3.6.0.0\r\n");
            file(retired, NULL);
            file(elsewhere, "XHCIDI-JOB 1\r\n");
            setio();
            inst_left_plan_upgrade(&io, &plan);
            CHECK(in_plan(LEFT_FFILE, wiz, NULL) &&
                  in_plan(LEFT_FFILE, console, NULL) &&
                  in_plan(LEFT_FFILE, helper, NULL) &&
                  in_plan(LEFT_FFILE, job, NULL) &&
                  in_plan(LEFT_FFILE, result, NULL) &&
                  in_plan(LEFT_FFILE, retired, NULL),
                  "finish plans xHCI98's installer and helper files");
            CHECK(!in_plan(LEFT_FFILE, elsewhere, NULL),
                  "the same job name outside xHCI98's folder is left");

            if (keep) {
                strcpy(F.Files[find_file(wiz)].Text, "foreign wizard");
                strcpy(F.Files[find_file(job)].Text, "RDCUDI-JOB 1\r\n");
                file("C:\\XHCI98\\notes.txt", "keep");
            }
            do_run(0);
            CHECK_EQ(res.Failed, 0, "the installer files are retired");
            CHECK(!has_file(console) && !has_file(helper) &&
                  !has_file(result) && !has_file(retired),
                  "the old installer and helper files are gone");
            CHECK(has_file(elsewhere), "the other folder's job is still there");
            CHECK_EQ(has_file(wiz), keep, "wizard ownership is checked again");
            CHECK_EQ(has_file(job), keep, "job ownership is checked again");
            CHECK_EQ(has_file(folder), keep, "only an empty folder goes");
            CHECK_EQ(has_val(rec, "InstallDir"), keep,
                     "InstallDir goes with its folder");

            setio();
            inst_left_plan_upgrade(&io, &plan);
            CHECK(!in_plan(LEFT_FFILE, wiz, NULL) &&
                  !in_plan(LEFT_FFILE, job, NULL),
                  "a later finish leaves the foreign files out of its plan");
        }
    }
}

/* 98 SE finish accepted the recorded folder. The source installer
 * copied its own programs outside the package list. */
static void test_98se_finish_known_names(void)
{
    reset(0);
    dir("C:\\XHCI98");
    val(RECK, "InstallDir", "C:\\XHCI98");
    key(RECK "\\Placed9x");
    file("C:\\WINDOWS\\INF\\OTHER\\Yeo Kheng Mengxhci98.inf", XINF);
    file("C:\\WINDOWS\\System32\\Drivers\\xhci98.sys", NULL);
    file("C:\\WINDOWS\\System32\\Drivers\\xhciuas.sys", NULL);
    file("C:\\XHCI98\\XHCITR.EXE", NULL);
    file("C:\\XHCI98\\xhci98.inf", XINF);
    file("C:\\XHCI98\\xhci98.PNF", NULL);
    file("C:\\XHCI98\\xhci98.sys", NULL);
    file("C:\\XHCI98\\xhciuas.inf", XINF);
    file("C:\\XHCI98\\xhciuas.sys", NULL);
    file("C:\\XHCI98\\XHCIPFW.VXD", NULL);
    file("C:\\XHCI98\\XHCIINST.LST",
         "#TAG 1\r\nXHCITR.EXE\r\nxhci98.inf\r\nxhci98.sys\r\n"
         "xhciuas.inf\r\nxhciuas.sys\r\nXHCIPFW.VXD\r\nEND\r\n");
    file("C:\\XHCI98\\XHCIWIZ.EXE", "xHCI98 wizard");
    file("C:\\XHCI98\\XHCIINST.EXE", NULL);
    file("C:\\XHCI98\\XHCIDI.EXE", NULL);
    file("C:\\XHCI98\\DIJOB.TXT", "XHCIDI-JOB 1\r\n");
    file("C:\\XHCI98\\XHCIDI.RES", "XHCIDI 3.6.0.0\r\n");

    setio();
    inst_left_plan_upgrade(&io, &plan);
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCITR.EXE", NULL) &&
          in_plan(LEFT_FFILE, "C:\\XHCI98\\xhci98.inf", NULL) &&
          in_plan(LEFT_DIR, "C:\\XHCI98", NULL),
          "98 SE finish recognizes the folder and its package files");
    CHECK(in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIWIZ.EXE", NULL) &&
          in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIINST.EXE", NULL) &&
          in_plan(LEFT_FFILE, "C:\\XHCI98\\XHCIDI.EXE", NULL),
          "98 SE finish plans the installer programs outside the list");
    do_run(0);
    CHECK_EQ(res.Failed, 0, "98 SE finish removes the old files");
    CHECK(!has_file("C:\\XHCI98") && !has_val(RECK, "InstallDir"),
          "98 SE finish removes the empty folder and InstallDir");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_offer();
    test_upgrade_plan();
    test_upgrade_installer_files();
    test_98se_finish_known_names();
    test_review_fixes();
    test_folder_forms();
    test_ownership_rechecks();
    test_inf_folder_list_rechecks();
    test_inf_directives();
    test_inf_never_names();
    test_service_subkey_reread();
    test_ffile_infs();
    test_images_follow_registration();
    test_list_reread_before_delete();
    test_filter_images_and_pairs();
    test_predicates();
    test_verdict();
    test_plan_sort();
    test_cddb_subkeys();
    test_nt_kinds();
    test_nt_run();
    test_never_asked();
    test_plan_poisoned();
    test_9x();
    test_9x_devpath_fails();
    test_whole_folder_removed();
    test_folders_refused();
    test_unread();
    test_foreign_values();
    test_tree_off();
    test_services();
    test_failures_and_pending();
    test_infs();
    test_list_only_and_full();

    printf("test_left: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
