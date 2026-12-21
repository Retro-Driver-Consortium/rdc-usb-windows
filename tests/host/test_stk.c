/* test_stk.c - the USB stacks already on the system and their boxes
 * (src/installer/rdcu_inst_stk.c; design record 0002, sections 8 and 10):
 * a controller's type and answer on the cases of the detection readings'
 * fixtures (tests/guests/detect/fixtures/expected.txt, one controller
 * each, the facts copied from each report), whose driver it is per system,
 * every row of the boxes' default table, the switches, the xHCI box's
 * first state and the texts. This project's own suite, not one of
 * xHCI98's. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_nusb.h"
#include "../installer/rdcu_inst_stk.h"

#define MSZ(s) s, sizeof(s)

static void test_type(void)
{
    /* The lists of QEMU's ICH9 EHCI as read on XP (four hardware ids,
     * seven compatible ids, the exact class item the sixth of them). */
    static const char hw[] =
        "PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\0"
        "PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4\0"
        "PCI\\VEN_8086&DEV_293A&CC_0C0320\0"
        "PCI\\VEN_8086&DEV_293A&CC_0C03\0";
    static const char compat[] =
        "PCI\\VEN_8086&DEV_293A&REV_03\0PCI\\VEN_8086&DEV_293A\0"
        "PCI\\VEN_8086&CC_0C0320\0PCI\\VEN_8086&CC_0C03\0PCI\\VEN_8086\0"
        "PCI\\CC_0C0320\0PCI\\CC_0C03\0";
    static const char base[] = "PCI\\VEN_8086\0PCI\\CC_0C03\0";
    static const char uhci[] = "pci\\cc_0c0300\0";
    static const char ohci[] = "PCI\\CC_0C0310\0";
    static const char xhci[] = "PCI\\CC_0C0330\0";
    static const char fw[] = "PCI\\CC_0C0010\0";
    static const char cut[] = { 'P', 'C', 'I', '\\', 'C', 'C', '_', '0', 'C',
                                '0', '3', '2', '0' };

    CHECK_EQ(inst_stk_type(MSZ(hw), MSZ(compat)), STK_T_EHCI,
             "the type from the compatible ids");
    CHECK_EQ(inst_stk_type(MSZ(hw), NULL, 0), STK_T_NONE,
             "the hardware ids alone name no type");
    CHECK_EQ(inst_stk_type(MSZ(base), MSZ(base)), STK_T_NONE,
             "PCI\\CC_0C03 alone is no type");
    CHECK_EQ(inst_stk_type(NULL, 0, MSZ(uhci)), STK_T_UHCI, "UHCI, any case");
    CHECK_EQ(inst_stk_type(NULL, 0, MSZ(ohci)), STK_T_OHCI, "OHCI");
    CHECK_EQ(inst_stk_type(NULL, 0, MSZ(xhci)), STK_T_XHCI, "xHCI");
    CHECK_EQ(inst_stk_type(MSZ(xhci), NULL, 0), STK_T_XHCI,
             "a system that lists it among the hardware ids");
    CHECK_EQ(inst_stk_type(NULL, 0, MSZ(fw)), STK_T_NONE,
             "another serial bus controller");
    CHECK_EQ(inst_stk_type(NULL, 0, cut, sizeof(cut)), STK_T_NONE,
             "an item with no end is not read");
    CHECK(strcmp(inst_stk_type_name(STK_T_XHCI), "xHCI") == 0 &&
          strcmp(inst_stk_type_name(STK_T_UHCI), "UHCI") == 0 &&
          inst_stk_type_name(STK_T_NONE)[0] == '\0', "the types' names");
}

static STK_ENV env_nt(int win2000, int ownXhci)
{
    STK_ENV e;

    memset(&e, 0, sizeof(e));
    e.Nt = 1;
    e.Win2000 = win2000;
    e.OwnXhci = ownXhci;
    return e;
}

static STK_ENV env_98(int uhcd, int openhci, int usbehci, int coherent)
{
    STK_ENV e;

    memset(&e, 0, sizeof(e));
    e.Is98se = 1;
    e.UhcdOwner = uhcd;
    e.OpenhciOwner = openhci;
    e.UsbehciOwner = usbehci;
    e.NusbCoherent = coherent;
    return e;
}

static STK_ENV env_me(void)
{
    STK_ENV e;

    memset(&e, 0, sizeof(e));
    return e;
}

static STK_FACTS facts(int type, int present, unsigned long status,
                       unsigned long problem, int driver, const char *service,
                       int file)
{
    STK_FACTS f;

    memset(&f, 0, sizeof(f));
    f.Type = type;
    f.Present = present;
    f.StatusRead = present;
    f.Status = status;
    f.Problem = problem;
    f.HasDriver = driver;
    f.Service = service;
    f.FileState = file;
    return f;
}

/* The fixtures of tests/guests/detect/fixtures, with the answer
 * expected.txt gives for each. */
static void test_fixtures(void)
{
    STK_ENV w2k = env_nt(1, 0);
    STK_ENV xp = env_nt(0, 0);
    STK_ENV se33 = env_98(NUSB_FO_SE, NUSB_FO_SE, NUSB_FO_NUSB, 1);
    STK_ENV seun = env_98(NUSB_FO_SE, NUSB_FO_SE, NUSB_FO_ABSENT, 0);
    STK_ENV me = env_me();
    STK_FACTS f;
    STK_CTRL c;

    /* 2000-ohci-served.txt: OHCI served */
    f = facts(STK_T_OHCI, 1, 0x0180200AUL, 0, 1, "openhci", 1);
    inst_stk_classify(&f, &w2k, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_WINDOWS,
          "2000: OHCI served by openhci, Windows' own");
    /* xp-uhci-served.txt: UHCI served */
    f = facts(STK_T_UHCI, 1, 0x0180200AUL, 0, 1, "usbuhci", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_WINDOWS,
          "XP: UHCI served by usbuhci, Windows' own");
    /* 7-xhci-no-driver-failed-install.txt: XHCI not served (problem 28) */
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 28, 0, "", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_UNSERVED && c.Problem == 28 &&
          c.Owner == STK_O_NONE, "7: xHCI not served (problem 28)");
    /* xp-xhci-no-driver.txt: XHCI not served (problem 1) */
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 1, 0, "", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_UNSERVED && c.Problem == 1,
          "XP: xHCI not served (problem 1)");
    /* xp-ehci-disabled.txt: EHCI bound, disabled (problem 22) */
    f = facts(STK_T_EHCI, 1, 0x01802400UL, 22, 1, "usbehci", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_DISABLED && c.Owner == STK_O_WINDOWS,
          "XP: EHCI disabled (problem 22)");
    /* xp-ohci-service-disabled.txt: OHCI bound but failed (problem 32) */
    f = facts(STK_T_OHCI, 1, 0x01802400UL, 32, 1, "usbohci", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_FAILED && c.Problem == 32 && !c.FileGone,
          "XP: OHCI bound but failed (problem 32)");
    /* xp-ehci-left-behind.txt: EHCI not present */
    f = facts(STK_T_EHCI, 0, 0, 0, 1, "usbehci", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_ABSENT, "XP: EHCI not present, its keys left");
    /* 98se-nusb33-ehci-served.txt: EHCI served */
    f = facts(STK_T_EHCI, 1, 0x19886ACEUL, 0, 1, "usbehci", 1);
    inst_stk_classify(&f, &se33, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_NUSB,
          "98 SE with NUSB 3.3: EHCI served by NUSB's usbehci");
    /* 98se-ehci-started-file-deleted.txt: EHCI bound, driver file
     * missing (started, problem 0, usbehci.sys already deleted) */
    f = facts(STK_T_EHCI, 1, 0x19886ACEUL, 0, 1, "usbehci", 0);
    inst_stk_classify(&f, &seun, &c);
    CHECK(c.State == STK_S_FAILED && c.FileGone,
          "98 SE: started with its driver file gone is not served");
    /* 98se-ehci-after-nusb-uninstall.txt: EHCI bound but failed
     * (problem 2) */
    f = facts(STK_T_EHCI, 1, 0x19886AC6UL, 2, 1, "usbehci", 0);
    inst_stk_classify(&f, &seun, &c);
    CHECK(c.State == STK_S_FAILED && c.Problem == 2 && !c.FileGone,
          "98 SE after NUSB's uninstall: EHCI bound but failed (problem 2)");
    /* 98se-ehci-left-behind.txt: EHCI not present */
    f = facts(STK_T_EHCI, 0, 0, 0, 1, "usbehci", 1);
    inst_stk_classify(&f, &se33, &c);
    CHECK(c.State == STK_S_ABSENT, "98 SE: EHCI not present");
    /* 98se-ohci-file-missing.txt: OHCI bound but failed (problem 2) */
    f = facts(STK_T_OHCI, 1, 0x19886AC6UL, 2, 1, "openhci", 0);
    inst_stk_classify(&f, &se33, &c);
    CHECK(c.State == STK_S_FAILED && c.Problem == 2,
          "98 SE: OHCI bound but failed (problem 2)");
    /* 98se-uhci-profile-disabled.txt: UHCI bound, disabled (problem 22) */
    f = facts(STK_T_UHCI, 1, 0x19886AC6UL, 22, 1, "uhcd", 1);
    inst_stk_classify(&f, &se33, &c);
    CHECK(c.State == STK_S_DISABLED && c.Owner == STK_O_WINDOWS,
          "98 SE: UHCI disabled in the profile");
    /* 98se-xhci-no-driver.txt: XHCI not served (problem 28) */
    f = facts(STK_T_XHCI, 1, 0x19886AC6UL, 28, 0, "", 1);
    inst_stk_classify(&f, &se33, &c);
    CHECK(c.State == STK_S_UNSERVED && c.Problem == 28,
          "98 SE: xHCI not served (problem 28)");
    /* me-ohci-disabled.txt: OHCI bound, disabled (problem 22) */
    f = facts(STK_T_OHCI, 1, 0x19886AC6UL, 22, 1, "openhci", 1);
    inst_stk_classify(&f, &me, &c);
    CHECK(c.State == STK_S_DISABLED && c.Owner == STK_O_WINDOWS,
          "ME: OHCI disabled");
    /* nt40-usbnt.txt (cannot be read) is NT 4.0's, where this installer
     * does not run: no case here. */
}

/* Roadmap question 68: where the classifier reads what NUSB's own
 * uninstall leaves, the EHCI controllers still set to the deleted
 * USBEHCI.SYS are NUSB's, bound and not working, never served. */
static void test_left(void)
{
    STK_ENV left = env_98(NUSB_FO_SE, NUSB_FO_SE, NUSB_FO_ABSENT, 1);
    STK_ENV left36 = env_98(NUSB_FO_NUSB, NUSB_FO_NUSB, NUSB_FO_ABSENT, 1);
    STK_ENV unknown = env_98(NUSB_FO_SE, NUSB_FO_SE, NUSB_FO_ABSENT, 0);
    STK_FACTS f;
    STK_CTRL c[3];
    STK_BOX b;
    char t[400];

    left.NusbLeft = 1;
    left36.NusbLeft = 1;
    /* In the same start as the uninstall: started, problem 0, the file
     * gone. */
    f = facts(STK_T_EHCI, 1, 0x19886ACEUL, 0, 1, "usbehci", 0);
    inst_stk_classify(&f, &left, &c[0]);
    CHECK(c[0].State == STK_S_FAILED && c[0].FileGone &&
          c[0].Owner == STK_O_NUSB, "left: started with the file gone");
    inst_stk_ctrl_line("PCI\\X", &c[0], t, sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\X EHCI: bound to usbehci (NUSB's), its file "
                 "is not there") == 0, "left: the log's line, same start");
    /* After the restart: problem 2. */
    f = facts(STK_T_EHCI, 1, 0x19886AC6UL, 2, 1, "usbehci", 0);
    inst_stk_classify(&f, &left, &c[1]);
    CHECK(c[1].State == STK_S_FAILED && c[1].Problem == 2 &&
          !c[1].FileGone && c[1].Owner == STK_O_NUSB,
          "left: bound, not working (problem 2), NUSB's");
    inst_stk_ctrl_line("PCI\\X", &c[1], t, sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\X EHCI: bound to usbehci (NUSB's), not "
                 "working (problem 2)") == 0, "left: the log's line");
    /* The type's box: not working, unticked, the driver and the code. */
    inst_stk_box(c, 2, STK_T_EHCI, &b);
    CHECK(b.State == STK_B_FAILED && !b.Ticked && b.Failed == 2 &&
          b.Nusb == 0, "left: the EHCI box says not working, never NUSB's");
    inst_stk_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 2.0 controllers (EHCI): usbehci: its file is "
                 "missing") == 0, "left: the label, same start");
    inst_stk_box(c + 1, 1, STK_T_EHCI, &b);
    inst_stk_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 2.0 controller (EHCI): usbehci: not working (Code "
                 "2)") == 0, "left: the label");
    /* A controller that reads started with a file there, against the
     * classifier's reading: could not be read, never served. */
    f = facts(STK_T_EHCI, 1, 0x19886ACEUL, 0, 1, "usbehci", 1);
    inst_stk_classify(&f, &left, &c[2]);
    CHECK(c[2].State == STK_S_UNREAD, "left: never read as served");
    /* 3.6's leaving: its USB 1.1 replacements stay and serve. */
    f = facts(STK_T_UHCI, 1, 0x19886ACEUL, 0, 1, "uhcd", 1);
    inst_stk_classify(&f, &left36, &c[2]);
    CHECK(c[2].State == STK_S_SERVED && c[2].Owner == STK_O_NUSB,
          "left by 3.6: UHCI served by NUSB's replacement");
    /* The xHCI controller is as on any 98 SE. */
    f = facts(STK_T_XHCI, 1, 0x19886AC6UL, 28, 0, "", 1);
    inst_stk_classify(&f, &left, &c[2]);
    CHECK(c[2].State == STK_S_UNSERVED, "left: xHCI not served");
    /* The same files in an install that is not the fourth outcome (a
     * drive on another driver): the binding is another's, as before. */
    f = facts(STK_T_EHCI, 1, 0x19886AC6UL, 2, 1, "usbehci", 0);
    inst_stk_classify(&f, &unknown, &c[2]);
    CHECK(c[2].State == STK_S_FAILED && c[2].Owner == STK_O_OTHER,
          "unknown: bound, not working, another's");
}

static void test_rule(void)
{
    STK_ENV xp = env_nt(0, 0);
    STK_ENV w2k = env_nt(1, 0);
    STK_ENV w10 = env_nt(0, 1);
    STK_ENV se36 = env_98(NUSB_FO_NUSB, NUSB_FO_NUSB, NUSB_FO_NUSB, 1);
    STK_ENV sebad = env_98(NUSB_FO_SE, NUSB_FO_OTHER, NUSB_FO_NUSB, 0);
    STK_ENV me = env_me();
    STK_FACTS f;
    STK_CTRL c;

    /* The status not read; a status that is started with a problem. */
    f = facts(STK_T_XHCI, 1, 0, 0, 0, "", 1);
    f.StatusRead = 0;
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_UNREAD, "a status that was not read");
    f = facts(STK_T_XHCI, 1, STK_DN_STARTED, 10, 1, "rdcuxhci", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_UNREAD, "started, with a problem");
    /* A binding and a problem is bound, not working, whatever the code
     * (problem 28 with a driver key was never read; the rule holds it). */
    f = facts(STK_T_XHCI, 1, 0x400, 28, 1, "nusb3xhc", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_FAILED && c.Owner == STK_O_OTHER &&
          strcmp(c.Driver, "nusb3xhc") == 0, "problem 28 with a binding");
    f = facts(STK_T_XHCI, 1, 0x400, 10, 1, "iusb3xhc", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_FAILED && c.Problem == 10, "problem 10");
    /* NT: a Driver value with no Service is no binding. */
    f = facts(STK_T_XHCI, 1, 0x400, 28, 1, "", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_UNSERVED, "NT: no Service value");
    /* A Driver value naming a driver key that is gone: nothing loads. */
    f = facts(STK_T_XHCI, 1, 0x400, 28, 1, "rdcuxhci", 1);
    f.KeyGone = 1;
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_UNSERVED && c.Driver[0] == '\0',
          "a driver key that is gone");
    /* 98 SE, ME: the driver file's state not read. */
    f = facts(STK_T_UHCI, 1, STK_DN_STARTED, 0, 1, "uhcd", -1);
    inst_stk_classify(&f, &me, &c);
    CHECK(c.State == STK_S_UNREAD, "9x: the file not read");
    /* NT does not look at the file. */
    f = facts(STK_T_UHCI, 1, STK_DN_STARTED, 0, 1, "usbuhci", 0);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.State == STK_S_SERVED, "NT: served by its status");

    /* Whose driver: the names per system, as read. */
    f = facts(STK_T_UHCI, 1, STK_DN_STARTED, 0, 1, "uhcd", 1);
    inst_stk_classify(&f, &w2k, &c);
    CHECK(c.Owner == STK_O_WINDOWS, "2000: uhcd is Windows' own");
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.Owner == STK_O_OTHER, "XP: uhcd is not");
    f = facts(STK_T_OHCI, 1, STK_DN_STARTED, 0, 1, "USBOHCI", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.Owner == STK_O_WINDOWS, "XP: usbohci, any case");
    inst_stk_classify(&f, &w2k, &c);
    CHECK(c.Owner == STK_O_OTHER, "2000: usbohci is not");
    f = facts(STK_T_EHCI, 1, STK_DN_STARTED, 0, 1, "usbehci", 1);
    inst_stk_classify(&f, &w2k, &c);
    CHECK(c.Owner == STK_O_WINDOWS, "2000 SP4: usbehci");
    f = facts(STK_T_XHCI, 1, STK_DN_STARTED, 0, 1, "USBXHCI", 1);
    inst_stk_classify(&f, &w10, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_WINDOWS,
          "8 to 10: USBXHCI is Windows' own");
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.Owner == STK_O_OTHER, "7 and earlier have no xHCI driver");
    f = facts(STK_T_XHCI, 1, STK_DN_STARTED, 0, 1, "RDCUXHCI", 1);
    inst_stk_classify(&f, &w10, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_OURS,
          "this project's own");
    f = facts(STK_T_EHCI, 1, STK_DN_STARTED, 0, 1, "rdcuxhci", 1);
    inst_stk_classify(&f, &xp, &c);
    CHECK(c.Owner == STK_O_OTHER, "no driver of this project's for EHCI yet");

    /* 98 SE: one classification with the classifier. */
    f = facts(STK_T_UHCI, 1, STK_DN_STARTED, 0, 1, "uhcd", 1);
    inst_stk_classify(&f, &se36, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_NUSB,
          "98 SE with NUSB 3.6: UHCI on NUSB's replacement");
    f = facts(STK_T_OHCI, 1, STK_DN_STARTED, 0, 1, "openhci", 1);
    inst_stk_classify(&f, &sebad, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_OTHER,
          "98 SE: an OPENHCI.SYS of other bytes is another's");
    f = facts(STK_T_EHCI, 1, STK_DN_STARTED, 0, 1, "usbehci", 1);
    inst_stk_classify(&f, &sebad, &c);
    CHECK(c.State == STK_S_UNREAD,
          "98 SE: NUSB's EHCI driver in an install that is not coherent");
    sebad.UsbehciOwner = NUSB_FO_OTHER;
    inst_stk_classify(&f, &sebad, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_OTHER,
          "98 SE: a USBEHCI.SYS of other bytes is a third party's");
    sebad.UsbehciOwner = NUSB_FO_UNREAD;
    inst_stk_classify(&f, &sebad, &c);
    CHECK(c.State == STK_S_UNREAD, "98 SE: USBEHCI.SYS not read");
    f = facts(STK_T_EHCI, 1, STK_DN_STARTED, 0, 1, "usbehci", 1);
    inst_stk_classify(&f, &me, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_OTHER,
          "ME: an EHCI driver is a third party's");
    f = facts(STK_T_UHCI, 1, STK_DN_STARTED, 0, 1, "uhcd", 1);
    inst_stk_classify(&f, &me, &c);
    CHECK(c.Owner == STK_O_WINDOWS, "ME: uhcd is its own");
    f = facts(STK_T_XHCI, 1, STK_DN_STARTED, 0, 1, "", 1);
    inst_stk_classify(&f, &me, &c);
    CHECK(c.State == STK_S_SERVED && c.Owner == STK_O_OTHER,
          "9x: a driver key with no NTMPDriver is another's");
}

