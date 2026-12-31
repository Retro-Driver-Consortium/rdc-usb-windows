/*
 * test_trset.c - the pure half of the USB Tree's Settings window and its
 * /set (src/tree/rdcu_tr_set.c; xHCI98's design record 0025, section 22;
 * xHCI98's roadmap task 47.35). This project's suite, not one of xHCI98's: the table, the
 * values, the texts and the elevated run's request are held here without
 * any INF of xHCI98's or Stor98's, which the arrived suite needs.
 *
 * What the table promises and this suite holds: every value Setup asks
 * about has a row, listed or out with its reason; a listed row is a value
 * the installer's table holds; a row's tab, view and effect are ones the
 * window knows; within a tab the common rows come before the advanced
 * ones; a name is unique and fits the heading; a row's answers to the
 * system, its choices, a typed value and the driver's reading are the
 * ones the row's definition gives; the elevated run's request is whole or
 * nothing; the quick save, its hotkey, the STOP 0xA5 question and the
 * tray's menu answer as designed.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "test_harness.h"
#include "../tree/rdcu_tr_set.h"

/* ---- helpers -------------------------------------------------------------- */

static const TRS_ROW *by_effect(int effect)
{
    int i;

    for (i = 0; i < trs_row_count(); i++) {
        const TRS_ROW *r = trs_row_at(i);

        if (r->Effect == effect && r->View != TRS_VIEW_OUT) {
            return r;
        }
    }
    return NULL;
}

static int in_range(const INST_VALUE *x, INST_U32 v)
{
    if (v < x->Lo || v > x->Hi) {
        return 0;
    }
    if (x->Step > 1UL && v % x->Step != 0) {
        return 0;
    }
    if (x->Accept != 0 && v < 32UL && (x->Accept & (1UL << v)) == 0) {
        return 0;
    }
    return 1;
}

/* The Tree's system and hardware: Windows 7, an xHCI controller, the
 * connection manager and one controller the switchover can take. */
static void env_nt(TRS_ENV *e)
{
    memset(e, 0, sizeof(*e));
    e->Inst.Nt = 1;
    e->Inst.Major = 6UL;
    e->Inst.Minor = 1UL;
    e->Inst.Arch = INST_ARCH_X86;
    e->Inst.AnyXhci = 1;
    e->Inst.CmNhi = 1;
    e->Inst.PswController = 1;
    e->PswXhci = 1;
}

/* ---- the table ------------------------------------------------------------ */

static void test_table(void)
{
    TRS_ENV e;
    char name[64];
    int i;
    int k;
    int advanced[TRS_TABS];

    env_nt(&e);
    memset(advanced, 0, sizeof(advanced));

    CHECK(trs_row_count() > 0, "a table");
    CHECK(trs_row_count() >= instValueCount,
          "every value the installer's table holds has room");

    for (i = 0; i < trs_row_count(); i++) {
        const TRS_ROW *r = trs_row_at(i);
        const INST_VALUE *v;

        CHECK(r != NULL, "a row");
        CHECK(r->Name != NULL && r->Name[0] != '\0', "a row's name");
        CHECK(r->Name != NULL && strlen(r->Name) <= (size_t)TRS_NAME_MAX,
              "a name the heading holds");
        CHECK(r->Tab >= 0 && r->Tab < TRS_TABS, "a tab the window has");
        CHECK(r->View >= TRS_VIEW_OUT && r->View <= TRS_VIEW_ADV,
              "a view the window has");
        CHECK(r->Apply >= 0 && r->Apply <= TRS_AP_NHI,
              "a way a change applies");
        CHECK(r->Cycle == 0 || r->Cycle == 1, "a cycle flag");
        CHECK(r->Effect >= 0 && r->Effect <= TRS_EFF_BITS,
              "an effect the driver has");

        v = trs_value(r);
        if (r->View == TRS_VIEW_OUT) {
            CHECK(r->Note != NULL && r->Note[0] != '\0',
                  "a row that is out says why");
        } else {
            CHECK(v != NULL, "a listed row is a value Setup holds");
        }

        {
            char key[TRS_NAME_CHARS];
            trs_row_key(r, key, sizeof(key));
            CHECK(trs_row_find(key) == r, "each row reached by its key");
            for (k = 0; k < i; k++) {
                char other[TRS_NAME_CHARS];
                trs_row_key(trs_row_at(k), other, sizeof(other));
                CHECK(!inst_eq(key, other), "a unique command line key");
            }
        }

        /* Within a tab the common rows come first. */
        if (r->View != TRS_VIEW_OUT) {
            if (r->View == TRS_VIEW_ADV) {
                advanced[r->Tab] = 1;
            } else {
                CHECK(advanced[r->Tab] == 0, "common rows before advanced");
            }
        }

        /* trs_loc and trs_scoped are the row's place, read from Setup's
         * value: the mapping every Tree change depends on. */
        if (v != NULL && trs_loc(r) < TRS_LOC_BOOT &&
            !inst_eq(r->Name, "RdcUsbUasMapper")) {
            int want = TRS_LOC_DRIVER;

            if (v->Loc == INST_LOC_PFW) {
                want = TRS_LOC_PFW;
            } else if (v->Loc == INST_LOC_MARK) {
                want = TRS_LOC_MARK;
            } else if (v->Loc == INST_LOC_DRIVE) {
                want = TRS_LOC_DEVICE;
            } else if (v->Loc == INST_LOC_CTRL) {
                want = TRS_LOC_CTRL;
            } else if (v->Loc == INST_LOC_UAS_MW) {
                want = TRS_LOC_MACHINE;
            }
            CHECK_EQ(trs_loc(r), want, "the row's place");
            CHECK_EQ(trs_scoped(r),
                     want == TRS_LOC_DRIVER || want == TRS_LOC_CTRL,
                     "which rows are scoped");
        }
    }

    /* Every value Setup asks has its row, by name without case. */
    for (i = 0; i < instValueCount; i++) {
        const TRS_ROW *r;

        CHECK(instValues[i].Name != NULL, "a value's name");
        r = trs_row_find(instValues[i].Name);
        CHECK(r != NULL, "every value has a row");
        if (r != NULL) {
            CHECK(inst_eq(r->Name, instValues[i].Name),
                  "the row it finds is the value's");
            CHECK(trs_value(r) != NULL, "the row reaches its value");
        }
    }

    CHECK(trs_row_at(-1) == NULL, "no row before the first");
    CHECK(trs_row_at(trs_row_count()) == NULL, "no row past the last");
    CHECK(trs_row_find(NULL) == NULL, "no name, no row");
    CHECK(trs_row_find("RdcUsbNoSuchSetting") == NULL, "a name no row has");
    CHECK(trs_value(NULL) == NULL, "no row, no value");
    CHECK(trs_loc(NULL) == TRS_LOC_DRIVER, "no row, the driver's place");
    CHECK(trs_scoped(NULL) == 0, "no row, no scope");

    /* A name without case finds the same row. */
    {
        const TRS_ROW *r = trs_row_at(0);

        strcpy(name, r->Name);
        for (k = 0; name[k] != '\0'; k++) {
            if (name[k] >= 'A' && name[k] <= 'Z') {
                name[k] = (char)(name[k] - 'A' + 'a');
            }
        }
        CHECK(trs_row_find(name) == r, "a name without case");
    }

    /* trs_ready_applies: an Intel controller, its subsystem read and not
     * refused, listed or with the switchover's 2 in force. */
    for (i = 0; i < 32; i++) {
        int intel = i & 1;
        int listed = (i >> 1) & 1;
        int known = (i >> 2) & 1;
        int refused = (i >> 3) & 1;
        int override2 = (i >> 4) & 1;

        CHECK_EQ(trs_ready_applies(intel, listed, known, refused, override2),
                 intel && known && !refused && (listed || override2),
                 "the first-session check applies");
    }

    /* trs_matches and trs_listed. */
    CHECK_EQ(trs_matches(NULL, ""), 1, "an empty search matches");
    CHECK_EQ(trs_matches(NULL, "usb"), 0, "no row, no match");
    CHECK_EQ(trs_matches(trs_row_at(0), ""), 1, "every row matches nothing");
    CHECK_EQ(trs_matches(trs_row_at(0), trs_row_at(0)->Name), 1,
             "a row matches its own name");
    {
        const TRS_ROW *r = trs_row_at(0);
        char low[64];
        int n = (int)strlen(r->Name);

        if (n > (int)sizeof(low) - 1) {
            n = (int)sizeof(low) - 1;
        }
        memcpy(low, r->Name, (size_t)n);
        low[n] = '\0';
        for (k = 0; low[k] != '\0'; k++) {
            if (low[k] >= 'A' && low[k] <= 'Z') {
                low[k] = (char)(low[k] - 'A' + 'a');
            }
        }
        CHECK_EQ(trs_matches(r, low), 1, "a search without case");
    }
    CHECK_EQ(trs_listed(NULL, &e, 1, ""), 0, "no row is not listed");
    {
        const TRS_ROW *out = NULL;
        const TRS_ROW *adv = NULL;
        const TRS_ROW *common = NULL;

        for (i = 0; i < trs_row_count(); i++) {
            const TRS_ROW *r = trs_row_at(i);

            if (r->View == TRS_VIEW_OUT && out == NULL) {
                out = r;
            }
            if (r->View == TRS_VIEW_ADV && adv == NULL) {
                adv = r;
            }
            if (r->View == TRS_VIEW_COMMON && common == NULL) {
                common = r;
            }
        }
        CHECK(out != NULL && common != NULL,
              "the table holds both kinds");
        if (out != NULL) {
            CHECK_EQ(trs_listed(out, &e, 1, ""), 0, "an out row is not listed");
        }
        if (common != NULL) {
            CHECK_EQ(trs_listed(common, &e, 0, ""),
                     trs_state(common, &e) != TRS_HIDE,
                     "a common row is listed where its system is");
        }
        if (adv != NULL) {
            CHECK_EQ(trs_listed(adv, &e, 0, ""), 0,
                     "an advanced row is hidden without its box");
        }
    }
}

/* ---- the system rules and the rows' answers ------------------------------- */

/* Design record 0255: the rdcuehci tab's rows, shown where a controller
 * runs rdcuehci, on 95 and NT 4.0 as on 2000 and later, with no rdcuxhci
 * controller too; its rows of the USB tab's names reached by "ehci:". */
