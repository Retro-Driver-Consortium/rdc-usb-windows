/* test_w95.c - the install on Windows 95, the rules alone
 * (src/installer/rdcu_inst_w95.c; design record 0057, section 7 and step
 * 5; questions 1192, 1194, 1327 to 1331, 1333 and 1380): the package's
 * place, the switches the route takes, the supplement's check, the
 * controllers' type (the class alone and the programming interface read),
 * the INF's models, classification and the plan, usbd.sys's decision and
 * its uninstall, the
 * install's record, and what each helper outcome counts. This project's
 * own suite.
 *
 * C89, built by tests/run-host-tests.ps1. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_w95.h"

#define H1 "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define H2 "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210"

static void test_root(void)
{
    char out[260];

    CHECK(inst_w95_root("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE",
                        "RDCUINST.EXE", out, sizeof(out)) &&
          strcmp(out, "C:\\PKG") == 0, "the package root");
    CHECK(inst_w95_root("C:\\PKG\\TOOLS\\RDCUINST\\rdcuinst.exe",
                        "RDCUINST.EXE", out, sizeof(out)) &&
          strcmp(out, "C:\\PKG") == 0, "without case");
    CHECK(!inst_w95_root("C:\\PKG\\RDCUINST.EXE", "RDCUINST.EXE", out,
                         sizeof(out)) && out[0] == '\0',
          "not in tools\\rdcuinst");
    CHECK(!inst_w95_root("\\tools\\rdcuinst\\RDCUINST.EXE", "RDCUINST.EXE",
                         out, sizeof(out)), "nothing before the tail");
    CHECK(!inst_w95_root("C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE",
                         "RDCUINST.EXE", out, 6), "a root that does not fit");
}

static void test_os_name(void)
{
    CHECK(strcmp(inst_os_name(0, 4UL, 0UL, 950UL), "Windows 95") == 0,
          "Windows 95 first-release display name");
    CHECK(strcmp(inst_os_name(0, 4UL, 0UL, 1111UL), "Windows 95") == 0,
          "Windows 95 OSR2 display name");
    CHECK(strcmp(inst_os_name(0, 4UL, 10UL, 1998UL), "Windows 98 First Edition") == 0,
          "Windows 98 first-edition display name");
    CHECK(strcmp(inst_os_name(0, 4UL, 10UL, 2222UL), "Windows 98 SE") == 0,
          "Windows 98 SE display name");
    CHECK(strcmp(inst_os_name(0, 4UL, 90UL, 3000UL), "Windows ME") == 0,
          "Windows ME display name");
    CHECK(strcmp(inst_os_name(1, 4UL, 0UL, 1381UL), "Windows") == 0,
          "Windows NT 4.0 display name");
}

static void test_obj_name(void)
{
    const char global[] = INST_RUN_GUARD;
    const char plain[] = "RdcuSetupRun";

    CHECK(strcmp(inst_obj_name(global, 1, 3UL), plain) == 0, "NT 3.1");
    CHECK(strcmp(inst_obj_name(global, 1, 3UL), plain) == 0, "NT 3.51");
    CHECK(strcmp(inst_obj_name(global, 1, 4UL), plain) == 0, "NT 4.0");
    CHECK(inst_obj_name(global, 1, 5UL) == global, "Windows 2000");
    CHECK(inst_obj_name(global, 1, 5UL) == global, "Windows XP");
    CHECK(inst_obj_name(global, 1, 6UL) == global, "Windows Vista");
    CHECK(inst_obj_name(global, 1, 6UL) == global, "Windows 7");
    CHECK(strcmp(inst_obj_name(global, 0, 5UL), plain) == 0,
          "non-NT ignores the major version");
    CHECK(inst_obj_name(plain, 1, 4UL) == plain, "already unqualified");
}

static void test_names(void)
{
    CHECK(strcmp(inst_w95_inf(STK_T_XHCI), "rdcuxhcw.inf") == 0, "xHCI's INF");
    CHECK(strcmp(inst_w95_inf(STK_T_EHCI), "rdcuehcw.inf") == 0, "EHCI's INF");
    CHECK(strcmp(inst_w95_inf(STK_T_UHCI), "rdcuehcw.inf") == 0, "UHCI's INF");
    CHECK(strcmp(inst_w95_inf(STK_T_OHCI), "rdcuehcw.inf") == 0, "OHCI's INF");
    CHECK(inst_w95_inf(STK_T_NONE) == NULL, "no type, no INF");
    CHECK(strcmp(inst_w95_ours(STK_T_XHCI), "rdcuxhci") == 0, "xHCI ours");
    CHECK(strcmp(inst_w95_ours(STK_T_UHCI), "rdcuehci") == 0, "UHCI ours");
    CHECK(inst_w95_ours(7) == NULL, "no type, none ours");
    CHECK(inst_w95_own_name("RDCUXHCW.INF") && inst_w95_own_name("rdcuehcw.inf") &&
          inst_w95_own_name("rdcuxhci.sys") && inst_w95_own_name("RDCUEHCI.SYS") &&
          inst_w95_own_name("RDCUHDU.INF") && inst_w95_own_name("rdcuserw.inf") &&
          inst_w95_own_name("rdcuhdu.sys") &&
          inst_w95_own_name("rdcuser.sys") &&
          inst_w95_own_name("rdcunetw.inf") && inst_w95_own_name("rdcunet.sys") &&
          inst_w95_own_name("rdcumscw.inf") && inst_w95_own_name("rdcumsiw.inf") &&
          inst_w95_own_name("rdcumsio.inf") &&
          inst_w95_own_name("rdcumsc.sys") && inst_w95_own_name("RDCUMSIO.PDR"),
          "the package's own names");
    CHECK(!inst_w95_own_name("rdcuxhci.inf") && !inst_w95_own_name("usbd.sys") &&
          !inst_w95_own_name("rdcuusbd.sys") && !inst_w95_own_name("hidclass.sys") &&
          !inst_w95_own_name(""),
          "other names are not the route's own");
}

static void test_printer(void)
{
    int a, b, c;
    for (a = -1; a <= 1; a++) for (b = -1; b <= 1; b++)
        for (c = -1; c <= 1; c++) {
            int want = a == 1 && b == 1 && c == 1 ? W95_CLS_CARRY :
                       a == 0 && b == 0 && c == 0 ? W95_CLS_NONE : W95_CLS_PARTIAL;
            CHECK_EQ(inst_w95_class_triplet(a, b, c), want, "complete printer or serial set only");
        }
    CHECK(inst_w95_own_name("RDCUPRNW.INF") &&
          inst_w95_own_name("rdcuprn.sys") && inst_w95_own_name("rdcuprmn.dll"),
          "printer owned file names");
    {
        W95_REC r;
        W95_REC parsed;
        char text[8192];
        int j;
        memset(&r, 0, sizeof(r));
        r.Printer = 1;
        r.InfCount = 9;
        for (j = 0; j < 9; j++) sprintf(r.InfPath[j], "C:\\WINDOWS\\INF\\OTHER\\%d.INF", j);
        CHECK(inst_w95_rec_text(&r, text, sizeof(text)) &&
              inst_w95_rec_parse(text, &parsed) && parsed.InfCount == 9 && parsed.Printer,
              "record holds all nine current INFs");
    }
    {
        static const char hash[] =
            "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
        static const char twice[] = "HIDN 0123456789abcdef0123456789abcdef0123456789"
            "abcdef0123456789abcdef C:\\X\\hidclass.sys\r\nEND\r\n";
        W95_REC r, parsed;
        char text[4096];
        int j;

        /* Bit 0 the receipt, bit 1 the publication under way. */
        for (j = 0; j < 4; j++) {
            memset(&r, 0, sizeof(r));
            if (j & 1) {
                strcpy(r.HidPath, "C:\\WIN\\WINWDM\\hidclass.sys");
                strcpy(r.HidHash, hash);
            }
            if (j & 2) {
                strcpy(r.HidNextPath, "D:\\Other Kit\\hidclass.sys");
                strcpy(r.HidNextHash, hash);
            }
            CHECK(inst_w95_rec_text(&r, text, sizeof(text)) &&
                  inst_w95_rec_parse(text, &parsed) &&
                  strcmp(parsed.HidPath, r.HidPath) == 0 &&
                  strcmp(parsed.HidHash, r.HidHash) == 0 &&
                  strcmp(parsed.HidNextPath, r.HidNextPath) == 0 &&
                  strcmp(parsed.HidNextHash, r.HidNextHash) == 0,
                  "the HID and HIDN rows are read back");
        }
        strcpy(strstr(text, "END"), twice);
        CHECK(!inst_w95_rec_parse(text, &parsed), "a second HIDN row is refused");
        strcpy(r.HidNextPath, "D:\\Other Kit\\other.sys");
        CHECK(!inst_w95_rec_text(&r, text, sizeof(text)), "HIDN names the stand-in only");
    }
    CHECK(inst_w95_refused(0, 1, "Unknown") && inst_w95_refused(0, 1, "unknown") && inst_w95_refused(0, 0, ""),
          "an entry without a driver");
    CHECK(!inst_w95_refused(1, 1, "Unknown") && !inst_w95_refused(-1, 1, "Unknown") && !inst_w95_refused(0, 1, "Ports") &&
          !inst_w95_refused(0, -1, ""), "one with a driver, a class or an unread value is left");
    CHECK(inst_w95_prn_owned(1, 2, 1, 1, 1), "resume interrupted key creation");
    CHECK(!inst_w95_prn_owned(1, 2, 1, 1, 0), "missing Driver requires saved intent");
    CHECK(!inst_w95_prn_owned(1, 0, 1, 1, 1), "intent cannot claim a foreign Driver");
    CHECK(inst_w95_prn_owned(0, 0, 0, 0, 0), "fresh registration");
    CHECK(inst_w95_prn_owned(1, 1, 1, 1, 0), "owned registration and DLL");
    CHECK(inst_w95_prn_owned(0, 0, 1, 1, 0), "retry after key removal");
    CHECK(!inst_w95_prn_owned(1, 0, 1, 1, 0), "foreign Driver left");
    CHECK(!inst_w95_prn_owned(1, 1, 1, 0, 0), "foreign DLL left");
    CHECK(!inst_w95_prn_owned(-1, 1, 1, 1, 0), "unreadable key left");
    CHECK(!inst_w95_prn_owned(1, 1, -1, 1, 0), "unreadable DLL left");
    CHECK(!inst_w95_prn_owned(1, 1, 0, 1, 0), "absent DLL grants no key ownership");
    CHECK(!inst_w95_prn_owned(0, 0, 1, 0, 0), "foreign DLL beside absent key left");
}

#ifdef INST_PM_KEY
/* Record 0250: the monitor plan shared by the 95 and 98 to ME uninstalls.
 * Arguments: key, driver, subkeys, dll, receipt, match. */
static void test_prnmon_plan(void)
{
    const int all = INST_PM_KEY | INST_PM_DLL | INST_PM_FORGET;

    CHECK(inst_prnmon_plan(1, 1, 0, 1, 1, 1) == all,
          "owned key and DLL are both removed, the receipt last");
    CHECK(inst_prnmon_plan(-1, 0, 0, 1, 1, 1) == INST_PM_STOP &&
          inst_prnmon_plan(1, -1, 0, 1, 1, 1) == INST_PM_STOP &&
          inst_prnmon_plan(1, 1, -1, 1, 1, 1) == INST_PM_STOP &&
          inst_prnmon_plan(1, 1, 0, -1, 1, 0) == INST_PM_STOP &&
          inst_prnmon_plan(1, 1, 0, 1, -1, 0) == INST_PM_STOP &&
          inst_prnmon_plan(0, 0, 0, -1, 1, 0) == INST_PM_STOP &&
          inst_prnmon_plan(0, 0, 0, 1, -1, 0) == INST_PM_STOP,
          "any unreadable reading changes nothing");
    CHECK(inst_prnmon_plan(0, -1, -1, 0, 0, 0) == INST_PM_FORGET,
          "Driver and subkeys are not read without a key");
    CHECK(inst_prnmon_plan(1, 1, 1, 1, 1, 1) == INST_PM_HELD &&
          inst_prnmon_plan(1, 1, 1, 0, 1, 0) == INST_PM_HELD,
          "subkeys keep key, DLL and receipt");
    CHECK(inst_prnmon_plan(1, 0, 0, 1, 1, 1) == INST_PM_KEEP &&
          inst_prnmon_plan(1, 2, 0, 1, 1, 1) == INST_PM_KEEP &&
          inst_prnmon_plan(1, 0, 0, 1, 1, 0) == (INST_PM_KEEP | INST_PM_FORGET) &&
          inst_prnmon_plan(1, 0, 1, 0, 0, 0) == (INST_PM_KEEP | INST_PM_FORGET),
          "a registration naming another DLL, or none, is left with any DLL");
    CHECK(inst_prnmon_plan(1, 1, 0, 1, 1, 0) == (INST_PM_KEEP | INST_PM_FORGET) &&
          inst_prnmon_plan(1, 1, 0, 1, 0, 0) == (INST_PM_KEEP | INST_PM_FORGET),
          "DLL bytes no receipt proves are left with the registration");
    CHECK(inst_prnmon_plan(1, 1, 0, 0, 1, 0) == (INST_PM_KEY | INST_PM_FORGET),
          "a missing DLL takes the key with the receipt's proof");
    CHECK(inst_prnmon_plan(1, 1, 0, 0, 0, 0) == (INST_PM_KEEP | INST_PM_FORGET),
          "a missing DLL without proof leaves the key");
    CHECK(inst_prnmon_plan(0, 0, 0, 1, 1, 1) == (INST_PM_DLL | INST_PM_FORGET),
          "after the restart the receipt alone removes the DLL");
    CHECK(inst_prnmon_plan(0, 0, 0, 1, 1, 0) == (INST_PM_KEEP | INST_PM_FORGET) &&
          inst_prnmon_plan(0, 0, 0, 1, 0, 0) == (INST_PM_KEEP | INST_PM_FORGET),
          "a DLL beside no key is left unless the receipt proves it");
    CHECK(inst_prnmon_plan(0, 0, 0, 0, 1, 0) == INST_PM_FORGET &&
          inst_prnmon_plan(0, 0, 0, 0, 0, 0) == INST_PM_FORGET,
          "nothing left: only the receipt goes");
}