/* Roadmap question 69: a controller the user disabled in Device Manager
 * is left alone and its box starts unticked, with a driver or with none. */
static void test_disabled(void)
{
    STK_ENV xp = env_nt(0, 0);
    STK_ENV w10 = env_nt(0, 1);
    STK_ENV se = env_98(NUSB_FO_SE, NUSB_FO_SE, NUSB_FO_ABSENT, 0);
    STK_FACTS f;
    STK_CTRL c[3];
    STK_BOX b;
    char t[400];

    /* With no driver: disabled, not "nothing serves it". Read on XP as
     * status 0x01802400, problem 22, no Driver value. */
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 22, 0, "", 1);
    inst_stk_classify(&f, &xp, &c[0]);
    CHECK(c[0].State == STK_S_DISABLED && c[0].Owner == STK_O_NONE &&
          c[0].Driver[0] == '\0', "no driver, disabled: disabled");
    inst_stk_ctrl_line("PCI\\X", &c[0], t, sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\X xHCI: no driver, disabled (problem 22)")
          == 0, "no driver, disabled: the log's line");
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_DISABLED && !b.Ticked && b.Disabled == 1 &&
          b.Free == 0, "no driver, disabled: the box unticked");
    inst_stk_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 3 controller (xHCI): disabled in Device Manager")
          == 0, "no driver, disabled: the label");
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_NONE), 0,
             "7 and earlier: unticked where the arrived default is ticked");
    CHECK_EQ(inst_stk_first(&b, 0, 1, STK_SW_NONE), 0, "8 to 10: unticked");
    /* 98 SE: the same (a live disable, or the profile's). */
    f = facts(STK_T_XHCI, 1, 0x19886AC6UL, 22, 0, "", 1);
    inst_stk_classify(&f, &se, &c[0]);
    CHECK(c[0].State == STK_S_DISABLED, "98 SE: no driver, disabled");
    /* A Driver value naming a key that is gone, disabled: the same. */
    f = facts(STK_T_XHCI, 1, 0x400, 22, 1, "", 1);
    f.KeyGone = 1;
    inst_stk_classify(&f, &xp, &c[0]);
    CHECK(c[0].State == STK_S_DISABLED, "a driver key gone, disabled");
    /* With another driver: disabled, as before. */
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 22, 1, "rdtother", 1);
    inst_stk_classify(&f, &xp, &c[0]);
    CHECK(c[0].State == STK_S_DISABLED && c[0].Owner == STK_O_OTHER,
          "another driver, disabled");
    inst_stk_ctrl_line("PCI\\X", &c[0], t, sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\X xHCI: bound to rdtother (another's), "
                 "disabled (problem 22)") == 0, "another driver: the line");
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 22, 1, "USBXHCI", 1);
    inst_stk_classify(&f, &w10, &c[0]);
    CHECK(c[0].State == STK_S_DISABLED && c[0].Owner == STK_O_WINDOWS,
          "8 to 10: Windows' own, disabled");
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_DISABLED && !b.Ticked, "its box unticked");
    /* One disabled beside one nothing serves: the box is ticked for the
     * other, and the disabled one is still left (the engine's plan asks
     * inst_stk_disabled_left for each controller). */
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 22, 0, "", 1);
    inst_stk_classify(&f, &xp, &c[0]);
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 28, 0, "", 1);
    inst_stk_classify(&f, &xp, &c[1]);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_MIXED && b.Ticked && b.Free == 1 &&
          b.Disabled == 1, "one disabled, one free: ticked for the free one");
    inst_stk_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 3 controllers (xHCI): 1 of 2 have no other driver")
          == 0, "one disabled, one free: the label");
    /* This project's own driver on a disabled controller: an update. */
    f = facts(STK_T_XHCI, 1, 0x01802400UL, 22, 1, "rdcuxhci", 1);
    inst_stk_classify(&f, &xp, &c[0]);
    CHECK(c[0].State == STK_S_DISABLED && c[0].Owner == STK_O_OURS,
          "this project's, disabled");
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OURS && b.Ticked, "its box ticked: an update");

    /* Which controllers the plan leaves. */
    CHECK(inst_stk_disabled_left(STK_T_XHCI, 22, ""), "no driver: left");
    CHECK(inst_stk_disabled_left(STK_T_XHCI, 22, NULL), "no name: left");
    CHECK(inst_stk_disabled_left(STK_T_XHCI, 22, "rdtother"),
          "another's: left");
    CHECK(inst_stk_disabled_left(STK_T_XHCI, 22, "USBXHCI"),
          "Windows' own: left");
    CHECK(!inst_stk_disabled_left(STK_T_XHCI, 22, "rdcuxhci") &&
          !inst_stk_disabled_left(STK_T_XHCI, 22, "RDCUXHCI"),
          "this project's own is updated");
    CHECK(inst_stk_disabled_left(STK_T_EHCI, 22, "rdcuxhci"),
          "no driver of this project's for EHCI yet");
    CHECK(!inst_stk_disabled_left(STK_T_XHCI, 28, "") &&
          !inst_stk_disabled_left(STK_T_XHCI, 0, "USBXHCI") &&
          !inst_stk_disabled_left(STK_T_XHCI, 38, "rdtother"),
          "any other problem is not the user's disable");
    /* Roadmap question 73: an entry with no device node is no work. */
    CHECK(inst_stk_entry_counts(1) == 1 && inst_stk_entry_counts(0) == 0 &&
          inst_stk_entry_counts(7) == 1, "an entry counts with a node alone");
    CHECK(strcmp(STK_DISABLED_ROW, "Skip (disabled in Device Manager)") == 0
          && strcmp(STK_DISABLED_STEP, "Disabled in Device Manager; Setup "
                    "leaves it.") == 0, "the row and the step");
}

/* Roadmap question 71: on NT 3.1 to 4.0 a box starts ticked unless a
 * known third-party USB stack is installed, whose own report is then
 * used. */
static void test_ntold(void)
{
    STK_BOX b;
    char t[200];
    int type;
    static const char *const heads[] = {
        "USB 1.1 controllers (UHCI)", "USB 1.1 controllers (OHCI)",
        "USB 2.0 controllers (EHCI)", "USB 3 controllers (xHCI)"
    };

    CHECK(strcmp(inst_stk_ntold_known("usbnt"), "USBNT") == 0 &&
          strcmp(inst_stk_ntold_known("USBNT"), "USBNT") == 0,
          "USBNT's service, any case");
    CHECK(inst_stk_ntold_known("rdcuusb") == NULL &&
          inst_stk_ntold_known("usbhub") == NULL &&
          inst_stk_ntold_known("") == NULL &&
          inst_stk_ntold_known(NULL) == NULL, "no other service");
    /* No known stack: every type's box ticked, though no controller can
     * be listed. */
    for (type = 0; type < STK_TYPES; type++) {
        inst_stk_box_ntold(type, STK_NTO_NONE, NULL, 0, 0, &b);
        CHECK(b.State == STK_B_FREE && b.Ticked && b.Unread == 0 &&
              b.Type == type, "no stack: ticked");
        inst_stk_label(&b, t, sizeof(t));
        CHECK(strcmp(t, heads[type]) == 0,
              "no stack: the label");
        /* A count given without a report is not used. */
        inst_stk_box_ntold(type, STK_NTO_NONE, "USBNT", 3, 0, &b);
        CHECK(b.State == STK_B_FREE && b.Ticked && b.Count == 0,
              "no stack: a count is not a report");
    }
    /* WINUSB 1.4 installed and reporting, as read on NT 4.0 SP1 and NT 3.51:
     * the controllers it lists are served by it. */
    inst_stk_box_ntold(STK_T_UHCI, STK_NTO_REPORTS, "USBNT", 4, 0, &b);
    CHECK(b.State == STK_B_OTHER && !b.Ticked && b.Count == 4 &&
          b.Other == 4 && strcmp(b.Driver, "USBNT") == 0,
          "USBNT reports UHCI controllers: unticked, named");
    inst_stk_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 1.1 controllers (UHCI): USBNT runs them") == 0,
          "its label");
    inst_stk_box_ntold(STK_T_EHCI, STK_NTO_REPORTS, "USBNT", 1, 0, &b);
    inst_stk_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 2.0 controller (EHCI): USBNT runs it") == 0,
          "one controller");
    /* A type its report lists none of: nothing serves it. */
    inst_stk_box_ntold(STK_T_XHCI, STK_NTO_REPORTS, "USBNT", 0, 0, &b);
    CHECK(b.State == STK_B_FREE && b.Ticked, "none of the type reported");
    /* Installed and giving no report: could not be read, unticked; a
     * switch that ticks it is refused. */
    inst_stk_box_ntold(STK_T_OHCI, STK_NTO_SILENT, "USBNT", 0, 0, &b);
    CHECK(b.State == STK_B_UNREAD && !b.Ticked && b.Unread == 1,
          "a stack that does not report: not read, unticked");
    CHECK(inst_stk_switch(STK_T_OHCI, 1, 0, 1, &b) != NULL,
          "a tick on it is refused");
    inst_stk_box_ntold(STK_T_OHCI, STK_NTO_SILENT, "USBNT", 2, 1, &b);
    CHECK(b.State == STK_B_UNREAD && !b.Ticked,
          "not read, whatever else is given");
    /* This project's own driver installed: an update, ticked; and beside
     * a stack that holds the type, the stack's report stands. */
    inst_stk_box_ntold(STK_T_UHCI, STK_NTO_NONE, NULL, 0, 1, &b);
    CHECK(b.State == STK_B_OURS && b.Ticked, "this project's: an update");
    inst_stk_box_ntold(STK_T_UHCI, STK_NTO_REPORTS, "USBNT", 2, 1, &b);
    CHECK(b.State == STK_B_OTHER && !b.Ticked,
          "the stack's report first");
    inst_stk_box_ntold(STK_TYPES, STK_NTO_NONE, NULL, 0, 0, &b);
    CHECK(b.State == STK_B_NONE && !b.Ticked, "no such type");
}

/* Question 1435 (design record 0061, section 4.3): the UHCI, OHCI and
 * EHCI boxes act as one on NT 3.1 to 4.0 and Windows 95. */
static void test_boxes_one(void)
{
    int first[3];
    int tick[3];
    int untick[3];
    int out;
    char why[200];
    char note[200];

    memset(tick, 0, sizeof(tick));
    memset(untick, 0, sizeof(untick));

    /* No switch: ticked only where all three first states are ticked. */
    first[0] = 1;
    first[1] = 1;
    first[2] = 1;
    CHECK(inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          out == 1, "no switch, all three ticked: one tick");
    first[0] = 0;
    CHECK(inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          out == 0, "one type held: all three unticked, no split");

    /* A tick of any of the three ticks all three. */
    first[0] = 1;
    first[1] = 0;
    first[2] = 1;
    tick[0] = 1;
    CHECK(inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          out == 1, "/uhci ticks the three");
    tick[0] = 0;
    tick[1] = 1;
    CHECK(inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          out == 1, "/ohci ticks the three");
    tick[1] = 0;
    tick[2] = 1;
    CHECK(inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          out == 1, "/ehci ticks the three");

    /* An untick of any of the three unticks all three. */
    tick[2] = 0;
    untick[2] = 1;
    CHECK(inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          out == 0, "/noehci unticks the three");
    untick[2] = 0;
    untick[0] = 1;
    CHECK(inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          out == 0, "/nouhci unticks the three");

    /* A tick and an untick of the three together contradict. */
    untick[0] = 0;
    tick[0] = 1;
    untick[2] = 1;
    CHECK(!inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          strcmp(why, "/uhci and /noehci were both given (the UHCI, OHCI "
                 "and EHCI boxes act as one).") == 0,
          "a tick and an untick of the three: refused, both named");
    tick[0] = 0;
    tick[1] = 1;
    untick[1] = 1;
    untick[2] = 0;
    CHECK(!inst_stk_boxes_one(first, tick, untick, &out, why, sizeof(why)) &&
          strcmp(why, "/ohci and /noohci were both given (the UHCI, OHCI "
                 "and EHCI boxes act as one).") == 0,
          "both switches of one box of the three: refused");

    inst_stk_boxes_one_note(note, sizeof(note));
    CHECK(strstr(note, "act as one") != NULL && note[0] != '\0',
          "the note says the three act as one");
}

static STK_CTRL ctrl(int type, int state, int owner, const char *driver,
                     unsigned long problem)
{
    STK_CTRL c;

    memset(&c, 0, sizeof(c));
    c.Type = type;
    c.State = state;
    c.Owner = owner;
    c.Problem = problem;
    strncpy(c.Driver, driver, sizeof(c.Driver) - 1);
    return c;
}

/* Every row of section 8.4's default table. */
static void test_box(void)
{
    STK_CTRL c[6];
    STK_BOX b;

    /* No controller of the type: no box. */
    c[0] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "usbuhci", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_NONE && b.Count == 0 && !b.Ticked, "no box");
    /* Nothing serves any controller of the type: ticked. */
    c[0] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 1);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_FREE && b.Ticked && b.Count == 2 && b.Free == 2,
          "nothing serves: ticked");
    /* Windows' own serves it: unticked. */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_WINDOWS, "USBXHCI", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_WINDOWS && !b.Ticked, "Windows' own: unticked");
    /* A third party's serves it: unticked, the driver named. */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "nusb3xhc", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OTHER && !b.Ticked &&
          strcmp(b.Driver, "nusb3xhc") == 0, "a third party's: unticked");
    c[1] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "iusb3xhc", 0);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OTHER && b.Driver[0] == '\0',
          "two third parties: no one name");
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_NUSB, "usbehci", 0);
    inst_stk_box(c, 1, STK_T_EHCI, &b);
    CHECK(b.State == STK_B_NUSB && !b.Ticked, "NUSB's: unticked");
    /* This project's own serves it (an update): ticked. */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OURS && b.Ticked && b.Ours == 1,
          "this project's own: ticked");
    /* ... also where it does not work or is disabled: Setup's run is how
     * it is put right. */
    c[0] = ctrl(STK_T_XHCI, STK_S_FAILED, STK_O_OURS, "rdcuxhci", 10);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OURS && b.Ticked, "this project's own, failed");
    /* Bound but not working: unticked, the driver and the code named. */
    c[0] = ctrl(STK_T_OHCI, STK_S_FAILED, STK_O_WINDOWS, "usbohci", 32);
    inst_stk_box(c, 1, STK_T_OHCI, &b);
    CHECK(b.State == STK_B_FAILED && !b.Ticked && b.Problem == 32 &&
          strcmp(b.Driver, "usbohci") == 0, "bound, not working: unticked");
    /* Disabled by the user: unticked, left (Q17 (a)). */
    c[0] = ctrl(STK_T_EHCI, STK_S_DISABLED, STK_O_WINDOWS, "usbehci", 22);
    inst_stk_box(c, 1, STK_T_EHCI, &b);
    CHECK(b.State == STK_B_DISABLED && !b.Ticked, "disabled: unticked");
    /* Not present: no row, and it counts toward no box. */
    c[0] = ctrl(STK_T_EHCI, STK_S_ABSENT, STK_O_NONE, "usbehci", 0);
    inst_stk_box(c, 1, STK_T_EHCI, &b);
    CHECK(b.State == STK_B_NONE && b.Count == 0, "not present: no box");
    /* Could not be read: unticked, whatever else is there. */
    c[0] = ctrl(STK_T_XHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_UNREAD && !b.Ticked, "not read: unticked");
    /* (maintainers: "Type box, unserved only"): one served and one not,
     * the box ticked, for the unserved one. */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "nusb3xhc", 0);
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_MIXED && b.Ticked && b.Free == 1 && b.Other == 1,
          "one served, one not: ticked");
    /* Served by more than one kind, none free. */
    c[0] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "uhcd", 0);
    c[1] = ctrl(STK_T_UHCI, STK_S_DISABLED, STK_O_WINDOWS, "uhcd", 22);
    inst_stk_box(c, 2, STK_T_UHCI, &b);
    CHECK(b.State == STK_B_OTHERS && !b.Ticked, "served and disabled");
    /* The detection readings' machine on XP: four UHCI and two OHCI and
     * two EHCI on Windows' own, two xHCI with no driver. */
    c[0] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "usbuhci", 0);
    c[1] = ctrl(STK_T_OHCI, STK_S_SERVED, STK_O_WINDOWS, "usbohci", 0);
    c[2] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_WINDOWS, "usbehci", 0);
    c[3] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    c[4] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 1);
    c[5] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "usbuhci", 0);
    inst_stk_box(c, 6, STK_T_UHCI, &b);
    CHECK(b.State == STK_B_WINDOWS && b.Count == 2 && !b.Ticked, "XP: UHCI");
    inst_stk_box(c, 6, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_FREE && b.Count == 2 && b.Ticked, "XP: xHCI");
}

