/* test_x98.c - the guard on an installed xHCI98 (src/installer/rdcu_inst_x98.c;
 * design record 0002, sections 6 and 10): the decision on fixtures, RDC-only
 * systems that must read "none", each kind of evidence, leftovers that do not
 * stop, the reading contract (absent is not unreadable; unreadable stops),
 * and the texts. This project's own suite, not one of xHCI98's.
 *
 * A fixture is a list of registry keys, values and files, each present or
 * unreadable; whatever it does not list is absent. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_x98.h"
#include "../installer/rdcu_inst_core.h"

#define P X98_PRESENT
#define U X98_UNREADABLE

typedef struct FK { const char *Path; int State; } FK;
typedef struct FV { const char *Path; int Value; const char *Text; int State; } FV;
typedef struct FF { const char *Path; int State; const char *Text; } FF;

typedef struct FIX {
    const FK *Keys;
    const FV *Vals;
    const FF *Files;
    char Log[8192];
} FIX;

static int eq_i(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        int x = (*a >= 'A' && *a <= 'Z') ? *a + 32 : *a;
        int y = (*b >= 'A' && *b <= 'Z') ? *b + 32 : *b;

        if (x != y) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

/* 1 when path is parent's child, with the child's name (one level). */
static int child_of(const char *parent, const char *path, char *name, size_t cap)
{
    size_t n = strlen(parent);
    const char *c;
    size_t m;
    char head[600];

    if (strlen(path) <= n + 1 || n >= sizeof(head)) {
        return 0;
    }
    memcpy(head, path, n);
    head[n] = '\0';
    if (!eq_i(head, parent) || path[n] != '\\') {
        return 0;
    }
    c = path + n + 1;
    m = strcspn(c, "\\");
    if (m == 0 || m >= cap) {
        return 0;
    }
    memcpy(name, c, m);
    name[m] = '\0';
    return 1;
}

static int f_key(void *ctx, const char *path)
{
    FIX *f = (FIX *)ctx;
    const FK *k;

    for (k = f->Keys; k != NULL && k->Path != NULL; k++) {
        if (eq_i(k->Path, path)) {
            return k->State;
        }
    }
    return X98_ABSENT;
}

static int f_value(void *ctx, const char *path, int value, char *buf, size_t cap)
{
    FIX *f = (FIX *)ctx;
    const FV *v;
    int k = f_key(ctx, path);

    if (k != X98_PRESENT) {
        return k;
    }
    for (v = f->Vals; v != NULL && v->Path != NULL; v++) {
        if (v->Value == value && eq_i(v->Path, path)) {
            if (v->State != P || strlen(v->Text) + 1 > cap) {
                return X98_UNREADABLE;
            }
            strcpy(buf, v->Text);
            return P;
        }
    }
    return X98_ABSENT;
}

static int f_subkey(void *ctx, const char *path, unsigned long index, char *name,
                    size_t cap)
{
    FIX *f = (FIX *)ctx;
    const FK *k;
    unsigned long seen = 0;
    int s = f_key(ctx, path);

    if (s != X98_PRESENT) {
        return s;
    }
    for (k = f->Keys; k->Path != NULL; k++) {
        if (child_of(path, k->Path, name, cap) &&
            strlen(k->Path) == strlen(path) + 1 + strlen(name)) {
            if (seen++ == index) {
                return P;
            }
        }
    }
    return X98_ABSENT;
}

static int f_file(void *ctx, const char *path)
{
    FIX *f = (FIX *)ctx;
    const FF *x;

    for (x = f->Files; x != NULL && x->Path != NULL; x++) {
        if (eq_i(x->Path, path)) {
            return x->State;
        }
    }
    return X98_ABSENT;
}

/* "oem*.inf" and "*.inf" alone. */
static int f_match(const char *pattern, const char *name)
{
    const char *star = strchr(pattern, '*');
    size_t pre = (size_t)(star - pattern);
    size_t post = strlen(star + 1);
    size_t n = strlen(name);
    char a[64];

    if (n < pre + post || pre >= sizeof(a)) {
        return 0;
    }
    memcpy(a, name, pre);
    a[pre] = '\0';
    memcpy(a + 32, pattern, pre);
    a[32 + pre] = '\0';
    return eq_i(a, a + 32) && eq_i(name + n - post, star + 1);
}

static int f_each(void *ctx, const char *dir, const char *pattern,
                  void (*fn)(void *arg, const char *name), void *arg)
{
    FIX *f = (FIX *)ctx;
    const FF *x;
    char name[260];
    int any = f_file(ctx, dir);

    if (any != X98_PRESENT) {
        return any;
    }
    for (x = f->Files; x->Path != NULL; x++) {
        if (child_of(dir, x->Path, name, sizeof(name)) && x->Text != NULL &&
            f_match(pattern, name)) {
            fn(arg, name);
        }
    }
    return P;
}

static int f_text(void *ctx, const char *path, char *buf, size_t cap)
{
    FIX *f = (FIX *)ctx;
    const FF *x;

    for (x = f->Files; x != NULL && x->Path != NULL; x++) {
        if (eq_i(x->Path, path)) {
            if (x->State != P || x->Text == NULL || strlen(x->Text) + 1 > cap) {
                return X98_UNREADABLE;
            }
            strcpy(buf, x->Text);
            return P;
        }
    }
    return X98_ABSENT;
}

static void f_log(void *ctx, const char *line)
{
    FIX *f = (FIX *)ctx;

    if (strlen(f->Log) + strlen(line) + 2 < sizeof(f->Log)) {
        strcat(f->Log, line);
        strcat(f->Log, "\n");
    }
}

static FIX fix;

static void run(int nt, const FK *keys, const FV *vals, const FF *files,
                X98_RESULT *r)
{
    X98_IO io;

    memset(&fix, 0, sizeof(fix));
    fix.Keys = keys;
    fix.Vals = vals;
    fix.Files = files;
    memset(&io, 0, sizeof(io));
    io.Ctx = &fix;
    io.Nt = nt;
    io.Windir = "C:\\WINDOWS";
    io.SysDrive = "C:";
    io.Key = f_key;
    io.Value = f_value;
    io.Subkey = f_subkey;
    io.File = f_file;
    io.Each = f_each;
    io.Text = f_text;
    io.Log = f_log;
    inst_x98_check(&io, r);
}

#define SVC "SYSTEM\\CurrentControlSet\\Services\\"
#define ENUMNT "SYSTEM\\CurrentControlSet\\Enum"
#define CLASSNT "SYSTEM\\CurrentControlSet\\Control\\Class"
#define CLASS9X "System\\CurrentControlSet\\Services\\Class"
#define UNINST "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
#define RUN "Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define DRV "C:\\WINDOWS\\System32\\drivers\\"
#define DRV9X "C:\\WINDOWS\\SYSTEM32\\DRIVERS\\"
#define CTL "PCI\\VEN_1B21&DEV_1142"

/* ---- RDC alone, on 2000 to 10: this project's services, files, INFs and
 * keys, and what is never evidence (usbd.sys, SilentClasses, NUSB, Stor98) */