static void test_ehci_tab(void)
{
    static const char *const want[] = {
        "RdcUsbForceBulkOnly", "RdcUsbBulkOnlyOwnId", "RdcUsbVendorConfig",
        "RdcUsbUsb3Hubs", "RdcUsbHubMultiTt", "RdcUsbDisableControllers",
        "RdcUsbOhciOutPackets", "RdcUsbInterruptMode", "RdcUsbIsoBeforeInterrupt"
    };
    TRS_ENV e;
    TRS_ENV none;
    TRS_ENV w95;
    const TRS_ROW *r;
    unsigned int i;
    int shown = 0;
    INST_U32 v;
    char canon[TRS_VAL_CHARS];
    const char *why;

    memset(&e, 0, sizeof(e));
    e.Inst.Nt = 1;
    e.Inst.Major = 5UL;
    e.Inst.Minor = 1UL;
    e.Inst.Arch = INST_ARCH_X86;
    e.AnyEhci = 1;              /* an EHCI-only XP machine */
    none = e;
    none.AnyEhci = 0;
    w95 = e;
    w95.Inst.Nt = 0;
    w95.Inst.Major = 4UL;
    w95.Inst.Minor = 0UL;

    for (i = 0; i < sizeof(want) / sizeof(want[0]); i++) {
        char key[TRS_NAME_CHARS];
        tr_copy(key, TRS_EHCI_PREFIX, sizeof(key));
        tr_copy(key + strlen(key), want[i], sizeof(key) - strlen(key));
        r = trs_row_find(key);
        CHECK(r != NULL && r->Tab == TRS_TAB_EHCI, "an rdcuehci row by its ehci: key");
        CHECK(r != NULL && trs_value(r) != NULL, "an rdcuehci row has its definition");
        CHECK(r != NULL && trs_state(r, &e) == TRS_SHOW, "shown with an rdcuehci controller alone");
        CHECK(r != NULL && trs_state(r, &w95) == TRS_SHOW, "shown on Windows 95 too");
        CHECK(r != NULL && trs_state(r, &none) == TRS_HIDE, "hidden without an rdcuehci controller");
        CHECK(r != NULL && trs_row_binary_ok(r), "a four-byte binary is its number (record 0252)");
        CHECK(r != NULL && r->Cycle == 1, "taken at the controller's start: a cycle applies it too");
        shown += r != NULL && trs_state(r, &e) == TRS_SHOW;
    }
    CHECK_EQ(shown, 9, "nine rdcuehci rows");
    r = trs_row_find(TRS_EHCI_PREFIX "RdcUsbInterruptMode");
    if (r != NULL) {
        static const char *const labels[] = {
            "0 - automatic (the default for the controller type)",
            "1 - the interrupt line", "2 - polling only"
        };
        INST_U32 choices[5];
        char label[100];
        TRS_RAW raw;
        int how = 0;
        unsigned int k;

        CHECK(r->AbsentDef == 0UL && r->InstallDef == 0UL &&
              r->Apply == TRS_AP_CTRL, "the interrupt setting defaults to 0 at start");
        CHECK_EQ(trs_choices(r, &e, 1, choices, 5), 3, "three interrupt choices");
        memset(&raw, 0, sizeof(raw));
        raw.State = TRS_RAW_DWORD;
        for (k = 0; k < sizeof(labels) / sizeof(labels[0]); k++) {
            char number[2];

            number[0] = (char)('0' + k);
            number[1] = '\0';
            CHECK_EQ(choices[k], k, "interrupt choices in numerical order");
            raw.Value = k;
            trs_raw_text(r, &raw, label, sizeof(label));
            CHECK(strcmp(label, labels[k]) == 0, "interrupt choice label");
            CHECK(trs_parse(r, &e, number, canon, sizeof(canon), &why) &&
                  strcmp(canon, number) == 0, "each interrupt choice can be written");
        }
        CHECK(trs_parse(r, &e, "default", canon, sizeof(canon), &why) &&
              strcmp(canon, "0") == 0, "default writes 0");
        CHECK(!trs_parse(r, &e, "3", canon, sizeof(canon), &why), "refuse message-signalled mode");
        CHECK(!trs_parse(r, &e, "4", canon, sizeof(canon), &why), "refuse xHCI test mode");
        CHECK(trs_effective(r, 1, 3UL, TRS_NO_HOLD, &how) == 0UL &&
              how == TRS_HOW_DEFAULT, "message-signalled mode uses the interrupt default");
        CHECK(trs_effective(r, 1, 4UL, TRS_NO_HOLD, &how) == 0UL &&
              how == TRS_HOW_DEFAULT, "the xHCI test mode uses the interrupt default");
        CHECK(trs_effective(r, 0, 0UL, TRS_NO_HOLD, &how) == 0UL &&
              how == TRS_HOW_DEFAULT, "an absent value uses the interrupt default");
    } else {
        CHECK(0, "interrupt setting row exists");
    }
    /* The USB tab's row of a shared name stays rdcuxhci's: hidden with no
     * rdcuxhci controller, its plain name the USB tab's. */
    r = trs_row_find("RdcUsbForceBulkOnly");
    CHECK(r != NULL && r->Tab == TRS_TAB_USB, "the plain name is the USB tab's row");
    CHECK(r != NULL && trs_state(r, &e) == TRS_HIDE, "the USB tab's row hidden with no rdcuxhci");
    CHECK(trs_row_ehci_twin(r) == trs_row_find(TRS_EHCI_PREFIX "RdcUsbForceBulkOnly"),
          "its twin is the rdcuehci tab's row");
    CHECK(trs_row_ehci_twin(trs_row_find("RdcUsbInterruptMode")) ==
          trs_row_find(TRS_EHCI_PREFIX "RdcUsbInterruptMode"),
          "the shared interrupt name has its own rdcuehci row");
    r = trs_row_find("RdcUsbVendorConfig");
    {
        char key[TRS_NAME_CHARS];
        key[0] = '\0';
        if (r != NULL) {
            trs_row_key(r, key, sizeof(key));
        }
        CHECK(r != NULL && r->Tab == TRS_TAB_EHCI && strcmp(key, "RdcUsbVendorConfig") == 0,
              "an rdcuehci-only name goes plain");
    }
    r = trs_row_find(TRS_EHCI_PREFIX "RdcUsbLogVerbosity");
    CHECK(r != NULL && r->View == TRS_VIEW_OUT, "its logging level set in the Logging level dialog");
    /* Values: the effects the core gives, the ranges offered. */
    r = trs_row_find("RdcUsbOhciOutPackets");
    {
        int how = 0;
        CHECK(r != NULL && trs_effective(r, 1, 1UL, TRS_NO_HOLD, &how) == 3UL && how == TRS_HOW_HELD,
              "OhciOutPackets 1 is read as 3");
        CHECK(r != NULL && trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how) == 3UL && how == TRS_HOW_HELD,
              "OhciOutPackets 2 is read as 3");
        CHECK(r != NULL && trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how) == 0UL,
              "OhciOutPackets 0 is no limit");
        CHECK(r != NULL && trs_effective(r, 1, 8UL, TRS_NO_HOLD, &how) == 8UL,
              "OhciOutPackets 8 is 8");
    }
    r = trs_row_find("RdcUsbDisableControllers");
    {
        int how = 0;
        CHECK(r != NULL && trs_effective(r, 1, 0xFFFFFFFFUL, TRS_NO_HOLD, &how) == 0xFFFFFFFFUL &&
              how == TRS_HOW_AS_SET, "DisableControllers 0xFFFFFFFF is every bit, not the default");
        CHECK(r != NULL && trs_effective(r, 1, 4UL, TRS_NO_HOLD, &how) == 4UL, "DisableControllers 4 is 4");
    }
    r = trs_row_find(TRS_EHCI_PREFIX "RdcUsbForceBulkOnly");
    CHECK(r != NULL && r->AbsentDef == 1UL && r->InstallDef == 0UL && r->Apply == TRS_AP_CTRL,
          "rdcuehci's ForceBulkOnly: absent 1, the INF's 0, at the controller's start");
    CHECK(r != NULL && trs_value(r) != trs_value(trs_row_find("RdcUsbForceBulkOnly")),
          "rdcuehci's ForceBulkOnly has its own definition");
    r = trs_row_find(TRS_EHCI_PREFIX "RdcUsbBulkOnlyOwnId");
    CHECK(r != NULL && r->AbsentDef == 1UL && r->InstallDef == 1UL && r->Apply == TRS_AP_CTRL,
          "rdcuehci's BulkOnlyOwnId: absent 1, the INF's 1, at the controller's start");
    CHECK(r != NULL && trs_value(r) != trs_value(trs_row_find("RdcUsbBulkOnlyOwnId")),
          "rdcuehci's BulkOnlyOwnId has its own definition");
    r = trs_row_find("RdcUsbHubMultiTt");
    {
        int how = 0;
        v = trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how);
        CHECK_EQ(v, 0UL, "HubMultiTt: only 1 is on");
        v = trs_effective(r, 1, 1UL, TRS_NO_HOLD, &how);
        CHECK_EQ(v, 1UL, "HubMultiTt 1 is on");
        r = trs_row_find("RdcUsbUsb3Hubs");
        v = trs_effective(r, 0, 0UL, TRS_NO_HOLD, &how);
        CHECK_EQ(v, 1UL, "Usb3Hubs absent is 1");
        r = trs_row_find("RdcUsbIsoBeforeInterrupt");
        v = trs_effective(r, 0, 0UL, TRS_NO_HOLD, &how);
        CHECK_EQ(v, 1UL, "IsoBeforeInterrupt absent is 1");
        v = trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how);
        CHECK_EQ(v, 0UL, "IsoBeforeInterrupt 0 is off");
    }
    r = trs_row_find("RdcUsbOhciOutPackets");
    CHECK(trs_parse(r, &e, "0", canon, sizeof(canon), &why), "OhciOutPackets 0 (no limit) taken");
    CHECK(!trs_parse(r, &e, "2", canon, sizeof(canon), &why), "OhciOutPackets 2 refused (the core makes it 3)");
    CHECK(trs_parse(r, &e, "33", canon, sizeof(canon), &why), "OhciOutPackets 33 taken");
    CHECK(!trs_parse(r, &e, "256", canon, sizeof(canon), &why), "OhciOutPackets above 255 refused");
    r = trs_row_find("RdcUsbDisableControllers");
    CHECK(trs_parse(r, &e, "4", canon, sizeof(canon), &why), "DisableControllers 4 taken");
    CHECK(!trs_parse(r, &e, "16", canon, sizeof(canon), &why), "DisableControllers 16 refused");
}

/* Design record 0255: a command line's plain shared name routed to the
 * rdcuehci tab's twin only with no rdcuxhci controller, or with /on naming
 * an rdcuehci controller; RdcUsbDisableControllers asks first where it
 * leaves alone a type of the controllers it is for; results and the
 * restart summary name the twin by its ehci: key. */
static int count_of(const char *hay, const char *word);

static void test_ehci_route_disable(void)
{
    static const char ehciHw[] = "PCI\\VEN_8086&DEV_293A&CC_0C0320\0";
    static const char uhciCompat[] = "PCI\\VEN_8086&DEV_2934\0PCI\\CC_0C0300\0";
    static const char ohciHw[] = "PCI\\VEN_106B&DEV_003F&CC_0C0310\0";
    static const char bareHw[] = "PCI\\VEN_8086&DEV_7020\0";
    const TRS_ROW *usb = trs_row_find("RdcUsbForceBulkOnly");
    const TRS_ROW *twin = trs_row_find(TRS_EHCI_PREFIX "RdcUsbForceBulkOnly");
    const TRS_ROW *xhciIrq = trs_row_find("RdcUsbInterruptMode");
    const TRS_ROW *ehciIrq = trs_row_find(TRS_EHCI_PREFIX "RdcUsbInterruptMode");
    const TRS_ROW *dis = trs_row_find("RdcUsbDisableControllers");
    const TRS_ROW *vc = trs_row_find("RdcUsbVendorConfig");
    TRS_ENV e;
    TRS_SUM s;
    char out[600];
    char key[TRS_NAME_CHARS];

    CHECK(usb != NULL && twin != NULL && usb != twin && xhciIrq != NULL && ehciIrq != NULL &&
          dis != NULL && vc != NULL, "the rows routed and asked about");
    if (usb == NULL || twin == NULL || xhciIrq == NULL || ehciIrq == NULL || dis == NULL ||
        vc == NULL) {
        return;
    }
    /* both drivers present */
    CHECK(trs_route_name(usb, 1, 1, 0, 0) == usb, "both drivers, no /on: the USB tab's");
    CHECK(trs_route_name(usb, 1, 1, 1, 0) == twin, "both drivers, /on an rdcuehci controller: rdcuehci's");
    CHECK(trs_route_name(usb, 1, 1, 0, 1) == usb, "both drivers, /on an rdcuxhci controller: the USB tab's");
    /* one driver */
    CHECK(trs_route_name(usb, 0, 1, 0, 0) == twin, "rdcuehci alone: rdcuehci's");
    CHECK(trs_route_name(usb, 0, 1, 1, 0) == twin, "rdcuehci alone, /on its controller: rdcuehci's");
    CHECK(trs_route_name(usb, 1, 0, 0, 0) == usb, "rdcuxhci alone: the USB tab's");
    CHECK(trs_route_name(usb, 0, 0, 0, 0) == usb, "neither: the USB tab's");
    /* rows that are never routed */
    CHECK(trs_route_name(twin, 1, 1, 0, 1) == twin, "an ehci: key stays rdcuehci's");
    CHECK(trs_route_name(xhciIrq, 1, 1, 0, 0) == xhciIrq, "shared interrupt name goes to USB when both drivers are present");
    CHECK(trs_route_name(xhciIrq, 0, 1, 0, 0) == ehciIrq, "shared interrupt name goes to EHCI when it is alone");
    CHECK(trs_route_name(xhciIrq, 1, 1, 1, 0) == ehciIrq, "shared interrupt name follows an EHCI /on");
    CHECK(trs_route_name(xhciIrq, 1, 1, 0, 1) == xhciIrq, "shared interrupt name follows an xHCI /on");
    CHECK(trs_route_name(ehciIrq, 1, 1, 0, 0) == ehciIrq, "an explicit EHCI interrupt key stays on the EHCI tab");
    CHECK(trs_route_name(vc, 1, 1, 0, 0) == vc, "an rdcuehci-only name stays its own");
    CHECK(trs_route_name(NULL, 0, 1, 1, 0) == NULL, "no row");

    /* the types a controller answers to */
    CHECK_EQ(trs_ehci_type_bits(ehciHw, sizeof(ehciHw), NULL, 0), 4UL, "EHCI by its hardware id");
    CHECK_EQ(trs_ehci_type_bits(bareHw, sizeof(bareHw), uhciCompat, sizeof(uhciCompat)), 1UL,
             "UHCI by its compatible id");
    CHECK_EQ(trs_ehci_type_bits(ohciHw, sizeof(ohciHw), NULL, 0), 2UL, "OHCI");
    CHECK_EQ(trs_ehci_type_bits(bareHw, sizeof(bareHw), NULL, 0), 7UL,
             "no class read: any of the three (95's VEN/DEV ids)");

    /* the caution */
    CHECK(trs_disable_hits(dis, "4", 4UL), "4 leaves the EHCI alone");
    CHECK(!trs_disable_hits(dis, "4", 1UL | 2UL), "4 with UHCI and OHCI alone: no caution");
    CHECK(trs_disable_hits(dis, "3", 1UL | 4UL), "3 hits a UHCI");
    CHECK(!trs_disable_hits(dis, "8", 7UL), "8 (xHCI): rdcuehci runs none");
    CHECK(!trs_disable_hits(dis, "0", 7UL), "0 leaves nothing alone");
    CHECK(!trs_disable_hits(dis, "4", 0UL), "no controller addressed");
    CHECK(!trs_disable_hits(vc, "4", 7UL), "another row");
    CHECK(trs_disable_hits(dis, "010", 2UL), "010 is decimal 10, not octal 8: hits the OHCI");
    CHECK(!trs_disable_hits(dis, "09", 2UL | 4UL), "09 is decimal 9 (UHCI and xHCI): no caution for OHCI and EHCI");
    CHECK(trs_disable_hits(dis, "09", 1UL), "09 hits a UHCI");
    CHECK(trs_disable_hits(dis, "0x4", 4UL), "hex after 0x");
    CHECK(trs_disable_hits(dis, "zz", 1UL), "not a number: asked about");
    trs_disable_text("zz", 2UL, out, sizeof(out));
    CHECK(strstr(out, "OHCI controllers") != NULL, "not a number: the caution names the types addressed");
    memset(&e, 0, sizeof(e));
    e.Inst.Nt = 1;
    e.Inst.Major = 5UL;
    e.Inst.Minor = 1UL;
    e.Inst.Arch = INST_ARCH_X86;
    e.AnyEhci = 1;
    e.EhciTypes = 4UL;
    CHECK_EQ(trs_set_note(dis, &e, "4"), TRS_NOTE_DISABLE, "/set's note: wants /yes");
    CHECK_EQ(trs_set_note(dis, &e, "1"), TRS_NOTE_NONE, "a type not addressed: no note");
    CHECK_EQ(trs_set_note(dis, &e, "16"), TRS_NOTE_NONE, "a refused value has no note");
    trs_disable_text("5", 1UL | 4UL, out, sizeof(out));
    CHECK(strstr(out, "UHCI and EHCI controllers") != NULL, "the caution names the types hit");
    CHECK(strstr(out, "Windows does not start") != NULL, "the caution names the start disk");
    trs_disable_text("7", 7UL, out, sizeof(out));
    CHECK(strstr(out, "UHCI, OHCI and EHCI controllers") != NULL, "three types listed");

    /* the twin named by its key in the restart summary */
    trs_row_key(twin, key, sizeof(key));
    CHECK(strcmp(key, TRS_EHCI_PREFIX "RdcUsbForceBulkOnly") == 0, "the twin's key");
    trs_sum_init(&s);
    trs_sum_add(&s, twin, 1);
    CHECK(strstr(s.Names, TRS_EHCI_PREFIX "RdcUsbForceBulkOnly") != NULL,
          "the summary names the twin by its key");
    trs_sum_add(&s, trs_row_find(TRS_EHCI_PREFIX "RdcUsbBulkOnlyOwnId"), 1);
    trs_sum_add(&s, twin, 1);
    CHECK_EQ(count_of(s.Names, "RdcUsbForceBulkOnly"), 1, "named once");
}

static void test_state(void)
{
    TRS_ENV e;
    TRS_ENV nine;
    const TRS_ROW *r;

    env_nt(&e);
    nine = e;
    nine.Inst.Nt = 0;
    nine.Inst.Minor = 90UL;

    CHECK_EQ(trs_state(NULL, &e), TRS_HIDE, "no row is not shown");

    /* The connection manager's rows need its controller. */
    {
        TRS_ENV noCm = e;

        noCm.Inst.CmNhi = 0;
        {
            int i;
            int found = 0;

            for (i = 0; i < trs_row_count(); i++) {
                const TRS_ROW *x = trs_row_at(i);

                if (x->Tab == TRS_TAB_CM && x->View != TRS_VIEW_OUT) {
                    CHECK_EQ(trs_state(x, &noCm), TRS_HIDE,
                             "a Thunderbolt row with no controller");
                    found = 1;
                }
            }
            CHECK(found, "the table has Thunderbolt rows");
        }
    }

    /* The USB rows need an xHCI controller. */
    {
        TRS_ENV noX = e;

        noX.Inst.AnyXhci = 0;
        {
            int i;
            int found = 0;

            for (i = 0; i < trs_row_count(); i++) {
                const TRS_ROW *x = trs_row_at(i);

                if (x->Tab == TRS_TAB_USB && x->View != TRS_VIEW_OUT &&
                    trs_value(x) != NULL &&
                    trs_value(x)->Loc == INST_LOC_MW) {
                    CHECK_EQ(trs_state(x, &noX), TRS_HIDE,
                             "a USB row with no controller");
                    found = 1;
                }
            }
            CHECK(found, "the table has machine-wide USB rows");
        }
    }

    /* 98 SE and ME: a value Setup offers there is shown there and greyed
     * on NT; one for 2000 and later is the other way round. trs_only says
     * which system a greyed row is for. */
    r = trs_row_find("RdcUsbSilentInstall");
    CHECK(r != NULL, "the silent install's row");
    if (r != NULL) {
        int s = trs_state(r, &e);
        int n = trs_state(r, &nine);

        CHECK(s == TRS_GREY || s == TRS_HIDE, "not shown as NT's own");
        CHECK(n == TRS_SHOW || n == TRS_GREY, "offered on 98 SE and ME");
        if (s == TRS_GREY) {
            CHECK(trs_only(r, &e) != NULL, "a greyed row says for whom");
        }
        if (n == TRS_GREY) {
            CHECK(trs_only(r, &nine) != NULL, "the same, the other way");
        }
    }
}