static void test_acts(void)
{
    STK_CTRL c[2];
    STK_BOX uhci;
    STK_BOX ohci;
    STK_BOX xhci;

    c[0] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "uhcd", 0);
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 2, STK_T_UHCI, &uhci);
    inst_stk_box(c, 2, STK_T_OHCI, &ohci);
    inst_stk_box(c, 2, STK_T_XHCI, &xhci);
    CHECK_EQ(inst_stk_acts(STK_T_XHCI, 1, &uhci, &ohci, 0), 1, "xHCI acts");
    CHECK_EQ(inst_stk_acts(STK_T_UHCI, 0, &uhci, &ohci, 0), 0,
             "no driver for the type on this Windows");
    /* (maintainers: "Not until it is read") */
    CHECK_EQ(inst_stk_acts(STK_T_EHCI, 1, &uhci, &ohci, 0), -1,
             "EHCI beside Windows' own companions only reports");
    /* Question 1766: beside (the switch's 2) lifts that; Setup's carry
     * acts. */
    CHECK_EQ(inst_stk_acts(STK_T_EHCI, 1, &uhci, &ohci, 1), 1,
             "EHCI beside Windows' own companions acts at beside 1");
    c[0] = ctrl(STK_T_UHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 2, STK_T_UHCI, &uhci);
    CHECK_EQ(inst_stk_acts(STK_T_EHCI, 1, &uhci, &ohci, 0), 1,
             "EHCI with no companion on Windows' own");
    CHECK_EQ(inst_stk_acts(STK_T_EHCI, 0, &uhci, &ohci, 0), 0,
             "EHCI not carried");
    /* Question 1713: in the package's folder, not installed by Setup. */
    CHECK_EQ(inst_stk_acts(STK_T_EHCI, STK_CARRY_PACKAGE, &uhci, &ohci, 0),
             STK_ACTS_PACKAGE, "EHCI in the package only reports");
    c[0] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "uhcd", 0);
    inst_stk_box(c, 2, STK_T_UHCI, &uhci);
    CHECK_EQ(inst_stk_acts(STK_T_EHCI, STK_CARRY_PACKAGE, &uhci, &ohci, 0),
             STK_ACTS_COMPANIONS, "the companions' reason comes first");
    CHECK_EQ(inst_stk_acts(STK_T_EHCI, STK_CARRY_PACKAGE, &uhci, &ohci, 1),
             STK_ACTS_PACKAGE, "the package's reason at beside 1");
    CHECK_EQ(inst_stk_acts(STK_T_XHCI, STK_CARRY_SETUP, &uhci, &ohci, 0), 1,
             "xHCI, Setup's");

    /* The switches. */
    CHECK(inst_stk_switch(STK_T_XHCI, 0, 0, 1, &xhci) == NULL, "no switch");
    CHECK(inst_stk_switch(STK_T_XHCI, 1, 0, 1, &xhci) == NULL, "/xhci");
    CHECK(inst_stk_switch(STK_T_XHCI, 0, 1, 1, &xhci) == NULL, "/noxhci");
    CHECK(strcmp(inst_stk_switch(STK_T_XHCI, 1, 1, 1, &xhci),
                 "/xhci and /noxhci contradict each other.") == 0,
          "both switches");
    CHECK(strcmp(inst_stk_switch(STK_T_UHCI, 1, 0, 0, &uhci),
                 "/uhci: this package has no UHCI driver for this "
                 "Windows.") == 0, "/uhci with no driver");
    CHECK(strcmp(inst_stk_switch(STK_T_EHCI, 1, 0, STK_ACTS_PACKAGE, &uhci),
                 "/ehci: Setup does not install the RDC EHCI driver; it "
                 "only\nreports the EHCI controllers.") == 0,
          "/ehci where the package's driver only reports");
    CHECK(inst_stk_switch(STK_T_EHCI, 0, 1, STK_ACTS_PACKAGE, &uhci) == NULL,
          "/noehci where the package's driver only reports");
    CHECK(inst_stk_switch(STK_T_UHCI, 0, 1, 0, &uhci) == NULL,
          "/nouhci is accepted");
    CHECK(strstr(inst_stk_switch(STK_T_EHCI, 1, 0, -1, &uhci),
                 "only reports") != NULL, "/ehci where the box only reports");
    c[1] = ctrl(STK_T_XHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    inst_stk_box(c, 2, STK_T_XHCI, &xhci);
    CHECK(strcmp(inst_stk_switch(STK_T_XHCI, 1, 0, 1, &xhci),
                 "/xhci: what runs the xHCI controllers could not be read; "
                 "nothing is changed.") == 0,
          "a tick where the detection could not be read is refused");
    CHECK(inst_stk_switch(STK_T_XHCI, 0, 1, 1, &xhci) == NULL,
          "/noxhci there is accepted");
    CHECK(inst_stk_switch(STK_T_NONE, 1, 1, 1, NULL) == NULL, "no type");
}

static void test_first(void)
{
    STK_CTRL c[2];
    STK_BOX b;

    /* No xHCI controller: as the arrived engine decided. */
    inst_stk_box(c, 0, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_NONE), 1, "none, arrived in");
    CHECK_EQ(inst_stk_first(&b, 0, 1, STK_SW_NONE), 0, "none, arrived out");
    /* Nothing serves it: ticked, on 8 to 10 too. */
    c[0] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_NONE), 1, "free, 7 and earlier");
    CHECK_EQ(inst_stk_first(&b, 0, 1, STK_SW_NONE), 1, "free, 8 to 10");
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_UNTICK), 0, "/noxhci");
    /* A third party's on 7 and earlier: unticked where it arrived
     * ticked. */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "nusb3xhc", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_NONE), 0, "a third party's");
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_TICK), 1, "/xhci or /usb");
    /* Windows' own on 8 to 10: unticked. */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_WINDOWS, "USBXHCI", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 0, 1, STK_SW_NONE), 0, "Windows' own");
    CHECK_EQ(inst_stk_first(&b, 0, 1, STK_SW_TICK), 1, "/usb on 8 to 10");
    /* This project's own: ticked (an update). */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 1, STK_SW_NONE), 1, "an update");
    /* One served and one not. On 7 and earlier the box is ticked and acts
     * on the unserved one; on 8 to 10 a tick would also replace Windows'
     * own, so it stays as it arrived (Q19). */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_WINDOWS, "USBXHCI", 0);
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 0, 1, STK_SW_NONE), 0,
             "8 to 10: never a default that replaces a serving driver");
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "nusb3xhc", 0);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_NONE), 1,
             "7 and earlier: ticked for the unserved one");
    /* This project's own on one controller and Windows' own on another,
     * on 8 to 10: the arrived default is ticked (an update), but a tick
     * replaces USBXHCI too (all or nothing, roadmap question 76), so the
     * box starts unticked; /xhci or /usb takes both (a code review found
     * the arrived default ticked). */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    c[1] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_WINDOWS, "USBXHCI", 0);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.Ticked && b.Ours == 1 && b.Windows == 1, "ours and Windows' own");
    CHECK_EQ(inst_stk_first(&b, 1, 1, STK_SW_NONE), 0,
             "8 to 10, ours and Windows' own: unticked, not the update");
    CHECK_EQ(inst_stk_first(&b, 1, 1, STK_SW_TICK), 1,
             "8 to 10, ours and Windows' own: /xhci takes both");
    /* The same with Windows' own not working: still a driver a tick would
     * replace. */
    c[1] = ctrl(STK_T_XHCI, STK_S_FAILED, STK_O_WINDOWS, "USBXHCI", 10);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 1, STK_SW_NONE), 0,
             "8 to 10, ours and Windows' own not working: unticked");
    /* Windows' own disabled beside ours: the plan leaves the disabled one
     * (question 69), so the update stays ticked. */
    c[1] = ctrl(STK_T_XHCI, STK_S_DISABLED, STK_O_WINDOWS, "USBXHCI", 22);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 1, STK_SW_NONE), 1,
             "8 to 10, ours and Windows' own disabled: the update ticked");
    /* One with no driver beside Windows' own disabled: ticked for the free
     * one, on 8 to 10 too. */
    c[0] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 0, 1, STK_SW_NONE), 1,
             "8 to 10, free and Windows' own disabled: ticked");
    /* Could not be read: unticked. */
    c[0] = ctrl(STK_T_XHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    CHECK_EQ(inst_stk_first(&b, 1, 0, STK_SW_NONE), 0, "not read");
    /* The Windows disk below a controller Windows' own USBXHCI runs on 8 to
     * 10: left, as the takeover leaves another's (a code review found the
     * ticked box installed over it). */
    CHECK_EQ(inst_stk_inbox_boot_left(1, "USBXHCI", 1), 1,
             "8 to 10, USBXHCI, the Windows disk below: left");
    CHECK_EQ(inst_stk_inbox_boot_left(1, "usbxhci", 1), 1, "any case");
    CHECK_EQ(inst_stk_inbox_boot_left(1, "USBXHCI", 0), 0,
             "8 to 10, USBXHCI, the disk elsewhere: installed over");
    CHECK_EQ(inst_stk_inbox_boot_left(1, "USBXHCI", -1), 0,
             "8 to 10, USBXHCI, unread: installed over, warned");
    CHECK_EQ(inst_stk_inbox_boot_left(0, "USBXHCI", 1), 0,
             "7 and earlier: not this rule (the takeover's)");
    CHECK_EQ(inst_stk_inbox_boot_left(1, "rdcuxhci", 1), 0,
             "this project's own: updated");
    CHECK_EQ(inst_stk_inbox_boot_left(1, NULL, 1), 0, "no driver");
}

static void label_is(const STK_CTRL *c, int n, int type, const char *want)
{
    STK_BOX b;
    char t[200];

    inst_stk_box(c, n, type, &b);
    inst_stk_label(&b, t, sizeof(t));
    if (strcmp(t, want) != 0) {
        printf("label: got \"%s\"\n", t);
    }
    CHECK(strcmp(t, want) == 0, want);
    CHECK(strlen(t) <= 70, "a label fits its box");
}

/* Design record 0002, section 8.10 (a code review found the arrived
 * give-back called any driver not this package's given back, Code 10
 * included, and dropped the record whatever it read). */
static void test_back(void)
{
    char t[400];

    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "nusb3xhc", 0, 1), STK_BACK_OK,
             "back on the recorded driver, working");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "NUSB3XHC", 0, 1), STK_BACK_OK,
             "any case");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "nusb3xhc", 10, 1),
             STK_BACK_WRONG, "the recorded driver at Code 10: not given back");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "USBXHCI", 0, 1), STK_BACK_WRONG,
             "another driver, working: not the recorded one");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "", 28, 1), STK_BACK_WRONG,
             "no driver, settled");
    CHECK_EQ(inst_stk_back(1, 0, "nusb3xhc", NULL, 0, 0), STK_BACK_WAIT,
             "not found: at the restart");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", NULL, 0, 1), STK_BACK_WAIT,
             "Service unreadable");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "", 1, 1), STK_BACK_WAIT,
             "Code 1: still being set up");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "nusb3xhc", 18, 1),
             STK_BACK_WAIT, "Code 18: still being set up");
    CHECK_EQ(inst_stk_back(0, 1, "nusb3xhc", "", 28, 1), STK_BACK_WAIT,
             "not settled, no driver");
    CHECK_EQ(inst_stk_back(0, 1, "nusb3xhc", "nusb3xhc", 0, 1), STK_BACK_OK,
             "not settled, but read on the recorded driver and working");
    CHECK_EQ(inst_stk_back(1, 1, "nusb3xhc", "nusb3xhc", 0, 0), STK_BACK_WAIT,
             "status unread");
    CHECK_EQ(inst_stk_back(1, 1, "", "nusb3xhc", 0, 1), STK_BACK_WRONG,
             "nothing recorded: never verified");
    inst_stk_back_text("USB 3 Controller", "rdtother", "rdtother", 38, t,
                       sizeof(t));
    CHECK(strcmp(t, "USB 3 Controller: rdtother is on it and does not work "
                    "(Code 38). Setup keeps its record; restart Windows and "
                    "run the uninstall again.\n") == 0, "the text, not working");
    inst_stk_back_text("USB 3 Controller", "rdtother", "USBXHCI", 0, t,
                       sizeof(t));
    CHECK(strcmp(t, "USB 3 Controller: runs USBXHCI, not rdtother as before. "
                    "Setup keeps its record; restart Windows and run the "
                    "uninstall again.\n") == 0, "the text, another driver");
    inst_stk_back_text("USB 3 Controller", "rdtother", "", 28, t, sizeof(t));
    CHECK(strcmp(t, "USB 3 Controller: has no driver, not rdtother as before. "
                    "Setup keeps its record; restart Windows and run the "
                    "uninstall again.\n") == 0, "the text, no driver");
    inst_stk_back_text("USB 3 Controller", "rdtother", "rdtother", 38, t, 10);
    CHECK(strlen(t) == 9, "the text cut to its buffer");
}

/* The record's fourth field, "was started" (design record 0002, sections
 * 8.4 and 8.10; read on XP: a controller at Code 38 before the takeover
 * was put back at Code 38 and read as not given back). */
/* Design record 0002, section 8.10, item 6: the record read whole, and
 * its key deleted only when nothing is left in it. */
static void test_rec_left(void)
{
    CHECK(inst_stk_rec_whole(1, 0UL), "read to the end, none passed over");
    CHECK(!inst_stk_rec_whole(0, 0UL),
          "stopped at the table's limit with values left: not whole");
    CHECK(!inst_stk_rec_whole(1, 1UL), "a value passed over: not whole");
    CHECK(!inst_stk_rec_whole(0, 2UL), "both: not whole");
    CHECK(inst_stk_rec_goes(1, 0UL, 0UL), "an empty record's key goes");
    CHECK(!inst_stk_rec_goes(1, 1UL, 0UL),
          "a value left (one not read, or not given back) keeps the key");
    CHECK(!inst_stk_rec_goes(1, 17UL, 0UL),
          "values beyond the table's 16 keep the key");
    CHECK(!inst_stk_rec_goes(1, 0UL, 1UL), "a subkey keeps the key");
    CHECK(!inst_stk_rec_goes(0, 0UL, 0UL), "a key not read is kept");
}

static void test_started(void)
{
    char three[64];
    char v[64];
    int s;

    CHECK(inst_stk_rec_split("done;rdtother;oem0.inf", three, sizeof(three),
                             &s) && strcmp(three, "done;rdtother;oem0.inf")
          == 0 && s == -1, "the arrived three-field form: unknown");
    CHECK(inst_stk_rec_split("done;rdtother;oem0.inf;0", three,
                             sizeof(three), &s) &&
          strcmp(three, "done;rdtother;oem0.inf") == 0 && s == 0,
          "the four-field form, not started");
    CHECK(inst_stk_rec_split("attempt;nusb3xhc;oem3.inf;1", three,
                             sizeof(three), &s) &&
          strcmp(three, "attempt;nusb3xhc;oem3.inf") == 0 && s == 1,
          "the four-field form, started");
    CHECK(inst_stk_rec_split("done;x;oem0.inf;7", three, sizeof(three), &s) &&
          strcmp(three, "done;x;oem0.inf") == 0 && s == -1,
          "a fourth field not known: unknown");
    CHECK(inst_stk_rec_split("done;x;", three, sizeof(three), &s) &&
          strcmp(three, "done;x;") == 0 && s == -1, "no INF recorded");
    CHECK(!inst_stk_rec_split("done;rdtother;oem0.inf;1", three, 8, &s),
          "too long for the buffer");
    strcpy(v, "done;rdtother;oem0.inf");
    CHECK(inst_stk_rec_add(v, sizeof(v), 0) &&
          strcmp(v, "done;rdtother;oem0.inf;0") == 0, "add 0");
    strcpy(v, "done;rdtother;oem0.inf");
    CHECK(inst_stk_rec_add(v, sizeof(v), 1) &&
          strcmp(v, "done;rdtother;oem0.inf;1") == 0, "add 1");
    strcpy(v, "done;rdtother;oem0.inf");
    CHECK(inst_stk_rec_add(v, sizeof(v), -1) &&
          strcmp(v, "done;rdtother;oem0.inf") == 0, "unknown: nothing added");
    strcpy(v, "done;a;b");
    CHECK(!inst_stk_rec_add(v, 10, 1), "does not fit");
    /* Give-back against the field. */
    CHECK_EQ(inst_stk_back_was(1, 1, "rdtother", "rdtother", 38, 1, 0),
             STK_BACK_OK, "not started before, back at Code 38: given back");
    CHECK_EQ(inst_stk_back_was(1, 1, "rdtother", "rdtother", 38, 1, 1),
             STK_BACK_WRONG, "started before, now Code 38: not given back");
    CHECK_EQ(inst_stk_back_was(1, 1, "rdtother", "rdtother", 38, 1, -1),
             STK_BACK_WRONG, "unknown (old record), Code 38: not given back");
    CHECK_EQ(inst_stk_back_was(1, 1, "rdtother", "USBXHCI", 0, 1, 0),
             STK_BACK_WRONG, "not started before, another driver now");
    CHECK_EQ(inst_stk_back_was(1, 1, "rdtother", "", 28, 1, 0),
             STK_BACK_WRONG, "not started before, no driver now");
    CHECK_EQ(inst_stk_back_was(1, 1, "rdtother", "rdtother", 18, 1, 0),
             STK_BACK_WAIT, "not started before, Code 18: being set up");
    CHECK_EQ(inst_stk_back_was(0, 1, "rdtother", "rdtother", 38, 1, 0),
             STK_BACK_WAIT, "not settled");
    CHECK_EQ(inst_stk_back_was(1, 1, "rdtother", "rdtother", 0, 1, 0),
             STK_BACK_OK, "not started before, working now");
}

static void check_console_width(const char *text)
{
    const char *end;

    while ((end = strchr(text, '\n')) != NULL) {
        CHECK(end - text <= 79, "console line fits within 79 columns");
        text = end + 1;
    }
    CHECK(strlen(text) <= 79, "last console line fits within 79 columns");
}