/* Record 0250: the trusted inventory of shipped 98 and ME monitors. */
static void test_prnmon_shipped(void)
{
    CHECK(inst_prnmon_shipped("8b464205fd08646f60f6d9dc1b736838a992fda7d82e9506ec109369772ae6bb") &&
          inst_prnmon_shipped("45F2894CB3CCF85CB39475CECFF1F855BB35208386EA0096BC1F3FE0022C5E52"),
          "released monitor bytes are in the inventory, any case");
    CHECK(!inst_prnmon_shipped("8b464205fd08646f60f6d9dc1b736838a992fda7d82e9506ec109369772ae6ba") &&
          !inst_prnmon_shipped("") && !inst_prnmon_shipped(NULL),
          "other bytes are not");
}
#endif

static void test_printer_command(void)
{
    static const char exe[] = "C:\\WINDOWS\\RUNDLL32.EXE";
    static const char dll[] = "C:\\WINDOWS\\SYSTEM\\rdcuprmn.dll";
    static const char expected[] =
        "\"C:\\WINDOWS\\RUNDLL32.EXE\" C:\\WINDOWS\\SYSTEM\\rdcuprmn.dll,InstallMonitor";
    char cmd[128];

    CHECK(inst_w95_prn_cmd(cmd, sizeof(expected), exe, dll) &&
          strcmp(cmd, expected) == 0, "only the executable is quoted");
    CHECK(inst_w95_prn_cmd(cmd, sizeof(cmd), "C:\\WIN 95\\RUNDLL32.EXE",
                           "C:\\WIN95~1\\SYSTEM\\rdcuprmn.dll") &&
          strcmp(cmd, "\"C:\\WIN 95\\RUNDLL32.EXE\" "
                      "C:\\WIN95~1\\SYSTEM\\rdcuprmn.dll,InstallMonitor") == 0,
          "the executable may contain spaces while the DLL uses its alias");
    CHECK(!inst_w95_prn_cmd(cmd, sizeof(cmd), exe, "C:\\WIN 95\\rdcuprmn.dll"),
          "space in DLL refused");
    CHECK(!inst_w95_prn_cmd(cmd, sizeof(cmd), exe, "C:\\WIN,95\\rdcuprmn.dll"),
          "comma in DLL refused");
    CHECK(!inst_w95_prn_cmd(cmd, sizeof(cmd), exe, "C:\\WIN\"95\\rdcuprmn.dll"),
          "quote in DLL refused");
    CHECK(!inst_w95_prn_cmd(cmd, sizeof(cmd), exe, "C:rdcuprmn.dll"),
          "drive-relative DLL refused");
    CHECK(!inst_w95_prn_cmd(cmd, sizeof(expected) - 1, exe, dll),
          "command buffer must leave room for the terminator");
}

static void test_class_pair(void)
{
    CHECK_EQ(inst_w95_class_pair(1, 1), W95_CLS_CARRY, "both there: carried");
    CHECK_EQ(inst_w95_class_pair(0, 0), W95_CLS_NONE, "neither there: none");
    CHECK_EQ(inst_w95_class_pair(1, 0), W95_CLS_PARTIAL, "an INF with no image");
    CHECK_EQ(inst_w95_class_pair(0, 1), W95_CLS_PARTIAL, "an image with no INF");
    CHECK_EQ(inst_w95_class_pair(1, -1), W95_CLS_PARTIAL, "an image not read");
    CHECK_EQ(inst_w95_class_pair(-1, 1), W95_CLS_PARTIAL, "an INF not read");
    CHECK_EQ(inst_w95_class_pair(-1, -1), W95_CLS_PARTIAL, "neither read");

    CHECK(inst_w95_hid_extra(W95_CLS_CARRY, 1), "minidriver and stand-in: whole");
    CHECK(!inst_w95_hid_extra(W95_CLS_CARRY, 0), "minidriver, no stand-in: fault");
    CHECK(!inst_w95_hid_extra(W95_CLS_CARRY, -1), "minidriver, stand-in not read: fault");
    CHECK(inst_w95_hid_extra(W95_CLS_NONE, 0), "no minidriver: no stand-in needed");
    CHECK(inst_w95_hid_extra(W95_CLS_NONE, 1), "a stand-in alone is no fault");
}

static void test_msc_set(void)
{
    CHECK_EQ(inst_w95_msc_set(1, 1, 1, 1), W95_CLS_CARRY, "all four: carried");
    CHECK_EQ(inst_w95_msc_set(0, 0, 0, 0), W95_CLS_NONE, "none: none");
    CHECK_EQ(inst_w95_msc_set(1, 1, 1, 0), W95_CLS_PARTIAL, "no port driver file");
    CHECK_EQ(inst_w95_msc_set(1, 0, 1, 1), W95_CLS_PARTIAL, "no rdcumsiw.inf");
    CHECK_EQ(inst_w95_msc_set(0, 1, 1, 1), W95_CLS_PARTIAL, "no rdcumscw.inf");
    CHECK_EQ(inst_w95_msc_set(1, 1, 0, 1), W95_CLS_PARTIAL, "no image");
    CHECK_EQ(inst_w95_msc_set(1, 1, -1, 1), W95_CLS_PARTIAL, "the image not read");
    CHECK_EQ(inst_w95_msc_set(0, 0, 0, 1), W95_CLS_PARTIAL, "a port driver file alone");
}

static void test_switches(void)
{
    INST_OPTS o;
    int *refused[16];
    int n = 0;
    int i;

    memset(&o, 0, sizeof(o));
    CHECK(inst_w95_switches(&o) == NULL, "no switch");
    o.Uninstall = 1;
    o.List = 1;
    o.Yes = 1;
    o.Defaults = 1;
    o.Force = 1;
    o.NoPause = 1;
    o.Console = 1;
    o.Usb = 1;
    o.StkTick[STK_T_XHCI] = 1;
    o.StkUntick[STK_T_UHCI] = 1;
    strcpy(o.Log, "C:\\X.LOG");
    strcpy(o.Dir, "98-me");
    CHECK(inst_w95_switches(&o) == NULL, "every switch the route takes");
    refused[n++] = &o.Restage;
    refused[n++] = &o.Leftovers;
    refused[n++] = &o.Upgrade;
    o.Thunderbolt = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/thunderbolt is taken");
    o.Thunderbolt = 0;
    refused[n++] = &o.CmOnly;
    refused[n++] = &o.AllClass;
    refused[n++] = &o.Takeover;
    o.Storage = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/storage is taken");
    o.Storage = 0;
    o.NoStorage = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/nostorage is taken");
    o.NoStorage = 0;
    o.Pfw = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/rdcupfw is taken");
    o.Pfw = 0;
    o.NoPfw = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/nordcupfw is taken");
    o.NoPfw = 0;
    o.TbNet = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/tbnet reaches the package check");
    o.TbNet = 0;
    o.NoTbNet = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/notbnet reaches the package check");
    o.NoTbNet = 0;
    refused[n++] = &o.Devices;
    refused[n++] = &o.Eject;
    for (i = 0; i < n; i++) {
        *refused[i] = 1;
        CHECK(inst_w95_switches(&o) != NULL, "a switch the route does not take");
        *refused[i] = 0;
    }
    strcpy(o.To, "C:\\X");
    CHECK(inst_w95_switches(&o) != NULL, "/to is refused");
    o.To[0] = '\0';
    CHECK(inst_w95_switches(&o) == NULL, "back to the route's switches");
    /* Task 19.4: /set and /set /show are taken now. */
    o.SetCount = 1;
    o.SetIndex[0] = 0;
    o.SetValue[0] = 160;
    CHECK(inst_w95_switches(&o) == NULL, "/set is taken");
    o.SetCount = 0;
    o.SetShow = 1;
    CHECK(inst_w95_switches(&o) == NULL, "/set /show is taken");
    o.SetShow = 0;
}

static void test_supp(void)
{
    char t[512];

    CHECK(inst_w95_supp(0) == W95_SUPP_NONE, "no NTKERN.VXD: go on");
    CHECK(inst_w95_supp(1) == W95_SUPP_FOUND, "NTKERN.VXD: the supplement");
    CHECK(inst_w95_supp(-1) == W95_SUPP_UNREAD, "not read: stop");
    inst_w95_supp_text(W95_SUPP_FOUND, "C:\\WINDOWS\\SYSTEM\\VMM32\\NTKERN.VXD",
                       t, sizeof(t));
    CHECK(strstr(t, "NTKERN.VXD") != NULL && strstr(t, "Nothing has been") != NULL,
          "the supplement's text names the file and says nothing changed");
    inst_w95_supp_text(W95_SUPP_UNREAD, "P", t, sizeof(t));
    CHECK(strstr(t, "could not") != NULL, "the unread text");
    inst_w95_supp_text(W95_SUPP_NONE, "P", t, sizeof(t));
    CHECK(t[0] == '\0', "no text where it goes on");
    inst_w95_supp_text(W95_SUPP_FOUND, "P", t, 10);
    CHECK(strlen(t) == 9, "a text cut short at its buffer");
}

/* A controller: type, present, status read, status, problem, driver bound,
 * key gone, service, file state. */
static W95_CTL ctl(const char *id, int type, int present, int statusRead,
                   unsigned long status, unsigned long problem, int bound,
                   const char *service, int fileState)
{
    W95_CTL c;

    memset(&c, 0, sizeof(c));
    strcpy(c.Id, id);
    strcpy(c.Desc, id);
    c.Facts.Type = type;
    c.Facts.Present = present;
    c.Facts.StatusRead = statusRead;
    c.Facts.Status = status;
    c.Facts.Problem = problem;
    c.Facts.HasDriver = bound;
    c.Facts.FileState = fileState;
    strcpy(c.Service, service);
    c.Model = 1;    /* its INF names it, unless a case says otherwise */
    inst_w95_classify(&c);
    return c;
}

#define ST  STK_DN_STARTED

static void test_type(void)
{
    static const char hw[] = "PCI\\VEN_8086&DEV_7112&SUBSYS_00000000&REV_01\0"
                             "PCI\\VEN_8086&DEV_7112\0";
    static const char cc[] = "PCI\\VEN_8086&CC_0C0300\0PCI\\CC_0C0300\0PCI\\CC_0C03\0";
    static const char cx[] = "PCI\\CC_0C0330\0";
    static const char none[] = "PCI\\CC_0C03\0";

    CHECK(inst_w95_type(hw, sizeof(hw), cc, sizeof(cc)) == STK_T_UHCI, "UHCI");
    CHECK(inst_w95_type(hw, sizeof(hw), cx, sizeof(cx)) == STK_T_XHCI, "xHCI");
    CHECK(inst_w95_type(hw, sizeof(hw), none, sizeof(none)) == STK_T_NONE,
          "PCI\\CC_0C03 alone is no type");
}

/* Question 1333: the class alone, and the type read from offset 08h. */
static void test_class_only(void)
{
    /* As the first release gave qemu-xhci's (testing/installer-win95-
     * install.md, the reading of question 1328). */
    static const char hw[] = "PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\0"
                             "PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4\0"
                             "PCI\\VEN_1B36&DEV_000D&REV_01\0"
                             "PCI\\VEN_1B36&DEV_000D\0";
    static const char cc[] = "PCI\\CC_0C03\0";
    static const char cclow[] = "pci\\cc_0c03\0";
    static const char cx[] = "PCI\\CC_0C0330\0PCI\\CC_0C03\0";
    static const char other[] = "PCI\\CC_0C0300X\0PCI\\CC_0C030\0PCI\\CC_0C04\0";
    static const char cut[] = { 'P', 'C', 'I', '\\', 'C', 'C', '_', '0', 'C',
                                '0', '3' };

    CHECK(inst_w95_class_only(hw, sizeof(hw), cc, sizeof(cc)),
          "the first release's qemu-xhci: the class alone");
    CHECK(inst_w95_class_only(hw, sizeof(hw), cclow, sizeof(cclow)),
          "without case");
    CHECK(inst_w95_class_only(cc, sizeof(cc), hw, sizeof(hw)),
          "PCI\\CC_0C03 among the hardware ids");
    CHECK(!inst_w95_class_only(hw, sizeof(hw), cx, sizeof(cx)),
          "an id with the interface: its type, no read");
    CHECK(!inst_w95_class_only(hw, sizeof(hw), other, sizeof(other)),
          "longer, shorter or other classes are not the class");
    CHECK(!inst_w95_class_only(hw, sizeof(hw), cut, sizeof(cut)),
          "an item with no NUL in its bytes is not read");
    CHECK(!inst_w95_class_only(hw, sizeof(hw), NULL, 0), "no compatible ids");

    CHECK(inst_w95_config_type(0x0C033001UL) == STK_T_XHCI, "0C0330: xHCI");
    CHECK(inst_w95_config_type(0x0C032010UL) == STK_T_EHCI, "0C0320: EHCI");
    CHECK(inst_w95_config_type(0x0C031000UL) == STK_T_OHCI, "0C0310: OHCI");
    CHECK(inst_w95_config_type(0x0C0300FFUL) == STK_T_UHCI, "0C0300: UHCI, any revision");
    CHECK(inst_w95_config_type(0x0C034000UL) == STK_T_NONE, "0C0340: no type served");
    CHECK(inst_w95_config_type(0x0C03FE00UL) == STK_T_NONE, "0C03FE: a device port");
    CHECK(inst_w95_config_type(0x0C033100UL) == STK_T_NONE, "0C0331: no type");
    CHECK(inst_w95_config_type(0x0C053000UL) == W95_PCI_NOT_USB, "0C05: not USB");
    CHECK(inst_w95_config_type(0x0D033000UL) == W95_PCI_NOT_USB, "0D03: not USB");
    CHECK(inst_w95_config_type(0xFFFFFFFFUL) == W95_PCI_NOT_USB,
          "all ones (no device): not USB");
    CHECK(inst_w95_config_type(0UL) == W95_PCI_NOT_USB, "zero: not USB");
}