static const FK rdcNtKeys[] = {
    { SVC "rdcuxhci", P }, { SVC "rdcucm", P }, { SVC "rdcuhlpr", P },
    { SVC "rdcumark", P }, { SVC "rdcupfw", P }, { SVC "stor98", P },
    { SVC "USB\\SilentClasses", P }, { SVC "RdcUsb", P },
    { ENUMNT, P }, { ENUMNT "\\PCI", P }, { ENUMNT "\\" CTL, P },
    { ENUMNT "\\" CTL "\\4&1", P },
    { ENUMNT "\\USB", P }, { ENUMNT "\\USB\\RDCUXHCI_ROOT_HUB", P },
    { ENUMNT "\\USB\\RDCUXHCI_ROOT_HUB\\5&2", P },
    { CLASSNT, P }, { CLASSNT "\\{36FC9E60-C465-11CF-8056-444553540000}", P },
    { "Software\\RdcUsb", P }, { UNINST "\\RdcUsb", P }, { UNINST "\\USB20U", P },
    { RUN, P },
    { NULL, 0 }
};
static const FV rdcNtVals[] = {
    { SVC "rdcuxhci", X98_V_IMAGEPATH, "system32\\DRIVERS\\rdcuxhci.sys", P },
    { SVC "rdcucm", X98_V_IMAGEPATH, "\\SystemRoot\\System32\\drivers\\rdcucm.sys", P },
    { SVC "rdcumark", X98_V_IMAGEPATH, "\"C:\\RDCUSB\\RDCUMARK.EXE\"", P },
    { SVC "stor98", X98_V_IMAGEPATH, "system32\\DRIVERS\\stor98.sys", P },
    { ENUMNT "\\" CTL "\\4&1", X98_V_SERVICE, "rdcuxhci", P },
    { ENUMNT "\\" CTL "\\4&1", X98_V_UPPERFILTERS, "rdcupfw\n", P },
    { ENUMNT "\\USB\\RDCUXHCI_ROOT_HUB\\5&2", X98_V_SERVICE, "usbhub", P },
    { CLASSNT "\\{36FC9E60-C465-11CF-8056-444553540000}", X98_V_UPPERFILTERS, "rdcupfw\n", P },
    { "Software\\RdcUsb", X98_V_INSTALLDIR, "C:\\RDCUSB", P },
    { UNINST "\\RdcUsb", X98_V_UNINSTALLSTRING, "\"C:\\RDCUSB\\RDCUWIZ.EXE\" /uninstall", P },
    { UNINST "\\USB20U", X98_V_UNINSTALLSTRING, "C:\\WINDOWS\\USB20U.EXE", P },
    { NULL, 0, NULL, 0 }
};
static const FF rdcNtFiles[] = {
    { DRV "rdcuxhci.sys", P, NULL }, { DRV "rdcucm.sys", P, NULL },
    { DRV "usbd.sys", P, NULL }, { DRV "stor98.sys", P, NULL },
    { "C:\\RDCUSB", P, NULL }, { "C:\\RDCUSB\\RDCUINST.LST", P, NULL },
    { "C:\\RDCUSB\\RDCUTR32.EXE", P, NULL }, { "C:\\RDCUSB\\RDCUWIZ.EXE", P, NULL },
    { "C:\\RDCUSB\\RDCUMARK.EXE", P, NULL },
    { "C:\\WINDOWS\\INF", P, NULL },
    { "C:\\WINDOWS\\INF\\oem3.inf", P,
      "[Version]\r\nProvider=%P%\r\n[S]\r\nAddService=rdcuxhci,0x00000002,X\r\n"
      "%D%=D,USB\\RDCUXHCI_ROOT_HUB\r\n" },
    { "C:\\WINDOWS\\INF\\oem4.inf", P, "AddService = stor98, 2, S\r\n" },
    { NULL, 0, NULL }
};

/* ---- RDC alone, on 98 SE: bound by NTMPDriver, its filter's VxD */
static const FK rdc9xKeys[] = {
    { "Enum", P }, { "Enum\\PCI", P }, { "Enum\\" CTL, P }, { "Enum\\" CTL "\\BUS_00", P },
    { "Enum\\USB", P }, { "Enum\\USB\\RDCUXHCI_ROOT_HUB", P },
    { "Enum\\USB\\RDCUXHCI_ROOT_HUB\\0", P },
    { CLASS9X "\\USB\\0000", P }, { CLASS9X "\\USB\\0001", P },
    { "System\\CurrentControlSet\\Services\\VxD\\RDCUPFW", P },
    { "Software\\RdcUsb", P },
    { NULL, 0 }
};
static const FV rdc9xVals[] = {
    { "Enum\\" CTL "\\BUS_00", X98_V_DRIVER, "USB\\0000", P },
    { "Enum\\USB\\RDCUXHCI_ROOT_HUB\\0", X98_V_DRIVER, "USB\\0001", P },
    { CLASS9X "\\USB\\0000", X98_V_NTMPDRIVER, "rdcuxhci.sys usbd.sys", P },
    { CLASS9X "\\USB\\0001", X98_V_NTMPDRIVER, "usbhub.sys", P },
    { "System\\CurrentControlSet\\Services\\VxD\\RDCUPFW", X98_V_STATICVXD,
      "C:\\WINDOWS\\SYSTEM\\RDCUPFW.VXD", P },
    { "Software\\RdcUsb", X98_V_INSTALLDIR, "C:\\RDCUSB", P },
    { NULL, 0, NULL, 0 }
};
static const FF rdc9xFiles[] = {
    { DRV9X "rdcuxhci.sys", P, NULL }, { "C:\\WINDOWS\\SYSTEM\\RDCUPFW.VXD", P, NULL },
    { "C:\\RDCUSB\\RDCUINST.LST", P, NULL },
    { "C:\\WINDOWS\\INF\\OTHER", P, NULL },
    { "C:\\WINDOWS\\INF\\OTHER\\Retro Driver Consortiumrdcuxhci.inf", P,
      "[Version]\r\nProvider=%Provider%\r\n"
      "[Models]\r\n%Hub%=Hub.Dev,XHCI98\\ROOT_HUB\r\n"
      "[Strings]\r\nProvider=\"Retro Driver Consortium\"\r\n" },
    { NULL, 0, NULL }
};

/* ---- a clean 98 SE: no NT service keys, no filter values */
static const FK clean9xKeys[] = {
    { "Enum", P }, { "Enum\\PCI", P }, { "Enum\\" CTL, P }, { "Enum\\" CTL "\\BUS_00", P },
    { NULL, 0 }
};

/* ---- xHCI98 whole, on XP */
static const FK x98NtKeys[] = {
    { SVC "xhci98", P }, { SVC "xhcihlpr", P },
    { ENUMNT, P }, { ENUMNT "\\PCI", P }, { ENUMNT "\\" CTL, P }, { ENUMNT "\\" CTL "\\4&1", P },
    { "Software\\xhci98", P }, { UNINST "\\xhci98", P },
    { NULL, 0 }
};
static const FV x98NtVals[] = {
    { SVC "xhci98", X98_V_IMAGEPATH, "system32\\DRIVERS\\xhci98.sys", P },
    { ENUMNT "\\" CTL "\\4&1", X98_V_SERVICE, "xhci98", P },
    { "Software\\xhci98", X98_V_INSTALLDIR, "C:\\XHCI98", P },
    { UNINST "\\xhci98", X98_V_UNINSTALLSTRING, "\"C:\\XHCI98\\XHCIWIZ.EXE\" /uninstall", P },
    { NULL, 0, NULL, 0 }
};
static const FF x98NtFiles[] = {
    { DRV "xhci98.sys", P, NULL }, { DRV "xhcihlpr.sys", P, NULL },
    { "C:\\XHCI98", P, NULL }, { "C:\\XHCI98\\XHCITR.EXE", P, NULL },
    { "C:\\XHCI98\\XHCIWIZ.EXE", P, NULL },
    { NULL, 0, NULL }
};

/* Windows 7 report: only the xHCI98 host driver was installed. The
 * xhci98 bindings remain in Enum when the devnodes report Code 10. */
#define MATISSE "PCI\\VEN_1022&DEV_149C&SUBSYS_"
static const FK mixedWin7Keys[] = {
    { SVC "xhci98", P },
    { ENUMNT, P }, { ENUMNT "\\PCI", P },
    { ENUMNT "\\" MATISSE "14861022", P },
    { ENUMNT "\\" MATISSE "14861022\\0", P },
    { ENUMNT "\\" MATISSE "148C1022", P },
    { ENUMNT "\\" MATISSE "148C1022\\1", P },
    { ENUMNT "\\" MATISSE "FFFF1849", P },
    { ENUMNT "\\" MATISSE "FFFF1849\\2", P },
    { NULL, 0 }
};
static const FV mixedWin7Vals[] = {
    { SVC "xhci98", X98_V_IMAGEPATH, "system32\\DRIVERS\\xhci98.sys", P },
    { ENUMNT "\\" MATISSE "14861022\\0", X98_V_SERVICE, "xhci98", P },
    { ENUMNT "\\" MATISSE "148C1022\\1", X98_V_SERVICE, "xhci98", P },
    { ENUMNT "\\" MATISSE "FFFF1849\\2", X98_V_SERVICE, "USBXHCI", P },
    { NULL, 0, NULL, 0 }
};
static const FF mixedWin7Files[] = {
    { DRV "xhci98.sys", P, NULL }, { DRV "usbxhci.sys", P, NULL },
    { NULL, 0, NULL }
};