static void test_driver_details(void)
{
    STK_ENV env = env_nt(0, 1);
    STK_FACTS f = facts(STK_T_XHCI, 1, STK_DN_STARTED, 0, 1, "USBXHCI", 1);
    STK_CTRL c[3];
    STK_BOX b;
    char label[200];
    char provider[65], inf[65];
    const char *service = "LongControllerService23";
    const char *longService = "LongControllerService23Extra";
    const char *backport = "USB 3 controllers (xHCI): Microsoft USBXHCI "
                           "(oem4.inf) runs them";

    env.XhciBackport = 1;
    f.Provider = "Microsoft";
    f.Inf = "oem4.inf";
    inst_stk_classify(&f, &env, &c[0]);
    CHECK(c[0].Owner == STK_O_WINDOWS && c[0].State == STK_S_SERVED &&
          c[0].Backport, "Microsoft backport is still served and Windows-owned");
    c[1] = c[2] = c[0];
    inst_stk_box(c, 3, STK_T_XHCI, &b);
    CHECK(b.Backport == 3 && inst_stk_keeps(&b), "three backport drivers stay");
    label_is(c, 3, STK_T_XHCI, backport);
    inst_stk_console_label(&b, label, sizeof(label));
    CHECK(strcmp(label, backport) == 0, "console names the backport and its INF");
    label_is(c, 1, STK_T_XHCI,
             "USB 3 controller (xHCI): Microsoft USBXHCI (oem4.inf) runs it");

    strcpy(c[1].Inf, "oem5.inf");
    label_is(c, 2, STK_T_XHCI,
             "USB 3 controllers (xHCI): Microsoft USBXHCI runs them");
    strcpy(c[1].Provider, "Vendor");
    strcpy(c[1].Inf, c[0].Inf);
    label_is(c, 2, STK_T_XHCI,
             "USB 3 controllers (xHCI): USBXHCI (oem4.inf) runs them");
    strcpy(c[1].Inf, "oem5.inf");
    strcpy(c[1].Driver, "USBXHCI2");
    label_is(c, 2, STK_T_XHCI,
             "USB 3 controllers (xHCI): Another driver runs them");

    env.XhciBackport = 0;
    inst_stk_classify(&f, &env, &c[1]);
    c[2] = c[1];
    label_is(c + 1, 2, STK_T_XHCI,
             "USB 3 controllers (xHCI): Windows' own driver runs them");
    inst_stk_box(c + 1, 2, STK_T_XHCI, &b);
    CHECK(!inst_stk_keeps(&b), "inbox driver does not get the keep line");

    env.OwnXhci = 0;
    f.Service = "nusb3xhc";
    f.Provider = "Renesas Electronics";
    f.Inf = "oem7.inf";
    inst_stk_classify(&f, &env, &c[1]);
    inst_stk_box(c + 1, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OTHER && inst_stk_keeps(&b), "vendor driver stays");
    label_is(c + 1, 1, STK_T_XHCI,
             "USB 3 controller (xHCI): Renesas Electronics nusb3xhc runs it");
    inst_stk_console_label(&b, label, sizeof(label));
    CHECK(strcmp(label, "USB 3 controller (xHCI): Renesas Electronics "
                        "nusb3xhc (oem7.inf) runs it") == 0,
          "console names the vendor, service and INF");
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OTHERS && inst_stk_keeps(&b),
          "backport and vendor drivers both stay");
    inst_stk_box(c + 1, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_OTHERS && !inst_stk_keeps(&b),
          "a tick replaces the inbox driver in a box with a vendor driver");

    c[2] = c[1];
    strcpy(c[2].Inf, "oem9.inf");
    inst_stk_box(c + 1, 2, STK_T_XHCI, &b);
    CHECK(strcmp(b.Driver, "nusb3xhc") == 0 && !b.Provider[0] && !b.Inf[0],
          "different INFs leave only the common service");
    strcpy(c[2].Driver, "iusb3xhc");
    inst_stk_box(c + 1, 2, STK_T_XHCI, &b);
    CHECK(!b.Driver[0] && !b.Provider[0] && !b.Inf[0],
          "different services leave no common details");

    f.Provider = NULL;
    f.Inf = "";
    inst_stk_classify(&f, &env, &c[1]);
    label_is(c + 1, 1, STK_T_XHCI, "USB 3 controller (xHCI): nusb3xhc runs it");
    f.Service = service;
    inst_stk_classify(&f, &env, &c[1]);
    label_is(c + 1, 1, STK_T_XHCI, "USB 3 controller (xHCI): LongControll runs it");

    f.Service = longService;
    f.Provider = "Long Provider Name for USB";
    f.Inf = "abcdefghijkl.inf";
    inst_stk_classify(&f, &env, &c[1]);
    c[2] = c[1];
    inst_stk_box(c + 1, 2, STK_T_XHCI, &b);
    inst_stk_label(&b, label, sizeof(label));
    CHECK(strlen(label) <= 66 &&
          strcmp(label, "USB 3 controllers (xHCI): Long "
                        "LongControllerService23 runs them") == 0,
          "window drops INF and keeps only whole provider words");
    strcpy(b.Provider, "Vendor");
    inst_stk_label(&b, label, sizeof(label));
    CHECK(strlen(label) <= 66 && strstr(label, "Vendor ") != NULL &&
          strstr(label, b.Inf) == NULL, "window drops INF before provider");

    memset(provider, 'P', sizeof(provider) - 1);
    provider[sizeof(provider) - 1] = '\0';
    memset(inf, 'I', sizeof(inf) - 1);
    inf[sizeof(inf) - 1] = '\0';
    f.Provider = provider;
    f.Inf = inf;
    inst_stk_classify(&f, &env, &c[1]);
    CHECK(strlen(c[1].Provider) == 63 && strlen(c[1].Inf) == 63,
          "classification stores and terminates long metadata");
    c[2] = c[1];
    inst_stk_box(c + 1, 2, STK_T_XHCI, &b);
    inst_stk_label(&b, label, sizeof(label));
    CHECK(strlen(label) <= 66 &&
          strcmp(label, "USB 3 controllers (xHCI): "
                        "LongControllerService23 runs them") == 0,
          "window drops the entire provider when no word fits");
    inst_stk_console_label(&b, label, sizeof(label));
    CHECK(strchr(label, '\n') != NULL && strstr(label, b.Provider) != NULL &&
          strstr(label, service) != NULL && strstr(label, longService) == NULL &&
          strstr(label, b.Inf) != NULL, "wrapped console retains stored details");
    check_console_width(label);
    inst_wrap_lines("", inst_page_text(INST_PT_DRIVERS_KEEP),
                    INST_WARN_COLUMNS, label, sizeof(label));
    check_console_width(label);

    c[1] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    label_is(c + 1, 1, STK_T_XHCI,
             "USB 3 controller (xHCI): the RDC driver runs it (it is updated)");
    inst_stk_box(c + 1, 1, STK_T_XHCI, &b);
    CHECK(!inst_stk_keeps(&b), "RDC has its own update line");
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_MIXED && !inst_stk_keeps(&b), "mixed drivers");
    inst_stk_box(c + 1, 1, STK_T_XHCI, &b);
    CHECK(b.State == STK_B_FREE && !inst_stk_keeps(&b), "free controller");

    CHECK(strcmp(inst_stk_found_none_text(1),
                 "USB 3 controllers found; another driver runs them.") == 0 &&
          strcmp(inst_stk_found_none_text(0), "No supported device found.") == 0,
          "empty found list distinguishes a driver from no device");
    CHECK(strcmp(inst_stk_found_none_plan(1),
                 "USB 3 controllers found; another driver runs them: "
                 "drivers stored for later.") == 0 &&
          strcmp(inst_stk_found_none_plan(0), "none found: drivers stored for later.") == 0,
          "empty plan distinguishes a driver from no device");
}

static void test_texts(void)
{
    STK_CTRL c[3];
    STK_BOX b;
    char t[400];
    int type;
    int i;

    c[0] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    label_is(c, 1, STK_T_XHCI, "USB 3 controller (xHCI)");
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    label_is(c, 2, STK_T_XHCI, "USB 3 controllers (xHCI)");
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_WINDOWS, "USBXHCI", 0);
    label_is(c, 1, STK_T_XHCI,
             "USB 3 controller (xHCI): Windows' own driver runs it");
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "nusb3xhc", 0);
    label_is(c, 1, STK_T_XHCI, "USB 3 controller (xHCI): nusb3xhc runs it");
    label_is(c, 2, STK_T_XHCI,
             "USB 3 controllers (xHCI): 1 of 2 have no other driver");
    c[1] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "iusb3xhc", 0);
    label_is(c, 2, STK_T_XHCI,
             "USB 3 controllers (xHCI): Another driver runs them");
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    label_is(c, 1, STK_T_XHCI,
             "USB 3 controller (xHCI): the RDC driver runs it (it is updated)");
    c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    label_is(c, 2, STK_T_XHCI,
             "USB 3 controllers (xHCI): RDC driver on 1 of 2; the rest have "
             "none");
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_NUSB, "usbehci", 0);
    label_is(c, 1, STK_T_EHCI,
             "USB 2.0 controller (EHCI): NUSB's driver runs it");
    c[0] = ctrl(STK_T_EHCI, STK_S_FAILED, STK_O_OTHER, "usbehci", 2);
    label_is(c, 1, STK_T_EHCI,
             "USB 2.0 controller (EHCI): usbehci: not working (Code 2)");
    c[0].Problem = 0;
    c[0].FileGone = 1;
    label_is(c, 1, STK_T_EHCI,
             "USB 2.0 controller (EHCI): usbehci: its file is missing");
    c[0] = ctrl(STK_T_OHCI, STK_S_DISABLED, STK_O_WINDOWS, "usbohci", 22);
    label_is(c, 1, STK_T_OHCI,
             "USB 1.1 controller (OHCI): disabled in Device Manager");
    c[0] = ctrl(STK_T_UHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    c[1] = ctrl(STK_T_UHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    label_is(c, 2, STK_T_UHCI,
             "USB 1.1 controllers (UHCI): what runs them could not be read");
    c[0] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "uhcd", 0);
    c[1] = ctrl(STK_T_UHCI, STK_S_DISABLED, STK_O_WINDOWS, "uhcd", 22);
    label_is(c, 2, STK_T_UHCI,
             "USB 1.1 controllers (UHCI): other drivers run them");
    inst_stk_box(c, 0, STK_T_UHCI, &b);
    inst_stk_label(&b, t, sizeof(t));
    CHECK(t[0] == '\0', "no label without a box");
    inst_stk_console_label(&b, t, sizeof(t));
    CHECK(t[0] == '\0', "no console label without a box");
    c[0] = ctrl(STK_T_UHCI, STK_S_UNSERVED, STK_O_NONE, "", 0);
    inst_stk_box(c, 1, STK_T_UHCI, &b);
    inst_stk_console_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 1.1 controller (UHCI): no driver") == 0,
          "Windows 95 console wording identifies the type once");
    c[0] = c[1] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 0);
    inst_stk_box(c, 2, STK_T_XHCI, &b);
    inst_stk_console_label(&b, t, sizeof(t));
    CHECK(strcmp(t, "USB 3 controllers (xHCI): no driver") == 0,
          "console retains the meaning of the bare Components heading");

    /* The longest labels: two digits, a long name, three digits of code. */
    for (type = 0; type < STK_TYPES; type++) {
        memset(&b, 0, sizeof(b));
        b.Type = type;
        b.Count = 99;
        b.Free = 49;
        b.Ours = 50;
        b.Problem = 4000000999UL;
        strcpy(b.Driver, "WWWWWWWWWWWWWWWWWWWWWWW");
        for (i = STK_B_FREE; i <= STK_B_OTHERS; i++) {
            b.State = i;
            inst_stk_label(&b, t, sizeof(t));
            if (strlen(t) > 70) {
                printf("label too long (%d): \"%s\"\n", (int)strlen(t), t);
            }
            CHECK(t[0] != '\0' && strlen(t) <= 70, "the longest label fits");
        }
    }

    /* The log's lines. */
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_WINDOWS, "usbehci", 0);
    inst_stk_ctrl_line("PCI\\VEN_8086&DEV_24CD\\3&13C0B0C5&0&40", &c[0], t,
                       sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\VEN_8086&DEV_24CD\\3&13C0B0C5&0&40 EHCI: "
                 "served by usbehci (Windows' own), started") == 0,
          "a served controller's line");
    c[0] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_ctrl_line("PCI\\X", &c[0], t, sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\X xHCI: no driver (problem 28)") == 0,
          "an unserved controller's line");
    c[0] = ctrl(STK_T_OHCI, STK_S_FAILED, STK_O_WINDOWS, "usbohci", 32);
    inst_stk_ctrl_line("PCI\\Y", &c[0], t, sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\Y OHCI: bound to usbohci (Windows' own), "
                 "not working (problem 32)") == 0, "a failed one's line");
    c[0] = ctrl(STK_T_EHCI, STK_S_ABSENT, STK_O_NONE, "usbehci", 0);
    inst_stk_ctrl_line("PCI\\Z", &c[0], t, sizeof(t));
    CHECK(strcmp(t, "stack: PCI\\Z EHCI: not present") == 0,
          "a controller that is not present");
    c[0] = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    inst_stk_box(c, 1, STK_T_XHCI, &b);
    inst_stk_box_line(&b, 1, t, sizeof(t));
    CHECK(strcmp(t, "stack: xHCI: 1 present; no driver 1, this project's 0, "
                 "Windows' own 0, NUSB's 0, another's 0, not working 0, "
                 "disabled 0, not read 0; box ticked") == 0, "a box's line");
    inst_stk_box(c, 1, STK_T_UHCI, &b);
    inst_stk_box_line(&b, 0, t, sizeof(t));
    CHECK(strstr(t, "box not shown (no driver of this project's for the "
                 "type on this Windows: logged only)") != NULL,
          "a type not carried");
    inst_stk_box_line(&b, STK_ACTS_PACKAGE, t, sizeof(t));
    CHECK(strstr(t, "(reports only: the package's driver, not installed by "
                 "Setup)") != NULL, "a type the package carries");
}

/* The boxes' switches on the command line (rdcu_inst_core.c). */
static int parse(const char *a, const char *b, INST_OPTS *o, char *err,
                 size_t cap)
{
    char *argv[3];
    int argc = 1;

    argv[0] = (char *)"RDCUINST.EXE";
    if (a != NULL) {
        argv[argc++] = (char *)a;
    }
    if (b != NULL) {
        argv[argc++] = (char *)b;
    }
    return inst_parse_args(argc, argv, o, err, cap);
}

static void test_parse(void)
{
    INST_OPTS o;
    char err[200];

    CHECK(parse("/xhci", NULL, &o, err, sizeof(err)) == 0 &&
          o.StkTick[STK_T_XHCI] && o.Usb && !o.StkUntick[STK_T_XHCI],
          "/xhci ticks the box and is /usb");
    CHECK(parse("/noxhci", NULL, &o, err, sizeof(err)) == 0 &&
          o.StkUntick[STK_T_XHCI] && !o.Usb, "/noxhci unticks it");
    CHECK(parse("/uhci", "/noehci", &o, err, sizeof(err)) == 0 &&
          o.StkTick[STK_T_UHCI] && o.StkUntick[STK_T_EHCI] &&
          !o.StkTick[STK_T_OHCI] && !o.Usb, "/uhci and /noehci are read");
    CHECK(parse("/ohci", "/nouhci", &o, err, sizeof(err)) == 0 &&
          o.StkTick[STK_T_OHCI] && o.StkUntick[STK_T_UHCI], "/ohci, /nouhci");
    CHECK(parse("/ehci", "/noohci", &o, err, sizeof(err)) == 0 &&
          o.StkTick[STK_T_EHCI] && o.StkUntick[STK_T_OHCI], "/ehci, /noohci");
    /* Both switches of the box reach the engine, whose refusal it is. */
    CHECK(parse("/xhci", "/noxhci", &o, err, sizeof(err)) == 0 &&
          o.StkTick[STK_T_XHCI] && o.StkUntick[STK_T_XHCI],
          "/xhci with /noxhci is the engine's refusal");
    CHECK(parse("/usb", "/noxhci", &o, err, sizeof(err)) == 1 &&
          strcmp(err, "/usb and /noxhci contradict each other") == 0,
          "/usb with /noxhci");
    CHECK(parse("/noxhci", "/takeover", &o, err, sizeof(err)) == 1 &&
          strcmp(err, "/noxhci and /takeover contradict each other") == 0,
          "/noxhci with /takeover");
    CHECK(parse("/xhci", "/uninstall", &o, err, sizeof(err)) == 1 &&
          strcmp(err, "/xhci belongs to an install") == 0,
          "/xhci with /uninstall");
    CHECK(parse("/nouhci", "/uninstall", &o, err, sizeof(err)) == 1 &&
          strcmp(err, "/nouhci belongs to an install") == 0,
          "/nouhci with /uninstall");
    CHECK(parse("/xhci", "/cmonly", &o, err, sizeof(err)) == 1 &&
          strcmp(err, "/xhci and /cmonly contradict each other") == 0,
          "/xhci with /cmonly is refused as /usb with /cmonly is");
    CHECK(parse("/usb", "/cmonly", &o, err, sizeof(err)) == 1 &&
          strcmp(err, "/usb and /cmonly contradict each other") == 0,
          "/usb with /cmonly keeps its words");
    CHECK(strcmp(inst_stk_type_name(3), "xHCI") == 0 && STK_T_XHCI == 3,
          "the switches' index is the type");
}

/* ---- EHCI: design record 0015, sections 2.2 and 2.3 (task 24.3) ---- */

static STK_EHCI_SYS esys(int family, int level)
{
    STK_EHCI_SYS s;

    memset(&s, 0, sizeof(s));
    s.Family = family;
    s.LevelRead = family == STK_EF_2000 || family == STK_EF_XP;
    s.Level = level;
    s.CacheFile = 0;            /* read, none (question 220) */
    s.NusbUsb2 = NUSB_PS_ABSENT;
    return s;
}

static int ehci_state(const STK_CTRL *c, int n, const STK_EHCI_SYS *s,
                      int *offered)
{
    STK_EHCI r;

    inst_stk_ehci(c, n, s, &r);
    *offered = r.Offered;
    return r.State;
}

#define EHCI_IS(c, n, s, want, off, what) do { \
        int o_; \
        CHECK_EQ(ehci_state((c), (n), (s), &o_), (want), (what)); \
        CHECK_EQ(o_, (off), (what)); \
    } while (0)

static void test_ehci_family(void)
{
    CHECK_EQ(inst_stk_ehci_family(0, 4, 10, 0, 1), STK_EF_98, "unreadable build");
    CHECK_EQ(inst_stk_ehci_family(0, 4, 10, 1999, 1), STK_EF_98, "after 98 FE");
    CHECK_EQ(inst_stk_ehci_family(0, 4, 10, 2221, 1), STK_EF_98, "before 2222");
    CHECK_EQ(inst_stk_ehci_family(0, 4, 10, 2222, 1), STK_EF_98SE, "98 SE");
    CHECK_EQ(inst_stk_ehci_family(0, 4, 10, 1998, 1), STK_EF_98,
             "98 first edition");
    CHECK_EQ(inst_stk_ehci_family(0, 4, 90, 3000, 1), STK_EF_ME, "ME");
    CHECK_EQ(inst_stk_ehci_family(1, 5, 0, 2195, 1), STK_EF_2000, "2000");
    CHECK_EQ(inst_stk_ehci_family(1, 5, 1, 2600, 1), STK_EF_XP, "XP");
    CHECK_EQ(inst_stk_ehci_family(1, 5, 2, 3790, 1), STK_EF_OTHER,
             "XP x64 and 2003");
    CHECK_EQ(inst_stk_ehci_family(1, 6, 0, 6002, 1), STK_EF_OTHER, "Vista");
    CHECK_EQ(inst_stk_ehci_family(1, 6, 1, 7601, 1), STK_EF_OTHER, "7");
    CHECK_EQ(inst_stk_ehci_family(1, 10, 0, 19045, 1), STK_EF_OTHER, "10");
    CHECK_EQ(inst_stk_ehci_family(1, 5, 1, 2600, 0), STK_EF_OTHER,
             "64-bit");
    CHECK_EQ(inst_stk_ehci_level(STK_EF_2000), 4, "2000 from SP4");
    CHECK_EQ(inst_stk_ehci_level(STK_EF_XP), 1, "XP from SP1");
    CHECK_EQ(inst_stk_ehci_level(STK_EF_ME), -1, "ME never");
}

/* The installer's RdcUsbEhciSystemOwn value (record 0015, section 6.4;
   question 1778): 1 where the system INF names PCI\CC_0C0320 with the
   service usbehci, else 0. */
static void test_ehci_own_value(void)
{
    STK_EHCI_SYS s = esys(STK_EF_2000, 0);

    s.SysInf = 1;
    CHECK_EQ(inst_stk_ehci_own_value(&s), 1, "the system INF found: 1");
    s.SysInf = 0;
    CHECK_EQ(inst_stk_ehci_own_value(&s), 0, "read, not found: 0");
    s.SysInf = -1;
    CHECK_EQ(inst_stk_ehci_own_value(&s), 0, "could not be read: 0");
    /* SysInf is read on 2000 and XP alone, so the value follows it and the
     * family is no further input (stk_ehci_read never sets it elsewhere). */
    s.Family = STK_EF_98SE;
    s.SysInf = 1;
    CHECK_EQ(inst_stk_ehci_own_value(&s), 1, "the value follows SysInf alone");
    /* The write's failure (question 1778): either step failing fails the
     * run, so the value is never left absent or stale while the driver
     * reads it. */
    CHECK_EQ(inst_stk_ehci_own_failed(1, 0), 1, "key open failed: fails");
    CHECK_EQ(inst_stk_ehci_own_failed(0, 1), 1, "value write failed: fails");
    CHECK_EQ(inst_stk_ehci_own_failed(1, 1), 1, "both failed: fails");
    CHECK_EQ(inst_stk_ehci_own_failed(0, 0), 0, "both done: no failure");
    /* The handback's failure (question 171): where it acts but its system
     * INF was not obtained, the run fails rather than skip the handback and
     * report success. */
    CHECK_EQ(inst_stk_ehci_handback_inf_failed(1, 0), 1,
             "the handback acts, no INF: fails");
    CHECK_EQ(inst_stk_ehci_handback_inf_failed(1, 1), 0,
             "the handback acts, INF read: no failure");
    CHECK_EQ(inst_stk_ehci_handback_inf_failed(0, 0), 0,
             "no handback, no INF: no failure");
    CHECK_EQ(inst_stk_ehci_handback_inf_failed(0, 1), 0,
             "no handback: no failure");
}