/* Question 1333: the INF's models over a controller's ids. */
static void test_inf_names(void)
{
    static const char inf[] =
        "; a comment naming PCI\\VEN_1234&DEV_5678\r\n"
        "[Version]\r\nSignature=\"$CHICAGO$\"\r\n\r\n"
        "[Manufacturer]\r\n%Mfg%=EhciModels ; the models\r\n\r\n"
        "[EhciModels]\r\n"
        "%UhciDesc%=Ehci.Dev,PCI\\CC_0C0300\r\n"
        "%EhciDesc%=Ehci.Dev, PCI\\VEN_8086&DEV_293A , PCI\\VEN_8086&DEV_293C\r\n"
        "%RootHubDesc%=RootHub.Dev,USB\\RDCUEHCI_ROOT_HUB\r\n"
        "%Quoted%=Ehci.Dev ; PCI\\VEN_1111&DEV_2222\r\n"
        "\r\n[Ehci.Dev]\r\nAddReg=X\r\n";
    static const char ich9[] = "PCI\\VEN_8086&DEV_293C&SUBSYS_11001AF4&REV_03\0"
                               "PCI\\VEN_8086&DEV_293C\0PCI\\CC_0C03\0";
    static const char low[] = "pci\\ven_8086&dev_293a\0";
    static const char piix[] = "PCI\\VEN_8086&DEV_7020\0PCI\\CC_0C03\0";
    static const char comment[] = "PCI\\VEN_1234&DEV_5678\0PCI\\VEN_1111&DEV_2222\0";
    static const char child[] = "USB\\RDCUEHCI_ROOT_HUB\0";
    static const char nomfg[] = "[Version]\r\n[EhciModels]\r\n"
                                "%E%=Ehci.Dev,PCI\\VEN_8086&DEV_293C\r\n";
    static const char nomodels[] = "[Manufacturer]\r\n%M%=Gone\r\n";
    static const char twomfg[] = "[Manufacturer]\r\n%A%=A\r\n%B%=B,NTx86\r\n"
                                 "[A]\r\n%X%=Xhci.Dev,PCI\\VEN_1B36&DEV_000E\r\n"
                                 "[B]\r\n%X%=Xhci.Dev,PCI\\VEN_1B36&DEV_000D\r\n";
    static const char qx[] = "PCI\\VEN_1B36&DEV_000D\0";

    CHECK(inst_w95_inf_names(inf, "Ehci.Dev", ich9, sizeof(ich9)) == 1,
          "the ICH9's EHCI named by its vendor and device");
    CHECK(inst_w95_inf_names(inf, "ehci.dev", low, sizeof(low)) == 1,
          "section and id without case, fields trimmed");
    CHECK(inst_w95_inf_names(inf, "Ehci.Dev", piix, sizeof(piix)) == 0,
          "a controller no model names: none");
    CHECK(inst_w95_inf_names(inf, "Ehci.Dev", comment, sizeof(comment)) == 0,
          "an id in a comment is no model's");
    CHECK(inst_w95_inf_names(inf, "Ehci.Dev", child, sizeof(child)) == 0,
          "an id of another section is not the controller's");
    CHECK(inst_w95_inf_names(nomfg, "Ehci.Dev", ich9, sizeof(ich9)) == -1,
          "no [Manufacturer]: not read");
    CHECK(inst_w95_inf_names(nomodels, "Ehci.Dev", ich9, sizeof(ich9)) == -1,
          "a models section not there: not read");
    CHECK(inst_w95_inf_names(twomfg, "Xhci.Dev", qx, sizeof(qx)) == 1,
          "every manufacturer's models read");
    CHECK(inst_w95_inf_names(NULL, "Xhci.Dev", qx, sizeof(qx)) == -1,
          "no INF text");
    CHECK(inst_w95_inf_names("[Manufacturer]\r\n\r\n[A]\r\n%X%=Xhci.Dev,"
                             "PCI\\VEN_1B36&DEV_000D\r\n", "Xhci.Dev", qx,
                             sizeof(qx)) == -1,
          "a [Manufacturer] naming no models section: not read");
    CHECK(strcmp(inst_w95_inf_section(STK_T_XHCI), "Xhci.Dev") == 0 &&
          strcmp(inst_w95_inf_section(STK_T_OHCI), "Ehci.Dev") == 0 &&
          inst_w95_inf_section(STK_T_NONE) == NULL, "each type's section");
}

/* The package's INF of that name, as tests/run-host-tests.ps1 stages it
 * beside the suite (..\nt3-4\, the same file 95\ carries); NULL not read. */
#ifdef _WIN32
#define W95_INF_DIR "..\\nt3-4\\"
#else
#define W95_INF_DIR "../nt3-4/"
#endif
static char *read_inf(const char *name)
{
    static char text[3][65536];
    static int next;
    char path[256];
    FILE *f;
    size_t n;
    char *t = text[next++ % 3];

    strcpy(path, W95_INF_DIR);
    strcat(path, name);
    f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    n = fread(t, 1, sizeof(text[0]) - 1, f);
    fclose(f);
    t[n] = '\0';
    return t;
}

/* Design record 0257: the class route. Windows 95's first release gives a
 * controller its vendor and device ids and PCI\CC_0C03 alone; a controller
 * pciread typed is installed by its type's class-code model where no model
 * names its ids. */
static void test_class_route(void)
{
    static const char inf[] =
        "[Manufacturer]\r\n%Mfg%=EhciModels\r\n"
        "[EhciModels]\r\n"
        "%UhciDesc%=Ehci.Dev,PCI\\CC_0C0300\r\n"
        "%OhciDesc%=Ehci.Dev,PCI\\CC_0C0310\r\n"
        "%EhciDesc%=Ehci.Dev,PCI\\CC_0C0320\r\n"
        "%EhciDesc%=Ehci.Dev,PCI\\VEN_8086&DEV_293A\r\n"
        "%RootHubDesc%=RootHub.Dev,PCI\\CC_0C0330\r\n";
    static const char noOhci[] =
        "[Manufacturer]\r\n%Mfg%=EhciModels\r\n"
        "[EhciModels]\r\n%UhciDesc%=Ehci.Dev,PCI\\CC_0C0300\r\n";
    /* QEMU's pci-ohci on the first release (the 0.1.4.0 reading); the ICH9
     * EHCI and the PIIX3 UHCI. */
    static const char ohci[] = "PCI\\VEN_106B&DEV_003F&SUBSYS_11001AF4&REV_00\0"
                               "PCI\\VEN_106B&DEV_003F\0PCI\\CC_0C03\0";
    static const char ich9[] = "PCI\\VEN_8086&DEV_293A\0PCI\\CC_0C03\0";
    static const char uhci[] = "PCI\\VEN_8086&DEV_7020\0PCI\\CC_0C03\0";
    static const char xhci[] = "PCI\\VEN_1B36&DEV_000D\0PCI\\CC_0C03\0";
    static const char xhci2[] = "PCI\\VEN_1234&DEV_ABCD\0PCI\\CC_0C03\0";
    static const char osr2[] = "PCI\\VEN_106B&DEV_003F\0PCI\\CC_0C0310\0";
    W95_CTL c[3];
    STK_BOX b[STK_TYPES];
    int first[STK_TYPES];
    int tick[STK_TYPES];
    int untick[STK_TYPES];
    const char *why;
    char *real;
    int n;

    CHECK(strcmp(inst_w95_class_id(STK_T_UHCI), "PCI\\CC_0C0300") == 0 &&
          strcmp(inst_w95_class_id(STK_T_OHCI), "PCI\\CC_0C0310") == 0 &&
          strcmp(inst_w95_class_id(STK_T_EHCI), "PCI\\CC_0C0320") == 0 &&
          strcmp(inst_w95_class_id(STK_T_XHCI), "PCI\\CC_0C0330") == 0 &&
          inst_w95_class_id(STK_T_NONE) == NULL &&
          inst_w95_class_id(W95_T_CM) == NULL, "each type's class-code id");

    CHECK(inst_w95_model(inf, STK_T_OHCI, 1, ohci, sizeof(ohci)) == 2,
          "the first release's OHCI, typed by pciread: the class route");
    CHECK(inst_w95_model(inf, STK_T_UHCI, 1, uhci, sizeof(uhci)) == 2,
          "a UHCI likewise");
    CHECK(inst_w95_model(inf, STK_T_EHCI, 1, ich9, sizeof(ich9)) == 1,
          "an EHCI a model names by its ids: Windows 95's own match, not the class route");
    CHECK(inst_w95_model(inf, STK_T_OHCI, 0, ohci, sizeof(ohci)) == 0,
          "not typed by pciread: no class route");
    CHECK(inst_w95_model(inf, STK_T_OHCI, 0, osr2, sizeof(osr2)) == 1,
          "a class code with its interface among the ids: named (OSR2's form)");
    CHECK(inst_w95_model(noOhci, STK_T_OHCI, 1, ohci, sizeof(ohci)) == 0,
          "an INF with no OHCI model: none");
    CHECK(inst_w95_model("[Manufacturer]\r\n%M%=X\r\n[X]\r\n"
                         "%O%=Ehci.Dev,PCI\\VEN_1234&DEV_0001,PCI\\CC_0C0310\r\n",
                         STK_T_OHCI, 1, ohci, sizeof(ohci)) == 0,
          "the class code as a model's second id only: no class route "
          "(the helper takes the node's hardware id, the first)");
    CHECK(inst_w95_model(inf, STK_T_XHCI, 1, xhci, sizeof(xhci)) == 0,
          "a class-code id under another section (a root hub's) is not the controller's");
    CHECK(inst_w95_model(inf, W95_T_CM, 1, ohci, sizeof(ohci)) == 0,
          "no class-code id for the connection manager: none");
    CHECK(inst_w95_model("[Manufacturer]\r\n%M%=Gone\r\n", STK_T_OHCI, 1, ohci,
                         sizeof(ohci)) == -1, "an INF not read: -1");

    /* The package's INFs as they stand. */
    real = read_inf("rdcuehcw.inf");
    CHECK(real != NULL, "rdcuehcw.inf read");
    if (real != NULL) {
        CHECK(inst_w95_model(real, STK_T_OHCI, 1, ohci, sizeof(ohci)) == 2,
              "rdcuehcw.inf: QEMU's pci-ohci on the first release, the class route");
        CHECK(inst_w95_model(real, STK_T_UHCI, 1, uhci, sizeof(uhci)) == 2,
              "rdcuehcw.inf: the PIIX3 UHCI, the class route");
        CHECK(inst_w95_model(real, STK_T_EHCI, 1, ich9, sizeof(ich9)) == 1,
              "rdcuehcw.inf: the ICH9 EHCI by its ids (question 1380)");
        CHECK(inst_w95_model(real, STK_T_EHCI, 1, uhci, sizeof(uhci)) == 2,
              "rdcuehcw.inf: an EHCI it does not name, the class route");
    }
    real = read_inf("rdcuxhcw.inf");
    CHECK(real != NULL, "rdcuxhcw.inf read");
    if (real != NULL) {
        CHECK(inst_w95_model(real, STK_T_XHCI, 1, xhci, sizeof(xhci)) == 1,
              "rdcuxhcw.inf: qemu-xhci by its ids");
        CHECK(inst_w95_model(real, STK_T_XHCI, 1, xhci2, sizeof(xhci2)) == 2,
              "rdcuxhcw.inf: an xHCI it does not name, the class route");
    }

    /* The plan and the rows: Model 2 installs as Model 1 does. */
    memset(tick, 0, sizeof(tick));
    memset(untick, 0, sizeof(untick));
    c[0] = ctl("O1", STK_T_OHCI, 1, 1, 0, 0, 0, "", 1);
    c[0].Model = 2;
    c[0].ClassOnly = 1;
    c[1] = ctl("U1", STK_T_UHCI, 1, 1, 0, 0, 0, "", 1);
    c[1].Model = 0;
    c[2] = ctl("E1", STK_T_EHCI, 1, 1, 0, 0, 0, "", 1);
    n = inst_w95_plan(c, 3, tick, untick, b, first, &why);
    CHECK(why == NULL && n == 2 && c[0].Install && !c[1].Install &&
          c[2].Install, "the class route installed beside a named one; no model, not");
    CHECK(strcmp(inst_w95_row(&c[0], first), "Install") == 0 &&
          strcmp(inst_w95_row(&c[1], first),
                 "Skip (its INF names none of its ids)") == 0,
          "rows: Install on the class route; Skip with no model");
    untick[STK_T_OHCI] = 1;
    n = inst_w95_plan(c, 3, tick, untick, b, first, &why);
    CHECK(n == 0 && !c[0].Install, "/noohci: the class route is left too");
    untick[STK_T_OHCI] = 0;
    c[0] = ctl("O2", STK_T_OHCI, 1, 1, 0, 0, 1, "rdcuehci", 1);
    c[0].Model = 2;
    n = inst_w95_plan(c, 1, tick, untick, b, first, &why);
    CHECK(n == 1 && c[0].Install &&
          strcmp(inst_w95_row(&c[0], first), "Update") == 0,
          "ours on the class route: updated");
    c[0] = ctl("C1", W95_T_CM, 1, 1, 0, 0, 0, "", 1);
    c[0].Model = 2;
    n = inst_w95_cm_plan(c, 1, 1, &b[0]);
    CHECK(n == 0 && !c[0].Install, "the connection manager takes no class route");
}

static void test_classify(void)
{
    W95_CTL c;

    c = ctl("A", STK_T_XHCI, 1, 1, 0, 0, 0, "", 1);
    CHECK(c.Ctrl.State == STK_S_UNSERVED, "no driver: unserved");
    c = ctl("A", STK_T_UHCI, 1, 1, ST, 0, 1, "rdcuehci", 1);
    CHECK(c.Ctrl.State == STK_S_SERVED && c.Ctrl.Owner == STK_O_OURS,
          "UHCI on rdcuehci: ours, served");
    c = ctl("A", STK_T_OHCI, 1, 1, 0, 10, 1, "RDCUEHCI", 1);
    CHECK(c.Ctrl.State == STK_S_FAILED && c.Ctrl.Owner == STK_O_OURS,
          "OHCI on rdcuehci, not started: ours, failed");
    c = ctl("A", STK_T_XHCI, 1, 1, ST, 0, 1, "rdcuehci", 1);
    CHECK(c.Ctrl.Owner == STK_O_OTHER, "xHCI on rdcuehci is not ours");
    c = ctl("A", STK_T_UHCI, 1, 1, ST, 0, 1, "*WINUSB", 1);
    CHECK(c.Ctrl.State == STK_S_SERVED && c.Ctrl.Owner == STK_O_OTHER,
          "another driver's loader: another's");
    c = ctl("A", STK_T_UHCI, 1, 1, 0, STK_PROB_DISABLED, 0, "", 1);
    CHECK(c.Ctrl.State == STK_S_DISABLED, "disabled with no driver");
    c = ctl("A", STK_T_UHCI, 1, 0, 0, 0, 1, "rdcuehci", 1);
    CHECK(c.Ctrl.State == STK_S_UNREAD, "status not read");
    c = ctl("A", STK_T_XHCI, 1, 1, ST, 0, 1, "rdcuxhci", 0);
    CHECK(c.Ctrl.State == STK_S_FAILED && c.Ctrl.FileGone, "started, file gone");
    c = ctl("A", STK_T_XHCI, 1, 1, ST, 0, 1, "rdcuxhci", -1);
    CHECK(c.Ctrl.State == STK_S_UNREAD, "started, file not read");
    c = ctl("A", STK_T_XHCI, 0, 1, ST, 0, 1, "rdcuxhci", 1);
    CHECK(c.Ctrl.State == STK_S_ABSENT, "not present");
}