/* ---- choices, parsing and the driver's reading ---------------------------- */

static void test_values(void)
{
    TRS_ENV e;
    INST_U32 vals[64];
    char in[64];
    char out[128];
    const char *why;
    int n;
    int i;

    env_nt(&e);

    CHECK_EQ(trs_choices(NULL, &e, 1, vals, 64), 0, "no row, no choices");

    for (i = 0; i < trs_row_count(); i++) {
        const TRS_ROW *r = trs_row_at(i);
        const INST_VALUE *v = trs_value(r);

        if (v == NULL) {
            continue;
        }
        n = trs_choices(r, &e, 1, vals, 64);
        CHECK(n >= 0 && n <= 32, "no more than 32 choices");
        if (trs_is_range(r)) {
            CHECK_EQ(n, 0, "a range offers no list");
        }
        if (v->PickCount > 0) {
            CHECK_EQ(n, v->PickCount, "the row's picks");
        }
    }

    /* A list row: a value it offers parses, one it does not is refused. */
    {
        const TRS_ROW *r = NULL;

        for (i = 0; i < trs_row_count() && r == NULL; i++) {
            const TRS_ROW *x = trs_row_at(i);
            const INST_VALUE *v = trs_value(x);

            if (x->Effect == TRS_EFF_LIST && x->View != TRS_VIEW_OUT &&
                v != NULL && v->PickCount == 0 && v->Hi == 0 &&
                trs_state(x, &e) == TRS_SHOW) {
                r = x;
            }
        }
        CHECK(r != NULL, "a list row to type at");
        if (r != NULL) {
            n = trs_choices(r, &e, 1, vals, 64);
            CHECK(n > 0, "a list row offers something");
            if (n > 0) {
                sprintf(in, "%lu", (unsigned long)vals[0]);
                why = "";
                CHECK_EQ(trs_parse(r, &e, in, out, sizeof(out), &why), 1,
                         "a value it offers");
                CHECK(why[0] == '\0', "no refusal's reason");
            }
            {
                unsigned long bad = 31UL;
                int found = 0;

                for (i = 0; i < 32; i++) {
                    int k;

                    for (k = 0; k < n; k++) {
                        if (vals[k] == (INST_U32)i) {
                            break;
                        }
                    }
                    if (k == n) {
                        bad = (unsigned long)i;
                        found = 1;
                        break;
                    }
                }
                if (found) {
                    sprintf(in, "%lu", bad);
                    why = "";
                    CHECK_EQ(trs_parse(r, &e, in, out, sizeof(out), &why), 0,
                             "a value it does not offer");
                    CHECK(why[0] != '\0', "a refusal's reason");
                }
            }
            why = "";
            CHECK_EQ(trs_parse(r, &e, "12x", out, sizeof(out), &why), 0,
                     "not a number");
        }
    }

    /* A range row: its bounds hold, its step and its refusals below 32. */
    {
        const TRS_ROW *r = NULL;

        for (i = 0; i < trs_row_count() && r == NULL; i++) {
            const TRS_ROW *x = trs_row_at(i);
            const INST_VALUE *v = trs_value(x);

            if (x->Effect == TRS_EFF_RANGE && x->View != TRS_VIEW_OUT &&
                v != NULL && v->Hi > v->Lo && v->PickCount == 0 &&
                trs_state(x, &e) == TRS_SHOW) {
                r = x;
            }
        }
        CHECK(r != NULL, "a range row to type at");
        if (r != NULL) {
            const INST_VALUE *v = trs_value(r);
            INST_U32 good = v->Lo;

            if (!in_range(v, good)) {
                good = v->Hi;
            }
            why = "";
            sprintf(in, "%lu", (unsigned long)good);
            CHECK_EQ(trs_parse(r, &e, in, out, sizeof(out), &why),
                     in_range(v, good), "a value in the range");
            why = "";
            sprintf(in, "%lu", (unsigned long)(v->Hi + 1UL));
            CHECK_EQ(trs_parse(r, &e, in, out, sizeof(out), &why), 0,
                     "a value above the range");
            CHECK(why[0] != '\0', "the range's refusal");
            CHECK_EQ(trs_parse(r, &e, "default", out, sizeof(out), &why), 1,
                     "the range's default");
        }
    }

    /* An out row cannot be set, whatever is typed. */
    {
        const TRS_ROW *out_row = NULL;

        for (i = 0; i < trs_row_count() && out_row == NULL; i++) {
            if (trs_row_at(i)->View == TRS_VIEW_OUT) {
                out_row = trs_row_at(i);
            }
        }
        if (out_row != NULL) {
            why = "";
            CHECK_EQ(trs_parse(out_row, &e, "1", out, sizeof(out), &why), 0,
                     "an out row is not a setting");
        }
    }

    /* A text row: auto or a list of bb:dd.f, nothing else. */
    {
        const TRS_ROW *r = NULL;

        for (i = 0; i < trs_row_count() && r == NULL; i++) {
            const INST_VALUE *v = trs_value(trs_row_at(i));

            if (v != NULL && v->Kind == INST_VK_TEXT &&
                trs_row_at(i)->View != TRS_VIEW_OUT) {
                r = trs_row_at(i);
            }
        }
        if (r != NULL) {
            why = "";
            CHECK_EQ(trs_parse(r, &e, "default", out, sizeof(out), &why), 1,
                     "text: default is auto");
            CHECK(strcmp(out, "auto") == 0, "text: the word auto");
            why = "";
            CHECK_EQ(trs_parse(r, &e, "00:1C.0", out, sizeof(out), &why), 1,
                     "text: one address");
            why = "";
            CHECK_EQ(trs_parse(r, &e, "zz:1C.0", out, sizeof(out), &why), 0,
                     "text: not an address");
        }
    }
}

/* ---- the driver's reading of a value -------------------------------------- */

/* Record 0079, section 8, question 1920: the installed default of RdcUsbForceBulkOnly
 * is 0 on Windows 95 and NT 3.1 to 4.0, as on every other system. */
static void test_force_older(void)
{
    const TRS_ROW *r = trs_row_find("RdcUsbForceBulkOnly");
    INST_ENV e;

    CHECK(r != NULL, "the force row");
    if (r == NULL) {
        return;
    }
    memset(&e, 0, sizeof(e));
    e.Nt = 0; e.Major = 4; e.Minor = 0;
    trs_set_system(&e);
    CHECK_EQ(trs_install_def(r), 0, "Windows 95: installed default 0");
    e.Nt = 1; e.Major = 4; e.Minor = 0;
    trs_set_system(&e);
    CHECK_EQ(trs_install_def(r), 0, "NT 4.0: installed default 0");
    e.Nt = 1; e.Major = 3; e.Minor = 51;
    trs_set_system(&e);
    CHECK_EQ(trs_install_def(r), 0, "NT 3.51: installed default 0");
    e.Nt = 0; e.Major = 4; e.Minor = 10;
    trs_set_system(&e);
    CHECK_EQ(trs_install_def(r), 0, "98 SE: installed default 0");
    e.Nt = 1; e.Major = 5; e.Minor = 1;
    trs_set_system(&e);
    CHECK_EQ(trs_install_def(r), 0, "XP: installed default 0");
    r = trs_row_find("RdcUsbBulkOnlyOwnId");
    e.Nt = 1; e.Major = 4; e.Minor = 0;
    trs_set_system(&e);
    CHECK(r != NULL && trs_install_def(r) == 1, "NT 4.0: own id's installed default 1, unchanged");
}

static void test_effective(void)
{
    TRS_ENV e;
    INST_U32 got;
    INST_U32 def;
    int how;

    env_nt(&e);
    trs_set_system(&e.Inst);

    /* Not found: the installed default, held where a bound is given. */
    {
        const TRS_ROW *r = by_effect(TRS_EFF_NONZERO);

        CHECK(r != NULL, "a nonzero row");
        if (r != NULL) {
            got = trs_effective(r, 0, 7UL, 0UL, &how);
            CHECK_EQ(got, 0, "held to zero");
            CHECK_EQ(how, TRS_HOW_DEFAULT,
                     "a default held to a bound is still the default");
            got = trs_effective(r, 0, 7UL, TRS_NO_HOLD, &how);
            CHECK_EQ(got, trs_absent_def(r), "the default");
            CHECK_EQ(how, TRS_HOW_DEFAULT, "the default's how");
        }
    }

    /* Each effect kind on a row that has it. */
    {
        static const int kinds[] = { TRS_EFF_LIST, TRS_EFF_NONZERO, TRS_EFF_ONE,
                                     TRS_EFF_RANGE, TRS_EFF_CLAMP,
                                     TRS_EFF_ZERODEF, TRS_EFF_HIGH,
                                     TRS_EFF_ASIS, TRS_EFF_LOW, TRS_EFF_SHARE,
                                     TRS_EFF_RING, TRS_EFF_LOW2 };
        int k;

        for (k = 0; k < 12; k++) {
            const TRS_ROW *r = by_effect(kinds[k]);
            const INST_VALUE *v;

            CHECK(r != NULL, "a row for every effect");
            if (r == NULL) {
                continue;
            }
            v = trs_value(r);
            CHECK(v != NULL, "an effect row has its value");
            def = trs_absent_def(r);

            switch (kinds[k]) {
            case TRS_EFF_LIST:
                got = trs_effective(r, 1, 1UL, TRS_NO_HOLD, &how);
                if ((r->Accept & 2UL) != 0) {
                    CHECK_EQ(got, 1, "a value the list holds");
                    CHECK_EQ(how, TRS_HOW_AS_SET, "as set");
                }
                {
                    INST_U32 bad = 31UL;
                    INST_U32 b;

                    for (b = 0; b < 32UL; b++) {
                        if ((r->Accept & (1UL << b)) == 0) {
                            bad = b;
                            break;
                        }
                    }
                    got = trs_effective(r, 1, bad, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, def, "a value the list does not hold");
                    CHECK_EQ(how, TRS_HOW_DEFAULT, "the default's how");
                }
                break;
            case TRS_EFF_NONZERO:
                got = trs_effective(r, 1, 9UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 1, "nonzero reads as on");
                CHECK_EQ(how, TRS_HOW_AS_ON, "as on");
                got = trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 0, "zero stays zero");
                break;
            case TRS_EFF_ONE:
                got = trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 0, "only 1 is on");
                CHECK_EQ(how, TRS_HOW_DEFAULT, "anything else is the default");
                got = trs_effective(r, 1, 1UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 1, "1 is on");
                break;
            case TRS_EFF_RANGE:
                if (v != NULL && in_range(v, v->Lo)) {
                    got = trs_effective(r, 1, v->Lo, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, v->Lo, "a value in the range");
                    CHECK_EQ(how, TRS_HOW_AS_SET, "as set");
                }
                if (v != NULL && v->Hi < 0xFFFFFFFFUL) {
                    got = trs_effective(r, 1, v->Hi + 1UL, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, r->Accept != 0 ? r->Accept : def,
                             "above the range is the default");
                    CHECK_EQ(how, TRS_HOW_DEFAULT, "the default's how");
                }
                break;
            case TRS_EFF_CLAMP:
                if (v != NULL && v->Lo > 0UL) {
                    got = trs_effective(r, 1, v->Lo - 1UL, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, v->Lo, "below the range is held up");
                    CHECK_EQ(how, TRS_HOW_HELD, "held");
                }
                if (v != NULL && v->Hi < 0xFFFFFFFFUL) {
                    got = trs_effective(r, 1, v->Hi + 1UL, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, v->Hi, "above the range is held down");
                    CHECK_EQ(how, TRS_HOW_HELD, "held");
                }
                break;
            case TRS_EFF_ZERODEF:
                got = trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, def, "zero is the default");
                if (v != NULL && v->Hi < 0xFFFFFFFFUL) {
                    got = trs_effective(r, 1, v->Hi + 1UL, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, v->Hi, "above the top is the top");
                    CHECK_EQ(how, TRS_HOW_HELD, "held");
                }
                break;
            case TRS_EFF_HIGH:
                if (v != NULL && v->Hi < 0xFFFFFFFFUL) {
                    got = trs_effective(r, 1, v->Hi + 1UL, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, v->Hi, "above the top is the top");
                    CHECK_EQ(how, TRS_HOW_HELD, "held");
                }
                break;
            case TRS_EFF_ASIS:
                got = trs_effective(r, 1, 0xFFFFFFFFUL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, def, "the reads' not-found is the default");
                CHECK_EQ(how, TRS_HOW_DEFAULT, "the default's how");
                got = trs_effective(r, 1, 3UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 3, "another value is as set");
                break;
            case TRS_EFF_LOW:
                if (v != NULL && v->Lo > 0UL) {
                    got = trs_effective(r, 1, v->Lo - 1UL, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, v->Lo, "below the bottom is the bottom");
                    CHECK_EQ(how, TRS_HOW_HELD, "held");
                }
                break;
            case TRS_EFF_SHARE:
                got = trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 1, "zero is no sharing");
                CHECK_EQ(how, TRS_HOW_HELD, "held");
                got = trs_effective(r, 1, 0xFFFFFFFFUL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, def, "not found is the default");
                if (v != NULL && v->Hi < 0xFFFFFFFFUL) {
                    got = trs_effective(r, 1, v->Hi + 1UL, TRS_NO_HOLD, &how);
                    CHECK_EQ(got, v->Hi, "above the top is the top");
                }
                break;
            case TRS_EFF_RING:
                got = trs_effective(r, 1, 256UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 256, "the small ring");
                got = trs_effective(r, 1, 1024UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 1024, "the large ring");
                got = trs_effective(r, 1, 300UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 1024, "another size is the large ring");
                CHECK_EQ(how, TRS_HOW_HELD, "held");
                break;
            case TRS_EFF_LOW2:
                got = trs_effective(r, 1, 7UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 3, "the low two bits");
                CHECK_EQ(how, TRS_HOW_HELD, "held");
                got = trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how);
                CHECK_EQ(got, 2, "as set in the two bits");
                break;
            default:
                break;
            }
        }
    }

    /* A held value bounds even one that would be as set. */
    {
        const TRS_ROW *r = by_effect(TRS_EFF_ASIS);

        CHECK(r != NULL, "a row whose value is as set");
        if (r != NULL) {
            got = trs_effective(r, 1, 9UL, 4UL, &how);
            CHECK_EQ(got, 4, "held to the bound");
            CHECK_EQ(how, TRS_HOW_HELD, "held");
        }
    }

    /* A value set to 98 SE and ME's reading is the default there. */
    {
        const TRS_ROW *r = trs_row_find("RdcUsbCmRingInterrupt");

        trs_set_nine(0);
        if (r != NULL) {
            got = trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how);
            CHECK_EQ(got, 2, "the ring's 2 on NT");
            trs_set_nine(1);
            got = trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how);
            CHECK_EQ(got, trs_absent_def(r), "the ring's 2 polls there");
            CHECK_EQ(how, TRS_HOW_DEFAULT, "the default's how");
        }
        trs_set_nine(0);
    }

    /* The two rows a value is held to. */
    CHECK(trs_held_by(NULL) == NULL, "no row, no bound");
    {
        const TRS_ROW *one = by_effect(TRS_EFF_ONE);

        if (one != NULL) {
            CHECK(trs_held_by(one) == NULL, "a row without a bound says so");
        }
    }
    {
        const TRS_ROW *a = trs_row_find("RdcUsbPollActiveMs");
        const TRS_ROW *b = trs_row_find("RdcUsbPollIdleMs");

        if (a != NULL && b != NULL) {
            CHECK(trs_held_by(a) == b, "the poll's active is held to idle");
        }
    }
}