/* Every row of record 0015, section 2.3, in its order. */
static void test_ehci_rows(void)
{
    STK_CTRL c[3];
    STK_EHCI_SYS s;
    STK_FACTS f;
    STK_ENV e;

    /* 98 SE, NUSB 3.3 or 3.6 installed: the controller on NUSB's
     * USBEHCI.SYS, or its USB 2.0 part on the disk with the controller not
     * yet bound. */
    s = esys(STK_EF_98SE, 0);
    s.NusbUsb2 = NUSB_PS_WHOLE;
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_NUSB, "usbehci", 0);
    EHCI_IS(c, 1, &s, STK_E_NUSB, 0, "98 SE, NUSB installed");
    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    EHCI_IS(c, 1, &s, STK_E_NUSB, 0, "98 SE, NUSB's part, not bound");
    s.NusbUsb2 = NUSB_PS_PARTIAL;
    EHCI_IS(c, 1, &s, STK_E_NUSB, 0, "98 SE, NUSB's part partial");
    s.NusbUsb2 = NUSB_PS_UNREAD;
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "98 SE, NUSB's part unread");

    /* 98 SE, NUSB's storage part alone: no EHCI binding but ours. */
    s = esys(STK_EF_98SE, 0);
    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "98 SE, NUSB storage alone");
    c[1] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OURS, "rdcuehci", 0);
    EHCI_IS(c, 2, &s, STK_E_OURS, 1, "98 SE, storage alone, ours on one");

    /* 98 SE after NUSB's own uninstall (question 68): whatever the
     * binding to the deleted USBEHCI.SYS reads. */
    s = esys(STK_EF_98SE, 0);
    s.NusbLeft = 1;
    c[0] = ctrl(STK_T_EHCI, STK_S_FAILED, STK_O_NUSB, "usbehci", 0);
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "98 SE, NUSB left, bound");
    c[0] = ctrl(STK_T_EHCI, STK_S_UNREAD, STK_O_NUSB, "usbehci", 0);
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "98 SE, NUSB left, unread");
    /* As the classification gives it. */
    e = env_98(NUSB_FO_SE, NUSB_FO_SE, NUSB_FO_ABSENT, 1);
    e.NusbLeft = 1;
    f = facts(STK_T_EHCI, 1, 0x19886AC6UL, 2, 1, "usbehci", 0);
    inst_stk_classify(&f, &e, &c[0]);
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "98 SE, NUSB left, classified");

    /* 98 SE with another EHCI stack bound: the driver named. */
    s = esys(STK_EF_98SE, 0);
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OTHER, "usb2drv", 0);
    EHCI_IS(c, 1, &s, STK_E_OTHER, 0, "98 SE, another bound");
    {
        STK_EHCI r;

        inst_stk_ehci(c, 1, &s, &r);
        CHECK(strcmp(r.Driver, "usb2drv") == 0, "the driver named");
        CHECK_EQ(r.How, STK_S_SERVED, "served");
    }
    s.NusbUsb2 = NUSB_PS_FOREIGN;
    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    EHCI_IS(c, 1, &s, STK_E_OTHER, 0, "98 SE, another stack in NUSB's place");

    /* 98 SE, nothing. */
    s = esys(STK_EF_98SE, 0);
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "98 SE, nothing");
    s.OtherInf = 1;
    strcpy(s.OtherName, "USB2.INF");
    EHCI_IS(c, 1, &s, STK_E_STAGED, 0, "98 SE, another's INF");

    /* ME: none of its own; a third party's withholds it. */
    s = esys(STK_EF_ME, 0);
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "ME, nothing");
    s.DiskFile = 1;             /* not read on ME: no reason */
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "ME, item 2's NT files not used");
    s.DiskFile = 0;
    s.OtherInf = 1;
    strcpy(s.OtherName, "OTHEHCI.INF");
    EHCI_IS(c, 1, &s, STK_E_STAGED, 0, "ME, another's INF");
    s.OtherInf = -1;
    s.OtherName[0] = '\0';
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "ME, the INFs unread");
    s.OtherInf = 0;
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OTHER, "usbehci", 0);
    EHCI_IS(c, 1, &s, STK_E_OTHER, 0, "ME, a usbehci bound is another's");
    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);

    /* 2000 first release to SP3: the level below 4. */
    s = esys(STK_EF_2000, 0);
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "2000 first release");
    s.Level = 3;
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "2000 SP3");
    s.DiskFile = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "2000 SP3, usbehci.sys found");
    s.DiskFile = 0;
    s.SysInf = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "2000 SP3, the INF found");
    s.SysInf = 0;
    s.CacheFile = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "2000 SP3, in the driver cache");
    s.CacheFile = 0;
    s.OtherInf = 1;
    strcpy(s.OtherName, "oem3.inf");
    EHCI_IS(c, 1, &s, STK_E_STAGED, 0, "2000 SP3, another's INF");
    s.OtherInf = 0;
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_WINDOWS, "usbehci", 0);
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "2000 SP3, usbehci bound");
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OTHER, "vendehci", 0);
    EHCI_IS(c, 1, &s, STK_E_OTHER, 0, "2000 SP3, a maker's driver bound");
    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);

    /* 2000 SP4: item 2 finds usbehci.sys. */
    s = esys(STK_EF_2000, 4);
    s.DiskFile = 1;
    s.SysInf = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "2000 SP4");
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_WINDOWS, "usbehci", 0);
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "2000 SP4, usbehci serving");
    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);

    /* XP first release: the level 0. */
    s = esys(STK_EF_XP, 0);
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "XP first release");
    s.SysInf = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "XP first release, the INF found");
    s.SysInf = 0;
    s.OtherInf = 1;
    strcpy(s.OtherName, "oem7.inf");
    EHCI_IS(c, 1, &s, STK_E_STAGED, 0, "XP first release, another's INF");

    /* XP SP1 to SP3. */
    s = esys(STK_EF_XP, 3);
    s.DiskFile = 1;
    s.SysInf = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "XP SP3");
    s = esys(STK_EF_XP, 1);
    s.SysInf = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "XP SP1, the INF alone");

    /* Only 98 SE uses the unread NUSB state to withhold this offer. */
    s = esys(STK_EF_98, 0);
    s.NusbUsb2 = NUSB_PS_UNREAD;
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "98 first edition");
    s.Family = STK_EF_98SE;
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "98 SE with unread NUSB state");

    /* Vista to 10, 64-bit Windows: no line. */
    s = esys(STK_EF_OTHER, 0);
    EHCI_IS(c, 1, &s, STK_E_NOLINE, 0, "Vista to 10");
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_WINDOWS, "usbehci", 0);
    EHCI_IS(c, 1, &s, STK_E_NOLINE, 0, "Vista to 10, usbehci serving");
}

/* The level as a cross-check, a file found below it, unreadable reads. */
static void test_ehci_level(void)
{
    STK_CTRL c[2];
    STK_EHCI_SYS s;

    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    s = esys(STK_EF_2000, 4);
    EHCI_IS(c, 1, &s, STK_E_LEVEL, 0, "2000 SP4 with no file found");
    s.Level = 5;
    EHCI_IS(c, 1, &s, STK_E_LEVEL, 0, "2000 above SP4 with none found");
    s = esys(STK_EF_XP, 1);
    EHCI_IS(c, 1, &s, STK_E_LEVEL, 0, "XP SP1 with no file found");
    s = esys(STK_EF_XP, 2);
    EHCI_IS(c, 1, &s, STK_E_LEVEL, 0, "XP SP2 with no file found");
    s.CacheFile = 0;
    EHCI_IS(c, 1, &s, STK_E_LEVEL, 0, "XP SP2, the cache read, nothing");
    /* Below the level, a file found: an update or an integrated medium. */
    s = esys(STK_EF_2000, 2);
    s.DiskFile = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "2000 SP2 with usbehci.sys");
    s = esys(STK_EF_XP, 0);
    s.CacheFile = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "XP first release, in the cache");
    /* Unreadable reads. */
    s = esys(STK_EF_2000, 3);
    s.LevelRead = 0;
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "2000, the level unread");
    s = esys(STK_EF_2000, 3);
    s.DiskFile = -1;
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "2000, usbehci.sys unread");
    s = esys(STK_EF_XP, 0);
    s.SysInf = -1;
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "XP, the system INFs unread");
    s = esys(STK_EF_XP, 0);
    s.OtherInf = -1;
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0, "XP, another's INFs unread");
    s = esys(STK_EF_XP, 0);
    s.CacheFile = -1;
    EHCI_IS(c, 1, &s, STK_E_UNREAD, 0,
            "XP, a cabinet of the cache unread (question 220)");
    s.CacheFile = STK_R_SKIPPED;
    EHCI_IS(c, 1, &s, STK_E_FREE, 1, "XP, the cache not read: not needed");
    s.CacheFile = -1;
    s.DiskFile = -1;
    s.SysInf = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "XP, found beats unread");
    s = esys(STK_EF_XP, 0);
    c[1] = ctrl(STK_T_EHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    EHCI_IS(c, 2, &s, STK_E_UNREAD, 0, "XP, one controller unread");
    s.SysInf = 1;
    EHCI_IS(c, 2, &s, STK_E_WINDOWS, 0, "XP, one unread, the INF found");
}

/* This project's EHCI service, the companions and the other types, the
 * controllers disabled, none present. */
static void test_ehci_ours(void)
{
    STK_CTRL c[4];
    STK_EHCI_SYS s;
    STK_FACTS f;
    STK_ENV e;
    STK_CTRL k;
    STK_BOX b;

    e = env_nt(1, 0);
    f = facts(STK_T_EHCI, 1, STK_DN_STARTED, 0, 1, "rdcuehci", 1);
    inst_stk_classify(&f, &e, &k);
    CHECK_EQ(k.Owner, STK_O_OURS, "2000: rdcuehci is this project's");
    CHECK_EQ(k.State, STK_S_SERVED, "2000: served");
    inst_stk_box(&k, 1, STK_T_EHCI, &b);
    CHECK_EQ(b.State, STK_B_OURS, "the box: ours");
    CHECK(b.Ticked, "the box: ticked (an update)");
    e = env_98(NUSB_FO_SE, NUSB_FO_SE, NUSB_FO_ABSENT, 1);
    f = facts(STK_T_EHCI, 1, STK_DN_STARTED, 0, 1, "rdcuehci", 1);
    inst_stk_classify(&f, &e, &k);
    CHECK_EQ(k.Owner, STK_O_OURS, "98 SE: rdcuehci is this project's");
    e = env_me();
    inst_stk_classify(&f, &e, &k);
    CHECK_EQ(k.Owner, STK_O_OURS, "ME: rdcuehci is this project's");
    e = env_nt(0, 0);
    f = facts(STK_T_XHCI, 1, STK_DN_STARTED, 0, 1, "rdcuehci", 1);
    inst_stk_classify(&f, &e, &k);
    CHECK_EQ(k.Owner, STK_O_OTHER, "rdcuehci on xHCI is not ours");
    f = facts(STK_T_EHCI, 1, STK_DN_STARTED, 0, 1, "rdcuxhci", 1);
    inst_stk_classify(&f, &e, &k);
    CHECK_EQ(k.Owner, STK_O_OTHER, "rdcuxhci on EHCI is not ours");
    CHECK(!inst_stk_disabled_left(STK_T_EHCI, 22, "rdcuehci"),
          "ours disabled is updated");
    CHECK(inst_stk_disabled_left(STK_T_EHCI, 22, "usbehci"),
          "usbehci disabled is left");

    /* Ours bound, a service pack brought usbehci.sys since (record 0015,
     * section 6.4): not offered, Windows' own. */
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OURS, "rdcuehci", 0);
    s = esys(STK_EF_XP, 0);
    EHCI_IS(c, 1, &s, STK_E_OURS, 1, "XP, ours: an update");
    s = esys(STK_EF_XP, 1);
    s.DiskFile = 1;
    s.SysInf = 1;
    EHCI_IS(c, 1, &s, STK_E_WINDOWS, 0, "XP SP1 after ours");
    c[0] = ctrl(STK_T_EHCI, STK_S_FAILED, STK_O_OURS, "rdcuehci", 10);
    s = esys(STK_EF_2000, 3);
    EHCI_IS(c, 1, &s, STK_E_OURS, 1, "ours not working: put right");

    /* The companions and the xHCI controllers are not EHCI's. */
    c[0] = ctrl(STK_T_UHCI, STK_S_SERVED, STK_O_WINDOWS, "uhcd", 0);
    c[1] = ctrl(STK_T_OHCI, STK_S_SERVED, STK_O_WINDOWS, "openhci", 0);
    c[2] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    c[3] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    s = esys(STK_EF_2000, 0);
    EHCI_IS(c, 4, &s, STK_E_FREE, 1, "2000, companions on uhcd");
    EHCI_IS(c, 3, &s, STK_E_NONE, 0, "no EHCI controller");
    c[3] = ctrl(STK_T_EHCI, STK_S_ABSENT, STK_O_NONE, "usbehci", 0);
    EHCI_IS(c, 4, &s, STK_E_NONE, 0, "an EHCI entry not present");

    /* Two controllers, one served by another and one free: not offered
     * (item 1: some controller bound to another driver). */
    c[0] = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    c[1] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OTHER, "vendehci", 0);
    EHCI_IS(c, 2, &s, STK_E_OTHER, 0, "one free, one another's");
    c[1] = ctrl(STK_T_EHCI, STK_S_FAILED, STK_O_OTHER, "vendehci", 10);
    EHCI_IS(c, 2, &s, STK_E_OTHER, 0, "one free, one another's failing");
    c[1] = ctrl(STK_T_EHCI, STK_S_DISABLED, STK_O_WINDOWS, "usbehci", 22);
    EHCI_IS(c, 2, &s, STK_E_WINDOWS, 0, "one free, one disabled on usbehci");
    {
        STK_EHCI r;

        inst_stk_ehci(c, 2, &s, &r);
        CHECK_EQ(r.How, STK_S_DISABLED, "disabled with a driver");
    }
    /* Disabled with no driver: left alone, no driver of the system's. */
    c[1] = ctrl(STK_T_EHCI, STK_S_DISABLED, STK_O_NONE, "", 22);
    EHCI_IS(c, 2, &s, STK_E_FREE, 1, "one free, one disabled, no driver");
    EHCI_IS(c + 1, 1, &s, STK_E_DISABLED, 0, "disabled alone, no driver");
}

static void test_ehci_switch(void)
{
    static const int closed[] = {
        STK_E_NONE, STK_E_NOLINE, STK_E_LATER, STK_E_WINDOWS, STK_E_NUSB,
        STK_E_OTHER, STK_E_STAGED, STK_E_UNREAD, STK_E_LEVEL, STK_E_DISABLED
    };
    STK_EHCI r;
    const char *w;
    int i;

    memset(&r, 0, sizeof(r));
    r.Count = 1;
    for (i = 0; i < (int)(sizeof(closed) / sizeof(closed[0])); i++) {
        r.State = closed[i];
        strcpy(r.Driver, closed[i] == STK_E_STAGED ? "oem3.inf" : "");
        w = inst_stk_ehci_switch(1, 0, 1, &r);
        CHECK(w != NULL && strncmp(w, "/ehci: ", 7) == 0,
              "/ehci refused where not offered");
        CHECK(w != NULL && strstr(w, "nothing is changed.") != NULL,
              "before any change");
        CHECK(inst_stk_ehci_switch(0, 1, 1, &r) == NULL,
              "/noehci accepted where not offered");
        CHECK(inst_stk_ehci_switch(0, 0, 1, &r) == NULL, "no switch");
    }
    r.State = STK_E_WINDOWS;
    CHECK(strstr(inst_stk_ehci_switch(1, 0, 1, &r), "Windows' own") != NULL,
          "Windows' own named");
    r.State = STK_E_OTHER;
    strcpy(r.Driver, "vendehci");
    CHECK(strstr(inst_stk_ehci_switch(1, 0, 1, &r), "vendehci") != NULL,
          "another's named");
    r.State = STK_E_STAGED;
    strcpy(r.Driver, "oem3.inf");
    CHECK(strstr(inst_stk_ehci_switch(1, 0, 1, &r), "oem3.inf") != NULL,
          "the INF named");
    r.State = STK_E_LEVEL;
    CHECK(strstr(inst_stk_ehci_switch(1, 0, 1, &r), "could not be read") !=
          NULL, "the level case: could not be read");
    CHECK(strstr(inst_stk_ehci_switch(1, 1, 1, &r), "contradict") != NULL,
          "both");
    /* Offered: the package and question 36 decide. */
    r.State = STK_E_FREE;
    r.Offered = 1;
    r.Driver[0] = '\0';
    CHECK(inst_stk_ehci_switch(1, 0, 1, &r) == NULL, "offered, acting");
    CHECK(strstr(inst_stk_ehci_switch(1, 0, 0, &r),
                 "no EHCI driver for this Windows") != NULL,
          "offered, the package has none");
    CHECK(strstr(inst_stk_ehci_switch(1, 0, STK_ACTS_PACKAGE, &r),
                 "does not install the RDC EHCI driver") != NULL,
          "offered, the package's driver (question 1713)");
    CHECK(strstr(inst_stk_ehci_switch(1, 0, -1, &r), "only reports") != NULL,
          "offered, reports only (question 36)");
    CHECK(inst_stk_ehci_switch(0, 1, 1, &r) == NULL, "/noehci, offered");
    r.State = STK_E_OURS;
    CHECK(inst_stk_ehci_switch(1, 0, 1, &r) == NULL, "ours, acting");
}

/* Design record 0002, section 8.12: the line under the EHCI line, and the
 * restoration record of a controller USBXHCI runs (questions 1713 and
 * 1714). */