/* The NHI has its own choice and INF, independent of the USB boxes. */
static void test_cm(void)
{
    W95_CTL c[4];
    STK_BOX b;
    W95_REC rec;
    W95_REC back;
    char text[W95_REC_BYTES];
    int done[W95_INFS] = { 0, 0, 0 };
    int ask;
    int def;
    int first[STK_TYPES] = { 0, 0, 0, 0 };
    INST_ENV env;
    int value;
    static const char ids[] = "PCI\\VEN_8086&DEV_15BF\0\0";
    static const char no[] = "PCI\\VEN_8086&DEV_15C0\0\0";
    static const char inf[] = "[Manufacturer]\r\n%M%=CmModels\r\n"
        "[CmModels]\r\n%N%=Cm.Dev,PCI\\VEN_8086&DEV_15BF\r\n"
        "%U%=Cm.Dev,PCI\\CC_0C0340\r\n";

    CHECK(strcmp(inst_w95_inf(W95_T_CM), "rdcucmw.inf") == 0 &&
          strcmp(inst_w95_inf_section(W95_T_CM), "Cm.Dev") == 0 &&
          strcmp(inst_w95_ours(W95_T_CM), "rdcucm") == 0,
          "NHI INF, section and service");
    CHECK(inst_w95_inf_names(inf, "Cm.Dev", ids, sizeof(ids)) == 1 &&
          inst_w95_inf_names(inf, "Cm.Dev", no, sizeof(no)) == 0,
          "only an NHI model in the INF binds");
    CHECK(inst_w95_inf_names(inf, "Cm.Dev", "PCI\\CC_0C0340\0\0", sizeof("PCI\\CC_0C0340\0\0")) == 1,
          "USB4 class model binds");
    c[0] = ctl("N1", W95_T_CM, 1, 1, 0, 0, 0, "", 1);
    c[1] = ctl("N2", W95_T_CM, 1, 1, ST, 0, 1, "rdcucm", 1);
    c[2] = ctl("X1", STK_T_XHCI, 1, 1, 0, 0, 0, "", 1);
    CHECK(c[0].Ctrl.State == STK_S_UNSERVED &&
          c[1].Ctrl.Owner == STK_O_OURS, "new and installed NHI classified");
    CHECK(inst_w95_cm_plan(c, 3, 1, &b) == 2 && c[0].Install &&
          c[1].Install && !c[2].Install, "NHI choice independent of USB");
    CHECK(strcmp(inst_w95_row(&c[1], first), "Update") == 0,
          "installed NHI update row");
    CHECK(inst_w95_cm_plan(c, 3, 0, &b) == 0 && !c[1].Install,
          "declining leaves installed NHI");
    c[0] = ctl("N1", W95_T_CM, 1, 1, 0, STK_PROB_DISABLED, 0, "", 1);
    c[1] = ctl("N2", W95_T_CM, 1, 0, 0, 0, 0, "", 1);
    c[2] = ctl("N3", W95_T_CM, 1, 1, ST, 0, 1, "other", 1);
    c[2].Model = 0;
    CHECK(inst_w95_cm_plan(c, 3, 1, &b) == 0,
          "disabled, unread and unmatched NHIs left");
    CHECK(c[2].Ctrl.Owner == STK_O_OTHER, "another NHI driver is not ours");
    c[0] = ctl("N1", W95_T_CM, 1, 1, 0, STK_PROB_DISABLED, 1, "rdcucm", 1);
    CHECK(inst_w95_cm_plan(c, 1, 1, &b) == 1,
          "our disabled NHI can be repaired");
    CHECK(inst_tb_decide(1, 1, 0, 0, 0, 0, 0, 0, &ask, &def) == 0 && ask,
          "ordinary install asks the Thunderbolt question");
    CHECK(inst_tb_decide(1, 1, 1, 1, 0, 0, 0, 0, &ask, &def) == 1 && !ask,
          "/thunderbolt includes the connection manager");
    CHECK(inst_tb_box_default(1, 1, 0, 0, 1) == 1 &&
          inst_tb_box_default(1, 1, 0, 1, 1) == 0,
          "default updates ours and leaves another driver");
    {
        static const char x98Up[] = "xhcicm\0";
        static const char rdcUp[] = "rdcucm\0";
        static const char other[] = "nhi\0";
        static const char titan[] = "PCI\\VEN_8086&DEV_15E9&SUBSYS_0000" "\0"
                                    "PCI\\VEN_8086&DEV_15E9\0";
        static const char plain[] = "PCI\\VEN_8086&DEV_1E31\0";
        static const char near_[] = "PCI\\VEN_8086&DEV_15E90\0";
        static const char barlow[] = "PCI\\VEN_8086&DEV_5782" "\0"
                                     "PCI\\VEN_8086&DEV_5785\0";
        static const char portHw[] = "PCI\\VEN_8086&DEV_15EA&CC_0604\0";
        static const char other2[] = "PCI\\VEN_8086&DEV_1E31\0";

        CHECK(inst_tb_bound("rdcucm", NULL, 0, 1, 0) == INST_TB_BOUND_RDC &&
              inst_tb_bound("xhcicm", NULL, 0, 1, 0) == INST_TB_BOUND_X98 &&
              inst_tb_bound("XHCICM", NULL, 0, 1, 0) == INST_TB_BOUND_X98,
              "a host interface bound to RDC's or xHCI98's connection manager");
        CHECK(inst_tb_bound("rdcuxhci", NULL, 0, 0, 1) == INST_TB_BOUND_RDC &&
              inst_tb_bound("xhci98", NULL, 0, 0, 1) == INST_TB_BOUND_X98,
              "the xHCI of a known host bound to RDC's or xHCI98's driver");
        CHECK(inst_tb_bound("xhci98", NULL, 0, 0, 0) == INST_TB_BOUND_NONE &&
              inst_tb_bound("xhcicm", NULL, 0, 0, 0) == INST_TB_BOUND_NONE &&
              inst_tb_bound("rdcuxhci", NULL, 0, 0, 0) == INST_TB_BOUND_NONE,
              "an ordinary xHCI or a non-host service is not a Thunderbolt part");
        CHECK(inst_tb_bound("", x98Up, sizeof(x98Up), 0, 0) == INST_TB_BOUND_X98 &&
              inst_tb_bound("", rdcUp, sizeof(rdcUp), 0, 0) == INST_TB_BOUND_RDC &&
              inst_tb_bound("pci", other, sizeof(other), 0, 0) == INST_TB_BOUND_NONE,
              "a tunnel port's filter names its connection manager");
        CHECK(inst_tb_xhci_host(barlow, sizeof(barlow)) &&
              inst_tb_xhci_host("PCI\\VEN_8086&DEV_5785", 22),
              "the xHCI of a Barlow Ridge host (rdcuxhci.inf's two ids) is found");
        CHECK(inst_tb_installed_dev(1, 0, "xhci98", NULL, 0, barlow, sizeof(barlow), 0) == 1 &&
              inst_tb_installed_dev(1, 0, "rdcuxhci", NULL, 0, barlow, sizeof(barlow), 0) == 1 &&
              inst_tb_installed_dev(1, 0, "xhci98", NULL, 0, other2, sizeof(other2), 0) == 0 &&
              inst_tb_installed_dev(0, 0, "xhci98", NULL, 0, barlow, sizeof(barlow), 0) == 0,
              "a present Barlow Ridge xHCI bound to xHCI98 or RDC counts as Thunderbolt installed");
        CHECK(inst_tb_installed_dev(0, 0, "rdcucm", NULL, 0, other2, sizeof(other2), 1) == 0 &&
              inst_tb_installed_dev(1, 1, "rdcucm", NULL, 0, other2, sizeof(other2), 1) == 0 &&
              inst_tb_installed_dev(1, 0, "rdcucm", NULL, 0, other2, sizeof(other2), 1) == 1,
              "a devnode counts only when present and not a leftover, before its service is read");
        CHECK(inst_tb_installed_dev(1, 0, "usbhub", rdcUp, sizeof(rdcUp), other2, sizeof(other2), 0) == 0 &&
              inst_tb_installed_dev(1, 0, "usbhub", x98Up, sizeof(x98Up), other2, sizeof(other2), 0) == 0 &&
              inst_tb_installed_dev(1, 0, "pci", rdcUp, sizeof(rdcUp), portHw, sizeof(portHw), 0) == 1 &&
              inst_tb_installed_dev(1, 0, "pci", x98Up, sizeof(x98Up), portHw, sizeof(portHw), 0) == 1 &&
              inst_tb_installed_dev(0, 0, "pci", rdcUp, sizeof(rdcUp), portHw, sizeof(portHw), 0) == 0,
              "a connection manager in the filters counts only on a Thunderbolt or USB4 port");
        CHECK(inst_tb_xhci_host(titan, sizeof(titan)) &&
              inst_tb_xhci_host("PCI\\VEN_1B21&DEV_2426", 21) &&
              !inst_tb_xhci_host(plain, sizeof(plain)) &&
              !inst_tb_xhci_host(near_, sizeof(near_)) &&
              !inst_tb_xhci_host(NULL, 0),
              "the xHCI of an Intel Thunderbolt host or the ASM4242 is found by its ids, an ordinary xHCI is not");
        CHECK(inst_tb_bound("nhi", NULL, 0, 1, 0) == INST_TB_BOUND_NONE &&
              inst_tb_bound(NULL, NULL, 0, 1, 1) == INST_TB_BOUND_NONE,
              "Intel's driver and no service are not bound to either");
        CHECK(inst_tb_box_default(1, 1, 0, 0, inst_tb_bound("xhcicm", NULL, 0,
                                                            1, 0) != 0) == 1 &&
              inst_tb_box_default(1, 1, 0, 0, 0) == 0 &&
              inst_tb_box_default(1, 1, 0, 1, 1) == 0,
              "the box starts ticked over xHCI98's host interface, not over a free or Intel one");
    }
    inst_w95_done(STK_T_EHCI, 1, done);
    inst_w95_done(STK_T_XHCI, 1, done);
    CHECK(!inst_w95_nocopy(W95_T_CM, done), "USB copies do not cover CM");
    inst_w95_done(W95_T_CM, 0, done);
    CHECK(!inst_w95_nocopy(W95_T_CM, done), "failed NHI job does not cover CM");
    inst_w95_done(W95_T_CM, 1, done);
    CHECK(inst_w95_nocopy(W95_T_CM, done), "later NHI uses CM copy state");
    CHECK(inst_w95_own_name("RDCUCMW.INF") &&
          inst_w95_own_name("RDCUCM.SYS") &&
          !inst_w95_own_name("rdcucmf.inx"), "only Windows 95 CM files owned");
    CHECK(inst_w95_un_takes(1, "RDCUCM") == W95_UN_REMOVE &&
          inst_w95_un_takes(1, "other") == W95_UN_OTHER &&
          inst_w95_un_takes(-1, "rdcucm") == W95_UN_UNREAD,
          "uninstall removes only our read NHI binding");
    memset(&rec, 0, sizeof(rec));
    CHECK(inst_w95_rec_ctl(&rec, "PCI\\NHI\\0") &&
          inst_w95_rec_sum(&rec, "rdcucmw.inf", H1) &&
          inst_w95_rec_sum(&rec, "rdcucm.sys", H2) &&
          inst_w95_rec_set(&rec, "RdcUsbCmNet") &&
          inst_w95_rec_text(&rec, text, sizeof(text)) &&
          inst_w95_rec_parse(text, &back) && back.Whole &&
          back.CtlCount == 1 && back.SumCount == 2 && back.SetCount == 1,
          "NHI, image, INF and network setting survive record round trip");
    CHECK(inst_w95_rec_sum(&rec, "rdcucmw.inf", H2) &&
          inst_w95_rec_sum_remove(&rec, "rdcucmw.inf", H2, 1, H1) &&
          !inst_w95_rec_sum_remove(&rec, "rdcucmw.inf", H2, 0, H1) &&
          !inst_w95_rec_sum_remove(&rec, "rdcucmw.inf", H2, 1, H2),
          "CM update removes old INF bytes only after successful replacement");
    memset(&env, 0, sizeof(env));
    env.Major = 4;
    env.Arch = INST_ARCH_X86;
    value = inst_value_find("RdcUsbCmNetE2E");
    CHECK(value >= 0 && inst_value_allowed(value, &env, 1) &&
          !inst_value_allowed(value, &env, 2), "95 accepts CM networking range");
    value = inst_value_find("RdcUsbCmPollIdleMs");
    CHECK(value >= 0 && inst_value_allowed(value, &env, 50),
          "95 accepts CM range settings");
    CHECK(inst_tb_decide(1, 1, 0, 0, 0, 0, 0, 0, &ask, &def) == 0 && ask,
          "ordinary CM install asks the existing question");
    CHECK(inst_tb_decide(1, 1, 1, 0, 0, 0, 0, 1, &ask, &def) == 1 && !ask,
          "yes updates an installed CM");
    CHECK(inst_tb_decide(1, 1, 1, 1, 0, 0, 0, 0, &ask, &def) == 1 && !ask,
          "thunderbolt selects CM without asking");
    CHECK(!inst_value_older_apply(INST_APPLY_NT_CM, &env) &&
          !inst_value_older_apply(INST_APPLY_NT5_CM, &env) &&
          !inst_value_older_apply(INST_APPLY_9X_CM, &env),
          "system-specific CM classes retain the older-route exclusions");
}