/* ---- the Thunderbolt part alone, on 10 */
static const FK tbKeys[] = { { SVC "xhcicm", P }, { NULL, 0 } };
static const FV tbVals[] = {
    { SVC "xhcicm", X98_V_IMAGEPATH, "\\SystemRoot\\System32\\drivers\\xhcicm.sys", P },
    { NULL, 0, NULL, 0 }
};
static const FF tbFiles[] = { { DRV "xhcicm.sys", P, NULL }, { NULL, 0, NULL } };

/* ---- the tools alone: the record and its folder */
static const FK toolKeys[] = { { "Software\\xhci98", P }, { NULL, 0 } };
static const FV toolVals[] = {
    { "Software\\xhci98", X98_V_INSTALLDIR, "D:\\Tools\\XHCI98\\", P },
    { NULL, 0, NULL, 0 }
};
static const FF toolFiles[] = { { "D:\\Tools\\XHCI98\\XHCIINST.LST", P, NULL }, { NULL, 0, NULL } };

/* ---- the PCI-port filter on its second image name, no ImagePath */
static const FK pfwKeys[] = { { SVC "xhcipfw", P }, { NULL, 0 } };
static const FF pfwFiles[] = { { DRV "xhcipf2.sys", P, NULL }, { NULL, 0, NULL } };

/* ---- the mark service, by its absolute ImagePath */
static const FK markKeys[] = { { SVC "xhcimark", P }, { NULL, 0 } };
static const FV markVals[] = {
    { SVC "xhcimark", X98_V_IMAGEPATH, "\"C:\\XHCI98\\XHCIMK64.EXE\" -service", P },
    { NULL, 0, NULL, 0 }
};
static const FF markFiles[] = { { "C:\\XHCI98\\XHCIMK64.EXE", P, NULL }, { NULL, 0, NULL } };

/* ---- after xHCI98's uninstall: a service marked for deletion, a service
 * whose image is gone, a record whose folder is empty, a device entry, a
 * staged INF, the folder */
static const FK afterKeys[] = {
    { SVC "xhci98", P }, { SVC "xhcicm", P },
    { ENUMNT, P }, { ENUMNT "\\USB", P }, { ENUMNT "\\USB\\XHCI98_ROOT_HUB", P },
    { ENUMNT "\\USB\\XHCI98_ROOT_HUB\\5&1", P },
    { "Software\\xhci98", P }, { RUN, P },
    { NULL, 0 }
};
static const FV afterVals[] = {
    { SVC "xhci98", X98_V_DELETEFLAG, "1", P },
    { SVC "xhci98", X98_V_IMAGEPATH, "system32\\DRIVERS\\xhci98.sys", P },
    { SVC "xhcicm", X98_V_IMAGEPATH, "system32\\DRIVERS\\xhcicm.sys", P },
    { "Software\\xhci98", X98_V_INSTALLDIR, "C:\\XHCI98", P },
    { RUN, X98_V_TRAYRUN, "C:\\XHCI98\\XHCITR.EXE /tray", P },
    { NULL, 0, NULL, 0 }
};
static const FF afterFiles[] = {
    { DRV "xhci98.sys", P, NULL }, { "C:\\XHCI98", P, NULL },
    { "C:\\WINDOWS\\INF", P, NULL },
    { "C:\\WINDOWS\\INF\\oem12.inf", P,
      "[Xhci.Services]\r\nAddService = xhci98 , 0x00000002, Xhci.AddService\r\n" },
    { NULL, 0, NULL }
};

/* ---- a filter on a live service whose image is gone: bound evidence */
static const FK filtKeys[] = {
    { SVC "xhcipfw", P }, { ENUMNT, P }, { ENUMNT "\\PCI", P }, { ENUMNT "\\" CTL, P },
    { ENUMNT "\\" CTL "\\4&1", P }, { NULL, 0 }
};
static const FV filtVals[] = {
    { ENUMNT "\\" CTL "\\4&1", X98_V_LOWERFILTERS, "pci\nxhcipfw\n", P },
    { NULL, 0, NULL, 0 }
};

/* ---- 98 SE: the bus driver bound by NTMPDriver; a root hub entry with a
 * live driver key; XHCIPFW.VXD */
static const FK x98NtmpKeys[] = {
    { "Enum", P }, { "Enum\\PCI", P }, { "Enum\\" CTL, P }, { "Enum\\" CTL "\\BUS_00", P },
    { CLASS9X "\\USB\\0000", P }, { NULL, 0 }
};
static const FV x98NtmpVals[] = {
    { "Enum\\" CTL "\\BUS_00", X98_V_DRIVER, "USB\\0000", P },
    { CLASS9X "\\USB\\0000", X98_V_NTMPDRIVER, "xhci98.sys usbd.sys", P },
    { NULL, 0, NULL, 0 }
};
static const FF x98NtmpFiles[] = { { DRV9X "xhci98.sys", P, NULL }, { NULL, 0, NULL } };

static const FK x98HubKeys[] = {
    { "Enum", P }, { "Enum\\USB", P }, { "Enum\\USB\\XHCI98_ROOT_HUB", P },
    { "Enum\\USB\\XHCI98_ROOT_HUB\\0", P }, { CLASS9X "\\USB\\0003", P }, { NULL, 0 }
};
static const FV x98HubVals[] = {
    { "Enum\\USB\\XHCI98_ROOT_HUB\\0", X98_V_DRIVER, "USB\\0003", P },
    { NULL, 0, NULL, 0 }
};

static const FK vxdKeys[] = { { "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW", P }, { NULL, 0 } };
static const FV vxdVals[] = {
    { "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW", X98_V_STATICVXD, "XHCIPFW.VXD", P },
    { NULL, 0, NULL, 0 }
};
static const FF vxdFiles[] = { { "C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD", P, NULL }, { NULL, 0, NULL } };

/* ---- unreadable: a service key that does not open; an enumeration that
 * fails; a value of the wrong kind */
static const FK unKeyKeys[] = { { SVC "xhcicm", U }, { NULL, 0 } };
static const FK unEnumKeys[] = { { ENUMNT, P }, { ENUMNT "\\PCI", U }, { NULL, 0 } };
static const FK unValKeys[] = { { SVC "xhci98", P }, { NULL, 0 } };
static const FV unValVals[] = {
    { SVC "xhci98", X98_V_IMAGEPATH, "", U },
    { NULL, 0, NULL, 0 }
};
/* An unreadable INF is a leftover at most: logged, not a stop. */
static const FF unInfFiles[] = {
    { "C:\\WINDOWS\\INF", P, NULL },
    { "C:\\WINDOWS\\INF\\oem9.inf", U, "" },
    { NULL, 0, NULL }
};

/* ---- the Run value under xHCI98's name: this project's Tree, written there
 * by an earlier build (not evidence, not a leftover), and xHCI98's own */
static const FK runKeys[] = { { RUN, P }, { NULL, 0 } };
static const FV ourRunVals[] = {
    { RUN, X98_V_TRAYRUN, "\"C:\\RDCUSB\\RDCUTR32.EXE\" /tray", P },
    { NULL, 0, NULL, 0 }
};
static const FV our64RunVals[] = {
    { RUN, X98_V_TRAYRUN, "C:\\RDCUSB\\rdcutr64.exe", P },
    { NULL, 0, NULL, 0 }
};
static const FF ourRunFiles[] = {
    { "C:\\RDCUSB\\RDCUTR32.EXE", P, NULL }, { NULL, 0, NULL }
};
static const FV theirRunVals[] = {
    { RUN, X98_V_TRAYRUN, "\"C:\\XHCI98\\XHCITR.EXE\" /tray", P },
    { NULL, 0, NULL, 0 }
};
static const FF theirRunFiles[] = {
    { "C:\\XHCI98\\XHCITR.EXE", P, NULL }, { NULL, 0, NULL }
};
static const FV unRunVals[] = {
    { RUN, X98_V_TRAYRUN, "", U },
    { NULL, 0, NULL, 0 }
};