static void test_report(void)
{
    STK_EHCI r;
    char t[120];

    /* The EHCI line over this project's driver promises no update (Setup
     * does not install the EHCI driver while the box reports). */
    memset(&r, 0, sizeof(r));
    r.State = STK_E_OURS;
    r.Offered = 1;
    r.Count = 1;
    r.Ours = 1;
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strcmp(t, "USB 2.0 controller (EHCI): the RDC driver runs it") == 0,
          "this project's EHCI driver: no update said");

    memset(&r, 0, sizeof(r));
    r.State = STK_E_FREE;
    r.Offered = 1;
    inst_stk_ehci_report(&r, STK_ACTS_PACKAGE, t, sizeof(t));
    CHECK(strcmp(t, "Setup only reports it; the RDC EHCI driver is installed "
                 "with Device Manager.") == 0, "the package's driver");
    CHECK(strlen(t) <= 76, "within 76 columns");
    inst_stk_ehci_report(&r, STK_ACTS_COMPANIONS, t, sizeof(t));
    CHECK(strcmp(t, "Setup only reports it: Windows' own driver runs its "
                 "companion controllers.") == 0, "the companions");
    CHECK(strlen(t) <= 76, "within 76 columns, the companions");
    inst_stk_ehci_report(&r, 1, t, sizeof(t));
    CHECK(t[0] == '\0', "a box that acts: no line");
    inst_stk_ehci_report(&r, 0, t, sizeof(t));
    CHECK(t[0] == '\0', "no driver: no line");
    r.State = STK_E_WINDOWS;
    r.Offered = 0;
    inst_stk_ehci_report(&r, STK_ACTS_PACKAGE, t, sizeof(t));
    CHECK(t[0] == '\0', "not offered: the label says why");
    t[0] = 'x';
    inst_stk_ehci_report(&r, STK_ACTS_PACKAGE, t, 0);
    CHECK(t[0] == 'x', "no room: nothing written");

    CHECK_EQ(inst_stk_rec_inbox(1, "USBXHCI", 0, 0), 1,
             "USBXHCI installed over: recorded");
    CHECK_EQ(inst_stk_rec_inbox(1, "usbxhci", 0, 0), 1, "any case");
    CHECK_EQ(inst_stk_rec_inbox(0, "USBXHCI", 0, 0), 0,
             "not 8 to 10: the takeover's own record");
    CHECK_EQ(inst_stk_rec_inbox(1, "USBXHCI", 1, 0), 0,
             "left for the Windows disk");
    CHECK_EQ(inst_stk_rec_inbox(1, "USBXHCI", 0, 1), 0, "disabled and left");
    CHECK_EQ(inst_stk_rec_inbox(1, "", 0, 0), 0, "no driver: removed");
    CHECK_EQ(inst_stk_rec_inbox(1, NULL, 0, 0), 0, "no service read");
    CHECK_EQ(inst_stk_rec_inbox(1, "rdcuxhci", 0, 0), 0, "this project's");
    CHECK_EQ(inst_stk_rec_inbox(1, "amdxhc", 0, 0), 0,
             "another manufacturer's: the takeover's");
}

/* Design record 0002, section 8.13: the EHCI box's switch, the
 * controllers it takes and whether its part is in the run (questions 1717
 * to 1720). */
static void test_ehci_part(void)
{
    STK_CTRL c;

    CHECK_EQ(inst_stk_ehci_carry(0, 0), STK_CARRY_NONE, "not carried");
    CHECK_EQ(inst_stk_ehci_carry(0, 1), STK_CARRY_NONE,
             "not carried, the switch on");
    CHECK_EQ(inst_stk_ehci_carry(1, 0), STK_CARRY_PACKAGE,
             "carried, the switch off: a report");
    CHECK_EQ(inst_stk_ehci_carry(1, 1), STK_CARRY_SETUP,
             "carried, the switch on: Setup installs it");
    CHECK_EQ(inst_stk_ehci_carry(1, 2), STK_CARRY_SETUP,
             "carried, the release switch: Setup installs it");
    CHECK_EQ(RDCU_EHCI_OFFER, 2, "the release offers EHCI beside the companions");

    c = ctrl(STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    CHECK_EQ(inst_stk_ehci_takes(&c), 1, "no driver: taken");
    c = ctrl(STK_T_EHCI, STK_S_DISABLED, STK_O_NONE, "", 22);
    CHECK_EQ(inst_stk_ehci_takes(&c), 0, "disabled with no driver: left");
    c = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OURS, "rdcuehci", 0);
    CHECK_EQ(inst_stk_ehci_takes(&c), 1, "this project's: updated");
    c = ctrl(STK_T_EHCI, STK_S_DISABLED, STK_O_OURS, "rdcuehci", 22);
    CHECK_EQ(inst_stk_ehci_takes(&c), 1, "this project's, disabled: updated");
    c = ctrl(STK_T_EHCI, STK_S_FAILED, STK_O_OURS, "rdcuehci", 10);
    CHECK_EQ(inst_stk_ehci_takes(&c), 1, "this project's, not working");
    c = ctrl(STK_T_EHCI, STK_S_UNREAD, STK_O_OURS, "rdcuehci", 0);
    CHECK_EQ(inst_stk_ehci_takes(&c), 0, "not read: never");
    c = ctrl(STK_T_EHCI, STK_S_ABSENT, STK_O_OURS, "rdcuehci", 0);
    CHECK_EQ(inst_stk_ehci_takes(&c), 0, "not present: never");
    c = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_WINDOWS, "usbehci", 0);
    CHECK_EQ(inst_stk_ehci_takes(&c), 0, "Windows' own: never");
    c = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_NUSB, "usbehci", 0);
    CHECK_EQ(inst_stk_ehci_takes(&c), 0, "NUSB's: never");
    c = ctrl(STK_T_EHCI, STK_S_FAILED, STK_O_OTHER, "x", 10);
    CHECK_EQ(inst_stk_ehci_takes(&c), 0, "another's, not working: never");
    c = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    CHECK_EQ(inst_stk_ehci_takes(&c), 0, "an xHCI controller: never");
    CHECK_EQ(inst_stk_ehci_takes(NULL), 0, "none");

    CHECK_EQ(inst_stk_ehci_in(1, 1, 0, 0, -1), 1, "offered: ticked");
    CHECK_EQ(inst_stk_ehci_in(1, 1, 0, 1, -1), 0, "/noehci");
    CHECK_EQ(inst_stk_ehci_in(1, 1, 1, 0, -1), 1, "/ehci");
    CHECK_EQ(inst_stk_ehci_in(1, 1, 0, 0, 0), 0, "the window's untick");
    CHECK_EQ(inst_stk_ehci_in(1, 1, 0, 0, 1), 1, "the window's tick");
    CHECK_EQ(inst_stk_ehci_in(1, 1, 1, 0, 0), 0,
             "/ehci, then the window's untick: the window decides");
    CHECK_EQ(inst_stk_ehci_in(1, 1, 0, 1, 1), 1,
             "/noehci, then the window's tick: the window decides");
    CHECK_EQ(inst_stk_ehci_in(1, 1, 0, 1, -1), 0,
             "/noehci on the console: the window starts unticked");
    CHECK_EQ(inst_stk_ehci_in(1, 0, 1, 0, 1), 0, "not offered");
    CHECK_EQ(inst_stk_ehci_in(STK_ACTS_PACKAGE, 1, 1, 0, 1), 0,
             "a report: never");
    CHECK_EQ(inst_stk_ehci_in(STK_ACTS_COMPANIONS, 1, 1, 0, 1), 0,
             "beside Windows' companions: never");
    CHECK_EQ(inst_stk_ehci_in(0, 1, 1, 0, 1), 0, "no driver: never");

    /* Read again before the install. */
    CHECK_EQ(inst_stk_ehci_still(1, 0, "", 28UL), 1, "still no driver");
    CHECK_EQ(inst_stk_ehci_still(1, 0, NULL, 1UL), 1, "still none, problem 1");
    CHECK_EQ(inst_stk_ehci_still(1, 0, "", 22UL), 0,
             "disabled since: left");
    CHECK_EQ(inst_stk_ehci_still(1, 1, "usbehci", 0UL), 0,
             "Windows' own bound since: left");
    CHECK_EQ(inst_stk_ehci_still(1, 1, "", 28UL), 0,
             "a driver key since, no service: left");
    CHECK_EQ(inst_stk_ehci_still(1, 0, "other", 0UL), 0,
             "a service named with no driver key: left");
    CHECK_EQ(inst_stk_ehci_still(1, 1, "rdcuehci", 22UL), 1,
             "this project's, disabled: updated");
    CHECK_EQ(inst_stk_ehci_still(0, 0, "", 28UL), 0, "gone: left");
}

static void test_ehci_texts(void)
{
    STK_EHCI r;
    STK_EHCI_SYS s;
    char t[400];
    int st;
    int n;

    s = esys(STK_EF_XP, 0);
    for (st = STK_E_NONE; st <= STK_E_DISABLED; st++) {
        for (n = 1; n <= 2; n++) {
            memset(&r, 0, sizeof(r));
            r.State = st;
            r.Count = n;
            r.Ours = 1;
            r.Free = n - 1;
            r.How = st == STK_E_OTHER ? STK_S_FAILED : 0;
            r.Problem = 10;
            strcpy(r.Driver, st == STK_E_STAGED ? "oem123.inf" :
                             "averylongdrivername");
            inst_stk_ehci_label(&r, t, sizeof(t));
            CHECK(strlen(t) <= 70, "label within 70");
            CHECK((st == STK_E_NONE || st == STK_E_NOLINE) == (t[0] == '\0'),
                  "no label where no line");
            inst_stk_ehci_log(&r, &s, t, sizeof(t));
            CHECK(strncmp(t, "stack: EHCI rule: ", 18) == 0, "log line");
        }
    }
    memset(&r, 0, sizeof(r));
    r.State = STK_E_FREE;
    r.Count = 1;
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strcmp(t, "USB 2.0 controller (EHCI): this Windows has no EHCI "
                    "driver") == 0, "free label");
    r.State = STK_E_WINDOWS;
    r.Count = 2;
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strcmp(t, "USB 2.0 controllers (EHCI): Windows' own driver is "
                    "installed") == 0, "Windows' own label");
    r.State = STK_E_NUSB;
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strstr(t, "NUSB's USB 2.0 driver") != NULL, "NUSB label");
    r.State = STK_E_UNREAD;
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strstr(t, "could not be read") != NULL, "unread label");
    r.State = STK_E_OTHER;
    r.How = STK_S_SERVED;
    strcpy(r.Driver, "vendehci");
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strstr(t, "vendehci runs them") != NULL, "another's label");
    r.Offered = 1;
    r.State = STK_E_FREE;
    inst_stk_ehci_log(&r, &s, t, sizeof(t));
    CHECK(strstr(t, "box offered, ticked") != NULL, "log: offered");
}