static void test_plan(void)
{
    W95_CTL c[8];
    STK_BOX b[STK_TYPES];
    int first[STK_TYPES];
    int tick[STK_TYPES];
    int untick[STK_TYPES];
    const char *why;
    int n;

    memset(tick, 0, sizeof(tick));
    memset(untick, 0, sizeof(untick));
    c[0] = ctl("X1", STK_T_XHCI, 1, 1, 0, 0, 0, "", 1);          /* free      */
    c[1] = ctl("U1", STK_T_UHCI, 1, 1, ST, 0, 1, "*WINUSB", 1);  /* another's */
    c[2] = ctl("E1", STK_T_EHCI, 1, 1, ST, 0, 1, "rdcuehci", 1); /* ours      */
    c[3] = ctl("E2", STK_T_EHCI, 1, 1, 0, 0, 0, "", 1);          /* free      */
    c[4] = ctl("O1", STK_T_OHCI, 1, 1, 0, STK_PROB_DISABLED, 0, "", 1);
    c[5] = ctl("O2", STK_T_OHCI, 1, 0, 0, 0, 0, "", 1);          /* unread    */
    n = inst_w95_plan(c, 6, tick, untick, b, first, &why);
    CHECK(why == NULL, "no refusal");
    /* Question 1435: another's UHCI holds the three boxes unticked, so
     * the free EHCI is not installed; ours keeps its driver and gets the
     * package's file; the xHCI box is its own. */
    CHECK(n == 2, "one install and one update");
    CHECK(c[0].Install, "the free xHCI controller");
    CHECK(first[STK_T_XHCI] && !first[STK_T_EHCI] && !first[STK_T_UHCI] &&
          !first[STK_T_OHCI], "the xHCI box ticked, the three unticked");
    CHECK(!c[1].Install, "another's UHCI left");
    CHECK(c[2].Install, "our EHCI updated under the unticked box");
    CHECK(!c[3].Install, "the free EHCI not installed");
    CHECK(!c[4].Install, "a disabled OHCI left");
    CHECK(!c[5].Install, "an unread controller skipped");
    CHECK(strcmp(inst_w95_row(&c[0], first), "Install") == 0, "row: install");
    CHECK(strcmp(inst_w95_row(&c[2], first), "Update") == 0,
          "row: ours under an unticked box");
    untick[STK_T_EHCI] = 1;
    n = inst_w95_plan(c, 6, tick, untick, b, first, &why);
    CHECK(n == 1 && !c[2].Install, "an untick that was asked for updates nothing");
    CHECK(strcmp(inst_w95_row(&c[2], first), "Leave (the RDC driver stays)") == 0,
          "row: ours where the untick was asked for");
    untick[STK_T_EHCI] = 0;
    n = inst_w95_plan(c, 6, tick, untick, b, first, &why);
    CHECK(strcmp(inst_w95_row(&c[3], first), "Skip (box not ticked)") == 0,
          "row: an unticked free controller");
    CHECK(strcmp(inst_w95_row(&c[1], first), "Leave (another driver runs it)") == 0,
          "row: another's");
    CHECK(strcmp(inst_w95_row(&c[4], first), STK_DISABLED_ROW) == 0, "row: disabled");
    CHECK(strcmp(inst_w95_row(&c[5], first), "Skip (could not be read)") == 0,
          "row: unread");

    /* /uhci ticks the three over another's driver: our EHCI updated and the
     * free one installed with it (question 1435). */
    tick[STK_T_UHCI] = 1;
    n = inst_w95_plan(c, 5, tick, untick, b, first, &why);
    CHECK(why == NULL, "/uhci taken");
    CHECK(c[1].Install, "/uhci: installed over another's");
    CHECK(c[2].Install && c[3].Install, "/uhci: both EHCI too");
    CHECK(first[STK_T_EHCI] && first[STK_T_OHCI], "/uhci: the three ticked");
    CHECK(!c[4].Install, "a disabled OHCI still left");
    CHECK(n == 4, "four installs");
    CHECK(strcmp(inst_w95_row(&c[2], first), "Update") == 0, "row: update");
    /* /uhci with /noehci: the three act as one, so they contradict. */
    untick[STK_T_EHCI] = 1;
    inst_w95_plan(c, 5, tick, untick, b, first, &why);
    CHECK(why != NULL && strstr(why, "/uhci and /noehci") != NULL,
          "/uhci with /noehci refused, both named");
    /* /noehci alone: none of the three. */
    tick[STK_T_UHCI] = 0;
    n = inst_w95_plan(c, 5, tick, untick, b, first, &why);
    CHECK(why == NULL, "/noehci taken");
    CHECK(!c[1].Install && !c[2].Install && !c[3].Install,
          "/noehci: none of the three");
    CHECK(n == 1, "the xHCI install alone");
    untick[STK_T_EHCI] = 0;
    /* A tick of one held to the other boxes' refusals: /uhci over an OHCI
     * that could not be read is refused. */
    tick[STK_T_UHCI] = 1;
    inst_w95_plan(c, 6, tick, untick, b, first, &why);
    CHECK(why != NULL && strstr(why, "/ohci") != NULL,
          "/uhci where the OHCI box could not be read: refused");
    tick[STK_T_UHCI] = 0;

    /* Nothing holds the three: ticked together, a type with no controller
     * taking no part. */
    c[1] = ctl("U2", STK_T_UHCI, 1, 1, 0, 0, 0, "", 1);
    n = inst_w95_plan(c, 4, tick, untick, b, first, &why);
    CHECK(why == NULL && n == 4, "the three ticked, four installs");
    CHECK(first[STK_T_UHCI] && first[STK_T_EHCI] && !first[STK_T_OHCI],
          "no OHCI controller: no OHCI box");

    /* Both switches of a box: refused. */
    tick[STK_T_XHCI] = 1;
    untick[STK_T_XHCI] = 1;
    inst_w95_plan(c, 5, tick, untick, b, first, &why);
    CHECK(why != NULL, "/xhci with /noxhci refused");
    tick[STK_T_XHCI] = 0;
    untick[STK_T_XHCI] = 0;

    /* A controller of a type not read leaves the whole box unticked (the
     * 98 rule, inst_stk_box): the free one beside it is not installed
     * either until the box is ticked by its switch. */
    memset(tick, 0, sizeof(tick));
    memset(untick, 0, sizeof(untick));
    c[0] = ctl("X1", STK_T_XHCI, 1, 1, 0, 0, 0, "", 1);
    c[1] = ctl("X2", STK_T_XHCI, 1, 0, 0, 0, 0, "", 1);
    n = inst_w95_plan(c, 2, tick, untick, b, first, &why);
    CHECK(n == 0 && !first[STK_T_XHCI], "an unread xHCI: the box unticked");
    tick[STK_T_XHCI] = 1;
    n = inst_w95_plan(c, 2, tick, untick, b, first, &why);
    CHECK(why != NULL, "/xhci where the box could not be read: refused");

    /* A disabled controller beside a free one of its type: the box ticked
     * for the free one, the disabled one left (question 69). */
    memset(tick, 0, sizeof(tick));
    c[0] = ctl("X1", STK_T_XHCI, 1, 1, 0, 0, 0, "", 1);
    c[1] = ctl("X3", STK_T_XHCI, 1, 1, 0, STK_PROB_DISABLED, 0, "", 1);
    c[2] = ctl("X4", STK_T_XHCI, 1, 1, 0, STK_PROB_DISABLED, 1, "*WINUSB", 1);
    tick[STK_T_XHCI] = 1;
    n = inst_w95_plan(c, 3, tick, untick, b, first, &why);
    CHECK(why == NULL && first[STK_T_XHCI], "/xhci over a disabled one");
    CHECK(n == 1 && c[0].Install && !c[1].Install && !c[2].Install,
          "the disabled ones left, the free one installed");
    CHECK(strcmp(inst_w95_row(&c[1], first), STK_DISABLED_ROW) == 0 &&
          strcmp(inst_w95_row(&c[2], first), STK_DISABLED_ROW) == 0,
          "row: disabled, with a driver or without");

    /* Our own driver on a disabled controller is still updated. */
    memset(tick, 0, sizeof(tick));
    memset(untick, 0, sizeof(untick));
    c[0] = ctl("U2", STK_T_UHCI, 1, 1, 0, STK_PROB_DISABLED, 1, "rdcuehci", 1);
    n = inst_w95_plan(c, 1, tick, untick, b, first, &why);
    CHECK(n == 1 && c[0].Install, "ours on a disabled controller: updated");

    /* Question 1333: a free controller its INF names none of the ids of is
     * not installed, beside one it names; the box stays ticked. */
    c[0] = ctl("E3", STK_T_EHCI, 1, 1, 0, 0, 0, "", 1);
    c[1] = ctl("E4", STK_T_EHCI, 1, 1, 0, 0, 0, "", 1);
    c[1].Model = 0;
    n = inst_w95_plan(c, 2, tick, untick, b, first, &why);
    CHECK(why == NULL && first[STK_T_EHCI] && n == 1 && c[0].Install &&
          !c[1].Install, "no model: not installed, the named one is");
    CHECK(strcmp(inst_w95_row(&c[1], first),
                 "Skip (its INF names none of its ids)") == 0, "row: no model");
    tick[STK_T_EHCI] = 1;
    n = inst_w95_plan(c, 2, tick, untick, b, first, &why);
    CHECK(n == 1 && !c[1].Install, "/ehci does not install it either");
    tick[STK_T_EHCI] = 0;

    /* No controller: no box, no install. */
    n = inst_w95_plan(c, 0, tick, untick, b, first, &why);
    CHECK(n == 0 && b[STK_T_XHCI].State == STK_B_NONE && !first[STK_T_XHCI],
          "no controller, no box");
}

static void test_nocm(void)
{
    W95_CTL ctl;

    memset(&ctl, 0, sizeof(ctl));
    CHECK_EQ(inst_w95_nocm(&ctl), 0, "no driver keeps the live start");
    strcpy(ctl.DevLoader, "*NTKERN");
    CHECK_EQ(inst_w95_nocm(&ctl), INST_DI_NOCM, "DevLoader defers the start");
    strcpy(ctl.Service, "rdcuehci");
    CHECK_EQ(inst_w95_nocm(&ctl), INST_DI_NOCM, "both driver names defer the start");
    ctl.DevLoader[0] = '\0';
    CHECK_EQ(inst_w95_nocm(&ctl), INST_DI_NOCM, "NTMPDriver defers the start");
}

static void test_nocopy(void)
{
    int done[W95_INFS];

    done[0] = 0;
    done[1] = 0;
    done[2] = 0;
    CHECK(!inst_w95_nocopy(STK_T_EHCI, done), "the first EHCI job copies");
    inst_w95_done(STK_T_EHCI, 0, done);
    CHECK(!inst_w95_nocopy(STK_T_UHCI, done),
          "after a failed job of rdcuehcw.inf the next one still copies");
    inst_w95_done(STK_T_UHCI, 1, done);
    CHECK(inst_w95_nocopy(STK_T_OHCI, done) && inst_w95_nocopy(STK_T_EHCI, done),
          "after an install of rdcuehcw.inf every later one of it: nocopy");
    CHECK(!inst_w95_nocopy(STK_T_XHCI, done), "rdcuxhcw.inf is another INF");
    inst_w95_done(STK_T_XHCI, 1, done);
    CHECK(inst_w95_nocopy(STK_T_XHCI, done), "the second xHCI job: nocopy");
}

static void test_uninstall_takes(void)
{
    CHECK(inst_w95_un_takes(1, "rdcuxhci") == W95_UN_REMOVE, "ours: removed");
    CHECK(inst_w95_un_takes(1, "RDCUEHCI") == W95_UN_REMOVE, "ours without case");
    CHECK(inst_w95_un_takes(1, "*WINUSB") == W95_UN_OTHER, "another's now: left");
    CHECK(inst_w95_un_takes(1, "") == W95_UN_OTHER, "no driver now: left");
    CHECK(inst_w95_un_takes(0, "rdcuxhci") == W95_UN_GONE, "no entry: nothing");
    CHECK(inst_w95_un_takes(-1, "rdcuxhci") == W95_UN_UNREAD, "not read: left");
    CHECK(inst_w95_un_files_go(0, 0), "no controller failed or unread: the files go");
    CHECK(!inst_w95_un_files_go(1, 0), "one controller unread or failed: the files stay");
    CHECK(!inst_w95_un_files_go(3, 0), "several: the files stay");
    CHECK(!inst_w95_un_files_go(0, 1), "a removal cancelled or kept: the files stay");
    CHECK(!inst_w95_un_files_go(2, 2), "both: the files stay");
    {
        int failed = 0, restart = 0, steps = 0;
        inst_w95_count(inst_di_outcome(INST_DI_REMOVE, INST_DI_V_CANCELLED), &failed, &restart, &steps);
        CHECK(!inst_w95_un_files_go(failed, steps), "a cancelled removal, as counted: the files stay");
        failed = restart = steps = 0;
        inst_w95_count(inst_di_outcome(INST_DI_REMOVE, INST_DI_V_REMOVED_RESTART), &failed, &restart, &steps);
        CHECK(inst_w95_un_files_go(failed, steps), "a removal that wants a restart: the files go");
    }
}

static W95_USBD_SEEN usbd(int state, int ours, int vread, INST_U32 v0)
{
    W95_USBD_SEEN s;

    memset(&s, 0, sizeof(s));
    s.State = state;
    s.Ours = ours;
    s.VersionRead = vread;
    s.Version[0] = v0;
    s.Version[1] = 1;
    return s;
}

static void test_usbd(void)
{
    W95_USBD_SEEN s[2];
    INST_U32 pkg[4] = { 0, 1, 0, 0 };
    int w;

    s[0] = usbd(0, 0, 0, 0);
    s[1] = usbd(0, 0, 0, 0);
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_COPY && w == 0, "none: copied");
    s[0] = usbd(1, 0, 1, 4);
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_OTHER && w == 0,
          "another's in SYSTEM32\\DRIVERS: left");
    s[0] = usbd(0, 0, 0, 0);
    s[1] = usbd(1, 0, 1, 4);
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_OTHER && w == 1,
          "another's in SYSTEM: left");
    s[1] = usbd(-1, 0, 0, 0);
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_OTHER && w == 1,
          "not read: left, nothing copied");
    s[1] = usbd(0, 0, 0, 0);
    pkg[1] = 2;
    s[0] = usbd(1, 1, 1, 0);
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_REPLACE && w == 0,
          "ours, older: replaced");
    pkg[1] = 1;
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_KEEP && w == 0, "ours, same: kept");
    pkg[1] = 0;
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_KEEP, "ours, newer: kept");
    s[0] = usbd(1, 1, 0, 0);
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_REPLACE, "ours, no version: replaced");
    s[0] = usbd(0, 0, 0, 0);
    s[1] = usbd(1, 1, 1, 0);
    pkg[1] = 2;
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_REPLACE && w == 1,
          "ours in SYSTEM, older: replaced there");
    s[0] = usbd(1, 1, 1, 0);
    s[1] = usbd(1, 0, 1, 4);
    CHECK(inst_w95_usbd(s, pkg, &w) == W95_USBD_OTHER && w == 1,
          "ours and another's: left");

    CHECK(inst_w95_usbd_goes(1, H1, H1, 0), "recorded, the same bytes: removed");
    CHECK(inst_w95_usbd_goes(1, H1, "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF", 0),
          "the hash without case");
    CHECK(!inst_w95_usbd_goes(1, H1, H2, 1), "recorded, other bytes: left, ours or not");
    CHECK(!inst_w95_usbd_goes(1, H1, "", 1), "recorded, not hashed: left");
    CHECK(!inst_w95_usbd_goes(1, "", "", 1), "a record with no hash: left");
    CHECK(inst_w95_usbd_goes(0, "", "", 1), "the record lost, ours: removed");
    CHECK(!inst_w95_usbd_goes(0, "", "", 0), "the record lost, not ours: left");

    CHECK(inst_w95_usbd_names("Retro Driver Consortium", "rdcuusbd", "usbd.sys"),
          "this project's version resource");
    CHECK(inst_w95_usbd_names("RETRO DRIVER CONSORTIUM", "RDCUUSBD", "USBD.SYS"),
          "without case");
    CHECK(!inst_w95_usbd_names("Microsoft Corporation", "usbd", "usbd.sys"),
          "Microsoft's");
    CHECK(!inst_w95_usbd_names("Retro Driver Consortium", "usbd", "usbd.sys"),
          "two of three are not ours");
    CHECK(!inst_w95_usbd_names(NULL, "rdcuusbd", "usbd.sys"), "a string not read");
}