/* xHCI98's Tree at login turned off (design record 0002, section 6.2): the
 * copy msconfig keeps on 2000 to 7, the Run- value of 98 SE and ME's
 * msconfig, the start-up approval of 8 and 10. */
#define OFFNT "SOFTWARE\\Microsoft\\Shared Tools\\MSConfig\\startupreg\\" \
              "xHCI98 USB Tree"
#define OFF9X "Software\\Microsoft\\Windows\\CurrentVersion\\Run-"
#define APPRV "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\" \
              "StartupApproved\\Run"
static const FK offKeys[] = {
    { OFFNT, P }, { OFF9X, P }, { APPRV, P }, { NULL, 0 }
};
static const FK offRunKeys[] = {
    { RUN, P }, { APPRV, P }, { NULL, 0 }
};
static const FV offNtVals[] = {
    { OFFNT, X98_V_TRAYCMD, "\"C:\\XHCI98\\XHCITR64.EXE\" /tray", P },
    { NULL, 0, NULL, 0 }
};
static const FF offFiles[] = {
    { "C:\\XHCI98\\XHCITR64.EXE", P, NULL }, { "C:\\XHCI98\\XHCITR.EXE", P, NULL },
    { NULL, 0, NULL }
};
static const FV off9xVals[] = {
    { OFF9X, X98_V_TRAYRUN, "C:\\XHCI98\\XHCITR.EXE /tray", P },
    { NULL, 0, NULL, 0 }
};
static const FV offOursVals[] = {
    { OFFNT, X98_V_TRAYCMD, "C:\\RDCUSB\\RDCUTR64.EXE /tray", P },
    { NULL, 0, NULL, 0 }
};
static const FV offUnVals[] = {
    { OFFNT, X98_V_TRAYCMD, "", U },
    { APPRV, X98_V_TRAYAPPROVED, "", U },
    { NULL, 0, NULL, 0 }
};
static const FV apprVals[] = {
    { APPRV, X98_V_TRAYAPPROVED, "030000000000000000000000", P },
    { NULL, 0, NULL, 0 }
};
static const FV apprRunVals[] = {
    { RUN, X98_V_TRAYRUN, "\"C:\\XHCI98\\XHCITR64.EXE\" /tray", P },
    { APPRV, X98_V_TRAYAPPROVED, "030000000000000000000000", P },
    { NULL, 0, NULL, 0 }
};

/* The removal's fixture: the value's text and state, and whether a delete
 * was asked for and succeeds. Ownership as the engine decides it
 * (rdcu_inst_eng.c tray_own_exe): the Tree's file name in one of this
 * install's folders, each known by its long and its short form, compared in
 * any case. */
typedef struct ORUN {
    const char *Text;
    int State;          /* X98_PRESENT, X98_ABSENT, X98_UNREADABLE  */
    int DeleteOk;
    int Deleted;
    char Path[600];
} ORUN;

static const char *const ownDirs[] = {
    "C:\\RDCUSB", "C:\\Program Files\\RDC USB", "C:\\PROGRA~1\\RDCUSB~1"
};

static int o_value(void *ctx, char *buf, size_t cap)
{
    ORUN *o = (ORUN *)ctx;

    if (o->State != P) {
        return o->State;
    }
    if (strlen(o->Text) + 1 > cap) {
        return U;
    }
    strcpy(buf, o->Text);
    return P;
}

static int o_own(void *ctx, const char *path)
{
    const char *b = strrchr(path, '\\');
    char dir[600];
    size_t i;

    (void)ctx;
    if (b == NULL || (size_t)(b - path) >= sizeof(dir) ||
        !(eq_i(b + 1, "RDCUTR32.EXE") || eq_i(b + 1, "RDCUTR64.EXE"))) {
        return 0;
    }
    memcpy(dir, path, (size_t)(b - path));
    dir[b - path] = '\0';
    for (i = 0; i < sizeof(ownDirs) / sizeof(ownDirs[0]); i++) {
        if (eq_i(dir, ownDirs[i])) {
            return 1;
        }
    }
    return 0;
}

static int o_delete(void *ctx)
{
    ORUN *o = (ORUN *)ctx;

    if (!o->DeleteOk) {
        return 0;
    }
    o->Deleted++;
    o->State = X98_ABSENT;
    return 1;
}

static int old_run(ORUN *o, const char *text, int state, int deleteOk,
                   int listOnly)
{
    X98_RUNIO io;

    o->Text = text;
    o->State = state;
    o->DeleteOk = deleteOk;
    o->Deleted = 0;
    io.Ctx = o;
    io.Windir = "C:\\WINDOWS";
    io.SysDrive = "C:";
    io.Value = o_value;
    io.Own = o_own;
    io.Delete = o_delete;
    return inst_x98_old_run_clear(&io, listOnly, o->Path, sizeof(o->Path));
}

static int has(const char *s, const char *what)
{
    return strstr(s, what) != NULL;
}

/* ---- the table completed (design record 0002, sections 6.2 and 6.11): the
 * children's enumerator XHCI98\ of 2.0.0.0 to 2.3.1.0 and USB4 networking's
 * XHCICM\TBNET */

/* 98 SE with xHCI98 2.3.1.0: its root hub under Enum\XHCI98, its driver key
 * live; the controller's own entry gone. */
static const FK old9xKeys[] = {
    { "Enum", P }, { "Enum\\XHCI98", P }, { "Enum\\XHCI98\\ROOT_HUB", P },
    { "Enum\\XHCI98\\ROOT_HUB\\0", P }, { CLASS9X "\\USB\\0002", P }, { NULL, 0 }
};
static const FV old9xVals[] = {
    { "Enum\\XHCI98\\ROOT_HUB\\0", X98_V_DRIVER, "USB\\0002", P },
    { NULL, 0, NULL, 0 }
};
/* The same entry with its driver key gone: a leftover. */
static const FK old9xGoneKeys[] = {
    { "Enum", P }, { "Enum\\XHCI98", P }, { "Enum\\XHCI98\\HUB30", P },
    { "Enum\\XHCI98\\HUB30\\1", P }, { NULL, 0 }
};
static const FV old9xGoneVals[] = {
    { "Enum\\XHCI98\\HUB30\\1", X98_V_DRIVER, "USB\\0009", P },
    { NULL, 0, NULL, 0 }
};
/* XP with 2.3.1.0's children under Enum\XHCI98, the service gone. */
static const FK oldNtKeys[] = {
    { ENUMNT, P }, { ENUMNT "\\XHCI98", P }, { ENUMNT "\\XHCI98\\COMPOSITE", P },
    { ENUMNT "\\XHCI98\\COMPOSITE\\6&2", P }, { NULL, 0 }
};
static const FV oldNtVals[] = {
    { ENUMNT "\\XHCI98\\COMPOSITE\\6&2", X98_V_SERVICE, "xhci98", P },
    { NULL, 0, NULL, 0 }
};
/* 10 with the network adapter on xhcinet, its service live. */
static const FK netKeys[] = {
    { SVC "xhcinet", P }, { ENUMNT, P }, { ENUMNT "\\XHCICM", P },
    { ENUMNT "\\XHCICM\\TBNET", P }, { ENUMNT "\\XHCICM\\TBNET\\1", P }, { NULL, 0 }
};
static const FV netVals[] = {
    { SVC "xhcinet", X98_V_IMAGEPATH, "\\SystemRoot\\System32\\drivers\\xhcinet6.sys", P },
    { ENUMNT "\\XHCICM\\TBNET\\1", X98_V_SERVICE, "xhcinet", P },
    { NULL, 0, NULL, 0 }
};
static const FF netFiles[] = { { DRV "xhcinet6.sys", P, NULL }, { NULL, 0, NULL } };
/* The adapter's entry alone, after xHCI98's uninstall. */
static const FK netGoneKeys[] = {
    { ENUMNT, P }, { ENUMNT "\\XHCICM", P }, { ENUMNT "\\XHCICM\\TBNET", P },
    { ENUMNT "\\XHCICM\\TBNET\\1", P }, { NULL, 0 }
};
/* 98 SE: the adapter bound by its driver key (DeviceVxDs xhcinet.sys). */
static const FK net9xKeys[] = {
    { "Enum", P }, { "Enum\\XHCICM", P }, { "Enum\\XHCICM\\TBNET", P },
    { "Enum\\XHCICM\\TBNET\\0", P }, { CLASS9X "\\Net\\0004", P }, { NULL, 0 }
};
static const FV net9xVals[] = {
    { "Enum\\XHCICM\\TBNET\\0", X98_V_DRIVER, "Net\\0004", P },
    { NULL, 0, NULL, 0 }
};
/* A staged INF of 2.3.1.0 naming only its children's models. */
static const FF oldInfFiles[] = {
    { "C:\\WINDOWS\\INF", P, NULL },
    { "C:\\WINDOWS\\INF\\oem21.inf", P,
      "[XhciModels]\r\n%RootHubDesc%=RootHub.Dev,XHCI98\\ROOT_HUB\r\n" },
    { "C:\\WINDOWS\\INF\\oem22.inf", P,
      "[NetModels]\r\n%NetDesc%=Net.Dev,XHCICM\\TBNET\r\n" },
    { NULL, 0, NULL }
};