/* ---- what a change takes -------------------------------------------------- */

static int count_of(const char *hay, const char *word)
{
    int n = 0;
    const char *p = hay;

    while ((p = strstr(p, word)) != NULL) {
        n++;
        p += strlen(word);
    }
    return n;
}

static void test_apply(void)
{
    TRS_SUM s;
    char out[1024];
    int i;

    for (i = 0; i < trs_row_count(); i++) {
        const TRS_ROW *r = trs_row_at(i);

        if (r->Apply == TRS_AP_NOW) {
            CHECK_EQ(trs_apply(r, 1), TRS_AP_NOW, "the printer monitor reads when used");
            CHECK_EQ(trs_apply(r, 0), TRS_AP_NOW, "the printer monitor reads when used");
        } else if (r->Apply == TRS_AP_REPLUG) {
            CHECK_EQ(trs_apply(r, 1), TRS_AP_REPLUG, "a replug row on NT");
            CHECK_EQ(trs_apply(r, 0), TRS_AP_REPLUG, "a replug row on 9x");
        } else {
            CHECK_EQ(trs_apply(r, 1), r->Apply, "a row on NT");
            CHECK_EQ(trs_apply(r, 0), TRS_AP_BOOT, "every row but replug on 9x");
        }
    }
    CHECK_EQ(trs_apply(NULL, 1), TRS_AP_BOOT, "no row is a restart");

    trs_sum_init(&s);
    CHECK_EQ(s.Restart, 0, "nothing to restart");
    CHECK_EQ(s.Replug, 0, "nothing to replug");
    CHECK_EQ(s.CycleAll, 1, "cycling can stand for a restart");

    {
        const TRS_ROW *force = trs_row_find("RdcUsbForceBulkOnly");
        const TRS_ROW *own = trs_row_find("RdcUsbBulkOnlyOwnId");
        const TRS_ROW *silent = trs_row_find("RdcUsbSilentInstall");

        CHECK(force != NULL && own != NULL && silent != NULL,
              "the rows a change is summed from");
        if (force != NULL && own != NULL && silent != NULL) {
            trs_sum_add(&s, force, 1);
            CHECK_EQ(s.Restart, 0, "a replug row does not restart");
            CHECK_EQ(s.Replug, TRS_REPLUG_FORCE, "the force's replug");
            trs_sum_add(&s, own, 1);
            CHECK_EQ(s.Replug, TRS_REPLUG_FORCE | TRS_REPLUG_OWN_ID,
                     "both replug values");
            trs_sum_add(&s, silent, 1);
            CHECK_EQ(s.Restart, 1, "a restart row restarts");
            CHECK(strstr(s.Names, "RdcUsbSilentInstall") != NULL,
                  "the row is named");
            trs_sum_add(&s, silent, 1);
            CHECK_EQ(count_of(s.Names, "RdcUsbSilentInstall"), 1,
                     "a row is named once");
        }
    }

    trs_sum_text(&s, 1, out, sizeof(out));
    CHECK(strstr(out, "Restart Windows") != NULL, "the restart's line");
    CHECK(strstr(out, "plugged in again") != NULL, "the replug's line");
    CHECK(strstr(out, "Disabling and enabling") == NULL,
          "a row that is not cycled hides the alternative");
    trs_sum_text(&s, 0, out, sizeof(out));
    CHECK(strstr(out, "Disabling and enabling") == NULL,
          "the alternative is NT's alone");

    /* A row a Device Manager cycle applies keeps the alternative. */
    {
        const TRS_ROW *cyc = trs_row_find("RdcUsbIntelNoRouteIrq");

        CHECK(cyc != NULL, "the interrupt routing's row");
        if (cyc != NULL) {
            TRS_SUM c;

            trs_sum_init(&c);
            trs_sum_add(&c, cyc, 1);
            CHECK_EQ(c.CycleAll, 1, "every restart change may be cycled");
            trs_sum_text(&c, 1, out, sizeof(out));
            CHECK(strstr(out, "Disabling and enabling") != NULL,
                  "the Device Manager alternative");
            trs_sum_text(&c, 0, out, sizeof(out));
            CHECK(strstr(out, "Disabling and enabling") == NULL,
                  "the alternative is NT's alone, again");
        }
    }

    CHECK_EQ(trs_sum_exit(&s, 1, 1), INST_EXIT_REFUSED, "refused first");
    CHECK_EQ(trs_sum_exit(&s, 0, 1), INST_EXIT_FAILED, "then failed");
    CHECK_EQ(trs_sum_exit(&s, 0, 0), INST_EXIT_STEPS,
             "a replug still to come is steps");
    trs_sum_init(&s);
    CHECK_EQ(trs_sum_exit(&s, 0, 0), INST_EXIT_DONE, "nothing to do");
    trs_sum_add(&s, trs_row_find("RdcUsbSilentInstall"), 1);
    CHECK_EQ(trs_sum_exit(&s, 0, 0), INST_EXIT_RESTART, "a restart");
    trs_sum_add(&s, trs_row_find("RdcUsbForceBulkOnly"), 1);
    CHECK_EQ(trs_sum_exit(&s, 0, 0), INST_EXIT_STEPS,
             "a restart and a replug is the replug's");
}

/* ---- the elevated run's request ------------------------------------------- */

static void test_req(void)
{
    static TRS_CHANGE c[TRS_MAX_CHANGES];
    static TRS_CHANGE back[TRS_MAX_CHANGES];
    static char out[TRS_REQ_BYTES];
    const char *why;
    int n, i;

    memset(c, 0, sizeof(c));
    strcpy(c[0].Name, "RdcUsbSilentInstall");
    strcpy(c[0].Value, "1");
    strcpy(c[1].Name, "RdcUsbForceBulkOnly");
    strcpy(c[1].Value, "0");
    strcpy(c[1].On, "USB\\VID_1234&PID_5678\\A");
    strcpy(c[1].Drv, "SYSTEM\\CurrentControlSet\\Enum\\USB");

    CHECK_EQ(trs_req_make(c, 2, out, sizeof(out)), 1, "a request");
    CHECK(strncmp(out, "RDCUTR32-SET 1\n", 15) == 0, "its header");
    CHECK(strstr(out, "RdcUsbSilentInstall=1\t*\n") != NULL, "* for every");
    CHECK(strstr(out, "END\n") != NULL, "its end");
    n = -1;
    CHECK_EQ(trs_req_parse(out, sizeof(out), back, TRS_MAX_CHANGES, &n), 1,
             "the request reads back");
    CHECK_EQ(n, 2, "two changes");
    CHECK(strcmp(back[0].Name, c[0].Name) == 0, "the first name");
    CHECK(strcmp(back[0].Value, c[0].Value) == 0, "the first value");
    CHECK(back[0].On[0] == '\0', "every device reads back as none");
    CHECK(strcmp(back[1].Name, c[1].Name) == 0, "the second name");
    CHECK(strcmp(back[1].On, c[1].On) == 0, "the second's device");
    CHECK(strcmp(back[1].Drv, c[1].Drv) == 0, "the second's driver key");

    for (i = 0; i < TRS_MAX_CHANGES; i++) {
        memset(&c[i], 0, sizeof(c[i]));
        memset(c[i].Name, 'N', sizeof(c[i].Name) - 1);
        memset(c[i].Value, 'V', sizeof(c[i].Value) - 1);
        memset(c[i].On, 'I', sizeof(c[i].On) - 1);
        memset(c[i].Drv, 'K', sizeof(c[i].Drv) - 1);
        memset(c[i].Dest, 'P', sizeof(c[i].Dest) - 1);
    }
    CHECK(trs_req_make(c, TRS_MAX_CHANGES, out, sizeof(out)), "a full pinned request fits");
    CHECK(trs_req_parse(out, sizeof(out), back, TRS_MAX_CHANGES, &n),
          "a full pinned request reads back");
    CHECK_EQ(n, TRS_MAX_CHANGES, "every destination was read");
    CHECK(memcmp(c, back, sizeof(c)) == 0, "every pin reads back exactly");

    /* An empty request is the header and the end, and reads back. */
    CHECK_EQ(trs_req_make(c, 0, out, sizeof(out)), 1, "a request with nothing");
    n = -1;
    CHECK_EQ(trs_req_parse(out, sizeof(out), back, TRS_MAX_CHANGES, &n), 1,
             "nothing reads back");
    CHECK_EQ(n, 0, "no changes");

    /* Nothing in a field the reader would take as a rule of the form. */
    memset(c, 0, sizeof(c));
    strcpy(c[0].Name, "RdcUsbSilentInstall");
    strcpy(c[0].Value, "1");
    c[0].Name[3] = '\t';
    CHECK_EQ(trs_req_make(c, 1, out, sizeof(out)), 0, "a tab in a name");
    c[0].Name[3] = '=';
    CHECK_EQ(trs_req_make(c, 1, out, sizeof(out)), 0, "an = in a name");
    strcpy(c[0].Name, "RdcUsbSilentInstall");
    strcpy(c[0].Value, "");
    CHECK_EQ(trs_req_make(c, 1, out, sizeof(out)), 0, "no value");
    strcpy(c[0].Value, "1");
    strcpy(c[0].Drv, "a key");
    CHECK_EQ(trs_req_make(c, 1, out, sizeof(out)), 0,
             "a driver key for every device");
    c[0].Drv[0] = '\0';
    CHECK_EQ(trs_req_make(c, TRS_MAX_CHANGES + 1, out, sizeof(out)), 0,
             "more changes than the request holds");
    CHECK_EQ(trs_req_make(c, 1, out, 8), 0, "a buffer too small");

    /* Malformed requests are refused whole. */
    n = -1;
    CHECK_EQ(trs_req_parse("nope\nEND\n", strlen("nope\nEND\n") + 1, back,
                           TRS_MAX_CHANGES, &n), 0, "no header");
    CHECK_EQ(trs_req_parse("RDCUTR32-SET 1\nEND\n",
                           strlen("RDCUTR32-SET 1\nEND\n") + 1, back,
                           TRS_MAX_CHANGES, &n), 1,
             "an empty request reads back");
    CHECK_EQ(n, 0, "with no changes");
    CHECK_EQ(trs_req_parse("RDCUTR32-SET 1\nEND\n",
                           strlen("RDCUTR32-SET 1\nEND\n"),
                           back, TRS_MAX_CHANGES, &n), 0,
             "without its NUL in the count");
    CHECK_EQ(trs_req_parse("RDCUTR32-SET 1\nA=1\t*\n",
                           strlen("RDCUTR32-SET 1\nA=1\t*\n") + 1, back,
                           TRS_MAX_CHANGES, &n), 0, "no end");
    CHECK_EQ(trs_req_parse("RDCUTR32-SET 1\nA=1\t*\nEND\nX",
                           strlen("RDCUTR32-SET 1\nA=1\t*\nEND\nX") + 1, back,
                           TRS_MAX_CHANGES, &n), 0, "past the end");
    CHECK_EQ(trs_req_parse("RDCUTR32-SET 1\nA=1\nEND\n",
                           strlen("RDCUTR32-SET 1\nA=1\nEND\n") + 1, back,
                           TRS_MAX_CHANGES, &n), 0, "a line with no tab");
    CHECK_EQ(trs_req_parse("RDCUTR32-SET 1\nA=1\t*\tkey\nEND\n",
                           strlen("RDCUTR32-SET 1\nA=1\t*\tkey\nEND\n") + 1,
                           back, TRS_MAX_CHANGES, &n), 0,
             "a driver key for every device, read");
    /* One change more than the caller's room. */
    {
        TRS_CHANGE two[2];

        memset(two, 0, sizeof(two));
        strcpy(two[0].Name, "A");
        strcpy(two[0].Value, "1");
        strcpy(two[1].Name, "B");
        strcpy(two[1].Value, "2");
        CHECK_EQ(trs_req_make(two, 2, out, sizeof(out)), 1, "two changes");
        CHECK_EQ(trs_req_parse(out, sizeof(out), back, 1, &n), 0,
                 "more changes than the reader holds");
    }

    /* /set's argument. */
    why = "";
    CHECK_EQ(trs_arg("RdcUsbSilentInstall=1", &c[0], &why), 1, "Name=Value");
    CHECK(strcmp(c[0].Name, "RdcUsbSilentInstall") == 0, "its name");
    CHECK(strcmp(c[0].Value, "1") == 0, "its value");
    why = "";
    CHECK_EQ(trs_arg("no equals", &c[0], &why), 0, "no =");
    CHECK(why[0] != '\0', "the reason");
    why = "";
    CHECK_EQ(trs_arg("=1", &c[0], &why), 0, "no name");
    CHECK_EQ(trs_arg("Name=", &c[0], &why), 0, "no value");
    why = "";
    CHECK_EQ(trs_arg("Name=12\t3", &c[0], &why), 0, "a tab in the value");
}

/* ---- the texts and the window's small answers ---------------------------- */