static void test_record(void)
{
    W95_REC r;
    W95_REC back;
    char text[W95_REC_BYTES];
    int i;

    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_ctl(&r, "PCI\\VEN_1033&DEV_0194\\BUS_00&DEV_04&FUNC_00"), "a controller");
    CHECK(inst_w95_rec_ctl(&r, "pci\\ven_1033&dev_0194\\bus_00&dev_04&func_00") &&
          r.CtlCount == 1, "the same controller once");
    CHECK(!inst_w95_rec_ctl(&r, "PCI\\A B"), "an id with a space is refused");
    r.InfCount = 2;
    strcpy(r.InfPath[0], "C:\\WINDOWS\\INF\\OTHER\\rdcuxhcw.inf");
    strcpy(r.InfPath[1], "C:\\WINDOWS\\INF\\OTHER\\rdcuehcw.inf");
    r.SumCount = 2;
    strcpy(r.SumName[0], "rdcuxhcw.inf");
    strcpy(r.SumHash[0], H1);
    strcpy(r.SumName[1], "rdcuxhci.sys");
    strcpy(r.SumHash[1], H2);
    r.Usbd = 1;
    strcpy(r.UsbdPath, "C:\\WINDOWS\\SYSTEM32\\DRIVERS\\usbd.sys");
    strcpy(r.UsbdHash, H1);
    r.UsbdSize = 5120;
    CHECK(inst_w95_rec_text(&r, text, sizeof(text)), "written");
    CHECK(strncmp(text, "RDCUW95 1\r\n", 11) == 0, "its first line");
    CHECK(strstr(text, "\r\nEND\r\n") != NULL, "its END line");
    CHECK(inst_w95_rec_parse(text, &back) && back.Whole, "read back");
    CHECK(back.CtlCount == 1 && back.InfCount == 2 && back.SumCount == 2 &&
          back.Usbd && back.UsbdSize == 5120UL &&
          strcmp(back.UsbdPath, r.UsbdPath) == 0 &&
          strcmp(back.CtlId[0], r.CtlId[0]) == 0 &&
          strcmp(back.SumHash[1], H2) == 0, "every item read back");
    CHECK(inst_w95_rec_ours(&back, H2), "a SUM hash is the package's");
    CHECK(inst_w95_rec_ours(&back, "FEDCBA9876543210FEDCBA9876543210FEDCBA9876543210FEDCBA9876543210"),
          "without case");
    CHECK(!inst_w95_rec_ours(&back, "00"), "a short hash is no one's");
    CHECK(!inst_w95_rec_ours(&back, "1123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"),
          "another hash is not the package's");
    CHECK(!inst_w95_rec_text(&r, text, 40), "a record that does not fit");
    strcpy(r.InfPath[0], "C:\\MY DOCS\\x.inf");
    CHECK(!inst_w95_rec_text(&r, text, sizeof(text)), "a path with a space");
    strcpy(r.InfPath[0], "C:\\WINDOWS\\INF\\OTHER\\rdcuxhcw.inf");

    CHECK(inst_w95_rec_parse("RDCUW95 1\r\nEND\r\n", &back) && back.Whole &&
          back.CtlCount == 0, "an empty record");
    CHECK(inst_w95_rec_parse("RDCUW95 1\nCTL A\nEND\n", &back) && back.CtlCount == 1,
          "LF line ends");
    CHECK(!inst_w95_rec_parse("RDCUW95 2\r\nEND\r\n", &back) && !back.Whole,
          "another version");
    CHECK(!inst_w95_rec_parse("CTL A\r\nEND\r\n", &back), "no first line");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nCTL A\r\n", &back), "no END");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nEND\r\nCTL B\r\n", &back),
          "a line after END");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nWHAT A\r\nEND\r\n", &back),
          "a line of no kind");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nCTL A B\r\nEND\r\n", &back),
          "a second field");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nCTL\r\nEND\r\n", &back),
          "an empty field");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nSUM x.inf 00\r\nEND\r\n", &back),
          "a short hash");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nUSBD 12x " H1 " C:\\u.sys\r\nEND\r\n",
                              &back), "a size not a number");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nUSBD 1 " H1 " C:\\u.sys\r\nUSBD 1 "
                              H1 " C:\\u.sys\r\nEND\r\n", &back), "usbd.sys twice");
    CHECK(!inst_w95_rec_parse(NULL, &back), "no text");
    text[0] = '\0';
    strcat(text, "RDCUW95 1\r\n");
    for (i = 0; i <= W95_REC_MAX; i++) {
        strcat(text, "CTL PCI\\X\r\n");
    }
    strcat(text, "END\r\n");
    CHECK(!inst_w95_rec_parse(text, &back), "more controllers than it holds");
    memset(&r, 0, sizeof(r));
    for (i = 0; i < W95_REC_MAX; i++) {
        char id[32];
        sprintf(id, "PCI\\X%d", i);
        inst_w95_rec_ctl(&r, id);
    }
    CHECK(r.CtlCount == W95_REC_MAX && !inst_w95_rec_ctl(&r, "PCI\\Y"),
          "a full record takes no more");
    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", H1) &&
          inst_w95_rec_sum(&r, "rdcuxhcw.inf", H2) && r.SumCount == 2,
          "an update keeps the earlier hash of a name beside the new one");
    CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", H1) && r.SumCount == 2,
          "a name and hash already recorded add nothing");
    CHECK(inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H1) &&
          inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H2),
          "both generations of a name are still this package's");
    CHECK(inst_w95_rec_sum(&r, "rdcuxhci.sys", H1) && r.SumCount == 3,
          "another file's hash sits beside them");
    CHECK(!inst_w95_rec_sum(&r, "x.inf", "00") && !inst_w95_rec_sum(&r, "a b", H1),
          "a short hash or a name with a space refused");
    /* inst_w95_rec_sum_prune (design record 0071, section 8): the write
     * side's sums_prune passes it the hashes still installed - the file's
     * new bytes alone where the older copy is gone, the new and an older one
     * where a copy SETUPX made still holds the older bytes, none where the
     * file is gone. */
    {
        static const char *keep[1];

        keep[0] = H2;
        CHECK(inst_w95_rec_sum_prune(&r, "rdcuxhcw.inf", keep, 1) &&
              r.SumCount == 2,
              "pruning to the new hash drops the older one");
        CHECK(inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H2) &&
              !inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H1) &&
              inst_w95_rec_ours_as(&r, "rdcuxhci.sys", H1),
              "the new hash is kept, the older retired, the other name's kept");
        CHECK(inst_w95_rec_sum_prune(&r, "rdcuxhci.sys", NULL, 0) &&
              r.SumCount == 1,
              "pruning a name gone drops every one of it");
        CHECK(!inst_w95_rec_sum_prune(&r, "rdcuxhci.sys", NULL, 0),
              "a name with nothing left to prune is unchanged");
        keep[0] = H1;
        CHECK(!inst_w95_rec_sum_prune(&r, "nosuch.inf", keep, 1),
              "a name not there is unchanged");
        CHECK(!inst_w95_rec_sum_prune(&r, "rdcuxhcw.inf", NULL, 1),
              "a keep count with no keep list is refused");
    }
    /* The canonical copy is replaced and a SETUPX copy keeps the older
     * bytes: pruning to the two still installed keeps both, so the uninstall
     * and the give-back still take the copy away. */
    {
        static const char *keep[2];
        static const char h0[] =
            "0000000000000000000000000000000000000000000000000000000000000000";

        memset(&r, 0, sizeof(r));
        CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", h0) &&
              inst_w95_rec_sum(&r, "rdcuxhcw.inf", H1) &&
              inst_w95_rec_sum(&r, "rdcuxhcw.inf", H2) && r.SumCount == 3,
              "three generations of a name");
        keep[0] = H2;
        keep[1] = H1;
        CHECK(inst_w95_rec_sum_prune(&r, "rdcuxhcw.inf", keep, 2) &&
              r.SumCount == 2 &&
              inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H1) &&
              inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H2) &&
              !inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", h0),
              "an older hash a SETUPX copy still holds is kept, an earlier retired");
    }
    memset(&r, 0, sizeof(r));
    for (i = 0; i < W95_SUM_MAX; i++) {
        char name[16];
        char h[65];
        sprintf(name, "f%d.sys", i);
        sprintf(h, "%064x", i + 10);
        CHECK(inst_w95_rec_sum(&r, name, h), "a distinct file name");
    }
    CHECK_EQ(r.SumCount, W95_SUM_MAX, "the names fill the record");
    {
        char h0[65];
        sprintf(h0, "%064x", 10);
        CHECK(inst_w95_rec_sum(&r, "f0.sys", h0) && r.SumCount == W95_SUM_MAX,
              "a pair already recorded adds nothing however full the record");
    }
    CHECK(!inst_w95_rec_sum(&r, "full.sys", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"),
          "a name beyond the full record is refused");
    /* A record an earlier install wrote with sixteen SUM lines (the form
     * before the storage set was added) parses whole. */
    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_parse("RDCUW95 1\r\n"
            "SUM a.inf " H1 "\r\nSUM b.inf " H1 "\r\nSUM c.inf " H1 "\r\n"
            "SUM d.inf " H1 "\r\nSUM e.inf " H1 "\r\nSUM f.inf " H1 "\r\n"
            "SUM g.inf " H1 "\r\nSUM h.inf " H1 "\r\nSUM i.inf " H1 "\r\n"
            "SUM j.inf " H1 "\r\nSUM k.inf " H1 "\r\nSUM l.inf " H1 "\r\n"
            "SUM m.inf " H1 "\r\nSUM n.inf " H1 "\r\nSUM o.inf " H1 "\r\n"
            "SUM p.inf " H1 "\r\nEND\r\n", &back) && back.Whole &&
          back.SumCount == 16,
          "a record of sixteen SUM lines parses whole");
    /* Three successive fully changed updates (design record 0071, section
     * 8): each appends the current package's seventeen files, then the run's
     * sums_prune keeps each name's last hash alone, so the record holds the
     * seventeen of the current package however many updates have run. */
    {
        static const char *const inv[] = {
            "rdcuxhcw.inf", "rdcuxhci.sys", "rdcuehcw.inf", "rdcuehci.sys",
            "rdcuhdu.inf", "rdcuhdu.sys", "hidclass.sys",
            "rdcuserw.inf", "rdcuser.sys", "rdcunetw.inf", "rdcunet.sys",
            "rdcumscw.inf", "rdcumsiw.inf", "rdcumsc.sys", "rdcumsio.pdr",
            "rdcucmw.inf", "rdcucm.sys"
        };
        int k;
        int gen;
        static const char *keep[1];

        memset(&r, 0, sizeof(r));
        for (gen = 1; gen <= 3; gen++) {
            for (k = 0; k < (int)(sizeof(inv) / sizeof(inv[0])); k++) {
                char h[65];
                sprintf(h, "%064x", gen * 100 + k);
                CHECK(inst_w95_rec_sum(&r, inv[k], h),
                      "a file of the current package");
            }
            /* the first install's seventeen, then each update's beside the
             * last one's seventeen the prune kept */
            CHECK_EQ(r.SumCount, gen == 1 ? 17 : 34, "each update adds its files");
            for (k = 0; k < (int)(sizeof(inv) / sizeof(inv[0])); k++) {
                char h[65];
                sprintf(h, "%064x", gen * 100 + k);
                keep[0] = h;
                inst_w95_rec_sum_prune(&r, inv[k], keep, 1);
            }
            CHECK_EQ(r.SumCount, 17, "then pruned to the current package alone");
        }
        {
            char h[65];
            sprintf(h, "%064x", 100);
            CHECK(!inst_w95_rec_ours(&r, h), "the first package's hash retired");
            sprintf(h, "%064x", 200);
            CHECK(!inst_w95_rec_ours(&r, h), "the second package's hash retired");
            sprintf(h, "%064x", 300);
            CHECK(inst_w95_rec_ours(&r, h), "the third package's kept");
        }
        CHECK(inst_w95_rec_text(&r, text, sizeof(text)), "the record text fits");
        CHECK(inst_w95_rec_parse(text, &back) && back.Whole && back.SumCount == 17,
              "and reads back whole");
    }
    /* An update interrupted before its end-of-run prune, then retried
     * (design record 0071, section 8): the record holds the previous
     * package's seventeen and the update's seventeen; the retry first prunes
     * each name to its file's current bytes (the update's), then adds the
     * current package's - the same bytes, which add nothing - and so neither
     * overflows nor fails. */
    {
        static const char *const inv[] = {
            "rdcuxhcw.inf", "rdcuxhci.sys", "rdcuehcw.inf", "rdcuehci.sys",
            "rdcuhdu.inf", "rdcuhdu.sys", "hidclass.sys",
            "rdcuserw.inf", "rdcuser.sys", "rdcunetw.inf", "rdcunet.sys",
            "rdcumscw.inf", "rdcumsiw.inf", "rdcumsc.sys", "rdcumsio.pdr",
            "rdcucmw.inf", "rdcucm.sys"
        };
        static const char *keep[1];
        int k;
        char h[65];

        memset(&r, 0, sizeof(r));
        for (k = 0; k < (int)(sizeof(inv) / sizeof(inv[0])); k++) {
            sprintf(h, "%064x", 100 + k);
            CHECK(inst_w95_rec_sum(&r, inv[k], h), "the previous package's file");
        }
        for (k = 0; k < (int)(sizeof(inv) / sizeof(inv[0])); k++) {
            sprintf(h, "%064x", 200 + k);
            CHECK(inst_w95_rec_sum(&r, inv[k], h), "the update's file");
        }
        CHECK_EQ(r.SumCount, 34, "the interrupted update left both packages' files");
        for (k = 0; k < (int)(sizeof(inv) / sizeof(inv[0])); k++) {
            sprintf(h, "%064x", 200 + k);
            keep[0] = h;
            inst_w95_rec_sum_prune(&r, inv[k], keep, 1);
        }
        CHECK_EQ(r.SumCount, 17, "the retry's prune keeps the update's files alone");
        for (k = 0; k < (int)(sizeof(inv) / sizeof(inv[0])); k++) {
            sprintf(h, "%064x", 200 + k);
            CHECK(inst_w95_rec_sum(&r, inv[k], h), "the retry's file, already recorded");
        }
        CHECK_EQ(r.SumCount, 17, "the retry adds nothing and does not overflow");
    }
    /* Task 19.4: the machine-wide setting values. */
    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_set(&r, "RdcUsbInterruptMode") &&
          inst_w95_rec_set(&r, "RdcUsbInterruptMode") && r.SetCount == 1,
          "a setting value recorded once");
    CHECK(!inst_w95_rec_set(&r, "RdcUsb A B"), "a name with a space refused");
    CHECK(inst_w95_rec_text(&r, text, sizeof(text)), "written with a SET line");
    CHECK(strstr(text, "\r\nSET RdcUsbInterruptMode\r\n") != NULL,
          "the SET line");
    memset(&back, 0, sizeof(back));
    CHECK(inst_w95_rec_parse(text, &back) && back.Whole &&
          back.SetCount == 1 &&
          strcmp(back.SetName[0], "RdcUsbInterruptMode") == 0,
          "the SET line read back");
    CHECK(inst_w95_rec_parse("RDCUW95 1\r\nSET RdcUsbLogVerbosity\r\nEND\r\n",
                             &back) && back.SetCount == 1 &&
          strcmp(back.SetName[0], "RdcUsbLogVerbosity") == 0,
          "a SET line alone parses");
    CHECK(inst_w95_rec_has_set(&back, "RdcUsbLogVerbosity") &&
          !inst_w95_rec_has_set(&back, "RdcUsbInterruptMode"),
          "a recorded setting value found, another not");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nSET A B\r\nEND\r\n", &back),
          "a SET line with a second field is refused");
    /* Task 19.4: the record holds W95_SET_MAX setting values; a value
     * beyond that is refused before it is written (the 16 limit). */
    memset(&r, 0, sizeof(r));
    for (i = 0; i < W95_SET_MAX; i++) {
        char name[32];
        sprintf(name, "RdcUsbSet%02d", i);
        CHECK(inst_w95_rec_set(&r, name), "a setting value recorded");
    }
    CHECK_EQ(r.SetCount, W95_SET_MAX, "the record holds its full set");
    CHECK(!inst_w95_rec_set(&r, "RdcUsbLogVerbosity"),
          "a value beyond the full set refused");
    /* Task 19.4: /defaults clears the recorded /set list: a recorded value
     * taken out, a name not there is none. */
    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_set(&r, "RdcUsbInterruptMode") &&
          inst_w95_rec_set(&r, "RdcUsbLogVerbosity") && r.SetCount == 2,
          "two setting values recorded");
    CHECK(inst_w95_rec_unset(&r, "RdcUsbInterruptMode") && r.SetCount == 1 &&
          !inst_w95_rec_has_set(&r, "RdcUsbInterruptMode") &&
          inst_w95_rec_has_set(&r, "RdcUsbLogVerbosity"),
          "one recorded value taken out, the other kept");
    CHECK(!inst_w95_rec_unset(&r, "RdcUsbInterruptMode"),
          "a value not recorded is none to take out");
    CHECK(inst_w95_rec_unset(&r, "RdcUsbLogVerbosity") && r.SetCount == 0,
          "/defaults clears the recorded /set list");
}