static X98_FACTS facts;
static X98_REL rel;

static void facts_upgrade(const X98_RESULT *r)
{
    static const unsigned long v[4] = { 3, 6, 0, 0 };

    memset(&facts, 0, sizeof(facts));
    memset(&rel, 0, sizeof(rel));
    inst_x98_release_add(&rel, X98_PRESENT, v);
    facts.Found = r;
    facts.Release = &rel;
    facts.Replaces = X98_P_REPLACED;
    facts.Material = 1;
}

static void table_and_decision(void)
{
    X98_RESULT r;
    unsigned long v[4];
    unsigned long missing;
    unsigned long part;
    static const unsigned long v3600[4] = { 3, 6, 0, 0 };
    static const unsigned long v3610[4] = { 3, 6, 1, 0 };
    static const unsigned long v2310[4] = { 2, 3, 1, 0 };

    run(0, old9xKeys, old9xVals, NULL, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "device XHCI98\\ROOT_HUB") &&
          r.Parts == X98_P_USB,
          "98 SE, 2.x: an XHCI98\\ entry with a live driver key: installed, the USB part");
    run(0, old9xGoneKeys, old9xGoneVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && has(fix.Log, "device entry XHCI98\\HUB30"),
          "98 SE, 2.x: its driver key gone: a leftover");
    run(1, oldNtKeys, oldNtVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && has(fix.Log, "device entry XHCI98\\COMPOSITE") &&
          has(fix.Log, "device on xhci98, the service or its file gone"),
          "XP, 2.x: a child entry, its service gone: leftovers");
    run(1, netKeys, netVals, netFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "device on xhcinet") &&
          r.Parts == X98_P_NET, "10: the network adapter on xhcinet: installed, networking");
    run(1, netGoneKeys, NULL, NULL, &r);
    CHECK(r.Verdict == X98_NONE && has(fix.Log, "device entry XHCICM\\TBNET"),
          "10: the adapter's entry alone: a leftover");
    run(0, net9xKeys, net9xVals, NULL, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "device XHCICM\\TBNET") &&
          r.Parts == X98_P_NET, "98 SE: the adapter with a live driver key: installed");
    run(1, NULL, NULL, oldInfFiles, &r);
    CHECK(r.Verdict == X98_NONE && has(fix.Log, "staged INF C:\\WINDOWS\\INF\\oem21.inf") &&
          has(fix.Log, "staged INF C:\\WINDOWS\\INF\\oem22.inf"),
          "INFs naming XHCI98\\ROOT_HUB and XHCICM\\TBNET: xHCI98's, staged");
    CHECK(inst_x98_inf_is_xhci98("%D%=Hub.Dev,XHCI98\\HUB\r\n") &&
          !inst_x98_inf_is_xhci98("%D%=Hub.Dev,RDCUXHCI\\HUB\r\n") &&
          !inst_x98_inf_is_xhci98("%D%=Net.Dev,RDCUCM\\TBNET\r\n"),
          "the INF reading: the old enumerator and the adapter, never this project's");
    CHECK(inst_x98_is_id("XHCI98\\ROOT_HUB\\0", &part) && part == X98_P_USB &&
          inst_x98_is_id("usb\\xhci98_hub30\\5&1", &part) && part == X98_P_USB &&
          inst_x98_is_id("PCI\\XHCI98_TUNNEL\\3", &part) && part == X98_P_CM &&
          inst_x98_is_id("XHCICM\\TBNET\\1", &part) && part == X98_P_NET &&
          !inst_x98_is_id("USB\\RDCUXHCI_ROOT_HUB\\0", &part) &&
          !inst_x98_is_id("XHCICM\\OTHER\\1", &part) &&
          !inst_x98_is_id("USB\\ROOT_HUB30\\4&1", &part),
          "the ids xHCI98 gives, and not this project's or Windows'");

    /* The parts of each kind of evidence. */
    run(1, x98NtKeys, x98NtVals, x98NtFiles, &r);
    CHECK(r.Parts == (X98_P_USB | X98_P_HLPR | X98_P_TOOLS),
          "xHCI98 whole: the USB driver, the helper, the tools");
    run(1, tbKeys, tbVals, tbFiles, &r);
    CHECK(r.Parts == X98_P_CM, "the Thunderbolt part: the connection manager");
    run(0, vxdKeys, vxdVals, vxdFiles, &r);
    CHECK(r.Parts == X98_P_PFW, "XHCIPFW.VXD: the PCI-port filter");
    run(1, markKeys, markVals, markFiles, &r);
    CHECK(r.Parts == X98_P_MARK, "the mark service");
    run(1, toolKeys, toolVals, toolFiles, &r);
    CHECK(r.Parts == 0, "a retained tools folder adds no installed part");

    /* Versions. */
    CHECK(inst_x98_version_text("3.6.0.0", v) && inst_x98_version_cmp(v, v3600) == 0,
          "a DisplayVersion read");
    CHECK(!inst_x98_version_text("3.6.0", v) && !inst_x98_version_text("3.6.0.0.1", v) &&
          !inst_x98_version_text("3.x.0.0", v) && !inst_x98_version_text("65536.0.0.0", v) &&
          !inst_x98_version_text("", v), "a version not of four numbers is not read");
    memset(&rel, 0, sizeof(rel));
    inst_x98_release_add(&rel, X98_PRESENT, v2310);
    inst_x98_release_add(&rel, X98_PRESENT, v3600);
    CHECK(rel.Read == 2 && rel.Mixed && inst_x98_version_cmp(rel.Top, v3600) == 0,
          "two versions: the highest, mixed");
    memset(&rel, 0, sizeof(rel));
    inst_x98_release_add(&rel, X98_PRESENT, v3600);
    inst_x98_release_add(&rel, X98_PRESENT, v3600);
    CHECK(!rel.Mixed, "the same version twice: not mixed");

    /* The decision, row by row (section 6.3). */
    run(1, unKeyKeys, NULL, NULL, &r);
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_UNREAD, "evidence not read: stop");
    run(1, x98NtKeys, x98NtVals, x98NtFiles, &r);
    strcpy(r.Unread, "x");
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UNREAD,
          "installed with something not read: the unread row first");
    run(1, afterKeys, afterVals, afterFiles, &r);
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_INSTALL, "leftovers alone: the install");
    run(1, x98NtKeys, x98NtVals, x98NtFiles, &r);
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_UPGRADE && missing == 0,
          "3.6.0.0 whole, everything in place: the upgrade");
    facts_upgrade(&r);
    memset(&rel, 0, sizeof(rel));
    inst_x98_release_add(&rel, X98_PRESENT, v3610);
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_NEWER, "a release above 3.6.0.0: stop");
    facts_upgrade(&r);
    inst_x98_release_add(&rel, X98_UNREADABLE, NULL);
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_NEWER, "an image's version not read: stop");
    facts_upgrade(&r);
    memset(&rel, 0, sizeof(rel));
    inst_x98_release_add(&rel, X98_PRESENT, v2310);
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UPGRADE, "2.3.1.0: the upgrade");
    facts_upgrade(&r);
    facts.RestartOwed = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_RESTART, "a restart owed: stop");
    facts.RestartOwed = -1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UNREAD, "the restart's reading not read: stop");
    memset(&rel, 0, sizeof(rel));
    inst_x98_release_add(&rel, X98_PRESENT, v3610);
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UNREAD,
          "the restart's reading not read and a newer release: the unread row first");
    inst_x98_release_add(&rel, X98_UNREADABLE, NULL);
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UNREAD,
          "the restart's reading not read and a version not read: the unread row first");
    run(1, tbKeys, tbVals, tbFiles, &r);
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_UPGRADE && missing == 0,
          "the connection manager, replaced where the package holds rdcucm: "
          "the upgrade (record 0056, section 8)");
    CHECK((X98_P_REPLACED & X98_P_TB) == X98_P_TB &&
          X98_P_TB == (X98_P_CM | X98_P_PFW | X98_P_MARK) &&
          (X98_P_REPLACED & X98_P_NET) == 0,
          "the package replaces the connection manager, XHCIPFW and the mark "
          "service, not networking");
    facts.Replaces = X98_P_REPLACED & ~X98_P_TB;
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_PART && missing == X98_P_CM,
          "a package without the connection manager: stop, naming it");
    run(0, vxdKeys, vxdVals, vxdFiles, &r);
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_UPGRADE,
          "XHCIPFW.VXD replaced: the upgrade");
    facts.Replaces = X98_P_REPLACED & ~X98_P_TB;
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_PART && missing == X98_P_PFW,
          "XHCIPFW.VXD, no connection manager in the package: stop");
    run(1, markKeys, markVals, markFiles, &r);
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_UPGRADE,
          "the mark service replaced: the upgrade");
    facts.Replaces = X98_P_REPLACED & ~X98_P_TB;
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_PART &&
          missing == X98_P_MARK,
          "the mark service, no connection manager in the package: stop");
    run(1, netKeys, netVals, netFiles, &r);
    r.Parts |= X98_P_UAS | X98_P_USB | X98_P_MSI;
    facts_upgrade(&r);
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_PART &&
          missing == (X98_P_NET | X98_P_UAS), "networking and the UAS driver: stop, both named");
    facts.Replaces |= X98_P_UAS | X98_P_NET;
    CHECK(inst_x98_decide(&facts, &missing) == X98_D_UPGRADE && missing == 0,
          "with their replacements carried, and xhcimsi needing none: the upgrade");
    run(1, x98NtKeys, x98NtVals, x98NtFiles, &r);
    facts_upgrade(&r);
    facts.Unattended = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_SWITCH, "unattended without the switch: stop");
    facts.UpgradeSwitch = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UPGRADE, "unattended with the switch: the upgrade");
    facts.Material = 0;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_MATERIAL, "the material not complete: stop");
    facts.Material = -1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_MATERIAL, "the material not read: stop");
    facts.Material = 1;
    facts.RolledBefore = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_ROLLED,
          "rolled back before, unattended: stop");
    facts.Force = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UPGRADE, "with /force: the upgrade");
    facts.Unattended = 0;
    facts.Force = 0;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UPGRADE,
          "rolled back before, at the keyboard: the upgrade, the failure shown first");
    facts.RestartOwed = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_RESTART,
          "rolled back before and a stop's row: the stop");
}