static void test_texts(void)
{
    TRS_ENV e;
    TRS_ENV a5;
    TRS_RAW raw;
    TRS_RAW own[2];
    char out[512];
    unsigned char d[8];
    const TRS_ROW *r;
    int i;
    int k;
    TR_U32 v;

    env_nt(&e);
    a5 = e;
    a5.Inst.Major = 5UL;
    a5.Inst.Minor = 0UL;
    a5.Inst.PirqController = 1;
    a5.NoRouteW2kListed = 1;

    /* Quick save: the install folder when both are known and made, else
     * the documents, else nowhere. */
    for (i = 0; i < 8; i++) {
        int known = i & 1;
        int made = (i >> 1) & 1;
        int docs = (i >> 2) & 1;
        int want = known && made ? TRS_QS_INSTALL
                                 : (docs ? TRS_QS_DOCS : TRS_QS_NONE);

        CHECK_EQ(trs_qs_where(known, made, docs), want, "where a save goes");
    }
    trs_qs_name(2026, 11, 26, 13, 5, 7, 0, out, sizeof(out));
    CHECK(strcmp(out, "2026-11-26_130507") == 0, "the save's name");
    trs_qs_name(2026, 11, 26, 13, 5, 7, 2, out, sizeof(out));
    CHECK(strcmp(out, "2026-11-26_130507-2") == 0, "the second of a second");
    trs_qs_name(999, 1, 2, 0, 0, 0, 0, out, sizeof(out));
    CHECK(strcmp(out, "0999-01-02_000000") == 0, "the numbers are padded");

    /* The hotkey: its choices, text and what the tool accepts. */
    CHECK(trs_hk_choice(0) == TRS_HK_DEFAULT, "the default hotkey");
    CHECK_EQ(trs_hk_choice(-1), 0, "no choice before the first");
    CHECK_EQ(trs_hk_choice(TRS_HK_CHOICES), 0, "no choice past the last");
    for (i = 0; i < TRS_HK_CHOICES; i++) {
        v = trs_hk_choice(i);
        CHECK(v != 0, "a choice");
        CHECK_EQ(trs_hk_index(v), i, "a choice finds itself");
        CHECK(trs_hk_ok(v) != 0, "a choice the tool accepts");
        for (k = i + 1; k < TRS_HK_CHOICES; k++) {
            CHECK(trs_hk_choice(k) != v, "choices differ");
        }
    }
    CHECK_EQ(trs_hk_index(0), -1, "no key, no choice");
    trs_hk_text(TRS_HK_DEFAULT, out, sizeof(out));
    CHECK(strcmp(out, "Ctrl+Alt+F11") == 0, "the default's text");
    trs_hk_text(0x2UL << 16 | 0x7AUL, out, sizeof(out));
    CHECK(strcmp(out, "Ctrl+F11") == 0, "two keys");
    trs_hk_text(0x3UL << 16 | 0x87UL, out, sizeof(out));
    CHECK(strcmp(out, "Ctrl+Alt+F24") == 0, "the last function key");
    CHECK_EQ(trs_hk_keys(TRS_HK_DEFAULT), 3, "three keys together");
    CHECK_EQ(trs_hk_keys(0x2UL << 16 | 0x7AUL), 2, "two keys together");
    CHECK_EQ(trs_hk_keys(0xFUL << 16 | 0x7AUL), 5, "all four together");
    CHECK_EQ(trs_hk_ok(0x3UL << 16 | 0x7AUL), 1, "Ctrl+Alt+F11 is one");
    CHECK_EQ(trs_hk_ok(0x3UL << 16 | 0x7BUL), 0, "F12 is NT's debugger");
    CHECK_EQ(trs_hk_ok(0x1UL << 16 | 0x7AUL), 1, "Alt+F11 is one");
    CHECK_EQ(trs_hk_ok(0x8UL << 16 | 0x7AUL), 0, "the Windows key is not");
    CHECK_EQ(trs_hk_ok(0x0UL << 16 | 0x7AUL), 0, "no modifier is not");
    CHECK_EQ(trs_hk_ok(0x3UL << 16 | 0x6FUL), 0, "F0 is not a function key");
    CHECK_EQ(trs_hk_ok(0x3UL << 16 | 0x88UL), 0, "past F24 is not");

    /* A PCI id's subsystem. */
    CHECK_EQ(trs_subsys("PCI\\VEN_1B21&DEV_2425&SUBSYS_24251B21", &v), 1,
             "the subsystem");
    CHECK_EQ(v, 0x24251B21UL, "subsystem id and vendor");
    CHECK_EQ(trs_subsys("PCI\\VEN_1B21&DEV_2425&SUBSYS_24251b21&REV_01", &v),
             1, "without case, before the revision");
    CHECK_EQ(trs_subsys("PCI\\VEN_1B21&DEV_2425", &v), 0, "no subsystem");
    CHECK_EQ(trs_subsys("PCI\\VEN_1B21&DEV_2425&SUBSYS_24251B2", &v), 0,
             "a subsystem short of eight digits");
    CHECK_EQ(trs_subsys(NULL, &v), 0, "no id");

    /* The tray's menu. */
    CHECK(trs_tray_item(0) != NULL && strcmp(trs_tray_item(0), "&Open") == 0,
          "the menu's first item");
    CHECK(strcmp(trs_tray_item(3), "-") == 0, "a separator");
    CHECK(strcmp(trs_tray_item(6), "E&xit") == 0, "the menu's last item");
    CHECK(trs_tray_item(7) == NULL, "past the menu");
    CHECK(trs_tray_item(-1) == NULL, "before the menu");

    /* The STOP 0xA5 question. */
    r = trs_row_find("RdcUsbIntelNoRouteIrq");
    CHECK(r != NULL, "the no-route row");
    if (r != NULL) {
        CHECK_EQ(trs_a5_confirm(r, &a5, "0"), 1, "0 on 2000 asks");
        CHECK_EQ(trs_a5_confirm(r, &a5, "1"), 0, "1 does not ask");
        {
            TRS_ENV xp = a5;
            xp.Inst.Minor = 1UL;
            CHECK_EQ(trs_a5_confirm(r, &xp, "0"), 0, "not on XP");
        }
        CHECK_EQ(trs_a5_confirm(r, &e, "0"), 0, "not on 7");
        CHECK_EQ(trs_a5_confirm(r, &a5, "00"), 1, "00 is 0 too");
        CHECK_EQ(trs_a5_confirm(r, &a5, "0x0"), 0, "not a decimal 0");
        CHECK_EQ(trs_a5_confirm(NULL, &a5, "0"), 0, "no row");
        trs_a5_text(out, sizeof(out));
        CHECK(strstr(out, "STOP 0x000000A5") != NULL, "the question's text");
        CHECK_EQ(trs_set_note(r, &a5, "0"), TRS_NOTE_A5, "the note is 0xA5's");
    }
    {
        const TRS_ROW *psw = trs_row_find("RdcUsbIntelPortSwitch");

        if (psw != NULL) {
            CHECK_EQ(trs_set_note(psw, &e, "1"), TRS_NOTE_PSW,
                     "the switch's warning");
            CHECK_EQ(trs_set_note(psw, &e, "zz"), TRS_NOTE_NONE,
                     "a refused value has no note");
            trs_psw_text(1, 0, out, sizeof(out));
            CHECK(strstr(out, "shared connectors") != NULL, "the switch on");
            trs_psw_text(0, 1, out, sizeof(out));
            CHECK(strstr(out, "no working driver") != NULL,
                  "the switch off, no driver");
        }
    }

    /* A raw reading and its text. */
    d[0] = 2;
    d[1] = 0;
    d[2] = 0;
    d[3] = 0;
    trs_raw_from_query(TRS_Q_OK, TRS_REG_DWORD, 4, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_DWORD, "a DWORD");
    CHECK_EQ(raw.Value, 2UL, "its value, little endian");
    d[0] = 1;
    d[4] = 0;
    trs_raw_from_query(TRS_Q_OK, 3, 4, d, &raw);
    CHECK(raw.State == TRS_RAW_DWORD && raw.Value == 1,
          "a 4-byte REG_BINARY is a DWORD");
    trs_raw_from_query(TRS_Q_OK, 3, 3, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_OTHER, "a 3-byte REG_BINARY is other");
    trs_raw_from_query(TRS_Q_OK, 3, 5, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_OTHER, "a 5-byte REG_BINARY is other");
    /* Issue 0125: absent is one number, a refused value another. */
    {
        static const struct { int State; INST_U32 Value; const char *Text; } c[] = {
            { TRS_RAW_ABSENT, 0, "not set (the driver uses 160)" },
            { TRS_RAW_OTHER, 0, "not a number (the driver uses 4000)" },
            { TRS_RAW_DWORD, 4001UL, "4001 (the driver uses its default, 4000)" },
            { TRS_RAW_DWORD, 40UL, "40" }
        };
        TRS_RAW v;
        char t[160];
        int k;

        for (k = 0; k < 4; k++) {
            memset(&v, 0, sizeof(v));
            v.State = c[k].State;
            v.Value = c[k].Value;
            trs_raw_text(trs_row_find("RdcUsbXhciImodInterval250ns"), &v, t, sizeof(t));
            CHECK(strcmp(t, c[k].Text) == 0, t);
        }
    }
    trs_raw_from_query(TRS_Q_NOT_FOUND, 0, 0, NULL, &raw);
    CHECK_EQ(raw.State, TRS_RAW_ABSENT, "not found");
    trs_raw_from_query(TRS_Q_OK, TRS_REG_NONE, 0, NULL, &raw);
    CHECK_EQ(raw.State, TRS_RAW_ABSENT, "none with no data");
    trs_raw_from_query(TRS_Q_MORE_DATA, TRS_REG_DWORD, 4, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_OTHER, "more data");
    trs_raw_from_query(TRS_Q_ERROR, 0, 0, NULL, &raw);
    CHECK_EQ(raw.State, TRS_RAW_UNREAD, "an error");
    d[0] = 'a';
    d[1] = 'u';
    d[2] = 't';
    d[3] = 'o';
    d[4] = 0;
    trs_raw_from_query(TRS_Q_OK, TRS_REG_SZ, 5, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_OTHER, "a string");
    CHECK(raw.IsText != 0, "a string is text");
    CHECK(strcmp(raw.Text, "auto") == 0, "the string's text");

    r = by_effect(TRS_EFF_NONZERO);
    if (r != NULL) {
        raw.State = TRS_RAW_DWORD;
        raw.Value = 5;
        trs_raw_text(r, &raw, out, sizeof(out));
        CHECK(strstr(out, "reads it as") != NULL, "a value read otherwise");
        raw.State = TRS_RAW_ABSENT;
        trs_raw_text(r, &raw, out, sizeof(out));
        CHECK(strncmp(out, "not set", 7) == 0, "not set");
        raw.State = TRS_RAW_UNREAD;
        trs_raw_text(r, &raw, out, sizeof(out));
        CHECK(strcmp(out, "could not be read") == 0, "unread");
        raw.State = TRS_RAW_DWORD;
        raw.Value = 1;
        trs_now_text(r, &raw, NULL, 0, out, sizeof(out));
        CHECK(strstr(out, "(machine-wide)") != NULL, "the machine-wide value");
        own[0] = raw;
        own[1] = raw;
        own[1].Value = 0;
        trs_now_text(r, NULL, own, 2, out, sizeof(out));
        CHECK(strstr(out, "not the same on every controller") != NULL,
              "two controllers that differ");
        own[1] = raw;
        trs_now_text(r, NULL, own, 2, out, sizeof(out));
        CHECK(strstr(out, "not the same") == NULL, "two that agree");
        {
            INST_U32 held[2];

            held[0] = 1;
            held[1] = 0;
            own[0] = raw;
            own[1] = raw;
            own[0].Value = 5;
            own[1].Value = 5;
            trs_now_text_each(r, NULL, own, 2, held, out, sizeof(out));
            CHECK(strstr(out, "not the same") != NULL,
                  "held to different bounds");
        }
    }

    /* A caution's text is complete: no format left in it. */
    for (i = 0; i < trs_row_count(); i++) {
        const TRS_ROW *x = trs_row_at(i);
        const char *c = trs_caution(x);

        if (c == NULL) {
            continue;
        }
        trs_caution_text(x, 1UL, out, sizeof(out));
        CHECK(out[0] != '\0', "a caution has its text");
        CHECK(strstr(out, "%s") == NULL, "no format left in a caution");
        CHECK(strstr(out, "%d") == NULL, "no number format left either");
    }
    CHECK(trs_caution(NULL) == NULL, "no row, no caution");
    trs_caution_text(NULL, 0, out, sizeof(out));
    CHECK(out[0] == '\0', "no row, no caution's text");
}

static void test_keepbot_inf(const char *file, const char *install,
                             INST_U32 expected)
{
    FILE *f = fopen(file, "rb");
    char *inf;
    long length;
    const char *p;
    char line[INST_LINE_CHARS];
    char key[INST_NAME_CHARS];
    char sections[INST_LINE_CHARS];
    char section[INST_NAME_CHARS];
    char field[INST_NAME_CHARS];
    int i;
    int found = 0;

    CHECK(f != NULL, file);
    if (f == NULL) {
        return;
    }
    fseek(f, 0, SEEK_END);
    length = ftell(f);
    rewind(f);
    inf = length > 0 ? (char *)malloc((size_t)length + 1) : NULL;
    CHECK(inf != NULL, file);
    if (inf == NULL) {
        fclose(f);
        return;
    }
    inf[fread(inf, 1, (size_t)length, f)] = '\0';
    fclose(f);

    p = inst_inf_section(inf, install);
    while ((p = inst_inf_line(p, line, sizeof(line))) != NULL) {
        if (!inst_inf_kv(line, key, sizeof(key), sections, sizeof(sections)) ||
            !inst_eq(key, "AddReg")) {
            continue;
        }
        for (i = 0; inst_inf_field(sections, i, section, sizeof(section)); i++) {
            const char *entry = inst_inf_section(inf, section);
            while ((entry = inst_inf_line(entry, line, sizeof(line))) != NULL) {
                if (inst_inf_field(line, 2, field, sizeof(field)) &&
                    inst_eq(field, "RdcUsbResumeKeepBot")) {
                    found++;
                    CHECK(inst_inf_field(line, 3, field, sizeof(field)) &&
                          strtoul(field, NULL, 0) == 0x00010003UL,
                          "Bulk-Only INF DWORD keeps existing values");
                    CHECK(inst_inf_field(line, 4, field, sizeof(field)), install);
                    CHECK_EQ(strtoul(field, NULL, 0), expected, install);
                }
            }
        }
    }
    CHECK_EQ(found, 1, install);
    free(inf);
}

static void test_keepbot_defaults(void)
{
    static const struct {
        const char *Name;
        int Nt;
        INST_U32 Major;
        INST_U32 Minor;
        int Arch;
        INST_U32 Expected;
    } systems[] = {
        { "Windows 95",    0, 4UL, 0UL,  INST_ARCH_X86, 0UL },
        { "Windows 98 SE", 0, 4UL, 10UL, INST_ARCH_X86, 0UL },
        { "Windows ME",    0, 4UL, 90UL, INST_ARCH_X86, 0UL },
        { "Windows NT 3.51", 1, 3UL, 51UL, INST_ARCH_X86, 1UL },
        { "Windows NT 4.0",  1, 4UL, 0UL,  INST_ARCH_X86, 1UL },
        { "Windows 2000",  1, 5UL, 0UL,  INST_ARCH_X86, 1UL },
        { "Windows XP",    1, 5UL, 1UL,  INST_ARCH_X86, 2UL },
        { "Windows XP x64",1, 5UL, 2UL,  INST_ARCH_AMD64, 2UL },
        { "Windows Vista", 1, 6UL, 0UL,  INST_ARCH_X86, 2UL },
        { "Windows 7",     1, 6UL, 1UL,  INST_ARCH_AMD64, 2UL },
        { "Windows 8",     1, 6UL, 2UL,  INST_ARCH_X86, 2UL },
        { "Windows 8.1",   1, 6UL, 3UL,  INST_ARCH_AMD64, 2UL },
        { "Windows 10",    1, 10UL, 0UL, INST_ARCH_AMD64, 2UL }
    };
    const char *name = "RdcUsbResumeKeepBot";
    const TRS_ROW *row = trs_row_find(name);
    int index = inst_value_find(name);
    INST_VNOW now;
    unsigned int i;

    CHECK(row != NULL && index >= 0, "Setup and Tree have the Bulk-Only row");
    if (row == NULL || index < 0) {
        return;
    }
    memset(&now, 0, sizeof(now));
    for (i = 0; i < sizeof(systems) / sizeof(systems[0]); i++) {
        INST_ENV env;
        INST_U32 def = ~0UL;
        char what[100];
        int how;

        memset(&env, 0, sizeof(env));
        env.Nt = systems[i].Nt;
        env.Major = systems[i].Major;
        env.Minor = systems[i].Minor;
        env.Arch = systems[i].Arch;
        env.AnyXhci = 1;
        sprintf(what, "Bulk-Only keep default on %s", systems[i].Name);
        CHECK(inst_value_default_env(index, NULL, &env, &def), what);
        CHECK_EQ(def, systems[i].Expected, what);
        trs_set_system(&env);
        CHECK_EQ(trs_absent_def(row), systems[i].Expected, what);
        CHECK_EQ(trs_install_def(row), systems[i].Expected, what);
        CHECK_EQ(trs_effective(row, 1, 0UL, 0UL, &how), 0UL,
                 "Tree respects a stored off value");
        CHECK_EQ(inst_keepbot_seed(env.Nt, 1, 0, 0, &now, 1), env.Nt,
                 "Setup seeds only on NT with no value");
    }

    CHECK(!inst_keepbot_seed(1, 1, 0, 1, &now, 1),
          "Setup preserves an existing machine-wide zero");
    now.State = 1;
    CHECK(!inst_keepbot_seed(1, 1, 0, 0, &now, 1),
          "Setup preserves an existing controller zero");
    CHECK(!inst_keepbot_seed_all(1, &now, 1),
          "Setup preserves an existing zero on a disconnected controller");
}