/* A hash of the record is retired only on positive evidence of absence
 * (design record 0071, section 8; question 1809), the rule
 * inst_w95_rec_sum_keep holds: a file that could not be read, or a folder of
 * copies that could not be listed to its end, keeps every hash of the name,
 * so sums_prune never retires the hash of a copy still installed. */
static void test_record_keep(void)
{
    W95_REC r;
    static const char h0[] =
        "0000000000000000000000000000000000000000000000000000000000000000";
    static const char *copy[2];

    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", h0) &&
          inst_w95_rec_sum(&r, "rdcuxhcw.inf", H1) && r.SumCount == 2,
          "two generations of a name");
    CHECK(!inst_w95_rec_sum_keep(&r, "rdcuxhcw.inf", -1, NULL, 1, NULL, 0, NULL) &&
          r.SumCount == 2 &&
          inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", h0) &&
          inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H1),
          "a file that could not be read keeps every hash");
    CHECK(!inst_w95_rec_sum_keep(&r, "rdcuxhcw.inf", 1, H1, 0, NULL, 0, NULL) &&
          r.SumCount == 2,
          "a listing that did not finish keeps every hash");
    CHECK(inst_w95_rec_sum_keep(&r, "rdcuxhcw.inf", 0, NULL, 1, NULL, 0, NULL) &&
          r.SumCount == 0,
          "a file gone with the listing complete retires every hash");
    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", h0) &&
          inst_w95_rec_sum(&r, "rdcuxhcw.inf", H1) && r.SumCount == 2,
          "two generations again");
    CHECK(inst_w95_rec_sum_keep(&r, "rdcuxhcw.inf", 1, H1, 1, NULL, 0, NULL) &&
          r.SumCount == 1 && inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H1) &&
          !inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", h0),
          "the file read as the new hash prunes the older one");
    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", h0) &&
          inst_w95_rec_sum(&r, "rdcuxhcw.inf", H1) &&
          inst_w95_rec_sum(&r, "rdcuxhcw.inf", H2) && r.SumCount == 3,
          "three generations once more");
    copy[0] = H1;
    CHECK(inst_w95_rec_sum_keep(&r, "rdcuxhcw.inf", 1, h0, 1, copy, 1, NULL) &&
          r.SumCount == 2 &&
          inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", h0) &&
          inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H1) &&
          !inst_w95_rec_ours_as(&r, "rdcuxhcw.inf", H2),
          "the file's older bytes and a copy's bytes stay, an earlier retired");
    /* A run stopped between put_file's two renames: the install place is
     * empty and the older file waits as .RD~; sums_prune hands its bytes in
     * as a copy's, so its hash stays for the put_file that puts it back. */
    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_sum(&r, "rdcuser.sys", h0) &&
          inst_w95_rec_sum(&r, "rdcuser.sys", H1) && r.SumCount == 2,
          "an image's two generations");
    copy[0] = h0;
    CHECK(inst_w95_rec_sum_keep(&r, "rdcuser.sys", 0, NULL, 1, copy, 1, NULL) &&
          r.SumCount == 1 && inst_w95_rec_ours_as(&r, "rdcuser.sys", h0),
          "the file set aside as .RD~ keeps its hash while its place is empty");
    CHECK(!inst_w95_rec_sum_keep(&r, "rdcuser.sys", -1, NULL, 1, NULL, 0, NULL) &&
          inst_w95_rec_ours_as(&r, "rdcuser.sys", h0),
          "a .RD~ that could not be read keeps every hash");
}

static void test_record_keep_staged(void)
{
    static const char name[] = "rdcuxhci.sys";
    static const char h3[] =
        "3333333333333333333333333333333333333333333333333333333333333333";
    static const char h4[] =
        "4444444444444444444444444444444444444444444444444444444444444444";
    W95_REC r;
    const char *copies[2];

    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_sum(&r, name, H1) &&
          !inst_w95_rec_sum_keep(&r, name, 0, NULL, 1, NULL, 0, H1) &&
          inst_w95_rec_ours_as(&r, name, H1),
          "matching SETUPX .TMP keeps ownership before restart");
    CHECK(!inst_w95_rec_sum_keep(&r, name, 1, H1, 1, NULL, 0, NULL) &&
          inst_w95_rec_ours_as(&r, name, H1),
          "promoted image is still owned after restart");
    CHECK(inst_w95_rec_sum(&r, "rdcuehci.sys", H2) &&
          inst_w95_rec_sum_keep(&r, name, 0, NULL, 1, NULL, 0, H2) &&
          !inst_w95_rec_ours_as(&r, name, H1),
          "foreign .TMP drops the old hash even if its hash belongs to another image");
    CHECK(inst_w95_rec_sum(&r, name, H1) &&
          inst_w95_rec_sum_keep(&r, name, 0, NULL, 1, NULL, 0, NULL) &&
          !inst_w95_rec_ours_as(&r, name, H1),
          "unreadable .TMP supplies no hash and drops the old hash");
    copies[0] = H2;
    copies[1] = h3;
    CHECK(inst_w95_rec_sum(&r, name, H1) &&
          inst_w95_rec_sum(&r, name, H2) &&
          inst_w95_rec_sum(&r, name, h3) &&
          inst_w95_rec_sum(&r, name, h4) &&
          !inst_w95_rec_sum_keep(&r, name, 1, H1, 1, copies, 2, h4) &&
          inst_w95_rec_ours_as(&r, name, H1) &&
          inst_w95_rec_ours_as(&r, name, H2) &&
          inst_w95_rec_ours_as(&r, name, h3) &&
          inst_w95_rec_ours_as(&r, name, h4),
          "final image, .RD~, .RD$ and matching .TMP keep their own hashes");
}

/* The record's capacity takes the copies a failed delete can leave (design
 * record 0071, section 8; question 1810): the three generations of the eight
 * INFs that SETUPX's copies keep, beside the nine current images, plus a
 * fully changed package's seventeen, all fit. */
static void test_record_capacity(void)
{
    W95_REC r;
    int k;
    int gen;

    memset(&r, 0, sizeof(r));
    {
        static const char *const infs[] = {
            "rdcuxhcw.inf", "rdcuehcw.inf", "rdcuhdu.inf", "rdcuserw.inf",
            "rdcumscw.inf", "rdcumsiw.inf", "rdcunetw.inf", "rdcucmw.inf", "rdcuprnw.inf"
        };
        static const char *const imgs[] = {
            "rdcuxhci.sys", "rdcuehci.sys", "rdcuhdu.sys", "hidclass.sys",
            "rdcuser.sys", "rdcumsc.sys", "rdcumsio.pdr", "rdcunet.sys", "rdcucm.sys", "rdcuprn.sys", "rdcuprmn.dll"
        };
        static const char *const all[] = {
            "rdcuxhcw.inf", "rdcuxhci.sys", "rdcuehcw.inf", "rdcuehci.sys",
            "rdcuhdu.inf", "rdcuhdu.sys", "hidclass.sys",
            "rdcuserw.inf", "rdcuser.sys", "rdcunetw.inf", "rdcunet.sys",
            "rdcumscw.inf", "rdcumsiw.inf", "rdcumsc.sys", "rdcumsio.pdr",
            "rdcucmw.inf", "rdcucm.sys", "rdcuprnw.inf", "rdcuprn.sys", "rdcuprmn.dll"
        };

        for (gen = 1; gen <= 3; gen++) {
            for (k = 0; k < (int)(sizeof(infs) / sizeof(infs[0])); k++) {
                char h[65];
                sprintf(h, "%064x", gen * 100 + k);
                CHECK(inst_w95_rec_sum(&r, infs[k], h),
                      "a generation of an INF a copy keeps");
            }
        }
        for (k = 0; k < (int)(sizeof(imgs) / sizeof(imgs[0])); k++) {
            char h[65];
            sprintf(h, "%064x", 400 + k);
            CHECK(inst_w95_rec_sum(&r, imgs[k], h), "a current image");
        }
        CHECK_EQ(r.SumCount, 38, "the retained copies beside the images");
        for (k = 0; k < (int)(sizeof(all) / sizeof(all[0])); k++) {
            char h[65];
            sprintf(h, "%064x", 500 + k);
            CHECK(inst_w95_rec_sum(&r, all[k], h), "a fully changed package");
        }
        CHECK_EQ(r.SumCount, 58, "the update's files fit beside the copies");
    }
}

/* The update's cleanup tells an older copy of an INF from the current one
 * by the package's hash, never the record's order (design record 0071,
 * section 8): A to B leaves an A copy (its delete failed), then A again -
 * the record still holds A before B, but A is the current package's bytes,
 * so B is the older copy deleted and A kept; and a replacement that failed
 * keeps every older copy and its hash. */
static void test_record_remove(void)
{
    W95_REC r;
    static const char hA[] =
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    static const char hB[] =
        "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";

    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", hA) &&
          inst_w95_rec_sum(&r, "rdcuxhcw.inf", hB) && r.SumCount == 2,
          "A to B with A's copy still there, then A again");
    CHECK(inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", hA, 1, hB),
          "A is the current package's bytes, B the older copy: B deleted");
    CHECK(!inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", hA, 1, hA),
          "the current package's own copy: kept");
    CHECK(inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", hB, 1, hA),
          "with B the current package, A is the older copy");
    CHECK(!inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", hA, 1, H1),
          "a copy of no recorded hash of the name: left");
    CHECK(!inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", hA, 0, hB),
          "a replacement that failed keeps every older copy");
    CHECK(!inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", "00", 1, hB),
          "a current hash not read: left");
    CHECK(!inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", NULL, 1, hB),
          "no current hash: left");
    CHECK(!inst_w95_rec_sum_remove(&r, "rdcuxhcw.inf", hA, 1, "00"),
          "a copy whose hash was not read: left");
}

static void test_count(void)
{
    int f = 0;
    int r = 0;
    int s = 0;

    inst_w95_count(INST_DI_OUT_OK, &f, &r, &s);
    CHECK(f == 0 && r == 0 && s == 0, "done counts nothing");
    inst_w95_count(INST_DI_OUT_RESTART, &f, &r, &s);
    CHECK(r == 1, "a restart");
    inst_w95_count(INST_DI_OUT_STEPS, &f, &r, &s);
    CHECK(s == 1, "steps");
    inst_w95_count(INST_DI_OUT_FAILED, &f, &r, &s);
    inst_w95_count(INST_DI_OUT_REFUSED, &f, &r, &s);
    inst_w95_count(INST_DI_OUT_ABSENT, &f, &r, &s);
    CHECK(f == 3, "failed, refused and absent each fail");
    CHECK(inst_exit_code(0, f, r, s) == INST_EXIT_FAILED, "the run fails");
    CHECK(inst_exit_code(0, 0, r, 0) == INST_EXIT_RESTART, "a restart alone");
}