static void test_98se_upgrade_modes(void)
{
    X98_RESULT r;

    run(0, x98NtmpKeys, x98NtmpVals, x98NtmpFiles, &r);
    facts_upgrade(&r);
    CHECK(r.Verdict == X98_INSTALLED && inst_x98_decide(&facts, NULL) == X98_D_UPGRADE,
          "98 SE with a live xHCI98 controller offers the interactive upgrade");
    facts.Unattended = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_SWITCH,
          "98 SE unattended Setup requires /upgrade");
    facts.UpgradeSwitch = 1;
    CHECK(inst_x98_decide(&facts, NULL) == X98_D_UPGRADE,
          "98 SE unattended Setup accepts /upgrade");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    X98_RESULT r;
    char text[1024];

    /* The table's files, as a restart owed names them (design record
     * 0056, section 2.2). */
    CHECK(inst_x98_is_file("\\??\\C:\\WINDOWS\\system32\\drivers\\XHCI98.SYS"),
          "is_file: the driver's image, any case, a full path");
    CHECK(inst_x98_is_file("C:\\WINDOWS\\SYSTEM32\\DRIVERS\\xhci98.tmp"),
          "is_file: its temporary name");
    CHECK(inst_x98_is_file("xhcipf2.sys") && inst_x98_is_file("xhcipf2.tmp"),
          "is_file: the alternating image and its temporary name");
    CHECK(inst_x98_is_file("C:\\XHCI98\\XHCITR.EXE"), "is_file: a tool");
    CHECK(inst_x98_is_file("C:\\WINDOWS\\INF\\xhcicmf.inf"),
          "is_file: an INF under xHCI98's name");
    CHECK(inst_x98_is_file("C:\\WINDOWS\\SYSTEM\\XHCIPFW.VXD"),
          "is_file: the static VxD");
    CHECK(!inst_x98_is_file("C:\\WINDOWS\\system32\\drivers\\rdcuxhci.sys"),
          "is_file: not this project's image");
    CHECK(!inst_x98_is_file("usbd.sys") && !inst_x98_is_file("usbui.dll"),
          "is_file: not Windows' own files xHCI98 copies");
    CHECK(!inst_x98_is_file("xhci98.sy") && !inst_x98_is_file("xhci.tmp") &&
          !inst_x98_is_file(NULL), "is_file: no near name, no path");
    CHECK(inst_x98_service_at(0) != NULL &&
          strcmp(inst_x98_service_at(0), "xhci98") == 0 &&
          inst_x98_service_at(9) == NULL, "service_at: the first, the end");

    /* RDC alone, and what is never evidence: none, no leftover. */
    run(1, rdcNtKeys, rdcNtVals, rdcNtFiles, &r);
    CHECK(r.Verdict == X98_NONE, "RDC alone on NT: none");
    CHECK_EQ(r.Leftovers, 0, "RDC alone on NT: no leftover");
    CHECK(r.Found[0] == '\0' && r.Unread[0] == '\0', "RDC alone on NT: nothing found");
    run(0, rdc9xKeys, rdc9xVals, rdc9xFiles, &r);
    CHECK(r.Verdict == X98_NONE, "RDC alone on 98 SE: none");
    CHECK_EQ(r.Leftovers, 0, "RDC alone on 98 SE: no leftover");
    run(0, clean9xKeys, NULL, NULL, &r);
    CHECK(r.Verdict == X98_NONE, "a clean 98 SE: none, not unreadable");
    run(1, NULL, NULL, NULL, &r);
    CHECK(r.Verdict == X98_NONE, "nothing at all: none");

    /* Each kind of evidence. */
    run(1, x98NtKeys, x98NtVals, x98NtFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED, "xHCI98 whole: installed");
    CHECK(has(r.Found, "service xhci98"), "xHCI98 whole: its service");
    CHECK(has(r.Found, "device on xhci98"), "xHCI98 whole: a device on it");
    CHECK(has(r.Found, "uninstall entry"), "xHCI98 whole: the uninstall entry");
    CHECK(has(r.Found, "install folder"), "xHCI98 whole: its folder");
    CHECK(has(r.Found, "service xhcihlpr"), "a service with no ImagePath: its default image");
    run(1, mixedWin7Keys, mixedWin7Vals, mixedWin7Files, &r);
    CHECK(r.Verdict == X98_INSTALLED && r.Parts == X98_P_USB &&
          has(r.Found, "device on xhci98"),
          "Windows 7: xhci98 plus USBXHCI detects the USB-only install");
    CHECK(!has(r.Found, "FFFF1849") && !has(r.Found, "USBXHCI"),
          "the Windows backport is outside the xHCI98 footprint");
    run(1, tbKeys, tbVals, tbFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "service xhcicm"),
          "the Thunderbolt part alone: installed");
    run(0, toolKeys, toolVals, toolFiles, &r);
    CHECK(r.Verdict == X98_NONE && has(fix.Log, "install folder D:"),
          "98 SE or ME: a recorded folder with tools alone allows uninstall");
    run(1, toolKeys, toolVals, toolFiles, &r);
    CHECK(r.Verdict == X98_NONE && has(fix.Log, "install folder D:"),
          "XP: a recorded folder with tools alone allows uninstall");
    run(1, pfwKeys, NULL, pfwFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "service xhcipfw"),
          "the filter on its alternate image: installed");
    run(1, markKeys, markVals, markFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "service xhcimark"),
          "the mark service by its ImagePath: installed");
    run(1, filtKeys, filtVals, NULL, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "filter on xhcipfw"),
          "a filter on a live service: installed");
    CHECK(has(fix.Log, "service xhcipfw, its image gone"), "its image gone is logged");
    run(0, x98NtmpKeys, x98NtmpVals, x98NtmpFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "device on xhci98"),
          "98 SE: bound by NTMPDriver with the file present: installed");
    run(0, x98HubKeys, x98HubVals, NULL, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "device USB\\XHCI98_ROOT_HUB"),
          "98 SE: a USB\\XHCI98_ entry with a live driver key: installed");
    run(0, vxdKeys, vxdVals, vxdFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "XHCIPFW.VXD"),
          "98 SE: XHCIPFW.VXD by its static-VxD key: installed");
    run(0, vxdKeys, vxdVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 1, "its key without the file: a leftover");

    /* After xHCI98's uninstall: leftovers alone, none stops. */
    run(1, afterKeys, afterVals, afterFiles, &r);
    CHECK(r.Verdict == X98_NONE, "after the uninstall: none");
    CHECK(has(fix.Log, "service xhci98, marked for deletion"), "marked for deletion: a leftover");
    CHECK(has(fix.Log, "service xhcicm, its image gone"), "image gone: a leftover");
    CHECK(has(fix.Log, "device entry USB\\XHCI98_ROOT_HUB"), "a device entry: a leftover");
    CHECK(has(fix.Log, "record Software\\xhci98, its folder empty or gone"), "the record: a leftover");
    CHECK(has(fix.Log, "USB Tree at login, its program gone"), "the Run value: a leftover");
    CHECK(has(fix.Log, "staged INF C:\\WINDOWS\\INF\\oem12.inf"),
          "a staged INF: logged and left (maintainers: \"Log it and continue\")");
    CHECK(has(fix.Log, "folder C:\\XHCI98"), "the folder: a leftover");
    CHECK_EQ(r.Leftovers, 7, "seven leftovers");
    inst_x98_log_line(&r, text, sizeof(text));
    CHECK(strcmp(text, "xhci98: not installed; its leftovers above are left as they are") == 0,
          "the log line with leftovers");

    /* The reading contract: unreadable stops; an INF is a leftover at most. */
    run(1, unKeyKeys, NULL, NULL, &r);
    CHECK(r.Verdict == X98_UNREAD && has(r.Unread, SVC "xhcicm"), "a key that does not open: unread");
    run(1, unEnumKeys, NULL, NULL, &r);
    CHECK(r.Verdict == X98_UNREAD && has(r.Unread, ENUMNT), "an enumeration that fails: unread");
    run(1, unValKeys, unValVals, NULL, &r);
    CHECK(r.Verdict == X98_UNREAD, "a value that cannot be read: unread");
    run(1, NULL, NULL, unInfFiles, &r);
    CHECK(r.Verdict == X98_NONE && has(fix.Log, "not read (an INF"), "an unreadable INF: logged");

    /* The INF reader. */
    CHECK(inst_x98_inf_is_xhci98("AddService=xhcicm,,CmFilter.AddService\r\n"), "an INF of xhcicm");
    CHECK(inst_x98_inf_is_xhci98("%D%=Hub.Dev,usb\\xhci98_hub\r\n"), "an INF by its device id");
    CHECK(!inst_x98_inf_is_xhci98("AddService=xhci98x,2,X\r\n"), "another service's name");
    CHECK(!inst_x98_inf_is_xhci98("AddService=rdcuxhci,2,X\r\nUSB\\RDCUXHCI_HUB\r\n"), "this project's INF");
    CHECK(!inst_x98_inf_is_xhci98("; xhci98 in a comment\r\n"), "the word alone");
    {
        static const char old[] = "[Version]\nProvider=%M%\nDriverVer=01/01/2020,0.1.0.0\n"
            "[Install]\nAddService=rdcuxhci,2,X\n"
            "[Models]\n%D%=Legacy,USB\\XHCI98_HUB\n"
            "[Strings]\nM=\"Retro Driver Consortium\"\n";
        static const char current[] = "[Version]\nProvider=Retro Driver Consortium\n"
            "DriverVer=01/01/2020,0.1.2.0\n[Install]\nAddService=rdcuxhci,2,X\n";

        CHECK(!inst_x98_inf_is_xhci98(old), "ownership outranks a shared model ID");
        CHECK(inst_inf_older_owned(old, current, "rdcuxhci"), "refresh an older RDC INF");
        CHECK(!inst_inf_older_owned(current, old, "rdcuxhci"), "preserve a newer RDC INF");
        CHECK(!inst_inf_older_owned(old, old, "rdcuxhci"), "preserve the same version");
    }
    CHECK(inst_x98_is_service("XHCIPFF") && !inst_x98_is_service("stor98") &&
          !inst_x98_is_service("rdcuxhci"), "the table's services");

    /* The Run values: this project's Tree starts under its own name, and
     * xHCI98's is read only by the guard (rdcu_inst_x98w.c reads the literal
     * "xHCI98 USB Tree"), so the two never name the same value. */
    CHECK(strcmp(INST_TRAY_RUN_VALUE, "RDC USB Tree") == 0,
          "this project's Run value is RDC USB Tree");
    CHECK(strcmp(INST_TRAY_RUN_VALUE, "xHCI98 USB Tree") != 0,
          "this project's Run value is not xHCI98's");
    CHECK(strcmp(INST_TRAY_RUN_KEY,
                 "Software\\Microsoft\\Windows\\CurrentVersion\\Run") == 0,
          "the Run key is the same key");

    /* xHCI98's name on this project's Tree (an earlier build's value): not
     * evidence and not a leftover, its program present or gone; xHCI98's
     * own Tree under it stays evidence, or a leftover when gone. */
    CHECK(inst_x98_run_is_ours("\"C:\\RDCUSB\\RDCUTR32.EXE\" /tray") &&
          inst_x98_run_is_ours("C:\\RDCUSB\\rdcutr64.exe") &&
          inst_x98_run_is_ours("%windir%\\RDCU\\RDCUTR32.EXE"),
          "this project's Tree by its file name");
    CHECK(!inst_x98_run_is_ours("\"C:\\XHCI98\\XHCITR.EXE\" /tray") &&
          !inst_x98_run_is_ours("C:\\XHCI98\\XHCITR64.EXE") &&
          !inst_x98_run_is_ours("C:\\X\\NOTRDCUTR32.EXE") &&
          !inst_x98_run_is_ours("") && !inst_x98_run_is_ours(NULL),
          "xHCI98's Tree and other programs are not this project's");
    /* The command line parsed, not cut at the first ".exe": a folder named
     * X.EXE does not end the path, and a name going on past ".EXE" is not
     * the Tree's. */
    CHECK(inst_x98_run_is_ours("\"C:\\TOOLS.EXE\\RDCUTR32.EXE\" /tray") &&
          inst_x98_run_is_ours("C:\\TOOLS.EXE\\RDCUTR32.EXE /tray") &&
          inst_x98_run_is_ours("C:\\Program Files\\RDC USB\\RDCUTR32.EXE"),
          "a folder named X.EXE, quoted or not, and spaces before the name");
    CHECK(!inst_x98_run_is_ours("\"C:\\OTHER\\RDCUTR32.EXE.COM\"") &&
          !inst_x98_run_is_ours("C:\\OTHER\\RDCUTR32.EXE.COM") &&
          !inst_x98_run_is_ours("C:\\OTHER\\RDCUTR32.EXE.COM /tray") &&
          !inst_x98_run_is_ours("\"C:\\RDCUTR32.EXE\\XHCITR.EXE\" /tray"),
          "a name going on past .EXE, and the Tree's name as a folder");
    run(1, runKeys, ourRunVals, ourRunFiles, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 0 && r.Found[0] == '\0',
          "this project's Tree under xHCI98's name: none, no leftover");
    CHECK(has(fix.Log, "not evidence: USB Tree at login"),
          "this project's Tree under xHCI98's name: logged as not evidence");
    run(1, runKeys, our64RunVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 0,
          "this project's x64 Tree under xHCI98's name, its file gone: none, "
          "no leftover");
    run(0, runKeys, ourRunVals, ourRunFiles, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 0,
          "98 SE: this project's Tree under xHCI98's name: none");
    run(1, runKeys, theirRunVals, theirRunFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && has(r.Found, "USB Tree at login"),
          "xHCI98's own Tree at login with its file: installed");
    run(1, runKeys, theirRunVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 1 &&
          has(fix.Log, "USB Tree at login, its program gone"),
          "xHCI98's own Tree at login, its file gone: a leftover");
    run(1, runKeys, unRunVals, NULL, &r);
    CHECK(r.Verdict == X98_UNREAD && has(r.Unread, RUN),
          "the Run value under xHCI98's name unreadable: unread");

    /* Turned off, its program there or gone: a leftover, never evidence. */
    run(1, offKeys, offNtVals, offFiles, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 1 && r.Found[0] == '\0' &&
          has(fix.Log, "USB Tree at login, turned off"),
          "msconfig's copy alone, its program there: a leftover, not installed");
    run(1, offKeys, offNtVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 1,
          "msconfig's copy alone, its program gone: a leftover");
    run(0, offKeys, off9xVals, offFiles, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 1 &&
          has(fix.Log, "USB Tree at login, turned off"),
          "98 SE and ME: the Run- value alone: a leftover, not installed");
    run(1, offKeys, off9xVals, offFiles, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 0,
          "NT: no Run- value read");
    run(0, offKeys, offNtVals, offFiles, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 0,
          "98 SE and ME: no msconfig key read");
    run(1, offKeys, offOursVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 0 &&
          has(fix.Log, "not xHCI98's Tree, left"),
          "this project's Tree turned off under xHCI98's name: no leftover");
    run(1, offKeys, offUnVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 0 &&
          has(fix.Log, "not read (a leftover at most)"),
          "a turned-off copy not read: said, decides nothing");
    run(1, offKeys, apprVals, NULL, &r);
    CHECK(r.Verdict == X98_NONE && r.Leftovers == 1 &&
          has(fix.Log, "its start-up approval"),
          "8 and 10: the start-up approval alone: a leftover");
    run(1, offRunKeys, apprRunVals, offFiles, &r);
    CHECK(r.Verdict == X98_INSTALLED && r.Leftovers == 0,
          "8 and 10: the approval beside the live Run value: installed, as "
          "the Run value says, the approval no leftover of its own");

    /* Its removal: the install, /notray and the uninstall each call the
     * same clear (rdcu_inst_eng.c tray_install and tray_remove). */
    {
        static const char *const runs[] = { "install", "/notray", "uninstall" };
        ORUN o;
        int i;
        char what[160];

        for (i = 0; i < 3; i++) {
            sprintf(what, "%s: this project's Tree under xHCI98's name removed",
                    runs[i]);
            CHECK(old_run(&o, "\"C:\\RDCUSB\\RDCUTR32.EXE\" /tray", P, 1, 0) ==
                      X98_OLDRUN_OURS && o.Deleted == 1, what);
            sprintf(what, "%s: the x64 Tree under xHCI98's name removed",
                    runs[i]);
            CHECK(old_run(&o, "C:\\RDCUSB\\RDCUTR64.EXE", P, 1, 0) ==
                      X98_OLDRUN_OURS && o.Deleted == 1, what);
            sprintf(what, "%s: the Tree in this install's folder by its short "
                    "form removed", runs[i]);
            CHECK(old_run(&o, "C:\\PROGRA~1\\RDCUSB~1\\RDCUTR32.EXE /tray", P,
                          1, 0) == X98_OLDRUN_OURS && o.Deleted == 1, what);
            sprintf(what, "%s: the Tree in this install's folder by its long "
                    "form, another case, removed", runs[i]);
            CHECK(old_run(&o, "\"c:\\program files\\rdc usb\\rdcutr32.exe\"", P,
                          1, 0) == X98_OLDRUN_OURS && o.Deleted == 1, what);
            sprintf(what, "%s: the Tree's name in an unrelated folder left",
                    runs[i]);
            CHECK(old_run(&o, "C:\\UNRELATED\\RDCUTR32.EXE", P, 1, 0) ==
                      X98_OLDRUN_ELSEWHERE && o.Deleted == 0 &&
                  strcmp(o.Path, "C:\\UNRELATED\\RDCUTR32.EXE") == 0, what);
            sprintf(what, "%s: under /list, the unrelated folder's left too",
                    runs[i]);
            CHECK(old_run(&o, "C:\\UNRELATED\\RDCUTR32.EXE", P, 1, 1) ==
                      X98_OLDRUN_ELSEWHERE && o.Deleted == 0, what);
            sprintf(what, "%s: a folder named TOOLS.EXE, not this install's, "
                    "left", runs[i]);
            CHECK(old_run(&o, "\"C:\\TOOLS.EXE\\RDCUTR32.EXE\" /tray", P, 1, 0) ==
                      X98_OLDRUN_ELSEWHERE && o.Deleted == 0 &&
                  strcmp(o.Path, "C:\\TOOLS.EXE\\RDCUTR32.EXE") == 0, what);
            sprintf(what, "%s: RDCUTR32.EXE.COM in this install's folder left",
                    runs[i]);
            CHECK(old_run(&o, "C:\\RDCUSB\\RDCUTR32.EXE.COM", P, 1, 0) ==
                      X98_OLDRUN_THEIRS && o.Deleted == 0, what);
            sprintf(what, "%s: RDCUTR32.EXE.COM elsewhere left", runs[i]);
            CHECK(old_run(&o, "\"C:\\OTHER\\RDCUTR32.EXE.COM\"", P, 1, 0) ==
                      X98_OLDRUN_THEIRS && o.Deleted == 0, what);
            sprintf(what, "%s: xHCI98's own Tree left", runs[i]);
            CHECK(old_run(&o, "\"C:\\XHCI98\\XHCITR.EXE\" /tray", P, 1, 0) ==
                      X98_OLDRUN_THEIRS && o.Deleted == 0, what);
            sprintf(what, "%s: no value of that name, nothing done", runs[i]);
            CHECK(old_run(&o, "", X98_ABSENT, 1, 0) == X98_OLDRUN_NONE &&
                      o.Deleted == 0, what);
            sprintf(what, "%s: under /list said, not removed", runs[i]);
            CHECK(old_run(&o, "C:\\RDCUSB\\RDCUTR32.EXE", P, 1, 1) ==
                      X98_OLDRUN_OURS && o.Deleted == 0, what);
            sprintf(what, "%s: a delete refused fails", runs[i]);
            CHECK(old_run(&o, "C:\\RDCUSB\\RDCUTR32.EXE", P, 0, 0) ==
                      X98_OLDRUN_FAILED, what);
            sprintf(what, "%s: an unreadable value fails, nothing deleted",
                    runs[i]);
            CHECK(old_run(&o, "", U, 1, 0) == X98_OLDRUN_FAILED &&
                      o.Deleted == 0, what);
        }
    }

    table_and_decision();
    test_98se_upgrade_modes();

    /* The texts (roadmap question 30). */
    run(1, tbKeys, tbVals, tbFiles, &r);
    inst_x98_message(&r, text, sizeof(text));
    CHECK(strcmp(text, "xHCI98 is installed on this computer (found: service xhcicm). "
                 "Uninstall xHCI98 first from Add/Remove Programs, restart Windows, "
                 "then run this Setup again. Nothing has been changed.") == 0,
          "the message");
    inst_x98_log_line(&r, text, sizeof(text));
    CHECK(strcmp(text, "xhci98: installed (service xhcicm); stopped before any change") == 0,
          "the log line");
    run(1, unKeyKeys, NULL, NULL, &r);
    inst_x98_message(&r, text, sizeof(text));
    CHECK(strcmp(text, "Setup could not check whether xHCI98 is installed: "
                 SVC "xhcicm could not be read. Nothing has been changed.") == 0,
          "the unread message");
    run(1, NULL, NULL, NULL, &r);
    inst_x98_message(&r, text, sizeof(text));
    CHECK(text[0] == '\0', "no message when none");

    printf("test_x98: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