/* Setup turns the silent install on by itself where Windows' list has USB
 * disks already, and never over a value found. */
static void test_silent_proposal(void)
{
    static const unsigned char disk[4] = { 0xC3, 0x08, 0x06, 0x50 };
    static const unsigned char single[4] = { 0x83, 0x08, 0x06, 0x50 };
    static const unsigned char any[4] = { 0x80, 0x08, 0x00, 0x00 };
    static const unsigned char parts[4] = { 0x43, 0x08, 0x06, 0x50 };
    static const unsigned char uas[4] = { 0xC3, 0x08, 0x06, 0x62 };
    static const unsigned char floppy[4] = { 0xC3, 0x08, 0x04, 0x00 };
    static const unsigned char hub[4] = { 0x80, 0x09, 0x00, 0x00 };
    static const unsigned char mouse[4] = { 0x43, 0x03, 0x01, 0x02 };

    CHECK(inst_silent_disk_entry(disk, 4) && inst_silent_disk_entry(single, 4) &&
          inst_silent_disk_entry(any, 4), "entries a flash drive matches");
    CHECK(!inst_silent_disk_entry(parts, 4) && !inst_silent_disk_entry(uas, 4) &&
          !inst_silent_disk_entry(floppy, 4) && !inst_silent_disk_entry(hub, 4) &&
          !inst_silent_disk_entry(mouse, 4) && !inst_silent_disk_entry(disk, 3) &&
          !inst_silent_disk_entry(NULL, 0), "entries it does not match");
    CHECK(inst_silent_propose(0, 1, 0, 0, 1), "on at a first install with the list");
    CHECK(!inst_silent_propose(0, 0, 0, 0, 1), "off without the entry");
    CHECK(!inst_silent_propose(1, 1, 0, 0, 1), "never on NT");
    CHECK(!inst_silent_propose(0, 1, 1, 0, 1), "never at an update");
    CHECK(!inst_silent_propose(0, 1, 0, 1, 1) &&
          !inst_silent_propose(0, 1, 0, -1, 1),
          "a machine-wide value, 0 too, or one not read is kept");
    CHECK(!inst_silent_propose(0, 1, 0, 0, 0), "a controller's own value is kept");
}

static void test_xhci_start_settings(void)
{
    static const char *const names[] = {
        "RdcUsbXhciPacketAlign", "RdcUsbXhciDoorbellReadback"
    };
    TRS_ENV env;
    INST_U32 choices[4] = { 0, 0, 0, 0 };
    unsigned int i;
    int how;

    memset(&env, 0, sizeof(env));
    env.Inst.Nt = 1;
    env.Inst.Major = 5;
    env.Inst.AnyXhci = 1;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        const TRS_ROW *r = trs_row_find(names[i]);

        CHECK(r != NULL, names[i]);
        if (r == NULL) {
            continue;
        }
        CHECK_EQ(trs_is_range(r), 0, "xHCI start setting is a list");
        CHECK(r->Note == NULL, "xHCI start setting has no caution");
        CHECK_EQ(trs_choices(r, &env, 0, choices, 4), 3,
                 "off, the listed uPD controllers and every controller offered");
        CHECK_EQ(choices[0], 0, "off is value zero");
        CHECK_EQ(choices[1], 1, "the listed uPD controllers is value one");
        CHECK_EQ(choices[2], 2, "every controller is value two");
        CHECK(r->Apply == TRS_AP_CTRL, "xHCI start setting applies on restart");
        CHECK(trs_row_binary_ok(r), "Windows 95 INF writes four binary bytes");
        CHECK_EQ(trs_absent_def(r), 1, "enabled when absent");
        CHECK_EQ(trs_install_def(r), 1, "enabled at install");
        CHECK_EQ(trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how), 0, "zero disables");
        CHECK_EQ(trs_effective(r, 1, 1UL, TRS_NO_HOLD, &how), 1,
                 "one is the listed uPD controllers");
        CHECK_EQ(trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how), 2,
                 "two is every controller");
        CHECK_EQ(trs_effective(r, 1, 3UL, TRS_NO_HOLD, &how), 1,
                 "another value is the default");
    }
}

static void test_usb2_flap_settings(void)
{
    static const struct {
        const char *Name;
        INST_U32 Default;
        INST_U32 Lo;
        INST_U32 Hi;
    } rows[] = {
        { "RdcUsbUsb2FlapGuard", 1UL, 0UL, 1UL },
        { "RdcUsbUsb2FlapCount", 6UL, 3UL, 50UL },
        { "RdcUsbUsb2FlapWindowMs", 10000UL, 1000UL, 120000UL },
        { "RdcUsbUsb2FlapBackoffMs", 60000UL, 5000UL, 3600000UL }
    };
    unsigned int i;
    int how;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        const TRS_ROW *r = trs_row_find(rows[i].Name);
        CHECK(r != NULL, rows[i].Name);
        if (r == NULL) {
            continue;
        }
        CHECK_EQ(r->Tab, TRS_TAB_USB, "USB 2 settings are on the USB tab");
        CHECK_EQ(r->View, TRS_VIEW_ADV, "USB 2 settings are advanced");
        CHECK_EQ(r->Apply, TRS_AP_CTRL, "USB 2 settings apply on restart");
        CHECK_EQ(trs_absent_def(r), rows[i].Default, "USB 2 absent default");
        CHECK_EQ(trs_install_def(r), rows[i].Default, "USB 2 INF default");
        CHECK_EQ(trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how), rows[i].Lo,
                 "USB 2 setting at zero");
        CHECK_EQ(trs_effective(r, 1, rows[i].Default, TRS_NO_HOLD, &how),
                 rows[i].Default, "USB 2 setting inside its range");
        CHECK_EQ(trs_effective(r, 1, 0xFFFFFFFFUL, TRS_NO_HOLD, &how),
                 rows[i].Hi, "USB 2 setting above its normal range");
    }
}

/* Design record 0249: RdcUsbUasMaxRequestKB, the UAS driver's request size
 * on 98 SE and ME, in the Settings window: one value in Services\RdcUsb,
 * its five sizes, any other value read as 64 (as rdc-usb-function-drivers
 * 0.1.4.0 reads it), greyed elsewhere, and never Setup's. */
static void test_uas_request(void)
{
    static const INST_U32 picks[] = { 64UL, 128UL, 256UL, 512UL, 1024UL };
    const TRS_ROW *r = trs_row_find("RdcUsbUasMaxRequestKB");
    const INST_VALUE *v;
    TRS_ENV se;
    TRS_ENV me;
    TRS_ENV xp;
    TRS_ENV none;
    TRS_RAW raw;
    INST_U32 vals[32];
    unsigned char d[4];
    char out[160];
    const char *why;
    int how;
    int n;
    int i;
    int k;

    CHECK(r != NULL, "the request size has a row");
    if (r == NULL) {
        return;
    }
    v = trs_value(r);
    CHECK(v != NULL, "the row is a value of Setup's table");
    if (v == NULL) {
        return;
    }
    CHECK_EQ(r->Tab, TRS_TAB_USB, "on the USB tab");
    CHECK_EQ(r->View, TRS_VIEW_ADV, "an advanced row");
    CHECK_EQ(r->Apply, TRS_AP_REPLUG, "read when the drive starts");
    CHECK_EQ(trs_apply(r, 0), TRS_AP_REPLUG,
             "98 SE and ME: plugged in again, not only a restart");
    CHECK_EQ(r->Effect, TRS_EFF_RANGE, "picks, else the default");
    CHECK_EQ(trs_absent_def(r), 64UL, "64 when none is set");
    CHECK_EQ(trs_install_def(r), 64UL, "64 as rdcuas.inf writes it");
    CHECK_EQ(v->Loc, INST_LOC_UAS_MW, "Services\\RdcUsb alone");
    CHECK(INST_LOC_TREE_ONLY(v->Loc), "the Tree's alone, not Setup's");
    CHECK_EQ(v->Apply, INST_APPLY_9X_XHCI, "98 SE and ME with xHCI");
    CHECK_EQ(trs_loc(r), TRS_LOC_MACHINE, "the machine key's place");
    CHECK_EQ(trs_scoped(r), 0, "no Applies to: one value for every drive");
    for (k = 0, i = 0; i < trs_row_count(); i++) {
        if (trs_loc(trs_row_at(i)) == TRS_LOC_MACHINE) {
            k++;
        }
    }
    CHECK_EQ(k, 1, "the machine place is the UAS request size's alone, "
                   "so its summary path names no other row");
    CHECK(v->Group != NULL && strcmp(v->Group, INST_G_UASMW) == 0,
          "under its own header");
    CHECK(strlen(r->Name) <= (size_t)TRS_NAME_MAX, "the heading holds it");

    /* Setup's uninstall still removes it by name (record 0240), and
     * Setup's /set does not take it. */
    for (k = 0, i = 0; i < instClassMwValueCount; i++) {
        if (inst_eq(instClassMwValues[i], r->Name)) {
            k = 1;
        }
    }
    CHECK(k, "the uninstall's list keeps it");
    {
        int idx = -1;
        INST_U32 val = 0;
        CHECK_EQ(inst_value_set("RdcUsbUasMaxRequestKB=128", &idx, &val), 0,
                 "Setup's /set refuses it");
    }
    {
        /* Setup's /list names no Tree-only value, this one included,
         * found by name or by every value. */
        static char list[65536];
        INST_ENV nine;
        memset(&nine, 0, sizeof(nine));
        nine.Major = 4UL;
        nine.Minor = 10UL;
        nine.Arch = INST_ARCH_X86;
        nine.AnyXhci = 1;
        (void)inst_settings_list("", &nine, NULL, list, sizeof(list));
        CHECK(strstr(list, "RdcUsbUasMaxRequestKB") == NULL,
              "Setup's /list leaves it out");
        CHECK(strstr(list, "RdcUsbForceBulkOnly") != NULL,
              "Setup's /list still lists the others");
        (void)inst_settings_list("UasMaxRequest", &nine, NULL, list,
                                 sizeof(list));
        CHECK(strstr(list, "RdcUsbUasMaxRequestKB") == NULL,
              "nor when it is searched for");
    }

    memset(&se, 0, sizeof(se));
    se.Inst.Nt = 0;
    se.Inst.Major = 4UL;
    se.Inst.Minor = 10UL;
    se.Inst.Arch = INST_ARCH_X86;
    se.Inst.AnyXhci = 1;
    me = se;
    me.Inst.Minor = 90UL;
    none = se;
    none.Inst.AnyXhci = 0;
    env_nt(&xp);
    xp.Inst.Major = 5UL;
    xp.Inst.Minor = 1UL;

    CHECK_EQ(trs_state(r, &se), TRS_SHOW, "98 SE: shown");
    CHECK_EQ(trs_state(r, &me), TRS_SHOW, "ME: shown");
    CHECK_EQ(trs_state(r, &xp), TRS_GREY, "XP: greyed, another system's");
    CHECK_EQ(trs_state(r, &none), TRS_HIDE, "no xHCI controller: not shown");
    {
        /* Windows 98 First Edition is 4.10 too: the driver reads the value
         * on its own route on every Windows 98 (design record 0249). */
        TRS_ENV fe = se;
        TRS_ENV w95 = se;
        TRS_ENV nt4;
        fe.Inst.Minor = 10UL;
        CHECK_EQ(trs_state(r, &fe), TRS_SHOW, "98 First Edition: shown");
        w95.Inst.Minor = 0UL;
        CHECK_EQ(trs_state(r, &w95), TRS_HIDE,
                 "Windows 95: not shown, no rdcuas.sys there");
        CHECK(!trs_parse(r, &w95, "128", out, sizeof(out), &why),
              "not written on Windows 95");
        nt4 = xp;
        nt4.Inst.Major = 4UL;
        nt4.Inst.Minor = 0UL;
        CHECK_EQ(trs_state(r, &nt4), TRS_HIDE,
                 "NT 4.0: not shown, no rdcuas.sys there");
    }
    {
        /* The summary names the request size alone, never
         * RdcUsbForceBulkOnly (TRS_REPLUG_FORCE). */
        TRS_SUM sum;
        char said[1024];
        trs_sum_init(&sum);
        trs_sum_add(&sum, r, 0);
        trs_sum_text(&sum, 0, said, sizeof(said));
        CHECK(strstr(said, "RdcUsbUasMaxRequestKB takes effect when the "
                           "drive is plugged in again.") != NULL,
              "the replug summary names the request size");
        CHECK(strstr(said, "RdcUsbForceBulkOnly") == NULL,
              "and not RdcUsbForceBulkOnly");
        CHECK_EQ(sum.Restart, 0, "no restart asked of 98 for it");
        CHECK((sum.Replug & TRS_REPLUG_FORCE) == 0, "no Bulk-Only flag");
        trs_sum_add(&sum, trs_row_find("RdcUsbUasFastReset"), 0);
        trs_sum_text(&sum, 0, said, sizeof(said));
        CHECK(strstr(said, "RdcUsbUasMaxRequestKB and RdcUsbUasFastReset "
                           "take effect") != NULL,
              "named with a drive's own value");
    }
    CHECK(trs_only(r, &xp) != NULL &&
          strcmp(trs_only(r, &xp), "Windows 98 and ME only") == 0,
          "a greyed row says whose it is: every Windows 98 and ME");
    CHECK(trs_only(trs_row_find("RdcUsbSilentInstall"), &xp) != NULL &&
          strcmp(trs_only(trs_row_find("RdcUsbSilentInstall"), &xp),
                 "Windows 98 SE and ME only") == 0,
          "the other 98 rows keep their words");
    CHECK_EQ(trs_listed(r, &se, 0, ""), 0, "hidden without the box");
    CHECK_EQ(trs_listed(r, &se, 1, ""), 1, "listed with the box");
    CHECK_EQ(trs_listed(r, &se, 0, "request"), 1, "Find reaches it");

    CHECK_EQ(trs_is_range(r), 0, "a list of picks, not a number box");
    n = trs_choices(r, &se, 0, vals, 32);
    CHECK_EQ(n, 5, "five sizes offered");
    for (i = 0; i < n && i < 5; i++) {
        CHECK_EQ(vals[i], picks[i], "the sizes in order");
    }
    trs_value_text(r, 64UL, out, sizeof(out));
    CHECK(strcmp(out, "64 - the default") == 0, "64 named the default");
    trs_value_text(r, 512UL, out, sizeof(out));
    CHECK(strcmp(out, "512") == 0, "a size as itself");

    for (i = 0; i < 5; i++) {
        char text[16];
        sprintf(text, "%lu", (unsigned long)picks[i]);
        CHECK(trs_parse(r, &se, text, out, sizeof(out), &why) &&
              strcmp(out, text) == 0, "each size is taken");
        CHECK_EQ(trs_effective(r, 1, picks[i], TRS_NO_HOLD, &how), picks[i],
                 "each size as set");
        CHECK_EQ(how, TRS_HOW_AS_SET, "as set");
    }
    CHECK(trs_parse(r, &se, "default", out, sizeof(out), &why) &&
          strcmp(out, "64") == 0, "default is 64");
    CHECK(!trs_parse(r, &se, "100", out, sizeof(out), &why),
          "a size the driver does not take is refused");
    CHECK(!trs_parse(r, &se, "2048", out, sizeof(out), &why),
          "above the largest is refused");
    CHECK(!trs_parse(r, &se, "0", out, sizeof(out), &why), "0 is refused");
    CHECK(!trs_parse(r, &xp, "128", out, sizeof(out), &why),
          "not written on XP, where nothing reads it");
    CHECK(!trs_parse(r, &none, "128", out, sizeof(out), &why),
          "not written with no xHCI controller");
    CHECK_EQ(trs_effective(r, 1, 0UL, TRS_NO_HOLD, &how), 64UL,
             "0 reads as 64");
    CHECK_EQ(how, TRS_HOW_DEFAULT, "0 is the default");
    CHECK_EQ(trs_effective(r, 1, 100UL, TRS_NO_HOLD, &how), 64UL,
             "100 reads as 64");
    CHECK_EQ(trs_effective(r, 1, 2048UL, TRS_NO_HOLD, &how), 64UL,
             "2048 reads as 64");
    CHECK_EQ(how, TRS_HOW_DEFAULT, "a size it does not take is the default");
    CHECK_EQ(trs_effective(r, 0, 0UL, TRS_NO_HOLD, &how), 64UL,
             "none set reads as 64");

    /* The 98 SE and ME INF writes it as four bytes of REG_BINARY, which
     * the driver reads as the number. */
    d[0] = 0x00;
    d[1] = 0x01;
    d[2] = 0x00;
    d[3] = 0x00;
    trs_raw_from_query_row(r, TRS_Q_OK, TRS_REG_BINARY, 4, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_DWORD, "four binary bytes are a number");
    CHECK_EQ(raw.Value, 256UL, "little endian");
    trs_raw_from_query_row(r, TRS_Q_OK, TRS_REG_BINARY, 3, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_OTHER, "three binary bytes are not");
    trs_raw_from_query_row(r, TRS_Q_OK, TRS_REG_DWORD, 4, d, &raw);
    CHECK_EQ(raw.Value, 256UL, "a DWORD as before");
    CHECK(trs_row_find("RdcUsbForceBulkOnly") != NULL,
          "another row to read with");
    trs_raw_from_query_row(trs_row_find("RdcUsbForceBulkOnly"), TRS_Q_OK,
                           TRS_REG_BINARY, 4, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_DWORD,
             "another xHCI row's four binary bytes are a number too");
    trs_raw_from_query_row(NULL, TRS_Q_OK, TRS_REG_BINARY, 4, d, &raw);
    CHECK_EQ(raw.State, TRS_RAW_OTHER, "no row, no binary number");
    {
        /* Rows whose consumer takes only a REG_DWORD (design record
         * 0252): the binary is another type, so Apply writes a DWORD and
         * the read-back after that write is a DWORD. */
        static const char *const only[] = {
            "RdcUsbPrinterResetOnCancel",
            "RdcUsbNetMtu",
            "RdcUsbNetWaitSeconds",
            "RdcUsbLendKeyboard",
            "RdcUsbBootLateWaitS",
            "RdcUsbPfwNhiLine",
            "RdcUsbMarkRestart", "RdcUsbMarkLogBytes",
            "RdcUsbCmBridgeReq", "RdcUsbCmTunnelBridge",
            "MaximumTransferLength"
        };
        const TRS_ROW *x = trs_row_find("RdcUsbForceBulkOnly");
        unsigned char one[4];
        TRS_RAW w;
        size_t k;
        int dwonly = 0;

        one[0] = 1;
        one[1] = 0;
        one[2] = 0;
        one[3] = 0;
        trs_raw_from_query_row(x, TRS_Q_OK, TRS_REG_BINARY, 4, one, &raw);
        CHECK(trs_row_binary_ok(x), "an xHCI row takes binary");
        CHECK(trs_raw_holds(&raw, 1UL),
              "an equal binary value skips the write on an xHCI row");
        for (k = 0; k < sizeof(only) / sizeof(only[0]); k++) {
            const TRS_ROW *o = trs_row_find(only[k]);

            CHECK(o != NULL, "the DWORD-only row exists");
            if (o == NULL) {
                continue;
            }
            CHECK(!trs_row_binary_ok(o), "the row takes a DWORD only");
            trs_raw_from_query_row(o, TRS_Q_OK, TRS_REG_BINARY, 4, one, &w);
            CHECK_EQ(w.State, TRS_RAW_OTHER, "its binary is another type");
            CHECK(!trs_raw_holds(&w, 1UL),
                  "the same bytes force a write on a DWORD-only row");
            if (strcmp(only[k], "RdcUsbCmTunnelBridge") != 0) {
                /* (the text row's own read-back is its text, not a number) */
                trs_raw_from_query_row(o, TRS_Q_OK, TRS_REG_DWORD, 4, one,
                                       &w);
                CHECK(trs_raw_holds(&w, 1UL),
                      "a DWORD reads back as the number");
            }
            trs_raw_from_query_row(o, TRS_Q_OK, TRS_REG_BINARY, 4, one, &w);
            CHECK(!trs_raw_holds(&w, 1UL), "a binary never verifies a write");
        }
        /* The allow list is every row of the table but the DWORD-only rows: a row
         * added later takes a DWORD only until it is listed with its
         * consumer. */
        for (k = 0; k < (size_t)trs_row_count(); k++) {
            const TRS_ROW *o = trs_row_at((int)k);
            size_t j;
            int listed = 0;

            for (j = 0; j < sizeof(only) / sizeof(only[0]); j++) {
                if (strcmp(o->Name, only[j]) == 0) {
                    listed = 1;
                }
            }
            CHECK(trs_row_binary_ok(o) == !listed,
                  "a row takes binary unless its reader takes DWORD only");
            if (!trs_row_binary_ok(o)) {
                dwonly++;
            }
        }
        CHECK(trs_stage_same(trs_row_find("RdcUsbSilentInstall"), 1, "0"),
              "an Off that already holds is dropped");
        CHECK(!trs_stage_same(trs_row_find("RdcUsbSilentInstall"), 1, "1"),
              "an explicit On stays staged, so the list is repaired");
        CHECK(trs_stage_same(trs_row_find("RdcUsbForceBulkOnly"), 1, "1"),
              "another row's equal value is dropped");
        CHECK(!trs_stage_same(trs_row_find("RdcUsbForceBulkOnly"), 0, "1"),
              "a different value stays staged");
        CHECK_EQ(dwonly, 11, "the non-binary rows stay unpromoted");
    }
    trs_raw_from_query_row(r, TRS_Q_NOT_FOUND, 0, 0, NULL, &raw);
    CHECK_EQ(raw.State, TRS_RAW_ABSENT, "not found");
}