/* The give-back at an update (design record 0061, section 6.1; questions
 * 1467, 1469 and 1471). */
static void test_gb(void)
{
    W95_CTL c[6];
    int untick[STK_TYPES];
    int asked[STK_TYPES];
    int act[6];
    int i;

    memset(untick, 0, sizeof(untick));
    untick[STK_T_OHCI] = 1;
    inst_w95_gb_asked(untick, asked);
    CHECK(asked[STK_T_UHCI] && asked[STK_T_OHCI] && asked[STK_T_EHCI] &&
          !asked[STK_T_XHCI], "/noohci asks for the three (question 1435)");
    memset(untick, 0, sizeof(untick));
    untick[STK_T_XHCI] = 1;
    inst_w95_gb_asked(untick, asked);
    CHECK(!asked[STK_T_UHCI] && !asked[STK_T_OHCI] && !asked[STK_T_EHCI] &&
          asked[STK_T_XHCI], "/noxhci asks for xHCI alone");
    memset(untick, 0, sizeof(untick));
    inst_w95_gb_asked(untick, asked);
    CHECK(!asked[0] && !asked[1] && !asked[2] && !asked[3],
          "no switch, nothing asked (question 1467)");

    c[0] = ctl("E1", STK_T_EHCI, 1, 1, ST, 0, 1, "rdcuehci", 1);  /* ours  */
    c[1] = ctl("U1", STK_T_UHCI, 1, 1, ST, 0, 1, "rdcuehci", 1);  /* ours  */
    c[2] = ctl("X1", STK_T_XHCI, 1, 1, ST, 0, 1, "rdcuxhci", 1);  /* ours  */
    c[3] = ctl("O1", STK_T_OHCI, 1, 1, ST, 0, 1, "*VENDOR", 1);   /* other */
    c[4] = ctl("E2", STK_T_EHCI, 0, 1, ST, 0, 1, "rdcuehci", 1);  /* gone  */
    c[5] = ctl("O2", STK_T_OHCI, 1, 0, 0, 0, 0, "", 1);           /* unread */
    untick[STK_T_EHCI] = 1;
    inst_w95_gb_asked(untick, asked);
    for (i = 0; i < 6; i++) {
        act[i] = inst_w95_gb(&c[i], asked);
    }
    CHECK(act[0] == W95_GB_REMOVE && act[1] == W95_GB_REMOVE,
          "ours of the three: removed");
    CHECK(act[2] == W95_GB_NONE, "xHCI not asked");
    CHECK(act[3] == W95_GB_NONE, "another's: nothing");
    CHECK(act[4] == W95_GB_NONE, "not present: nothing");
    CHECK(act[5] == W95_GB_STOP, "not read: stop (question 1469)");
    CHECK(!inst_w95_gb_inf_goes(c, 6, act, STK_T_EHCI),
          "a stop: no INF goes");
    CHECK(inst_w95_gb_inf_goes(c, 5, act, STK_T_UHCI),
          "the three given back: rdcuehcw.inf and its image go");
    CHECK(!inst_w95_gb_inf_goes(c, 5, act, STK_T_XHCI),
          "rdcuxhcw.inf stays with its controller");
    act[1] = W95_GB_NONE;
    CHECK(!inst_w95_gb_inf_goes(c, 5, act, STK_T_EHCI),
          "one of ours of the three not given back: rdcuehcw.inf stays");
    /* /noxhci alone. */
    memset(untick, 0, sizeof(untick));
    untick[STK_T_XHCI] = 1;
    inst_w95_gb_asked(untick, asked);
    for (i = 0; i < 5; i++) {
        act[i] = inst_w95_gb(&c[i], asked);
    }
    CHECK(act[2] == W95_GB_REMOVE && act[0] == W95_GB_NONE,
          "/noxhci: the xHCI controller alone");
    CHECK(inst_w95_gb_inf_goes(c, 5, act, STK_T_XHCI) &&
          !inst_w95_gb_inf_goes(c, 5, act, STK_T_EHCI),
          "rdcuxhcw.inf goes, rdcuehcw.inf stays");
    /* Nothing of ours given back: no INF goes. */
    memset(untick, 0, sizeof(untick));
    inst_w95_gb_asked(untick, asked);
    for (i = 0; i < 5; i++) {
        act[i] = inst_w95_gb(&c[i], asked);
    }
    CHECK(!inst_w95_gb_inf_goes(c, 5, act, STK_T_XHCI) &&
          !inst_w95_gb_inf_goes(c, 5, act, STK_T_EHCI), "nothing asked");
    CHECK(strlen(W95_GB_ROW) <= 60, "the row within 60");

    /* The record's helpers for the give-back's run. */
    {
        static W95_REC r;
        static const char h1[] =
            "1111111111111111111111111111111111111111111111111111111111111111";
        static const char h2[] =
            "2222222222222222222222222222222222222222222222222222222222222222";
        memset(&r, 0, sizeof(r));
        CHECK(inst_w95_rec_ctl(&r, "PCI\\A") && inst_w95_rec_ctl(&r, "PCI\\B") &&
              inst_w95_rec_ctl(&r, "PCI\\C"), "three controllers");
        CHECK(inst_w95_rec_unctl(&r, "pci\\b") && r.CtlCount == 2 &&
              strcmp(r.CtlId[0], "PCI\\A") == 0 &&
              strcmp(r.CtlId[1], "PCI\\C") == 0,
              "one taken out, any case, the others kept in order");
        CHECK(!inst_w95_rec_unctl(&r, "PCI\\B") && r.CtlCount == 2,
              "one not there: nothing taken out");
        CHECK(inst_w95_rec_unctl(&r, "PCI\\C") && r.CtlCount == 1,
              "the last taken out");
        CHECK(inst_w95_rec_sum(&r, "rdcuxhcw.inf", h1) &&
              inst_w95_rec_sum(&r, "rdcuehcw.inf", h2), "two sums");
        CHECK(inst_w95_rec_ours_as(&r, "RDCUEHCW.INF", h2) &&
              !inst_w95_rec_ours_as(&r, "rdcuehcw.inf", h1) &&
              !inst_w95_rec_ours_as(&r, "rdcuehci.sys", h2) &&
              !inst_w95_rec_ours_as(&r, "rdcuehcw.inf", "12"),
              "a file's bytes by its name alone");
        /* A give-back pending, kept through the record's text. */
        {
            static char text[4096];
            static W95_REC back;
            r.Pending[1] = 1;
            CHECK(inst_w95_rec_text(&r, text, sizeof(text)) &&
                  strstr(text, "PEND rdcuehcw.inf\r\n") != NULL &&
                  strstr(text, "PEND rdcuxhcw.inf") == NULL,
                  "the pending give-back written");
            CHECK(inst_w95_rec_parse(text, &back) && back.Whole &&
                  !back.Pending[0] && back.Pending[1],
                  "and read back");
            CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nPEND other.inf\r\nEND\r\n",
                                      &back), "another INF's name refused");
            CHECK(inst_w95_rec_parse("RDCUW95 1\r\nPEND RDCUXHCW.INF\r\nEND\r\n",
                                     &back) && back.Pending[0] &&
                  !back.Pending[1], "any case");
        }
    }
    /* Taken up only where nothing of its types is this project's,
     * installed in this run, or not read. */
    c[0] = ctl("E1", STK_T_EHCI, 1, 1, 0, 0, 0, "", 1);           /* free  */
    c[1] = ctl("X1", STK_T_XHCI, 1, 1, ST, 0, 1, "rdcuxhci", 1);  /* ours  */
    c[2] = ctl("E2", STK_T_EHCI, 0, 1, ST, 0, 1, "rdcuehci", 1);  /* gone  */
    CHECK(inst_w95_gb_inf_resume(c, 3, STK_T_EHCI),
          "the three: none of ours present: taken up");
    CHECK(!inst_w95_gb_inf_resume(c, 3, STK_T_XHCI),
          "xHCI: ours there: kept");
    c[0].Install = 1;
    CHECK(!inst_w95_gb_inf_resume(c, 3, STK_T_UHCI),
          "one of the three installed in this run: kept");
    c[0] = ctl("O1", STK_T_OHCI, 1, 0, 0, 0, 0, "", 1);           /* unread */
    CHECK(!inst_w95_gb_inf_resume(c, 3, STK_T_EHCI),
          "one of the three not read: kept");
}

static void test_set_gate(void)
{
    INST_ENV env;
    int imod = inst_value_find("RdcUsbXhciImodInterval250ns");
    int cmmode = inst_value_find("RdcUsbCmMode");
    int sil = inst_value_find("RdcUsbSilentInstall");
    int keepbot = inst_value_find("RdcUsbResumeKeepBot");
    int mark = inst_value_find("RdcUsbMarkRestart");
    int fast = inst_value_find("RdcUsbFastPollFsLs");
    W95_REC rec;

    CHECK(imod >= 0 && cmmode >= 0 && sil >= 0 && keepbot >= 0 && mark >= 0,
          "the gate's rows are all in the table");
    if (imod < 0 || cmmode < 0 || sil < 0 || keepbot < 0 || mark < 0) {
        return;
    }
    memset(&env, 0, sizeof(env));
    env.Nt = 0;
    env.Major = 4;
    env.Minor = 0;
    env.Arch = INST_ARCH_X86;
    CHECK(inst_env_older(&env), "Windows 95 is one of the older systems");
    CHECK(inst_value_allowed(imod, &env, 160UL), "rdcuxhci's row applies");
    CHECK(inst_value_allowed(cmmode, &env, 1UL),
          "the connection manager's row applies on 95");
    CHECK(inst_value_allowed(sil, &env, 1UL),
          "the silent-install row is read there");
    CHECK(inst_value_allowed(keepbot, &env, 1UL),
          "the keep-the-drive row is read there");
    CHECK(!inst_value_allowed(mark, &env, 1UL), "the mark service's row is refused");
    CHECK(fast >= 0, "fast polling has a setting row on Windows 95");
    CHECK(inst_value_allowed(fast, &env, 0) &&
              inst_value_allowed(fast, &env, 2) &&
              inst_value_allowed(fast, &env, 3) &&
              inst_value_allowed(fast, &env, 4),
          "Windows 95 accepts off and each fast polling mode");
    CHECK(!inst_value_allowed(fast, &env, 1) &&
              !inst_value_allowed(fast, &env, 5),
          "Windows 95 does not offer 1 or an unknown fast polling mode");
    memset(&rec, 0, sizeof(rec));
    CHECK(inst_w95_rec_set(&rec, "RdcUsbFastPollFsLs"),
          "the fast polling setting is recorded for defaults");

}

/* ---- /defaults' walk of the recorded /set values (task 19.4) -------------- */

static int w95_del_fail_once(void *ctx, const char *name)
{
    int *failed = (int *)ctx;

    if (!*failed && strcmp(name, "RdcUsbLogVerbosity") == 0) {
        *failed = 1;
        return 0;
    }
    return 1;
}

static int w95_del_ok(void *ctx, const char *name)
{
    (void)ctx;
    (void)name;
    return 1;
}

/* /set then /defaults (task 19.4): the recorded /set values are walked, a
 * deleted value's SET line dropped, and a failed one's kept for a later
 * run, which the run reports. */
static void test_set_defaults(void)
{
    W95_REC r;
    int failed = 0;

    memset(&r, 0, sizeof(r));
    CHECK(inst_w95_rec_set(&r, "RdcUsbInterruptMode") &&
          inst_w95_rec_set(&r, "RdcUsbLogVerbosity") && r.SetCount == 2,
          "two /set values recorded");
    /* The first walk: one deletion fails, its line stays, the other goes. */
    CHECK_EQ(inst_w95_rec_defaults(&r, w95_del_fail_once, &failed), 0,
             "a failed deletion reports the failure");
    CHECK(inst_w95_rec_has_set(&r, "RdcUsbLogVerbosity") &&
          !inst_w95_rec_has_set(&r, "RdcUsbInterruptMode") &&
          r.SetCount == 1, "the failed value's line stays, the other goes");
    /* The retry: the deletion now succeeds, its line goes. */
    CHECK_EQ(inst_w95_rec_defaults(&r, w95_del_ok, NULL), 1,
             "the retry deletes the rest");
    CHECK_EQ(r.SetCount, 0, "/defaults cleared the recorded /set list");
}

static void test_net_choice(void)
{
    W95_REC r, next;
    char text[1024];
    INST_TBNET d;
    int sw, current;
    for (current = 0; current <= 1; current++) {
        for (sw = -1; sw <= 1; sw++) {
            inst_tbnet_decide(1, 1, sw, current, -1, 1, 0, &d);
            memset(&r, 0, sizeof(r));
            r.NetSet = 1;
            r.Net = d.First;
            CHECK_EQ(r.Net, sw < 0 ? current : sw, "switch or retained choice");
            CHECK(inst_w95_rec_text(&r, text, sizeof(text)) &&
                  inst_w95_rec_parse(text, &next), "network choice round trip");
            CHECK(next.NetSet && next.Net == r.Net, "update preserves on and off");
            CHECK_EQ(d.Write, sw >= 0, "explicit choice writes even unchanged");
        }
    }
    CHECK(inst_w95_rec_parse("RDCUW95 1\r\nEND\r\n", &r) && !r.NetSet,
          "older record has no networking choice");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nNET 2\r\nEND\r\n", &r),
          "invalid networking choice refused");
    CHECK(!inst_w95_rec_parse("RDCUW95 1\r\nNET 1\r\nNET 0\r\nEND\r\n", &r),
          "contradictory networking record refused");
    inst_tbnet_decide(1, 0, 1, 0, -1, 1, 0, &d);
    CHECK(!d.Enabled && !d.Write, "missing pair cannot enable networking");
}

int main(void)
{
    RdcuHostNoDialogs();
    test_net_choice();
    test_root();
    test_os_name();
    test_obj_name();
    test_names();
    test_printer();
    test_printer_command();
#ifdef INST_PM_KEY
    test_prnmon_plan();
    test_prnmon_shipped();
#endif
    test_class_pair();
    test_msc_set();
    test_switches();
    test_supp();
    test_type();
    test_class_only();
    test_inf_names();
    test_class_route();
    test_classify();
    test_cm();
    test_plan();
    test_nocm();
    test_nocopy();
    test_uninstall_takes();
    test_usbd();
    test_record();
    test_record_keep();
    test_record_keep_staged();
    test_record_capacity();
    test_record_remove();
    test_count();
    test_gb();
    test_set_gate();
    test_set_defaults();
    printf("test_w95: %d checks, %d failures\n", checks, failures);
    return failures;
}