/* Section 2.2, item 2's INF reading, on the INF lines facts F12 gives. */
static void test_ehci_inf(void)
{
    /* 2000 SP4's usb.inf (the lines F12 reads). */
    static const char usb2000[] =
        "[Version]\r\nSignature=\"$Windows NT$\"\r\n"
        "[Manufacturer]\r\n%Generic.Mfg%=Generic.Section\r\n"
        "[Generic.Section]\r\n"
        "%PCI\\CC_0C0300.DeviceDesc%=UHCI,PCI\\CC_0C0300\r\n"
        "%PCI\\CC_0C0320.DeviceDesc%=EHCI,PCI\\CC_0C0320\r\n"
        "[UHCI.NT]\r\n[UHCI.NT.Services]\r\nAddService = uhcd, 2, U\r\n"
        "[EHCI.NT]\r\nCopyFiles=EHCI.CopyFiles\r\n"
        "[EHCI.NT.Services]\r\n"
        "AddService = usbehci, 0x00000002, EHCI.AddService\r\n"
        "[Strings]\r\nGeneric.Mfg=\"(Standard USB Host Controller)\"\r\n";
    /* XP's first release, usbport.inf: the EHCI install sections with no
     * models line naming them. */
    static const char usbportRtm[] =
        "[Manufacturer]\r\n%Generic.Mfg%=Generic.Section\r\n"
        "[Generic.Section]\r\n"
        "%PCI\\CC_0C0300.DeviceDesc%=UHCI.Dev,PCI\\CC_0C0300\r\n"
        "%PCI\\CC_0C0310.DeviceDesc%=OHCI.Dev,PCI\\CC_0C0310\r\n"
        "[EHCI.Dev]\r\n[EHCI.Dev.NT]\r\n[EHCI.Dev.NT.Services]\r\n"
        "AddService = usbehci, 0x00000002, EHCI.AddService\r\n";
    /* XP SP3, usbport.inf. */
    static const char usbportSp3[] =
        "[Manufacturer]\r\n%Generic.Mfg%=Generic.Section\r\n"
        "%Intel.Mfg%=Intel.Section\r\n"
        "[Generic.Section]\r\n"
        "%PCI\\CC_0C0320.DeviceDesc%=EHCI.Dev,PCI\\CC_0C0320\r\n"
        "[Intel.Section]\r\n"
        "%PCI\\VEN_8086&DEV_24CD.DeviceDesc%=EHCI.Dev,"
        "PCI\\VEN_8086&DEV_24CD&CC_0C0320\r\n"
        "[EHCI.Dev.NT]\r\n[EHCI.Dev.NT.Services]\r\n"
        "AddService = usbehci, 0x00000002, EHCI.AddService\r\n";
    /* A maker's driver for one controller, by its id, decorated. */
    static const char maker[] =
        "[Manufacturer]\r\n%M%=Mk,NTx86.5.1\r\n"
        "[Mk]\r\n\"Maker EHCI\"=Mk.Inst,PCI\\VEN_1033&DEV_00E0\r\n"
        "[Mk.NTx86.5.1]\r\n\"Maker EHCI\"=Mk.Inst,PCI\\VEN_1033&DEV_00E0\r\n"
        "[Mk.Inst.NTx86]\r\n[Mk.Inst.NTx86.Services]\r\n"
        "AddService = necehci, 2, S\r\n"
        "[Mk.Inst]\r\n[Mk.Inst.Services]\r\nAddService = old, 2, S\r\n";
    /* A chipset INF that names the controller and installs nothing. */
    static const char nameOnly[] =
        "[Manufacturer]\r\n%I%=Ich\r\n"
        "[Ich]\r\n%E%=Ehci.Name,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Ehci.Name.NT]\r\n[Ehci.Name.NT.Services]\r\nAddService=,2\r\n";
    /* rdcuehci.inf's lines as src/wdm/ehci holds them. */
    static const char rdcuehci[] =
        "[Version]\r\nLayoutFile=layout.inf\r\n"
        "[Manufacturer]\r\n%Mfg%=EhciModels,NTx86.5.1,NTx86.6.0\r\n"
        "[EhciModels]\r\n%EhciDesc%=Ehci.Dev,PCI\\CC_0C0320\r\n"
        "[EhciModels.NTx86.5.1]\r\n%EhciDesc%=Ehci.Dev,PCI\\CC_0C0320\r\n"
        "[EhciModels.NTx86.6.0]\r\n"
        "[SourceDisksFiles]\r\nrdcuehci.sys=1\r\n"
        "[DestinationDirs]\r\nEhci.CopyOS=10,System32\\Drivers\r\n"
        "[Ehci.Dev]\r\nCopyFiles=Ehci.CopyFiles,Ehci.CopyOS\r\n"
        "[Ehci.Dev.NTx86]\r\nCopyFiles=Ehci.CopyFiles,Ehci.CopyOS\r\n"
        "[Ehci.Dev.NTx86.Services]\r\n"
        "AddService=rdcuehci,0x00000002,Ehci.AddService\r\n"
        "[Ehci.CopyOS]\r\nusbd.sys,,,16\r\n";
    /* NUSB's USB2.INF on 98 SE, its lines as such an INF has them. */
    static const char usb2inf[] =
        "[Manufacturer]\r\n%M%=Usb2\r\n"
        "[Usb2]\r\n%E%=EHCI.Dev,PCI\\CC_0C0320\r\n"
        "[EHCI.Dev]\r\nAddReg=E.AddReg\r\n";
    static const char none[] =
        "[Manufacturer]\r\n%M%=Mk\r\n[Mk]\r\n%U%=U,PCI\\CC_0C0300\r\n";
    static const char *const ids[2] = {
        "PCI\\VEN_8086&DEV_24CD", "PCI\\VEN_1033&DEV_00E0"
    };
    INST_ENV nt5;
    INST_ENV xp;
    INST_ENV se;
    char svc[24];
    int ours;

    memset(&nt5, 0, sizeof(nt5));
    nt5.Nt = 1;
    nt5.Major = 5;
    nt5.Minor = 0;
    nt5.Arch = INST_ARCH_X86;
    xp = nt5;
    xp.Minor = 1;
    memset(&se, 0, sizeof(se));
    se.Major = 4;
    se.Minor = 10;

    CHECK_EQ(inst_stk_ehci_inf(usb2000, &nt5, ids, 0, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER, "2000 SP4 usb.inf");
    CHECK(strcmp(svc, "usbehci") == 0, "its service usbehci");
    CHECK(!ours, "not ours");
    CHECK_EQ(inst_stk_ehci_inf(usbportRtm, &xp, ids, 2, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_NONE,
             "XP first release usbport.inf: no models line");
    CHECK_EQ(inst_stk_ehci_inf(usbportSp3, &xp, ids, 0, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER, "XP SP3 usbport.inf");
    CHECK(strcmp(svc, "usbehci") == 0, "XP SP3: usbehci");
    CHECK_EQ(inst_stk_ehci_inf(maker, &xp, ids, 2, NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_DRIVER, "a maker's driver by the id, XP");
    CHECK(strcmp(svc, "necehci") == 0, "XP takes NTx86's services");
    CHECK_EQ(inst_stk_ehci_inf(maker, &xp, ids, 1, NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_NONE, "the maker's id not the machine's");
    CHECK_EQ(inst_stk_ehci_inf(maker, &nt5, ids, 2, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER,
             "the maker's driver, 2000 reads the undecorated models");
    CHECK_EQ(inst_stk_ehci_inf(nameOnly, &xp, ids, 2, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_NAMES,
             "a name-only INF (question 221)");
    CHECK(svc[0] == '\0', "no service");
    CHECK_EQ(inst_stk_ehci_inf(nameOnly, &se, ids, 2, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER,
             "98 SE and ME: any INF naming it");
    CHECK_EQ(inst_stk_ehci_inf(rdcuehci, &nt5, ids, 0, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER, "rdcuehci.inf, 2000");
    CHECK(ours && strcmp(svc, "rdcuehci") == 0, "its service on 2000");
    CHECK_EQ(inst_stk_ehci_inf(rdcuehci, &xp, ids, 0, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER, "rdcuehci.inf, XP");
    CHECK(ours, "rdcuehci.inf is ours");
    CHECK(strcmp(svc, "rdcuehci") == 0, "its service rdcuehci");
    CHECK_EQ(inst_stk_ehci_inf(rdcuehci, &se, ids, 0, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER, "rdcuehci.inf, 98 SE");
    CHECK(ours, "rdcuehci.inf is ours on 98 SE");
    CHECK_EQ(inst_stk_ehci_inf(usb2inf, &se, ids, 0, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER, "USB2.INF, 98 SE");
    CHECK_EQ(inst_stk_ehci_inf(none, &xp, ids, 2, NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_NONE, "an INF of UHCI alone");
    {
        INST_ENV vista = xp;

        vista.Major = 6;
        vista.Minor = 0;
        CHECK_EQ(inst_stk_ehci_inf(rdcuehci, &vista, ids, 0, NULL, NULL, svc,
                                   sizeof(svc), &ours), STK_INF_NONE,
                 "rdcuehci.inf: the empty NTx86.6.0 section on Vista");
    }

    CHECK(inst_stk_ehci_id("PCI\\VEN_8086&DEV_24CD&SUBSYS_00000000&REV_02"),
          "a device id");
    CHECK(inst_stk_ehci_id("pci\\ven_8086&dev_24cd"), "any case");
    CHECK(inst_stk_ehci_id("PCI\\VEN_8086&CC_0C0320"), "a vendor's EHCI");
    CHECK(!inst_stk_ehci_id("PCI\\VEN_8086&CC_0C03"), "a vendor's USB");
    CHECK(!inst_stk_ehci_id("PCI\\CC_0C0320"), "the class, read apart");
    CHECK(!inst_stk_ehci_id("PCI\\CC_0C03"), "the sub-class");
    CHECK(!inst_stk_ehci_id("USB\\ROOT_HUB20"), "not PCI");
}

/* The handback's system INF (question 171): only an INF whose models name
 * PCI\CC_0C0320 - the class id, matching every EHCI controller - may be
 * reused for each controller; an OEM INF naming one controller's id alone
 * serves that controller and no other, so it is never the handback's. */
static void test_ehci_generic(void)
{
    static const char generic[] =
        "[Manufacturer]\r\n%G%=G\r\n"
        "[G]\r\n%PCI\\CC_0C0320.DeviceDesc%=Ehci,PCI\\CC_0C0320\r\n"
        "[Ehci.NT]\r\n[Ehci.NT.Services]\r\n"
        "AddService = usbehci, 0x00000002, S\r\n";
    static const char oemA[] =
        "[Manufacturer]\r\n%M%=Mk,NTx86.5.1\r\n"
        "[Mk.NTx86.5.1]\r\n\"OEM\"=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NTx86]\r\n[Mk.Inst.NTx86.Services]\r\n"
        "AddService = usbehci, 0x00000002, S\r\n";
    static const char *const a[1] = { "PCI\\VEN_8086&DEV_24CD" };
    static const char *const b[1] = { "PCI\\VEN_1033&DEV_00E0" };
    INST_ENV xp;
    char svc[24];
    int ours;

    memset(&xp, 0, sizeof(xp));
    xp.Nt = 1;
    xp.Major = 5;
    xp.Minor = 1;
    xp.Arch = INST_ARCH_X86;

    CHECK_EQ(inst_stk_ehci_inf_generic(generic, &xp, NULL, NULL), 1,
             "the generic system INF names PCI\\CC_0C0320");
    CHECK_EQ(inst_stk_ehci_inf_generic(oemA, &xp, NULL, NULL), 0,
             "an OEM INF of one controller: no class id");
    /* Two controllers, two INFs: the OEM INF names controller A alone, so
     * only the generic INF is safe to reuse for every controller. */
    CHECK_EQ(inst_stk_ehci_inf(oemA, &xp, a, 1, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_DRIVER, "the OEM INF names A");
    CHECK_EQ(inst_stk_ehci_inf(oemA, &xp, b, 1, NULL, NULL, svc, sizeof(svc),
                               &ours), STK_INF_NONE, "the OEM INF names no B");
    CHECK_EQ(inst_stk_ehci_inf(generic, &xp, a, 1, NULL, NULL, svc,
                               sizeof(svc), &ours), STK_INF_DRIVER,
             "the generic INF names A");
    CHECK_EQ(inst_stk_ehci_inf(generic, &xp, b, 1, NULL, NULL, svc,
                               sizeof(svc), &ours), STK_INF_DRIVER,
             "the generic INF names B");
    /* A mixed INF: its specific model uses usbehci (so the controller's own
     * read names usbehci) but its generic PCI\CC_0C0320 model uses another
     * service (so it is never the handback's). */
    {
        static const char mixed[] =
            "[Manufacturer]\r\n%G%=G\r\n"
            "[G]\r\n"
            "\"OEM\"=Mk,PCI\\VEN_8086&DEV_24CD\r\n"
            "%PCI\\CC_0C0320.DeviceDesc%=Gen,PCI\\CC_0C0320\r\n"
            "[Mk.NTx86]\r\n[Mk.NTx86.Services]\r\n"
            "AddService = usbehci, 0x00000002, S\r\n"
            "[Gen.NTx86]\r\n[Gen.NTx86.Services]\r\n"
            "AddService = otherdrv, 0x00000002, S\r\n";

        CHECK_EQ(inst_stk_ehci_inf(mixed, &xp, a, 1, NULL, NULL, svc,
                                   sizeof(svc), &ours), STK_INF_DRIVER,
                 "the mixed INF names A on usbehci");
        CHECK(strcmp(svc, "usbehci") == 0,
              "its specific model's service usbehci");
        CHECK_EQ(inst_stk_ehci_inf_generic(mixed, &xp, NULL, NULL), 0,
                 "its generic model is on another service: never the "
                 "handback's");
        /* Each install section's own service, as the handback reads a
         * compatible-driver entry's: the specific model's is usbehci, the
         * generic model's is not. */
        CHECK_EQ(inst_stk_ehci_service(mixed, "Mk", NULL, NULL, svc,
                                       sizeof(svc)), 0,
                 "the specific model's section adds a service");
        CHECK(strcmp(svc, "usbehci") == 0, "its service usbehci");
        CHECK_EQ(inst_stk_ehci_service(mixed, "Gen", NULL, NULL, svc,
                                       sizeof(svc)), 0,
                 "the generic model's section adds a service");
        CHECK(strcmp(svc, "otherdrv") == 0, "its service is not usbehci");
    }
}

/* The handback's choice of the compatible-driver entry (question 171): the
 * entry whose service is usbehci, not the list's first, so a higher-ranked
 * controller-specific model on another service is never taken. */
static void test_ehci_choose(void)
{
    static const char *const one[2] = { "otherdrv", "usbehci" };
    static const char *const none[2] = { "otherdrv", "another" };
    static const char *const first[2] = { "usbehci", "usbehci2" };
    static const char *const cap[1] = { "USBEHCI" };

    CHECK_EQ(inst_stk_ehci_choose(one, 2), 1,
             "the usbehci entry after a specific model's other service");
    CHECK_EQ(inst_stk_ehci_choose(none, 2), -1,
             "none is usbehci: no entry");
    CHECK_EQ(inst_stk_ehci_choose(first, 2), 0,
             "the first of two usbehci entries");
    CHECK_EQ(inst_stk_ehci_choose(cap, 1), 0,
             "a service's case does not matter");
    CHECK_EQ(inst_stk_ehci_choose(NULL, 0), -1, "an empty list: no entry");
}

static void test_ehci_narrow(void)
{
    char b[32];
    size_t n;

    memcpy(b, "\xFF\xFE[\0M\0]\0\xE9\0\x41\x30", 12);
    n = inst_stk_inf_narrow(b, 12, sizeof(b));
    CHECK_EQ((int)n, 5, "UTF-16LE narrowed");
    CHECK(strcmp(b, "[M]??") == 0, "above 7Fh read '?'");
    memcpy(b, "[Version]", 9);
    n = inst_stk_inf_narrow(b, 9, sizeof(b));
    CHECK_EQ((int)n, 9, "ANSI as it is");
    CHECK(strcmp(b, "[Version]") == 0, "ended");
    memcpy(b, "\xFF\xFE[\0M", 5);
    n = inst_stk_inf_narrow(b, 5, sizeof(b));
    CHECK(strcmp(b, "[") == 0, "an odd last byte dropped");
}

/* The INF reading as Windows reads an INF: continued lines, a section
 * given twice, %tokens% from [Strings], Needs= and Include= in the
 * .Services section (the P2 points of change set 22's fix round). */

/* What the loader of the tests holds: usbport.inf's EHCI services, an INF
 * that could not be read, and none other. */
static const char inclUsbport[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\n"
    "[EHCI.Dev.NT.Services]\r\n"
    "AddService = usbehci, 0x00000002, EHCI.AddService\r\n"
    "[Chain.Services]\r\nNeeds=EHCI.Dev.NT.Services\r\n";
static int loads;

static int test_load(void *ctx, const char *name, const char **text)
{
    (void)ctx;
    loads++;
    *text = NULL;
    if (strcmp(name, "usbport.inf") == 0) {
        *text = inclUsbport;
        return 1;
    }
    if (strcmp(name, "broken.inf") == 0) {
        return -1;
    }
    return 0;
}

static INST_ENV env_xp(void)
{
    INST_ENV e;

    memset(&e, 0, sizeof(e));
    e.Nt = 1;
    e.Major = 5;
    e.Minor = 1;
    e.Arch = INST_ARCH_X86;
    return e;
}

/* text copied, prepared as the engine prepares it (inst_stk_inf_narrow),
 * then read. */
static int read_inf(const char *text, const INST_ENV *env, int n, char *svc,
                    size_t cap)
{
    static const char *const ids[1] = { "PCI\\VEN_8086&DEV_24CD" };
    static char buf[4096];
    size_t len = strlen(text);
    int ours;

    memcpy(buf, text, len + 1);
    inst_stk_inf_narrow(buf, len, sizeof(buf));
    return inst_stk_ehci_inf(buf, env, ids, n, test_load, NULL, svc, cap,
                             &ours);
}

static void test_ehci_inf_syntax(void)
{
    /* A models line continued onto the next. */
    static const char cont[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n\"Maker EHCI\"=Mk.Inst, \\\r\n"
        "    PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
        "AddService = makehci, 2, S\r\n";
    /* The same, with a comment after the backslash. */
    static const char contComment[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n\"Maker EHCI\"=Mk.Inst, \\ ; the id below\r\n"
        "    PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
        "AddService = makehci, 2, S\r\n";
    /* A backslash inside quotes or in a comment continues nothing. */
    static const char noCont[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n\"Maker \\\"=Mk.Inst ; \\\r\n"
        "PCI\\VEN_8086&DEV_24CD=Other\r\n"
        "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
        "AddService = makehci, 2, S\r\n";
    /* The models section given twice, the EHCI line in the second. */
    static const char twice[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%U%=U,PCI\\CC_0C0300\r\n"
        "[Mk.Inst.NT]\r\n"
        "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT.Services]\r\nAddService = makehci, 2, S\r\n";
    /* [Manufacturer] and .Services given twice. */
    static const char twice2[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Manufacturer]\r\n%N%=Nk\r\n"
        "[Nk]\r\n%E%=Nk.Inst,PCI\\CC_0C0320\r\n"
        "[Nk.Inst.NT]\r\n[Nk.Inst.NT.Services]\r\n"
        "[Nk.Inst.NT.Services]\r\nAddService = nkehci, 2, S\r\n";
    /* The id, the install section, the models section and the service as
     * tokens. */
    static const char tokens[] =
        "[Manufacturer]\r\n%M%=%Models%\r\n"
        "[MkModels]\r\n%E%=%Inst%,%EhciId%\r\n"
        "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
        "AddService = %Svc%, 2, S\r\n"
        "[Strings]\r\nModels=MkModels\r\nInst=\"Mk.Inst\"\r\n"
        "[Strings]\r\nEhciId=\"PCI\\VEN_8086&DEV_24CD\"\r\nSvc=tokehci\r\n";
    /* A token [Strings] does not hold names nothing. */
    static const char tokenMissing[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%E%=Mk.Inst,%NoSuchId%\r\n"
        "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
        "AddService = makehci, 2, S\r\n; PCI\\VEN_8086&DEV_24CD\r\n";
    INST_ENV xp = env_xp();
    char svc[24];
    char b[64];

    CHECK_EQ(read_inf(cont, &xp, 1, svc, sizeof(svc)), STK_INF_DRIVER,
             "a continued models line");
    CHECK(strcmp(svc, "makehci") == 0, "continued: its service");
    CHECK_EQ(read_inf(contComment, &xp, 1, svc, sizeof(svc)),
             STK_INF_DRIVER, "continued, a comment after the backslash");
    CHECK_EQ(read_inf(noCont, &xp, 1, svc, sizeof(svc)), STK_INF_NONE,
             "a backslash in quotes or a comment continues nothing");
    CHECK_EQ(read_inf(twice, &xp, 1, svc, sizeof(svc)), STK_INF_DRIVER,
             "the models section given twice");
    CHECK(strcmp(svc, "makehci") == 0, "twice: its service");
    CHECK_EQ(read_inf(twice2, &xp, 0, svc, sizeof(svc)), STK_INF_DRIVER,
             "[Manufacturer] and .Services given twice");
    CHECK(strcmp(svc, "nkehci") == 0, "twice: the second .Services");
    CHECK_EQ(read_inf(tokens, &xp, 1, svc, sizeof(svc)), STK_INF_DRIVER,
             "the id, sections and service as tokens");
    CHECK(strcmp(svc, "tokehci") == 0, "tokens: the service expanded");
    CHECK_EQ(read_inf(tokens, &xp, 0, svc, sizeof(svc)), STK_INF_NONE,
             "tokens: an id not the machine's");
    CHECK_EQ(read_inf(tokenMissing, &xp, 1, svc, sizeof(svc)),
             STK_INF_NONE, "a token [Strings] does not hold");

    /* The id whole only once expanded: no raw text of the INF holds it. */
    {
        static const char parts[] =
            "[Manufacturer]\r\n%M%=Mk\r\n"
            "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&%Dev%\r\n"
            "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
            "AddService = %Svc%, 2, S\r\n"
            "[Strings]\r\nDev=DEV_24CD\r\nSvc=partehci\r\n";
        static char longModels[3200];
        static char longString[3200];
        int p;

        CHECK_EQ(read_inf(parts, &xp, 1, svc, sizeof(svc)), STK_INF_DRIVER,
                 "an id built from a token, whole only once expanded");
        CHECK(strcmp(svc, "partehci") == 0, "id from a token: its service");

        /* A models line longer than the line buffer, the id past the cut:
         * not read, with no guess from the part before the cut. */
        strcpy(longModels, "[Manufacturer]\r\n%M%=Mk\r\n[Mk]\r\n%E%=Mk.Inst");
        for (p = 0; p < 50; p++) {
            strcat(longModels, ",PCI\\VEN_1234&DEV_0001");
        }
        strcat(longModels, ",PCI\\VEN_8086&DEV_24CD\r\n"
               "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
               "AddService = longehci, 2, S\r\n");
        CHECK(strlen(longModels) > 1100, "the long models line is long");
        CHECK_EQ(read_inf(longModels, &xp, 1, svc, sizeof(svc)),
                 STK_INF_UNREAD, "a models line cut at the buffer: not read");

        /* A long line the rule does not use (a [Strings] text no token
         * names) does not make the INF unread. */
        strcpy(longString, "[Manufacturer]\r\n%M%=Mk\r\n"
               "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
               "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
               "AddService = shortehci, 2, S\r\n[Strings]\r\nCopyright=\"");
        for (p = 0; p < 120; p++) {
            strcat(longString, "0123456789");
        }
        strcat(longString, "\"\r\n");
        CHECK_EQ(read_inf(longString, &xp, 1, svc, sizeof(svc)),
                 STK_INF_DRIVER, "a long line nothing reads leaves it read");
        CHECK(strcmp(svc, "shortehci") == 0, "long unused line: its service");

        /* The cut is read from the raw line: blanks past the buffer's end
         * hide the id that follows them once the line is trimmed. */
        strcpy(longModels, "[Manufacturer]\r\n%M%=Mk\r\n"
               "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_1234&DEV_0001");
        for (p = 0; p < 110; p++) {
            strcat(longModels, "          ");
        }
        strcat(longModels, ",PCI\\VEN_8086&DEV_24CD\r\n"
               "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
               "AddService = blankehci, 2, S\r\n");
        CHECK_EQ(read_inf(longModels, &xp, 1, svc, sizeof(svc)),
                 STK_INF_UNREAD, "blanks across the cut: not read");

        /* A long comment is no part of the line. */
        strcpy(longModels, "[Manufacturer]\r\n%M%=Mk\r\n"
               "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD ;");
        for (p = 0; p < 120; p++) {
            strcat(longModels, "0123456789");
        }
        strcat(longModels, "\r\n[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
               "AddService = comehci, 2, S\r\n");
        CHECK_EQ(read_inf(longModels, &xp, 1, svc, sizeof(svc)),
                 STK_INF_DRIVER, "a long comment leaves the line read");
        CHECK(strcmp(svc, "comehci") == 0, "long comment: its service");
    }

    /* Tokens from [Strings.<language>], where [Strings] does not hold them. */
    {
        static const char lang[] =
            "[Manufacturer]\r\n%M%=Mk\r\n"
            "[Mk]\r\n%E%=Mk.Inst,%EhciId%\r\n"
            "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
            "AddService = %Svc%, 2, S\r\n"
            "[Strings]\r\nOther=x\r\n"
            "[Strings.0409]\r\nEhciId=\"PCI\\VEN_8086&DEV_24CD\"\r\n"
            "[Strings.0407]\r\nSvc=langehci\r\n";
        static const char langNone[] =
            "[Manufacturer]\r\n%M%=Mk\r\n"
            "[Mk]\r\n%E%=Mk.Inst,%EhciId%\r\n"
            "[Mk.Inst.NT]\r\n[Mk.Inst.NT.Services]\r\n"
            "AddService = makehci, 2, S\r\n"
            "[Stringsx]\r\nEhciId=\"PCI\\VEN_8086&DEV_24CD\"\r\n";

        CHECK_EQ(read_inf(lang, &xp, 1, svc, sizeof(svc)), STK_INF_DRIVER,
                 "tokens from [Strings.<language>]");
        CHECK(strcmp(svc, "langehci") == 0, "language tokens: the service");
        CHECK_EQ(read_inf(langNone, &xp, 1, svc, sizeof(svc)), STK_INF_NONE,
                 "a section that is not a [Strings.*] holds no token");
    }

    strcpy(b, "a = b, \\\r\nc\r\nd \\ ; x\r\ne");
    inst_stk_inf_join(b);
    CHECK(strcmp(b, "a = b,    c\r\nd        e") == 0, "join in place");
    strcpy(b, "\"x\\\"\r\ny \\");
    inst_stk_inf_join(b);
    CHECK(strcmp(b, "\"x\\\"\r\ny \\") == 0,
          "quoted, and a backslash at the text's end, left");
}

static void test_ehci_inf_needs(void)
{
    /* An OEM INF whose .Services section takes usbport.inf's. */
    static const char needs[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\nInclude=usbport.inf\r\nNeeds=EHCI.Dev.NT\r\n"
        "[Mk.Inst.NT.Services]\r\nNeeds=EHCI.Dev.NT.Services\r\n"
        "Include=usbport.inf\r\n";
    /* Needs= of a section of the INF itself. */
    static const char needsOwn[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\n"
        "[Mk.Inst.NT.Services]\r\nNeeds=Own.Services\r\n"
        "[Own.Services]\r\nAddService = ownehci, 2, S\r\n";
    /* Needs= through two sections of the included INF. */
    static const char needsChain[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\n"
        "[Mk.Inst.NT.Services]\r\nInclude=usbport.inf\r\n"
        "Needs=Chain.Services\r\n";
    /* The included INF could not be read. */
    static const char needsBroken[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\n"
        "[Mk.Inst.NT.Services]\r\nInclude=broken.inf\r\n"
        "Needs=EHCI.Dev.NT.Services\r\n";
    /* The included INF is not there; Needs= names a section nowhere. */
    static const char needsGone[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\n"
        "[Mk.Inst.NT.Services]\r\nInclude=gone.inf\r\n"
        "Needs=EHCI.Dev.NT.Services\r\n";
    static const char amd64[] =
        "[Manufacturer]\r\nM=M,NTamd64\r\n"
        "[M.NTamd64]\r\nD=Model,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Model.NTamd64]\r\n[Model.NTamd64.Services]\r\n"
        "AddService=class64,2,Driver\r\n"
        "[Model.NTx86]\r\n[Model.NTx86.Services]\r\n"
        "AddService=class32,2,Driver\r\n";
    /* A section that needs itself. */
    static const char needsLoop[] =
        "[Manufacturer]\r\n%M%=Mk\r\n"
        "[Mk]\r\n%E%=Mk.Inst,PCI\\VEN_8086&DEV_24CD\r\n"
        "[Mk.Inst.NT]\r\n"
        "[Mk.Inst.NT.Services]\r\nNeeds=Mk.Inst.NT.Services\r\n";
    static const char *const ids[1] = { "PCI\\VEN_8086&DEV_24CD" };
    INST_ENV xp = env_xp();
    char svc[24];
    int ours;

    CHECK_EQ(read_inf(needs, &xp, 1, svc, sizeof(svc)), STK_INF_DRIVER,
             "Needs= of usbport.inf's EHCI services: not name-only");
    CHECK(strcmp(svc, "usbehci") == 0, "Needs=: usbehci");
    CHECK_EQ(read_inf(needsOwn, &xp, 1, svc, sizeof(svc)), STK_INF_DRIVER,
             "Needs= of a section of the INF itself");
    CHECK(strcmp(svc, "ownehci") == 0, "Needs=: its own section's service");
    CHECK_EQ(read_inf(needsChain, &xp, 1, svc, sizeof(svc)),
             STK_INF_DRIVER, "Needs= through the included INF's sections");
    CHECK(strcmp(svc, "usbehci") == 0, "Needs= chained: usbehci");
    CHECK_EQ(read_inf(needsBroken, &xp, 1, svc, sizeof(svc)),
             STK_INF_UNREAD, "the included INF could not be read");
    CHECK_EQ(read_inf(needsGone, &xp, 1, svc, sizeof(svc)), STK_INF_NAMES,
             "the included INF not there: nothing added");
    CHECK_EQ(read_inf(needsLoop, &xp, 1, svc, sizeof(svc)), STK_INF_UNREAD,
             "Needs= deeper than read: not taken for name-only");
    loads = 0;
    CHECK_EQ(inst_stk_ehci_inf(needs, &xp, ids, 1, NULL, NULL, svc,
                               sizeof(svc), &ours), STK_INF_UNREAD,
             "Include= with no loader: could not be read");
    CHECK_EQ(loads, 0, "no loader called");
    {
        INST_ENV x64 = xp;
        x64.Arch = INST_ARCH_AMD64;
        CHECK_EQ(inst_stk_inf_ids(amd64, &x64, ids, 1, NULL, NULL, svc,
                                  sizeof(svc), &ours), STK_INF_DRIVER,
                 "the class reader follows the amd64 install section");
        CHECK(strcmp(svc, "class64") == 0, "x86 service is not binding evidence");
        CHECK_EQ(inst_stk_inf_ids(amd64, &xp, ids, 1, NULL, NULL, svc,
                                  sizeof(svc), &ours), STK_INF_NONE,
                 "amd64 models are not binding evidence on x86");
    }
    {
        INST_ENV se;

        memset(&se, 0, sizeof(se));
        se.Major = 4;
        se.Minor = 10;
        CHECK_EQ(read_inf(needsBroken, &se, 1, svc, sizeof(svc)),
                 STK_INF_DRIVER, "98 SE: no service read, the INF counts");
    }
}

/* A cabinet's header and CFFILE entries, built: names, each with its
 * 16 bytes before it. */
static size_t make_cab(unsigned char *b, size_t cap, const char *const *names,
                       int n)
{
    size_t off = 36;
    int i;

    memset(b, 0, cap);
    memcpy(b, "MSCF", 4);
    b[16] = 36;                 /* coffFiles */
    b[24] = 3;                  /* versionMinor */
    b[25] = 1;                  /* versionMajor */
    b[26] = 1;                  /* cFolders */
    b[28] = (unsigned char)n;   /* cFiles */
    for (i = 0; i < n; i++) {
        size_t len = strlen(names[i]);

        off += 16;
        memcpy(b + off, names[i], len + 1);
        off += len + 1;
    }
    return off;
}

static void test_ehci_cache(void)
{
    static const char *const sp4[3] = {
        "usbport.sys", "i386\\USBEHCI.SYS", "usbd.sys"
    };
    static const char *const drv[2] = { "uhcd.sys", "openhci.sys" };
    unsigned char b[256];
    unsigned long coff;
    unsigned int count;
    size_t n;
    int each[3];
    char dir[64];

    n = make_cab(b, sizeof(b), sp4, 3);
    CHECK_EQ(inst_stk_cab_head(b, n, &coff, &count), 1, "a cabinet's head");
    CHECK(coff == 36UL && count == 3, "coffFiles and cFiles");
    CHECK_EQ(inst_stk_cab_has(b + coff, n - coff, count, "usbehci.sys"), 1,
             "a cabinet with usbehci.sys (in a folder, any case)");
    n = make_cab(b, sizeof(b), drv, 2);
    CHECK_EQ(inst_stk_cab_head(b, n, &coff, &count), 1, "another's head");
    CHECK_EQ(inst_stk_cab_has(b + coff, n - coff, count, "usbehci.sys"), 0,
             "a cabinet without it");
    CHECK_EQ(inst_stk_cab_has(b + coff, n - coff - 3, count, "usbehci.sys"),
             -1, "a file list cut short");
    CHECK_EQ(inst_stk_cab_has(b + coff, n - coff, count + 1, "usbehci.sys"),
             -1, "more entries than bytes");
    CHECK_EQ(inst_stk_cab_head(b, 35, &coff, &count), 0, "a head cut short");
    b[0] = 'X';
    CHECK_EQ(inst_stk_cab_head(b, n, &coff, &count), 0, "no cabinet");

    CHECK(inst_stk_cache_cab("DRIVER.CAB"), "DRIVER.CAB");
    CHECK(inst_stk_cache_cab("driver.cab"), "driver.cab");
    CHECK(inst_stk_cache_cab("SP4.CAB"), "SP4.CAB");
    CHECK(inst_stk_cache_cab("sp1.cab") && inst_stk_cache_cab("SP12.CAB"),
          "sp1.cab, SP12.CAB");
    CHECK(!inst_stk_cache_cab("SP.CAB") && !inst_stk_cache_cab("SPX.CAB") &&
          !inst_stk_cache_cab("SP1.CAB.BAK") &&
          !inst_stk_cache_cab("SETUP.CAB") && !inst_stk_cache_cab("SP1.INF"),
          "other files");

    /* Several cabinets: XP's first release with SP1 and SP2 cached. */
    each[0] = 0;
    each[1] = 0;
    each[2] = 1;
    CHECK_EQ(inst_stk_cache_answer(each, 3), 1,
             "DRIVER.CAB and SP1.CAB without, SP2.CAB with");
    each[2] = 0;
    CHECK_EQ(inst_stk_cache_answer(each, 3), 0, "none of three holds it");
    each[1] = -1;
    CHECK_EQ(inst_stk_cache_answer(each, 3), -1, "one unread, none holds it");
    each[2] = 1;
    CHECK_EQ(inst_stk_cache_answer(each, 3), 1, "found beats unread");
    CHECK_EQ(inst_stk_cache_answer(each, 0), 0, "no cabinet");

    CHECK(inst_stk_cache_dir("%SystemRoot%\\Driver Cache", "C:\\WINNT", dir,
                             sizeof(dir)) &&
          strcmp(dir, "C:\\WINNT\\Driver Cache\\i386") == 0,
          "DriverCachePath with %SystemRoot%");
    CHECK(inst_stk_cache_dir("%windir%\\Driver Cache\\", "C:\\WINDOWS", dir,
                             sizeof(dir)) &&
          strcmp(dir, "C:\\WINDOWS\\Driver Cache\\i386") == 0,
          "%windir%, a closing backslash");
    CHECK(inst_stk_cache_dir("D:\\Cache", "C:\\WINDOWS", dir, sizeof(dir)) &&
          strcmp(dir, "D:\\Cache\\i386") == 0, "a plain path");
    CHECK(!inst_stk_cache_dir("%ProgramFiles%\\C", "C:\\WINDOWS", dir,
                              sizeof(dir)), "another token: not read");
    CHECK(!inst_stk_cache_dir("%SystemRoot%\\Driver Cache", "C:\\WINDOWS",
                              dir, 12), "a path that does not fit");
}

/* The give-back at an update (design record 0061, section 6.1; questions
 * 1436 and 1467 to 1470). */
static void test_gb(void)
{
    STK_CTRL c[6];
    STK_CTRL k;
    STK_EHCI r;
    STK_GB s;
    int rec[6];
    int act[6];
    char t[300];
    int a;

    /* Question 1467: asked only by the user. */
    CHECK_EQ(inst_stk_gb_asked(1, 0, STK_SW_NONE), 1, "unticked by the user");
    CHECK_EQ(inst_stk_gb_asked(0, 0, STK_SW_NONE), 0,
             "unticked by the rule: nothing asked");
    CHECK_EQ(inst_stk_gb_asked(1, 1, STK_SW_NONE), 0, "left ticked");
    CHECK_EQ(inst_stk_gb_asked(0, 0, STK_SW_UNTICK), 1,
             "the untick switch over a box the rule left unticked");
    CHECK_EQ(inst_stk_gb_asked(1, 0, STK_SW_UNTICK), 1, "the untick switch");
    CHECK_EQ(inst_stk_gb_asked(1, 1, STK_SW_TICK), 0, "the tick switch");

    /* One controller. */
    k = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    CHECK_EQ(inst_stk_gb(&k, 1, 0), STK_GB_RECORD, "ours, recorded: put back");
    CHECK_EQ(inst_stk_gb(&k, 0, 0), STK_GB_REMOVE,
             "ours, no record value: removed (question 1468)");
    CHECK_EQ(inst_stk_gb(&k, -1, 0), STK_GB_STOP,
             "ours, the record not read whole (question 1469)");
    CHECK_EQ(inst_stk_gb(&k, 0, 1), STK_GB_REMOVE,
             "the handback is EHCI's alone");
    k = ctrl(STK_T_XHCI, STK_S_FAILED, STK_O_OURS, "rdcuxhci", 10);
    CHECK_EQ(inst_stk_gb(&k, 0, 0), STK_GB_REMOVE, "ours, not working");
    k = ctrl(STK_T_XHCI, STK_S_DISABLED, STK_O_OURS, "rdcuxhci", 22);
    CHECK_EQ(inst_stk_gb(&k, 1, 0), STK_GB_RECORD, "ours, disabled");
    k = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "vendxhci", 0);
    CHECK_EQ(inst_stk_gb(&k, 1, 0), STK_GB_NONE, "another's: nothing");
    k = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_WINDOWS, "USBXHCI", 0);
    CHECK_EQ(inst_stk_gb(&k, 0, 0), STK_GB_NONE, "Windows' own: nothing");
    k = ctrl(STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE, "", 28);
    CHECK_EQ(inst_stk_gb(&k, 0, 0), STK_GB_NONE, "no driver: nothing");
    k = ctrl(STK_T_XHCI, STK_S_ABSENT, STK_O_OURS, "rdcuxhci", 0);
    CHECK_EQ(inst_stk_gb(&k, 1, 0), STK_GB_NONE,
             "not present: its record value kept");
    k = ctrl(STK_T_XHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    CHECK_EQ(inst_stk_gb(&k, 0, 0), STK_GB_STOP, "not read: stop");
    k = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OURS, "rdcuehci", 0);
    CHECK_EQ(inst_stk_gb(&k, 0, 1), STK_GB_WINDOWS,
             "EHCI, handback: Windows' own (question 171)");
    CHECK_EQ(inst_stk_gb(&k, 0, 0), STK_GB_REMOVE, "EHCI, no handback");

    /* One type: two of ours, one taken from another maker's driver. */
    c[0] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    c[1] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OURS, "rdcuxhci", 0);
    c[2] = ctrl(STK_T_XHCI, STK_S_SERVED, STK_O_OTHER, "vendxhci", 0);
    c[3] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OURS, "rdcuehci", 0);
    c[4] = ctrl(STK_T_XHCI, STK_S_ABSENT, STK_O_OURS, "rdcuxhci", 0);
    rec[0] = 1;
    rec[1] = 0;
    rec[2] = 0;
    rec[3] = 0;
    rec[4] = 1;
    inst_stk_gb_type(c, rec, 5, STK_T_XHCI, 1, 0, act, &s);
    CHECK(act[0] == STK_GB_RECORD && act[1] == STK_GB_REMOVE,
          "each of ours by its record");
    CHECK(act[2] == STK_GB_NONE && act[3] == STK_GB_NONE &&
          act[4] == STK_GB_NONE, "another's, another type, not present");
    CHECK(s.Record == 1 && s.Remove == 1 && s.Windows == 0 && s.Stop == 0,
          "the counts");
    CHECK_EQ(s.PartGoes, 1, "the xHCI part goes with them");
    inst_stk_gb_type(c, rec, 5, STK_T_XHCI, 0, 0, act, &s);
    CHECK(act[0] == STK_GB_NONE && act[1] == STK_GB_NONE && s.PartGoes == 0,
          "not asked: nothing");
    inst_stk_gb_type(c, rec, 5, STK_T_XHCI, 0, 1, act, &s);
    CHECK(act[0] == STK_GB_NONE && s.PartGoes == 0,
          "a handback for xHCI is no ask");
    inst_stk_gb_type(c + 2, rec + 2, 1, STK_T_XHCI, 1, 0, act, &s);
    CHECK(act[0] == STK_GB_NONE && s.PartGoes == 0,
          "asked, none of ours: no part goes");
    /* Question 1469: one not read stops the type's give-back. */
    c[5] = ctrl(STK_T_XHCI, STK_S_UNREAD, STK_O_NONE, "", 0);
    rec[5] = 0;
    inst_stk_gb_type(c, rec, 6, STK_T_XHCI, 1, 0, act, &s);
    CHECK(s.Stop == 1 && s.PartGoes == 0 && s.Record == 0 && s.Remove == 0,
          "one not read: stopped");
    CHECK(act[0] == STK_GB_NONE && act[1] == STK_GB_NONE &&
          act[5] == STK_GB_STOP, "no act made, the stopping one named");
    rec[1] = -1;
    inst_stk_gb_type(c, rec, 5, STK_T_XHCI, 1, 0, act, &s);
    CHECK(s.Stop == 1 && act[0] == STK_GB_NONE && act[1] == STK_GB_STOP,
          "the record not whole: stopped");

    /* Question 1470: question 171's handback. */
    memset(&r, 0, sizeof(r));
    r.State = STK_E_WINDOWS;
    r.Count = 1;
    r.Ours = 1;
    CHECK_EQ(inst_stk_gb_handback(&r, 0), 1, "handed back by default");
    CHECK_EQ(inst_stk_gb_handback(&r, 1), 0, "kept by the user");
    /* The handback behind the offer's switch (design record 0002, section
     * 8.13): it acts only where the EHCI box acts; with the switch off the
     * box only reports, so the handback reports too and gives nothing back.
     * /cmonly leaves the handback out as it leaves the EHCI part out
     * (ehci_in): the connection manager's run touches no controller. */
    CHECK_EQ(inst_stk_ehci_handback_acts(&r, 0, 1, 0), 1, "acts where offered");
    CHECK_EQ(inst_stk_ehci_handback_acts(&r, 0, 0, 0), 0,
             "switch off: only reports");
    CHECK_EQ(inst_stk_ehci_handback_acts(&r, 1, 1, 0), 0, "kept: no act");
    CHECK_EQ(inst_stk_ehci_handback_acts(&r, 0, 1, 1), 0,
             "cmonly: the handback is driver work, left out");
    CHECK(inst_stk_ehci_switch(1, 0, 1, &r) == NULL &&
          inst_stk_ehci_switch(1, 0, -1, &r) == NULL,
          "/ehci accepted: it keeps this project's driver");
    CHECK(inst_stk_ehci_switch(0, 1, 1, &r) == NULL, "/noehci accepted");
    CHECK(strstr(inst_stk_ehci_switch(1, 1, 1, &r), "contradict") != NULL,
          "both refused");
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strcmp(t, "USB 2.0 controller (EHCI): Windows' own EHCI driver is "
                    "now installed") == 0, "question 171's line");
    r.Count = 2;
    inst_stk_ehci_label(&r, t, sizeof(t));
    CHECK(strlen(t) <= 70, "question 171's line within 70");
    r.Ours = 0;
    CHECK_EQ(inst_stk_gb_handback(&r, 0), 0, "none of ours: no handback");
    CHECK(inst_stk_ehci_switch(1, 0, 1, &r) != NULL,
          "/ehci still refused where none is ours");
    r.Ours = 1;
    r.State = STK_E_OURS;
    CHECK_EQ(inst_stk_gb_handback(&r, 0), 0, "no own driver: no handback");
    CHECK_EQ(inst_stk_ehci_handback_acts(&r, 0, 1, 0), 0, "no own driver: no act");
    c[0] = ctrl(STK_T_EHCI, STK_S_SERVED, STK_O_OURS, "rdcuehci", 0);
    c[1] = ctrl(STK_T_EHCI, STK_S_DISABLED, STK_O_OURS, "rdcuehci", 22);
    rec[0] = 0;
    rec[1] = 0;
    inst_stk_gb_type(c, rec, 2, STK_T_EHCI, 0, 1, act, &s);
    CHECK(act[0] == STK_GB_WINDOWS && act[1] == STK_GB_WINDOWS &&
          s.Windows == 2 && s.PartGoes == 1,
          "the handback with no ask: Windows' own, the EHCI part goes");

    /* The texts. */
    for (a = STK_GB_NONE; a <= STK_GB_STOP; a++) {
        const char *w = inst_stk_gb_row(a);
        CHECK((a == STK_GB_NONE) == (w == NULL), "a row for each act");
        CHECK(w == NULL || strlen(w) <= 60, "row within 60");
    }
    inst_stk_gb_stop_text(STK_T_EHCI, t, sizeof(t));
    CHECK(strncmp(t, "The EHCI controllers cannot be given back", 41) == 0 &&
          strstr(t, "Nothing has been changed.\n") != NULL, "the refusal");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_parse();
    test_type();
    test_fixtures();
    test_left();
    test_rule();
    test_disabled();
    test_ntold();
    test_boxes_one();
    test_box();
    test_acts();
    test_first();
    test_back();
    test_started();
    test_rec_left();
    test_texts();
    test_driver_details();
    test_ehci_family();
    test_ehci_own_value();
    test_ehci_rows();
    test_ehci_level();
    test_ehci_ours();
    test_ehci_switch();
    test_ehci_texts();
    test_report();
    test_ehci_part();
    test_ehci_inf();
    test_ehci_generic();
    test_ehci_choose();
    test_ehci_narrow();
    test_ehci_inf_syntax();
    test_ehci_inf_needs();
    test_ehci_cache();
    test_gb();
    printf("test_stk: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