static void test_audit_rows(void)
{
    TRS_ENV e;
    const TRS_ROW *r;
    TRS_RAW own, machine;
    char out[32];
    const char *why;
    int how;

    env_nt(&e);
    e.Inst.AnyXhci = 1;
    e.Inst.CmNhi = 1;
    r = trs_row_find("RdcUsbXhciCommandTimeoutMs");
    CHECK(trs_parse(r, &e, "60000", out, sizeof(out), &why), "timeout maximum");
    CHECK(!trs_parse(r, &e, "999", out, sizeof(out), &why), "timeout minimum");
    CHECK_EQ(trs_effective(r, 1, 60001, TRS_NO_HOLD, &how), 5000, "timeout fallback");
    r = trs_row_find("RdcUsbCmNet");
    CHECK(trs_parse(r, &e, "1", out, sizeof(out), &why), "CM network on");
    CHECK(!trs_parse(r, &e, "2", out, sizeof(out), &why), "no NT native client");
    CHECK_EQ(trs_loc(trs_row_find("cm:RdcUsbInterruptMode")), TRS_LOC_CM_MACHINE,
             "CM has a separate machine input");
    CHECK(trs_matches(trs_row_find("cm:RdcUsbInterruptMode"), "cm:rdcusbin"),
          "show finds the qualified CM row");
    CHECK(trs_hosted_uas_ids("USB\\Class_08&SubClass_06&Prot_62\0USB\\Class_08\0"),
          "hosted storage has the UAS protocol");
    CHECK(trs_hosted_uas_ids("USB\\Class_08\0USB\\Class_08&SubClass_05&Prot_62\0"),
          "hosted UAS protocol can follow the generic ID");
    CHECK(!trs_hosted_uas_ids("USB\\Class_08&SubClass_06&Prot_50\0USB\\Class_08\0"),
          "hosted Bulk-Only device never takes UAS settings");
    CHECK_EQ(trs_loc(trs_row_find("RdcUsbInterruptMode")), TRS_LOC_DRIVER,
             "xHCI retains its driver route");
    r = trs_row_find("RdcUsbBootLateWaitS");
    CHECK_EQ(trs_state(r, &e), TRS_HIDE, "no installed boot driver");
    e.Boot = 1;
    CHECK(trs_parse(r, &e, "default", out, sizeof(out), &why), "installed boot control");
    CHECK(strcmp(out, "300") == 0, "wait defaults to 300");
    CHECK_EQ(trs_effective(r, 1, 3601, TRS_NO_HOLD, &how), 3600, "wait caps at 3600");
    e.Adapters = 1;
    r = trs_row_find("RdcUsbNetMtu");
    CHECK(trs_parse(r, &e, "65522", out, sizeof(out), &why), "MTU maximum");
    CHECK(!trs_parse(r, &e, "1499", out, sizeof(out), &why), "MTU minimum");

    memset(&own, 0, sizeof(own));
    own.State = TRS_RAW_OTHER;
    own.IsText = 1;
    strcpy(own.Text, "9000");
    trs_adapter_number(&own);
    CHECK_EQ(own.Value, 9000, "NDIS string takes numeric form");
    CHECK_EQ(own.State, TRS_RAW_DWORD, "numeric NDIS reading");
    trs_adapter_number(&own);
    CHECK_EQ(own.State, TRS_RAW_OTHER, "actual DWORD excluded for this route");

    r = trs_row_find("uas:RdcUsbUasMaxRequestKB");
    CHECK_EQ(trs_loc(r), TRS_LOC_UAS_FIELD, "request hardware override");
    CHECK_EQ(trs_state(r, &e), TRS_HIDE, "request override is for 9x");
    machine = own;
    machine.State = TRS_RAW_DWORD;
    machine.Value = 512;
    own.State = TRS_RAW_ABSENT;
    trs_field_fallback(&own, &machine);
    CHECK_EQ(own.Value, 512, "absent hardware falls back to machine");
    own.Value = 128;
    trs_field_fallback(&own, &machine);
    CHECK_EQ(own.Value, 128, "hardware wins over machine");
    own.State = TRS_RAW_OTHER;
    trs_field_fallback(&own, &machine);
    CHECK_EQ(own.State, TRS_RAW_OTHER, "wrong hardware type blocks machine");

    r = trs_row_find("RdcUsbUasMaxPieceKB");
    CHECK_EQ(trs_effective(r, 1, 0, TRS_NO_HOLD, &how), 0, "zero follows request ceiling");
    CHECK_EQ(trs_effective(r, 1, 3, TRS_NO_HOLD, &how), 4, "piece floor");
    CHECK_EQ(trs_effective(r, 1, 19, TRS_NO_HOLD, &how), 16, "piece alignment");
    CHECK_EQ(trs_effective(r, 1, 68, TRS_NO_HOLD, &how), 64, "piece ceiling");
    CHECK(trs_row_find("RdcUsbQemuInject") == NULL, "QEMU input is report only");
    CHECK(trs_row_find("RdcUsbEhciSystemOwn") == NULL, "installer marker is report only");
}

static void test_legacy_class_rows(void)
{
    TRS_ENV e;
    const TRS_ROW *r;
    char canon[TRS_VAL_CHARS];
    const char *why;
    int how;

    memset(&e, 0, sizeof(e));
    e.Inst.Nt = 1;
    e.Inst.Major = 3;
    e.Inst.Minor = 10;
    r = trs_row_find("RdcUsbForceBulkOnly");
    CHECK(trs_legacy_machine(r, &e, 0), "legacy xHCI without discovery");
    r = trs_row_find("ehci:RdcUsbForceBulkOnly");
    CHECK(trs_legacy_machine(r, &e, 0), "legacy EHCI fallback");
    e.AnyEhci = 1;
    CHECK(!trs_legacy_machine(r, &e, 0), "EHCI uses a confirmed driver key");

    r = trs_row_find("RdcUsbAudioQueueMs");
    CHECK_EQ(trs_state(r, &e), TRS_HIDE, "audio row requires a reader");
    trs_class_show(&e, r);
    CHECK(trs_parse(r, &e, "128", canon, sizeof(canon), &why), "upper queue bound");
    CHECK(!trs_parse(r, &e, "129", canon, sizeof(canon), &why), "outside queue bound");
    CHECK_EQ(trs_effective(r, 1, 0xffffffffUL, TRS_NO_HOLD, &how), 32,
             "audio default sentinel");
    r = trs_row_find("RdcUsbPadTriggerButtons");
    trs_class_show(&e, r);
    CHECK(trs_parse(r, &e, "default", canon, sizeof(canon), &why), "automatic triggers");
    CHECK(!trs_parse(r, &e, "2", canon, sizeof(canon), &why), "canonical trigger values");
    CHECK_EQ(trs_effective(r, 1, 2, TRS_NO_HOLD, &how), 1, "nonzero enables");
}

/* Design record 0286: on NT 3.1 to 4.0 the CM machine-wide input is
 * offered without a hosted host interface, a CM or xHCI row the drivers
 * do not read there is not offered, and the port switchover's readiness
 * note is not offered; 2000 and later keep their rules. */
static void test_legacy_nt_routes(void)
{
    TRS_ENV e;
    const TRS_ROW *irq = trs_row_find("cm:RdcUsbInterruptMode");
    const TRS_ROW *approve = trs_row_find("RdcUsbCmApprove");
    const TRS_ROW *reads = trs_row_find("RdcUsbCmAsm4242Reads");
    const TRS_ROW *ready = trs_row_find("RdcUsbIntelPortSwitchReady");
    const TRS_ROW *dma = trs_row_find("RdcUsbDmaStaging");
    char canon[TRS_VAL_CHARS];
    const char *why;
    unsigned long major[] = { 3, 3, 3, 4 };
    unsigned long minor[] = { 10, 50, 51, 0 };
    int i;

    CHECK(irq != NULL && trs_loc(irq) == TRS_LOC_CM_MACHINE,
          "the CM interrupt input is the machine-wide row");
    for (i = 0; i < 4; i++) {
        memset(&e, 0, sizeof(e));
        e.Inst.Nt = 1;
        e.Inst.Major = major[i];
        e.Inst.Minor = minor[i];
        CHECK_EQ(trs_state(irq, &e), TRS_SHOW, "legacy NT CM input, no NHI");
        CHECK(trs_parse(irq, &e, "1", canon, sizeof(canon), &why),
              "legacy NT CM input takes 1 with no NHI");
        CHECK(trs_parse(trs_row_find("RdcUsbInterruptMode"), &e, "2", canon,
                        sizeof(canon), &why) &&
                  !trs_parse(trs_row_find("RdcUsbInterruptMode"), &e, "4",
                             canon, sizeof(canon), &why),
              "interrupt mode 4 there is Setup's alone");
        CHECK_EQ(trs_state(approve, &e), TRS_SHOW, "legacy NT CM row read there");
        CHECK_EQ(trs_state(dma, &e), TRS_SHOW, "legacy NT xHCI row read there");
        CHECK_EQ(trs_state(reads, &e), TRS_HIDE, "2000-and-later CM row, no NHI");
        e.Inst.CmNhi = 1;
        e.Inst.AnyXhci = 1;
        e.PswXhci = 1;
        CHECK_EQ(trs_state(reads, &e), TRS_HIDE, "2000-and-later CM row, NHI hosted");
        CHECK(!trs_parse(reads, &e, "1", canon, sizeof(canon), &why),
              "2000-and-later CM row refused on legacy NT");
        CHECK_EQ(trs_state(ready, &e), TRS_HIDE, "readiness note on legacy NT");
        CHECK(!trs_parse(ready, &e, "0", canon, sizeof(canon), &why),
              "readiness note refused on legacy NT");
        CHECK_EQ(trs_state(irq, &e), TRS_SHOW, "legacy NT CM input, NHI hosted");
    }
    memset(&e, 0, sizeof(e));
    e.Inst.Nt = 1;
    e.Inst.Major = 5;
    e.Inst.Minor = 0;
    CHECK_EQ(trs_state(irq, &e), TRS_HIDE, "2000 CM input needs an NHI");
    e.Inst.CmNhi = 1;
    e.Inst.AnyXhci = 1;
    CHECK_EQ(trs_state(irq, &e), TRS_SHOW, "2000 CM input with an NHI");
    CHECK_EQ(trs_state(ready, &e), TRS_HIDE, "2000 readiness note needs a listed controller");
    e.PswXhci = 1;
    CHECK(trs_state(ready, &e) != TRS_HIDE, "2000 readiness note offered");
    CHECK(trs_state(reads, &e) != TRS_HIDE, "2000 ASM4242 reads row offered");
    memset(&e, 0, sizeof(e));
    e.Inst.Nt = 0;
    e.Inst.Major = 4;
    e.Inst.Minor = 10;
    CHECK_EQ(trs_state(irq, &e), TRS_HIDE, "98 CM input needs an NHI");
}

static void test_audit_corrections(void)
{
    TRS_ENV e;
    const TRS_ROW *r;
    const char *why;
    char canon[32];
    int how;
    TRS_RAW raw;
    char range[64];
    static const unsigned char ready[] = { 1, 0, 0, 0 };

    memset(&e, 0, sizeof(e));
    e.Adapters = 1;
    e.Inst.Nt = 1;
    e.Inst.Major = 3;
    e.Inst.Minor = 10;
    trs_set_system(&e.Inst);
    r = trs_row_find("RdcUsbNetWaitSeconds");
    CHECK_EQ(trs_state(r, &e), TRS_SHOW, "NT 3.1 adapter row");
    CHECK(trs_parse(r, &e, "3600", canon, sizeof(canon), &why), "NT 3.1 accepts 3600");
    CHECK(!trs_parse(r, &e, "3601", canon, sizeof(canon), &why), "NT 3.1 input ceiling");
    CHECK_EQ(trs_effective(r, 1, 3601, TRS_NO_HOLD, &how), 3600, "NT 3.1 configuration cap");
    trs_range_text(r, &e, range, sizeof(range));
    CHECK(strcmp(range, "0 to 3600") == 0, "NT 3.1 wait range label");
    e.Inst.Minor = 50;
    trs_range_text(r, &e, range, sizeof(range));
    CHECK(strcmp(range, "0 to 60") == 0, "NT 3.50 wait range label");
    e.Inst.Minor = 51;
    trs_range_text(r, &e, range, sizeof(range));
    CHECK(strcmp(range, "0 to 60") == 0, "NT 3.51 wait range label");
    trs_set_system(&e.Inst);
    CHECK_EQ(trs_state(r, &e), TRS_SHOW, "later NT adapter row");
    CHECK(trs_parse(r, &e, "60", canon, sizeof(canon), &why), "NT 3.51 accepts 60");
    CHECK(!trs_parse(r, &e, "61", canon, sizeof(canon), &why), "NT 3.51 input ceiling");
    CHECK_EQ(trs_effective(r, 1, 0, TRS_NO_HOLD, &how), 10, "NT zero means ten");
    CHECK_EQ(trs_effective(r, 0, 0, TRS_NO_HOLD, &how), 10, "NT absent means ten");
    CHECK(trs_parse(r, &e, "default", canon, sizeof(canon), &why) &&
          strcmp(canon, "10") == 0, "NT default input");
    e.Inst.Major = 4;
    e.Inst.Minor = 0;
    trs_range_text(r, &e, range, sizeof(range));
    CHECK(strcmp(range, "0 to 60") == 0, "NT 4.0 wait range label");
    e.Inst.Major = 5;
    CHECK_EQ(trs_state(r, &e), TRS_HIDE, "NDIS 5 has no wait row");

    r = trs_row_find("RdcUsbHidMouseInterval");
    trs_class_show(&e, r);
    CHECK(trs_parse(r, &e, "0", canon, sizeof(canon), &why), "descriptor interval");
    CHECK(trs_parse(r, &e, "32", canon, sizeof(canon), &why), "mouse interval maximum");
    CHECK(!trs_parse(r, &e, "33", canon, sizeof(canon), &why), "mouse interval input ceiling");
    CHECK_EQ(trs_effective(r, 0, 0, TRS_NO_HOLD, &how), 0, "descriptor default");
    CHECK(trs_effective(r, 1, 33, TRS_NO_HOLD, &how) == 32 && how == TRS_HOW_HELD,
          "mouse interval is held at 32");

    r = trs_row_find("MaximumTransferLength");
    trs_class_show(&e, r);
    CHECK(trs_parse(r, &e, "2097120", canon, sizeof(canon), &why), "usbstor maximum");
    CHECK(!trs_parse(r, &e, "2097121", canon, sizeof(canon), &why), "usbstor input ceiling");
    CHECK_EQ(trs_effective(r, 1, 2097152, TRS_NO_HOLD, &how), 2097152, "UAS reader maximum");

    r = trs_row_find("RdcUsbIntelPortSwitchReady");
    trs_raw_from_query_row(r, TRS_Q_OK, TRS_REG_BINARY, sizeof(ready), ready, &raw);
    CHECK(raw.State == TRS_RAW_DWORD && raw.Value == 1, "binary port-switch readiness");
    r = trs_row_find("RdcUsbUasPerf");
    CHECK_EQ(trs_loc(r), TRS_LOC_DRIVER, "UAS performance row is for xHCI");
    CHECK(strstr(trs_value(r)->Meaning, "Class counters require") != NULL,
          "class counters need machine scope");
}

/* RdcUsbXhciPacketAlign and RdcUsbXhciDoorbellReadback: listed, set in the
 * window and with /set, and written in the saved report. */
static void test_ring_settings(void)
{
    static const char *const names[] = { "RdcUsbXhciPacketAlign", "RdcUsbXhciDoorbellReadback" };
    TRS_ENV e;
    TRS_RAW raw;
    TRS_CHANGE c;
    INST_U32 vals[INST_CHOICES];
    char out[64];
    char text[INST_TEXT_CHARS];
    const char *why;
    int how;
    int i;
    int v;

    env_nt(&e);
    for (i = 0; i < 2; i++) {
        const TRS_ROW *r = trs_row_find(names[i]);

        CHECK(r != NULL, names[i]);
        if (r == NULL) continue;
        CHECK(trs_listed(r, &e, 1, "") && !trs_listed(r, &e, 0, ""), "listed with the advanced settings");
        CHECK(trs_listed(r, &e, 0, names[i]), "found by its name");
        CHECK_EQ(trs_choices(r, &e, 1, vals, INST_CHOICES), 3, "three values offered");
        for (v = 0; v < 3; v++) {
            sprintf(text, "%s=%d", names[i], v);
            CHECK(trs_arg(text, &c, &why) == 1 && strcmp(c.Name, names[i]) == 0, "/set takes the name");
            CHECK(trs_parse(r, &e, c.Value, out, sizeof(out), &why) && out[0] == '0' + v && out[1] == '\0',
                  "and the value");
            CHECK_EQ(trs_effective(r, 1, (INST_U32)v, TRS_NO_HOLD, &how), v, "the driver runs with it");
            memset(&raw, 0, sizeof(raw));
            raw.State = TRS_RAW_DWORD;
            raw.Value = (INST_U32)v;
            trs_raw_text(r, &raw, text, sizeof(text));
            CHECK(text[0] == '0' + v, "the saved report names the value");
        }
        CHECK(!trs_parse(r, &e, "3", out, sizeof(out), &why), "3 is refused");
        CHECK_EQ(trs_effective(r, 1, 3UL, TRS_NO_HOLD, &how), 1, "a stored 3 runs as the default");
        CHECK_EQ(trs_effective(r, 0, 0UL, TRS_NO_HOLD, &how), 1, "none set runs as 1");
    }
}

typedef struct _TREE_DOC {
    const char *Name;
    int Tab;
    int Range;              /* 2 Lo to Hi, 1 Lo alone, 0 not in numbers,
                               3 the Picks alone */
    INST_U32 Lo;
    INST_U32 Hi;
    int HasDef;
    INST_U32 Def;           /* the driver's value when none is set */
    INST_U32 Installed;     /* the value the INFs write */
    const char *Where;
    const char *Picks;      /* "256 1024" */
} TREE_DOC;
typedef struct _TREE_INF {
    const char *Name;
    int Tab;                /* -1: any */
    int HasValue;
    INST_U32 Value;
    const char *Where;
} TREE_INF;
#include "tree_settings.inc"

/* The least and the most value the window and /set take. */
static int tree_bounds(const INST_VALUE *v, INST_U32 *lo, INST_U32 *hi)
{
    INST_U32 n;

    if (v == NULL) return 0;
    if (v->PickCount != 0) {
        *lo = v->Picks[0];
        *hi = v->Picks[v->PickCount - 1];
        return 1;
    }
    *lo = v->Lo;
    *hi = v->Hi;
    if (v->Hi == 0) {
        for (n = 0; n < 32 && (v->Settable & (1UL << n)) == 0; n++) { }
        *lo = n;
        for (n = 31; n > 0 && (v->Settable & (1UL << n)) == 0; n--) { }
        *hi = n;
    }
    return 1;
}

static const char *tree_picks(const INST_VALUE *v)
{
    static char text[200];
    int i;

    text[0] = '\0';
    for (i = 0; i < v->PickCount && strlen(text) < sizeof(text) - 12; i++) {
        sprintf(text + strlen(text), "%s%lu", i != 0 ? " " : "", (unsigned long)v->Picks[i]);
    }
    return text;
}

/* The table against the settings document's headings and what the INF files
 * write (stage_tree_settings.py; scripts/settings/tree-rows.allow). */
static void test_documents(void)
{
    INST_ENV later;
    INST_U32 lo;
    INST_U32 hi;
    char why[200];
    int i;
    int k;
    int found;

    memset(&later, 0, sizeof(later));
    later.Nt = 1;
    later.Major = 5;
    later.Minor = 1;
    trs_set_system(&later);
    for (i = 0; i < (int)(sizeof(treeDocs) / sizeof(treeDocs[0])); i++) {
        const TREE_DOC *d = &treeDocs[i];

        for (found = 0, k = 0; k < trs_row_count(); k++) {
            const TRS_ROW *r = trs_row_at(k);

            if (r->Tab != d->Tab || strcmp(r->Name, d->Name) != 0) continue;
            found = 1;
            sprintf(why, "%s (%s): the Tree's range is the document's", d->Name, d->Where);
            CHECK(d->Range == 0 || (tree_bounds(trs_value(r), &lo, &hi) && lo == d->Lo &&
                                    (d->Range == 1 || hi == d->Hi) &&
                                    strcmp(tree_picks(trs_value(r)), d->Picks) == 0), why);
            sprintf(why, "%s (%s): the Tree's defaults are the document's", d->Name, d->Where);
            CHECK(!d->HasDef || (trs_absent_def(r) == d->Def && trs_install_def(r) == d->Installed), why);
        }
        sprintf(why, "%s (%s): a row in the Tree's table", d->Name, d->Where);
        CHECK(found, why);
    }
    for (i = 0; i < (int)(sizeof(treeInfs) / sizeof(treeInfs[0])); i++) {
        const TREE_INF *f = &treeInfs[i];

        for (found = 0, k = 0; k < trs_row_count(); k++) {
            const TRS_ROW *r = trs_row_at(k);

            if ((f->Tab >= 0 && r->Tab != f->Tab) || strcmp(r->Name, f->Name) != 0) continue;
            found = 1;
            sprintf(why, "%s (%s): the Tree's installed value is the INF's", f->Name, f->Where);
            CHECK(!f->HasValue || trs_install_def(r) == f->Value, why);
        }
        sprintf(why, "%s (%s): a row in the Tree's table", f->Name, f->Where);
        CHECK(found, why);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_table();
    test_documents();
    test_ring_settings();
    test_audit_corrections();
    test_audit_rows();
    test_legacy_class_rows();
    test_legacy_nt_routes();
    test_ehci_tab();
    test_ehci_route_disable();
    test_uas_request();
    test_state();
    test_values();
    test_force_older();
    test_effective();
    test_apply();
    test_req();
    test_texts();
    test_keepbot_defaults();
    test_silent_proposal();
    test_xhci_start_settings();
    test_usb2_flap_settings();
    test_keepbot_inf("..\\wdm\\rdcuxhci.inf", "Xhci.Dev", 0UL);
    test_keepbot_inf("..\\wdm\\rdcuxhci.inf", "Xhci.Dev.NTx86", 1UL);
    test_keepbot_inf("..\\wdm\\rdcuxhci.inf", "Xhci.Dev5.NTx86", 2UL);
    test_keepbot_inf("..\\wdm\\rdcuxhci.inf", "Xhci.Dev6.NTx86", 2UL);
    test_keepbot_inf("..\\nt3-4\\rdcuxhcw.inf", "Xhci.Dev.NT", 1UL);
    test_keepbot_inf("..\\wdm\\rdcuxhci-amd64.inf", "Xhci.Dev.NTamd64", 2UL);
    test_keepbot_inf("..\\wdm\\rdcuxhci-amd64.inf", "Xhci.Dev6.NTamd64", 2UL);

    printf("test_trset: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
