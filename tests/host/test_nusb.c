/* test_nusb.c - the NUSB classifier on Windows 98 SE
 * (src/installer/rdcu_inst_nusb.c; design record 0002, sections 7 and 10):
 * the rule of each outcome on the states of section 7.4's matrix as tables
 * (each supported profile installed, clean absence, what NUSB's own
 * uninstall leaves, partial and conflicting installs, a clue alone), the
 * storage box, the texts, and the table held against the seven files the
 * arrived installer knows NUSB 3.3 by; the bindings' rules (section 7.6)
 * and the engine's wiring to them (section 7.7), on model machines and
 * read from src/installer/rdcu_inst_eng.c as it stands. This project's
 * own suite, not one of xHCI98's. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_nusb.h"

/* Bytes that are no profile's and not 98 SE's known ones. */
#define H_OTHER \
    "00112233445566778899AABBCCDDEEFF00112233445566778899AABBCCDDEEFF"
#define H_SEINF \
    "A0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBF"

static void put(NUSB_INPUT *in, const char *name, const char *hash)
{
    int i = inst_nusb_index(name);

    CHECK(i >= 0, name);
    if (i < 0) {
        return;
    }
    memset(&in->File[i], 0, sizeof(in->File[i]));
    if (hash[0] != '\0') {
        inst_nusb_file(in, i, NUSB_PRESENT, hash[0] == '*' ? H_SEINF : hash);
    }
}

/* A 98 SE that never had NUSB. */
static void clean(NUSB_INPUT *in)
{
    int i;

    inst_nusb_input_clear(in);
    for (i = 0; i < NUSB_FILES; i++) {
        put(in, instNusbFile[i].Name, instNusbFile[i].Se);
    }
}

/* A profile installed, a stick on it, two EHCI controllers on its
 * driver. */
static void installed(NUSB_INPUT *in, int p)
{
    int i;

    inst_nusb_input_clear(in);
    for (i = 0; i < NUSB_FILES; i++) {
        put(in, instNusbFile[i].Name, instNusbFile[i].Hash[p]);
    }
    in->StorNusb = 1;
    in->UnitNusb = 1;
    in->EhciNusb = 2;
    in->Usb20u = 1;
}

/* What NUSB's own uninstall leaves (docs/testing/usb-stack-detection-
 * facts.md, "NUSB on 98 SE"): the USB 2.0 files and INFs gone. */
static void uninstalled(NUSB_INPUT *in, int p)
{
    installed(in, p);
    put(in, "USBPORT.SYS", NUSB_NO);
    put(in, "USBEHCI.SYS", NUSB_NO);
    put(in, "USBHUB20.SYS", NUSB_NO);
    put(in, "USB2.INF", NUSB_NO);
    put(in, "_USB2UN.INF", NUSB_NO);
    in->Usb20u = 0;
}

static int has_item(const NUSB_RESULT *r, const char *text)
{
    int i;

    for (i = 0; i < r->ItemCount; i++) {
        if (strcmp(r->Item[i], text) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hex64(const char *s)
{
    size_t i;

    if (strlen(s) != 64) {
        return 0;
    }
    for (i = 0; i < 64; i++) {
        if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'A' && s[i] <= 'F'))) {
            return 0;
        }
    }
    return 1;
}

static void test_table(void)
{
    int i;
    int p;
    int n;

    for (i = 0; i < NUSB_FILES; i++) {
        const NUSB_FILE *t = &instNusbFile[i];

        CHECK(inst_nusb_index(t->Name) == i, t->Name);
        for (p = 0; p < NUSB_98SE_PROFILES; p++) {
            CHECK(t->Hash[p][0] == '\0' || t->Hash[p][0] == '*' ||
                  hex64(t->Hash[p]), t->Name);
        }
        CHECK(t->Se[0] == '\0' || t->Se[0] == '*' || hex64(t->Se), t->Name);
        CHECK(t->KeyFile == NULL || t->Dir == NUSB_DIR_INF, t->Name);
    }
    CHECK(inst_nusb_index("usbstor.sys") == inst_nusb_index("USBSTOR.SYS"),
          "a name in any case");
    CHECK(inst_nusb_index("stor98.sys") < 0, "a name not in the table");
    /* The seven files the arrived installer knows NUSB 3.3 by are a
     * check of the 3.3 profile (design record 0002, section 7.3). */
    n = 0;
    for (i = 0; i < INST_STOR_COUNT; i++) {
        int k = inst_nusb_index(instStorFile[i].Name);

        CHECK(k >= 0, instStorFile[i].Name);
        if (k >= 0) {
            CHECK(strcmp(instNusbFile[k].Hash[NUSB_P_33],
                         instStorFile[i].Sha256) == 0, instStorFile[i].Name);
            CHECK(instNusbFile[k].Part == NUSB_PART_STOR,
                  instStorFile[i].Name);
            n++;
        }
    }
    CHECK_EQ(n, 7, "the seven files of the arrived table");
}

static void test_outcomes(void)
{
    NUSB_INPUT in;
    NUSB_RESULT r;

    /* The main case first: each supported profile installed. */
    installed(&in, NUSB_P_33);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "NUSB 3.3 installed");
    CHECK_EQ(r.Profile, NUSB_P_33, "its profile");
    CHECK_EQ(r.Part[NUSB_PART_STOR], NUSB_PS_WHOLE, "3.3 storage part");
    CHECK_EQ(r.Part[NUSB_PART_USB2], NUSB_PS_WHOLE, "3.3 USB 2.0 part");
    CHECK_EQ(r.Part[NUSB_PART_USB11], NUSB_PS_ABSENT,
             "3.3 replaces no USB 1.1 file");
    CHECK(r.StorByNusb && r.ItemCount == 0 && !r.Uninstalled, "3.3 no items");

    installed(&in, NUSB_P_36);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "NUSB 3.6 installed");
    CHECK_EQ(r.Profile, NUSB_P_36, "its profile");
    CHECK_EQ(r.Part[NUSB_PART_USB11], NUSB_PS_WHOLE,
             "3.6 replaces the USB 1.1 files");

    /* No drive plugged in: the files alone are coherent too. */
    installed(&in, NUSB_P_33);
    in.StorNusb = 0;
    in.UnitNusb = 0;
    in.EhciNusb = 0;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "3.3 with no drive");
    CHECK(!r.StorByNusb, "no device on it");

    /* Clean absence; a clue alone changes nothing. */
    clean(&in);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE alone");
    CHECK_EQ(r.Profile, NUSB_P_NONE, "no profile");
    clean(&in);
    in.Usb20u = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "a USB20U entry alone");
    /* 98 SE's own INFs missing is not NUSB's doing. */
    clean(&in);
    put(&in, "USB.INF", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE without its USB.INF");

    /* 98 first edition (design record 0226): its own four USB drivers are
     * the system's, with no NUSB; NTMAP.SYS and NTMAP.INF are not on it. */
    clean(&in);
    in.Fe = 1;
    put(&in, "USBD.SYS", "25E843C95221CF5A6A464F2373E7F99F7164A1A451E2E1EE670FF81E1A4A9C59");
    put(&in, "USBHUB.SYS", "20F095F3E9DCD79BC8E42E2CE9BDAE8E1C8E0BA0F21F6DF860B8D134356D585F");
    put(&in, "UHCD.SYS", "2199CB6C2930BBE64E5260B16C3B78AFC78759F1064A32A43FED225A96C67FFB");
    put(&in, "OPENHCI.SYS", "2E672222C6BAEE0E81194795B244BAF6B90D74BB8F144F348157B2ACD31A1B27");
    put(&in, "NTMAP.SYS", NUSB_NO);
    put(&in, "NTMAP.INF", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 first edition alone");
    /* The first edition has no NTMAP.SYS and 98 SE's drivers are other
     * bytes than its own: neither copy is a storage driver (issue 0126). */
    put(&in, "NTMAP.SYS", instNusbFile[inst_nusb_index("NTMAP.SYS")].Se);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "a 98 SE NTMAP.SYS on the first edition");
    put(&in, "NTMAP.SYS", NUSB_NO);
    in.Fe = 0;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "the first edition's drivers on 98 SE");
    CHECK_EQ(inst_nusb_file_owner(&in, "USBD.SYS"), NUSB_FO_OTHER,
             "the first edition's bytes are not 98 SE's");

    /* A machine that never had a UHCI or OHCI controller: 98 SE has not
     * put its four USB 1.1 drivers in place (read on a 98 SE guest with an
     * xHCI controller alone). That is 98 SE alone, and NUSB 3.3, which
     * replaces none of them; NUSB 3.6 installs its own, so without them it
     * is not whole. */
    clean(&in);
    put(&in, "USBD.SYS", NUSB_NO);
    put(&in, "USBHUB.SYS", NUSB_NO);
    put(&in, "UHCD.SYS", NUSB_NO);
    put(&in, "OPENHCI.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE with no USB 1.1 driver in place");
    installed(&in, NUSB_P_33);
    put(&in, "USBD.SYS", NUSB_NO);
    put(&in, "USBHUB.SYS", NUSB_NO);
    put(&in, "UHCD.SYS", NUSB_NO);
    put(&in, "OPENHCI.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "3.3 with no USB 1.1 driver in place");
    CHECK_EQ(r.Part[NUSB_PART_USB11], NUSB_PS_ABSENT, "as 98 SE has it");
    CHECK_EQ(inst_nusb_file_owner(&in, "UHCD.SYS"), NUSB_FO_ABSENT,
             "no UHCD.SYS to own");
    installed(&in, NUSB_P_33);
    put(&in, "UHCD.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "3.3 with one of them not in place");
    installed(&in, NUSB_P_36);
    put(&in, "UHCD.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.6 without the UHCD.SYS it installs");
    CHECK(has_item(&r, "UHCD.SYS: not there"), "its item");
    installed(&in, NUSB_P_33);
    put(&in, "USBSTOR.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a file NUSB adds may not lack");

    /* What NUSB's own uninstall leaves (roadmap question 68, a fourth
     * outcome): the storage part coherent and left alone, the
     * controllers counted as left on a file that is not there, no item
     * and so no list to confirm. */
    uninstalled(&in, NUSB_P_33);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_LEFT, "after 3.3's uninstall");
    CHECK(r.Uninstalled, "named as what the uninstall leaves");
    CHECK(inst_nusb_sound(&r), "its files are a profile's, part by part");
    CHECK_EQ(r.Profile, NUSB_P_33, "after 3.3's uninstall: the profile");
    CHECK_EQ(r.Part[NUSB_PART_STOR], NUSB_PS_WHOLE, "the storage part stays");
    CHECK_EQ(r.Part[NUSB_PART_USB2], NUSB_PS_ABSENT, "the USB 2.0 part gone");
    CHECK_EQ(r.ItemCount + r.ItemsMore, 0, "nothing to confirm");
    CHECK_EQ(r.EhciLeft, 2, "the controllers left on USBEHCI.SYS, counted");
    CHECK(r.StorByNusb, "the stick still on NUSB's storage");
    uninstalled(&in, NUSB_P_36);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_LEFT, "after 3.6's uninstall");
    CHECK(r.Uninstalled && r.Profile == NUSB_P_36, "3.6's, named");
    CHECK_EQ(r.Part[NUSB_PART_USB11], NUSB_PS_WHOLE,
             "3.6's USB 1.1 files stay");
    /* After the restart the controllers read problem 2 and are still set
     * to usbehci; with none in the machine the count is 0. Either way the
     * outcome is the same. */
    uninstalled(&in, NUSB_P_33);
    in.EhciNusb = 0;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_LEFT, "after the uninstall, no EHCI controller");
    CHECK_EQ(r.EhciLeft, 0, "none counted");
    /* With no drive plugged in it is the same outcome. */
    uninstalled(&in, NUSB_P_33);
    in.StorNusb = 0;
    in.UnitNusb = 0;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_LEFT, "after the uninstall, no drive");
    CHECK(!r.StorByNusb, "no drive on it now");
    /* The fourth outcome needs the bindings in order, as the coherent one
     * does: a drive on another driver, a filter naming a missing file or
     * a failed read leaves it unknown, the state named in the list. */
    uninstalled(&in, NUSB_P_33);
    in.StorOther = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "after the uninstall, another driver");
    CHECK(r.Uninstalled && !inst_nusb_sound(&r), "named, and not sound");
    CHECK(has_item(&r, "NUSB 3.3's storage part without its USB 2.0 part, "
                   "as NUSB's own uninstall leaves it"), "its item");
    CHECK(has_item(&r, "2 USB 2.0 controller(s) still set to USBEHCI.SYS, "
                   "which is not there"), "the controllers' item");
    CHECK(has_item(&r, "1 USB storage device(s) on another driver"),
          "the binding's item");
    uninstalled(&in, NUSB_P_33);
    in.FilterGone = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "after the uninstall, a filter");
    uninstalled(&in, NUSB_P_33);
    in.Unread = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "after the uninstall, a failed read");
    /* One file of the USB 2.0 part still there is not that state. */
    uninstalled(&in, NUSB_P_33);
    put(&in, "USBHUB20.SYS", instNusbFile[inst_nusb_index("USBHUB20.SYS")]
        .Hash[NUSB_P_33]);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a USB 2.0 file left behind");
    CHECK(!r.Uninstalled, "not the uninstall's state");
    /* 3.6's storage part with 98 SE's own USB 1.1 files is neither
     * profile's leaving. */
    uninstalled(&in, NUSB_P_36);
    put(&in, "UHCD.SYS", instNusbFile[inst_nusb_index("UHCD.SYS")].Se);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.6's leaving with 98 SE's UHCD.SYS");
    CHECK(!inst_nusb_sound(&r), "not sound");
    installed(&in, NUSB_P_33);
    inst_nusb_classify(&in, &r);
    CHECK(inst_nusb_sound(&r), "coherent is sound");
    clean(&in);
    inst_nusb_classify(&in, &r);
    CHECK(!inst_nusb_sound(&r), "absent: no NUSB to be sound");

    /* Partial: one file missing, one INF missing. */
    installed(&in, NUSB_P_33);
    put(&in, "USBNTMAP.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "one file missing");
    CHECK(!r.Uninstalled, "not the uninstall's state");
    CHECK_EQ(r.Part[NUSB_PART_STOR], NUSB_PS_PARTIAL, "partial");
    CHECK(has_item(&r, "USBNTMAP.SYS: not there"), "the missing file's item");
    installed(&in, NUSB_P_33);
    put(&in, "USBNTMAP.INF", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "one INF missing");
    CHECK(has_item(&r, "USBNTMAP.INF: not there"), "the missing INF's item");
    installed(&in, NUSB_P_36);
    put(&in, "USBEHCI.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.6 without USBEHCI.SYS");
    CHECK(!r.Uninstalled && r.Profile == NUSB_P_36, "nearest 3.6");

    /* A renamed copy of an INF: the same bytes twice is one INF; other
     * bytes is a conflict. */
    installed(&in, NUSB_P_33);
    inst_nusb_file(&in, inst_nusb_index("USBSTOR.INF"), NUSB_PRESENT,
                   instNusbFile[inst_nusb_index("USBSTOR.INF")].Hash[NUSB_P_33]);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "a renamed copy of the same bytes");
    CHECK_EQ(in.File[inst_nusb_index("USBSTOR.INF")].Copies, 2, "two copies");
    inst_nusb_file(&in, inst_nusb_index("USBSTOR.INF"), NUSB_PRESENT, H_OTHER);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a copy of other bytes");
    CHECK(has_item(&r, "USBSTOR.INF: its copies differ"), "the copies' item");

    /* Conflicting: two profiles mixed, a file of bytes no profile has, a
     * filter naming a missing file. */
    installed(&in, NUSB_P_33);
    put(&in, "USBSTOR.INF",
        instNusbFile[inst_nusb_index("USBSTOR.INF")].Hash[NUSB_P_36]);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.3 with 3.6's USBSTOR.INF");
    CHECK(has_item(&r, "USBSTOR.INF: another NUSB's or Windows 98's own"),
          "the mixed INF's item");
    installed(&in, NUSB_P_33);
    put(&in, "UHCD.SYS", instNusbFile[inst_nusb_index("UHCD.SYS")].Hash[NUSB_P_36]);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.3 with 3.6's UHCD.SYS");
    installed(&in, NUSB_P_33);
    put(&in, "USBSTOR.SYS", H_OTHER);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a file of other bytes");
    CHECK_EQ(r.Part[NUSB_PART_STOR], NUSB_PS_FOREIGN, "foreign");
    CHECK(has_item(&r, "USBSTOR.SYS: not a file of NUSB 3.3 or 3.6"),
          "the foreign file's item");
    installed(&in, NUSB_P_33);
    in.FilterGone = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a filter naming a missing file");
    CHECK(has_item(&r, "1 device filter(s) naming a file that is not there"),
          "the filter's item");
    clean(&in);
    put(&in, "USBCCGP.SYS", H_OTHER);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "98 SE with a USBCCGP.SYS of its own");
    CHECK(has_item(&r, "USBCCGP.SYS: there, and not expected"), "its item");

    /* A read that failed. */
    installed(&in, NUSB_P_33);
    inst_nusb_file(&in, inst_nusb_index("USBU2A.SYS"), NUSB_UNREAD, NULL);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a file that could not be read");
    CHECK_EQ(r.Part[NUSB_PART_STOR], NUSB_PS_UNREAD, "unread");
    CHECK(has_item(&r, "USBU2A.SYS: could not be read"), "the unread item");
    clean(&in);
    in.Unread = 2;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a listing that failed");
    CHECK(has_item(&r, "2 reading(s) failed"), "the readings' item");

    /* The storage owner, read apart from the files. */
    installed(&in, NUSB_P_33);
    in.StorOther = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a drive on another driver");
    CHECK(has_item(&r, "1 USB storage device(s) on another driver"),
          "the other driver's item");
    clean(&in);
    in.StorOther = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "98 SE with a maker's storage driver");
    installed(&in, NUSB_P_33);
    in.StorNusb = 0;
    in.StorOurs = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "on this project's driver, no record");
    in.Migrated = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT,
             "on this project's driver, as its record says");
    clean(&in);
    in.StorFree = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "a drive with no driver");
    clean(&in);
    in.StorOurs = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE alone with its own install");

    /* More items than the list holds. */
    clean(&in);
    {
        int i;

        for (i = 0; i < NUSB_FILES; i++) {
            if (instNusbFile[i].Se[0] == '\0') {
                put(&in, instNusbFile[i].Name, H_OTHER);
            }
        }
    }
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.ItemCount, NUSB_ITEMS, "the list full");
    CHECK(r.ItemsMore > 0, "and counted beyond");
}

static void test_owner(void)
{
    NUSB_INPUT in;

    installed(&in, NUSB_P_33);
    CHECK_EQ(inst_nusb_file_owner(&in, "uhcd.sys"), NUSB_FO_SE,
             "3.3: UHCD.SYS is 98 SE's");
    CHECK_EQ(inst_nusb_file_owner(&in, "usbehci.sys"), NUSB_FO_NUSB,
             "3.3: USBEHCI.SYS is NUSB's");
    installed(&in, NUSB_P_36);
    CHECK_EQ(inst_nusb_file_owner(&in, "UHCD.SYS"), NUSB_FO_NUSB,
             "3.6: UHCD.SYS is NUSB's");
    CHECK_EQ(inst_nusb_file_owner(&in, "OPENHCI.SYS"), NUSB_FO_NUSB,
             "3.6: OPENHCI.SYS is NUSB's");
    put(&in, "OPENHCI.SYS", H_OTHER);
    CHECK_EQ(inst_nusb_file_owner(&in, "OPENHCI.SYS"), NUSB_FO_OTHER,
             "other bytes");
    clean(&in);
    CHECK_EQ(inst_nusb_file_owner(&in, "USBEHCI.SYS"), NUSB_FO_ABSENT,
             "absent");
    inst_nusb_file(&in, inst_nusb_index("USBEHCI.SYS"), NUSB_UNREAD, NULL);
    CHECK_EQ(inst_nusb_file_owner(&in, "USBEHCI.SYS"), NUSB_FO_UNREAD,
             "unread");
    CHECK_EQ(inst_nusb_file_owner(&in, "NOSUCH.SYS"), NUSB_FO_ABSENT,
             "a name not in the table");
}

static void test_inf_kind(void)
{
    static const char dev[] =
        "[Version]\r\nSignature=\"$CHICAGO$\"\r\n[Manufacturer]\r\n%M%=M\r\n"
        "[M]\r\n%D%=I,USB\\Class_08\r\n[I.CopyFiles]\r\nUSBSTOR.SYS\r\n";
    static const char layout[] =
        "[SourceDisksFiles]\r\nUSBSTOR.SYS=1\r\n";
    static const char near[] =
        "[Manufacturer]\r\n%M%=M\r\n[I.CopyFiles]\r\nXUSBSTOR.SYS\r\n";
    static const char ehci[] =
        " [manufacturer]\r\n[E.CopyFiles]\r\nusbehci.sys,,,2\r\n";

    CHECK_EQ(inst_nusb_inf_kind("usbstor.inf", NULL, 0),
             inst_nusb_index("USBSTOR.INF"), "by its name");
    CHECK_EQ(inst_nusb_inf_kind("OEM3.INF", dev, sizeof(dev) - 1),
             inst_nusb_index("USBSTOR.INF"), "a renamed copy, by its text");
    CHECK_EQ(inst_nusb_inf_kind("LAYOUT9.INF", layout, sizeof(layout) - 1), -1,
             "a file list is no device INF");
    CHECK_EQ(inst_nusb_inf_kind("OEM4.INF", near, sizeof(near) - 1), -1,
             "another file's name that ends the same");
    CHECK_EQ(inst_nusb_inf_kind("OEM5.INF", ehci, sizeof(ehci) - 1),
             inst_nusb_index("USB2.INF"), "USB2.INF renamed, any case");
    CHECK_EQ(inst_nusb_inf_kind("USBSTOR.SYS", NULL, 0), -1,
             "a table name that is no INF");
    CHECK_EQ(inst_nusb_inf_kind("USB.INF", NULL, 0),
             inst_nusb_index("USB.INF"), "USB.INF by its name");
}

static void test_rdc_inf_scan(void)
{
    static const char rdc[] =
        "; offered where Windows has no usbstor.sys\r\n"
        "[Version]\r\nProvider=%Provider%\r\n[Manufacturer]\r\n%Provider%=Models\r\n"
        "[Strings]\r\nProvider=\"Retro Driver Consortium\"\r\n";
    static const char other[] =
        "; this mentions Retro Driver Consortium\r\n"
        "[Version]\r\nProvider=\"Other vendor\"\r\n[Manufacturer]\r\nM=Models\r\n"
        "[Model.Copy]\r\nUSBSTOR.SYS\r\n";
    static const char * const names[] = { "rdcumsc.inf", "OEM7.INF" };
    NUSB_INPUT in;
    NUSB_RESULT r;
    NUSB_BOX b;
    int k;
    int i;

    clean(&in);
    for (i = 0; i < 2; i++) {
        k = inst_nusb_inf_kind(names[i], rdc, sizeof(rdc) - 1);
        CHECK_EQ(k, -1, "RDC provider excludes the installed and renamed INF");
        if (k >= 0) {
            inst_nusb_inf_copy(&in, names[i], k, NUSB_PRESENT, H_OTHER);
        }
    }
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "clean with RDC storage INF already installed");
    inst_nusb_box(&r, 1, 0, &b);
    CHECK(b.Available && b.Ticked && !b.Confirm, "update selects storage again");

    CHECK_EQ(inst_stor_inf_is(rdc, sizeof(rdc) - 1, INST_STOR_IDX_USBSTOR_INF),
             0, "RDC storage INF does not trigger the lone-INF warning");
    CHECK_EQ(inst_stor_inf_is(other, sizeof(other) - 1, INST_STOR_IDX_USBSTOR_INF),
             1, "legacy scan still sees another provider's copy");
    k = inst_nusb_inf_kind("OEM8.INF", other, sizeof(other) - 1);
    CHECK_EQ(k, inst_nusb_index("USBSTOR.INF"), "foreign renamed storage INF");
    inst_nusb_inf_copy(&in, "OEM8.INF", k, NUSB_PRESENT, H_OTHER);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "foreign storage still blocks automatic staging");
    CHECK_EQ(inst_nusb_inf_kind("USBSTOR.INF", rdc, sizeof(rdc) - 1),
             inst_nusb_index("USBSTOR.INF"), "literal name remains subject to hashing");
    CHECK(inst_stor_pair_warn(inst_stor_pair(1, 0)), "literal lone INF still warns");
}

static void test_box(void)
{
    NUSB_INPUT in;
    NUSB_RESULT r;
    NUSB_BOX b;

    /* Without this project's storage driver the row only reports. */
    installed(&in, NUSB_P_33);
    inst_nusb_classify(&in, &r);
    inst_nusb_box(&r, 0, 0, &b);
    CHECK(!b.Available && !b.Ticked && !b.Confirm, "coherent, no driver");
    inst_nusb_box(&r, 1, 0, &b);
    CHECK(!b.Available && !b.Ticked && !b.Confirm, "coherent: no choice");
    clean(&in);
    inst_nusb_classify(&in, &r);
    inst_nusb_box(&r, 1, 0, &b);
    CHECK(b.Available && b.Ticked && !b.Confirm, "absent: ticked");
    inst_nusb_box(&r, 0, 0, &b);
    CHECK(!b.Available && !b.Ticked, "absent, no driver");
    /* Roadmap question 68: what NUSB's uninstall leaves is offered as the
     * coherent case is, with no list to confirm. */
    uninstalled(&in, NUSB_P_33);
    inst_nusb_classify(&in, &r);
    inst_nusb_box(&r, 1, 0, &b);
    CHECK(b.Available && !b.Ticked && !b.Confirm, "left: unticked, no list");
    inst_nusb_box(&r, 0, 0, &b);
    CHECK(!b.Available && !b.Ticked && !b.Confirm, "left, no driver");
    /* (maintainers: "Offered after confirming") */
    installed(&in, NUSB_P_33);
    put(&in, "USBSTOR.SYS", H_OTHER);
    inst_nusb_classify(&in, &r);
    inst_nusb_box(&r, 1, 0, &b);
    CHECK(!b.Available && !b.Ticked && b.Confirm, "unknown: confirm first");
    inst_nusb_box(&r, 1, 1, &b);
    CHECK(b.Available && !b.Ticked && !b.Confirm, "unknown, confirmed");
    inst_nusb_box(&r, 0, 1, &b);
    CHECK(!b.Available && !b.Confirm, "unknown, no driver");
}

static void test_texts(void)
{
    NUSB_INPUT in;
    NUSB_RESULT r;
    char t[1200];
    int p;
    int have;

    installed(&in, NUSB_P_33);
    inst_nusb_classify(&in, &r);
    for (have = 0; have < 2; have++) {
        inst_nusb_short(&r, have, 0, t, sizeof(t));
        CHECK(strcmp(t, "NUSB's USB storage found and kept") == 0,
              "coherent, short");
        inst_nusb_note(&r, have, 0, t, sizeof(t));
        CHECK(strcmp(t, "NUSB's USB storage found and kept") == 0,
              "coherent, note");
    }
    inst_nusb_log_line(&r, t, sizeof(t));
    CHECK(strcmp(t, "nusb: supported and coherent; profile 3.3; storage "
                 "whole, usb2 whole, usb11 absent; uninstalled 0; items 0")
          == 0, "coherent, log");

    clean(&in);
    inst_nusb_classify(&in, &r);
    inst_nusb_short(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "No USB storage driver found; this package has none "
                 "yet.") == 0, "absent, short");
    inst_nusb_short(&r, 1, 1, t, sizeof(t));
    CHECK(strcmp(t, "No USB storage driver found; the RDC one will be "
                 "installed.") == 0, "absent, short with the driver");
    inst_nusb_short(&r, 1, 0, t, sizeof(t));
    CHECK(strcmp(t, "No USB storage driver found; the RDC one is not "
                 "installed.") == 0, "absent, short, not installed");
    inst_nusb_note(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "No USB storage driver was found. This package has none "
                 "yet, so USB drives need one from elsewhere.") == 0,
          "absent, note");
    inst_nusb_note(&r, 1, 1, t, sizeof(t));
    CHECK(strcmp(t, "No USB storage driver was found; the RDC storage "
                 "driver will be installed.") == 0, "absent, note, install");
    inst_nusb_note(&r, 1, 0, t, sizeof(t));
    CHECK(strcmp(t, "No USB storage driver was found. The RDC storage "
                 "driver is not installed.") == 0,
          "absent, note, not installed");
    inst_nusb_log_line(&r, t, sizeof(t));
    CHECK(strcmp(t, "nusb: cleanly absent; profile none; storage absent, "
                 "usb2 absent, usb11 absent; uninstalled 0; items 0") == 0,
          "absent, log");

    uninstalled(&in, NUSB_P_36);
    inst_nusb_classify(&in, &r);
    inst_nusb_short(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "NUSB 3.6's storage left by its uninstall: left as it "
                 "is.") == 0, "uninstalled, short");
    inst_nusb_note(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "NUSB 3.6's storage drivers are installed and complete; "
                 "NUSB's own uninstall removed its USB 2.0 drivers. They "
                 "keep serving USB drives; nothing of NUSB is changed. 2 "
                 "USB 2.0 controller(s) still set to USBEHCI.SYS, which is "
                 "not there: not working, left as they are.") == 0,
          "left, note");
    inst_nusb_note(&r, 1, 0, t, sizeof(t));
    CHECK(strcmp(t, "NUSB 3.6's storage drivers are installed and complete; "
                 "NUSB's own uninstall removed its USB 2.0 drivers. They "
                 "will be used. Tick to move your USB drives to the RDC "
                 "storage driver instead. 2 USB 2.0 controller(s) still set "
                 "to USBEHCI.SYS, which is not there: not working, left as "
                 "they are.") == 0, "left, note with the driver");
    CHECK(strstr(t, "Confirm") == NULL, "no list to confirm");
    inst_nusb_log_line(&r, t, sizeof(t));
    CHECK(strcmp(t, "nusb: storage left by NUSB's uninstall; profile 3.6; "
                 "storage whole, usb2 absent, usb11 whole; uninstalled 1; "
                 "items 0") == 0, "left, log");
    in.EhciNusb = 0;
    inst_nusb_classify(&in, &r);
    inst_nusb_note(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "NUSB 3.6's storage drivers are installed and complete; "
                 "NUSB's own uninstall removed its USB 2.0 drivers. They "
                 "keep serving USB drives; nothing of NUSB is changed.") == 0,
          "left, note, no controller");

    /* The same files with a drive on another driver: unknown, the state
     * named in the list that is to be confirmed. */
    uninstalled(&in, NUSB_P_36);
    in.StorOther = 1;
    inst_nusb_classify(&in, &r);
    inst_nusb_short(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "NUSB 3.6's storage left by its uninstall: left as it "
                 "is.") == 0, "uninstalled and unknown, short");
    inst_nusb_note(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "Setup cannot tell whose USB storage driver this is. "
                 "It is left as it is, and the RDC storage driver is not "
                 "installed. Found: NUSB 3.6's storage "
                 "part without its USB 2.0 part, as NUSB's own uninstall "
                 "leaves it; 2 USB 2.0 controller(s) still set to "
                 "USBEHCI.SYS, which is not there; 1 USB storage device(s) "
                 "on another driver.") == 0,
          "uninstalled and unknown, note");
    inst_nusb_note(&r, 1, 0, t, sizeof(t));
    CHECK(strstr(t, "Confirm") == NULL, "no promise of a list to confirm");

    installed(&in, NUSB_P_33);
    put(&in, "USBSTOR.SYS", H_OTHER);
    inst_nusb_classify(&in, &r);
    inst_nusb_short(&r, 0, 0, t, sizeof(t));
    CHECK(strcmp(t, "Unknown USB storage files found: the RDC one is not "
                 "installed.") == 0 && strlen(t) <= 62, "unknown, short");

    /* The page's line holds 62 characters. */
    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        for (have = 0; have < 2; have++) {
            installed(&in, p);
            inst_nusb_classify(&in, &r);
            inst_nusb_short(&r, have, 0, t, sizeof(t));
            CHECK(strlen(t) <= 62, "coherent short fits");
            uninstalled(&in, p);
            inst_nusb_classify(&in, &r);
            inst_nusb_short(&r, have, 0, t, sizeof(t));
            CHECK(strlen(t) <= 62, "uninstalled short fits");
            clean(&in);
            inst_nusb_classify(&in, &r);
            inst_nusb_short(&r, have, 0, t, sizeof(t));
            CHECK(strlen(t) <= 62, "absent short fits");
        }
    }
    /* A buffer too small cuts the text and ends it. */
    inst_nusb_note(&r, 0, 0, t, 10);
    CHECK(strlen(t) == 9, "a short buffer");
}

/* 98 SE's own NTMAP.SYS is copied only by its 1394.INF and SBP2.INF: a
 * machine that never had a 1394 controller has none, as one with no UHCI
 * or OHCI controller has none of the four USB 1.1 drivers. */
static void test_ntmap_lack(void)
{
    NUSB_INPUT in;
    NUSB_RESULT r;

    CHECK(instNusbFile[inst_nusb_index("NTMAP.SYS")].SeMayLack,
          "NTMAP.SYS may lack on 98 SE alone");
    clean(&in);
    put(&in, "NTMAP.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE with no NTMAP.SYS in place");
    CHECK_EQ(r.Part[NUSB_PART_STOR], NUSB_PS_ABSENT, "as 98 SE has it");
    /* The same with the USB 1.1 drivers not in place either: a 98 SE
     * whose only controller is an xHCI one. */
    put(&in, "USBD.SYS", NUSB_NO);
    put(&in, "USBHUB.SYS", NUSB_NO);
    put(&in, "UHCD.SYS", NUSB_NO);
    put(&in, "OPENHCI.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE with none of the five in place");
    /* NUSB installs its own NTMAP.SYS: without it a profile is not whole. */
    installed(&in, NUSB_P_33);
    put(&in, "NTMAP.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.3 without its NTMAP.SYS");
    CHECK(has_item(&r, "NTMAP.SYS: not there"), "its item");
    installed(&in, NUSB_P_36);
    put(&in, "NTMAP.SYS", instNusbFile[inst_nusb_index("NTMAP.SYS")].Se);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.6 with 98 SE's own NTMAP.SYS");
    uninstalled(&in, NUSB_P_33);
    put(&in, "NTMAP.SYS", NUSB_NO);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "3.3's leaving without its NTMAP.SYS");
    CHECK(!r.Uninstalled, "not the uninstall's state");
}

/* 98 SE's own USB.INF and NTMAP.INF as its media has them: named 98 SE's
 * own, not required (roadmap question 1362). */
static void test_se_media(void)
{
    NUSB_INPUT in;
    NUSB_RESULT r;
    int u = inst_nusb_index("USB.INF");
    int m = inst_nusb_index("NTMAP.INF");
    int i;

    CHECK(inst_nusb_se_media(u) != NULL && hex64(inst_nusb_se_media(u)),
          "USB.INF's media bytes held");
    CHECK(inst_nusb_se_media(m) != NULL && hex64(inst_nusb_se_media(m)),
          "NTMAP.INF's media bytes held");
    for (i = 0; i < NUSB_FILES; i++) {
        if (i != u && i != m) {
            CHECK(inst_nusb_se_media(i) == NULL, instNusbFile[i].Name);
        } else {
            CHECK(instNusbFile[i].Se[0] == '*', "held only where NUSB_ANY");
            CHECK(strcmp(inst_nusb_se_media(i), instNusbFile[i].Hash[0]) != 0
                  && strcmp(inst_nusb_se_media(i), instNusbFile[i].Hash[1])
                  != 0, "no profile's bytes");
        }
    }
    CHECK(inst_nusb_se_media(-1) == NULL && inst_nusb_se_media(NUSB_FILES)
          == NULL, "out of range");
    clean(&in);
    put(&in, "USB.INF", inst_nusb_se_media(u));
    put(&in, "NTMAP.INF", inst_nusb_se_media(m));
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE with its media INFs");
    CHECK_EQ(inst_nusb_file_owner(&in, "USB.INF"), NUSB_FO_SE,
             "USB.INF named 98 SE's own");
    CHECK_EQ(inst_nusb_file_owner(&in, "ntmap.inf"), NUSB_FO_SE,
             "NTMAP.INF named 98 SE's own");
    /* Other bytes stay allowed by the rule, and are named other. */
    clean(&in);
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE with other INF bytes");
    CHECK_EQ(inst_nusb_file_owner(&in, "USB.INF"), NUSB_FO_OTHER,
             "other bytes named other");
    installed(&in, NUSB_P_33);
    put(&in, "USB.INF", inst_nusb_se_media(u));
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "3.3 beside 98 SE's own USB.INF");
}

/* The stick of the NUSB readings, as usb-stack-detection-facts.md has
 * it: the USB device on USBSTOR.SYS through USBSTOR.INF with the upper
 * filter USBNTMAP.SYS, the disk unit on USBMPHLP.PDR through
 * USBNTMAP.INF; and two EHCI controllers. */
static const char upNtmap[] = "USBNTMAP.SYS";
static const char upNtmapMulti[] = "usbntmap.sys\0\0";
static const char lowAuth[] = "USBAUTH.SYS\0";
static const char upVendor[] = "USBNTMAP.SYS\0VENDFLT.SYS\0";

static void stick(NUSB_DEV *d)
{
    memset(d, 0, 4 * sizeof(*d));
    d[0].Role = NUSB_ROLE_USB;
    d[0].Parent = -1;
    d[0].HasDriver = 1;
    d[0].DevLoader = "*NTKERN";
    d[0].Driver = "USBSTOR.SYS";
    d[0].InfPath = "USBSTOR.INF";
    d[0].Upper = upNtmap;
    d[0].UpperBytes = sizeof(upNtmap);
    d[1].Role = NUSB_ROLE_DISK;
    d[1].Parent = 0;
    d[1].HasDriver = 1;
    d[1].DevLoader = "*IOS";
    d[1].Driver = "USBMPHLP.PDR";
    d[1].InfPath = "USBNTMAP.INF";
    d[2].Role = NUSB_ROLE_EHCI;
    d[2].Parent = -1;
    d[2].HasDriver = 1;
    d[2].DevLoader = "*NTKERN";
    d[2].Driver = "USBEHCI.SYS";
    d[2].InfPath = "USB2.INF";
    d[3] = d[2];
}

/* The files of a profile, its INFs kept by name, and no binding yet. */
static void files(NUSB_INPUT *in, int p)
{
    int i;

    inst_nusb_input_clear(in);
    for (i = 0; i < NUSB_FILES; i++) {
        const char *h = instNusbFile[i].Hash[p];

        if (h[0] == '\0') {
            continue;
        }
        if (h[0] == '*') {
            h = H_SEINF;
        }
        if (instNusbFile[i].Dir == NUSB_DIR_INF) {
            inst_nusb_inf_copy(in, instNusbFile[i].Name, i, NUSB_PRESENT, h);
        } else {
            inst_nusb_file(in, i, NUSB_PRESENT, h);
        }
    }
}

static void bind_run(NUSB_INPUT *in, NUSB_DEV *d, int n, NUSB_RESULT *r)
{
    inst_nusb_bindings(in, d, n);
    inst_nusb_classify(in, r);
}

static void test_bindings(void)
{
    NUSB_INPUT in;
    NUSB_RESULT r;
    NUSB_DEV d[4];
    int p;

    /* The main case, each profile: what the readings saw. */
    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        files(&in, p);
        stick(d);
        bind_run(&in, d, 4, &r);
        CHECK_EQ(in.StorNusb, 1, "the stick's USB device on NUSB");
        CHECK_EQ(in.UnitNusb, 1, "its disk unit on NUSB");
        CHECK_EQ(in.EhciNusb, 2, "two EHCI controllers on usbehci");
        CHECK(in.StorOdd == 0 && in.Split == 0 && in.FilterGone == 0 &&
              in.FilterForeign == 0 && in.Unread == 0, "nothing else");
        CHECK_EQ(r.Outcome, NUSB_COHERENT, "a profile with its stick");
        CHECK_EQ(r.Profile, p, "its profile");
        CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_NUSB, "verdict");
    }
    /* Values in any case, the filter as a multi-string, a path. */
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Driver = "usbstor.sys";
    d[0].DevLoader = "*ntkern";
    d[0].InfPath = "C:\\WINDOWS\\INF\\usbstor.inf";
    d[0].Upper = upNtmapMulti;
    d[0].UpperBytes = sizeof(upNtmapMulti);
    d[1].Driver = "usbmphlp.pdr";
    bind_run(&in, d, 4, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "any case, multi-string, a path");
    /* A renamed copy: the driver key names the copy, found by its text. */
    files(&in, NUSB_P_33);
    inst_nusb_inf_copy(&in, "OEM3.INF", inst_nusb_index("USBSTOR.INF"),
                       NUSB_PRESENT, instNusbFile[inst_nusb_index(
                           "USBSTOR.INF")].Hash[NUSB_P_33]);
    stick(d);
    d[0].InfPath = "OEM3.INF";
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.StorNusb, 1, "bound through a renamed copy");
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "a renamed copy of the same bytes");
    CHECK_EQ(inst_nusb_inf_named(&in, "oem3.inf"),
             inst_nusb_index("USBSTOR.INF"), "the copy told by its name");
    CHECK_EQ(inst_nusb_inf_named(&in, "OEM9.INF"), -1, "an INF not found");
    CHECK_EQ(inst_nusb_inf_named(&in, ""), -1, "no InfPath");
    CHECK_EQ(inst_nusb_inf_named(&in, NULL), -1, "no InfPath at all");
    /* Read by inst_nusb_file alone, no names kept: the table's own name. */
    installed(&in, NUSB_P_33);
    CHECK_EQ(inst_nusb_inf_named(&in, "USBNTMAP.INF"),
             inst_nusb_index("USBNTMAP.INF"), "by the table's name");
    put(&in, "USBNTMAP.INF", NUSB_NO);
    CHECK_EQ(inst_nusb_inf_named(&in, "USBNTMAP.INF"), -1,
             "by the table's name, not there");
    CHECK_EQ(inst_nusb_inf_named(&in, "USBSTOR.SYS"), -1, "no INF");

    /* NUSB's file, not as NUSB's INF sets it. */
    files(&in, NUSB_P_33);
    stick(d);
    d[0].InfPath = "OEM9.INF";
    bind_run(&in, d, 4, &r);
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD, "another INF");
    CHECK_EQ(in.StorOdd, 1, "counted odd");
    CHECK_EQ(in.StorNusb, 0, "not on NUSB");
    CHECK_EQ(in.Split, 1, "its disk unit on NUSB alone");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    CHECK(has_item(&r, "1 USB storage device(s) on NUSB's files, not as "
                   "NUSB's INFs set them"), "the odd item");
    CHECK(has_item(&r, "1 USB disk(s) whose USB device and disk unit are "
                   "not both on NUSB's drivers"), "the split item");
    /* The same device with no disk unit below it yet: odd alone. */
    files(&in, NUSB_P_33);
    bind_run(&in, d, 1, &r);
    CHECK(in.StorOdd == 1 && in.Split == 0, "odd, no split");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "odd alone beside NUSB's files");
    files(&in, NUSB_P_33);
    stick(d);
    d[0].InfPath = "";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD, "no InfPath");
    d[0].InfPath = "USBSTOR.INF";
    d[0].Upper = NULL;
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD,
             "no upper filter");
    d[0].Upper = lowAuth;
    d[0].UpperBytes = sizeof(lowAuth);
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD,
             "an upper filter that is not USBNTMAP.SYS");
    stick(d);
    d[0].Lower = upNtmap;
    d[0].LowerBytes = sizeof(upNtmap);
    d[0].Upper = NULL;
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD,
             "USBNTMAP.SYS as a lower filter only");
    stick(d);
    d[0].DevLoader = "VENDOR.VXD";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD, "another loader");
    d[0].DevLoader = NULL;
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD, "no loader");
    stick(d);
    d[0].Driver = "wdmstub.sys,USBSTOR.SYS";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD,
             "in a list with another file");
    d[0].Driver = "wdmstub.sys,C:\\WINDOWS\\SYSTEM32\\DRIVERS\\USBSTOR.SYS";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD,
             "a list ending in a path");
    d[0].Driver = "C:\\WINDOWS\\SYSTEM32\\DRIVERS\\USBSTOR.SYS,wdmstub.sys";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_ODD,
             "a list starting with a path");
    d[0].Driver = "C:\\WINDOWS\\SYSTEM32\\DRIVERS\\USBSTOR.SYS";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_NUSB,
             "the file alone, with its path");
    d[0].Driver = "XUSBSTOR.SYS";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_OTHER,
             "another file whose name ends the same");
    stick(d);
    d[1].DevLoader = "*NTKERN";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 1), NUSB_B_ODD,
             "a disk unit with another loader");
    stick(d);
    d[1].InfPath = "USBSTOR.INF";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 1), NUSB_B_ODD,
             "a disk unit through the parent's INF");
    stick(d);
    d[1].InfPath = "NTMAP.INF";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 1), NUSB_B_ODD,
             "a disk unit through NTMAP.INF");
    /* The hazard of record 26 section 6.5.5: USBSTOR.INF without
     * USBNTMAP.INF, the disk unit taken by 98 SE's own NTMAP.INF. */
    files(&in, NUSB_P_33);
    put(&in, "USBNTMAP.INF", NUSB_NO);
    stick(d);
    d[1].Driver = "NTMAPHLP.PDR";
    d[1].InfPath = "NTMAP.INF";
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.UnitOther, 1, "the disk unit on another driver");
    CHECK_EQ(in.Split, 1, "parent and child apart");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");

    /* Another driver, none, this project's. */
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Driver = "VENDSTOR.SYS";
    d[0].InfPath = "OEM5.INF";
    d[0].Upper = NULL;
    d[1].Driver = "VENDSTOR.PDR";
    d[1].InfPath = "OEM5.INF";
    bind_run(&in, d, 4, &r);
    CHECK(in.StorOther == 1 && in.UnitOther == 1 && in.Split == 0,
          "a maker's driver, both halves");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown beside NUSB's files");
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Driver = "";
    d[0].DevLoader = "VENDOR.VXD";
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_OTHER,
             "a VxD's loader with no NTMPDriver");
    d[0].Problem = 28UL;
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 0), NUSB_B_NONE,
             "the same with problem 28");
    /* NUSB's USBSTOR_BULKNO section sets no driver: a device it takes
     * has none. */
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Driver = "";
    d[0].DevLoader = "";
    d[0].Upper = NULL;
    bind_run(&in, d, 1, &r);
    CHECK_EQ(in.StorFree, 1, "a device NUSB declines: no driver");
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "coherent");
    files(&in, NUSB_P_33);
    stick(d);
    d[0].HasDriver = 0;
    d[1].HasDriver = 0;
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.StorFree, 1, "no driver key");
    CHECK_EQ(in.UnitNusb + in.UnitOther, 0, "a unit with none not counted");
    CHECK_EQ(in.Split, 0, "neither half on NUSB");
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "coherent with a stick not bound");
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Rdc = 1;
    d[1].Rdc = 1;
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.StorOurs, 1, "on this project's driver");
    CHECK_EQ(in.Split, 0, "both halves this project's");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "with no record of the move");
    in.Migrated = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "as its record says");
    /* The package's own device, and the disk unit under it. */
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Package = 1;
    d[0].Driver = "RDCUAS.SYS";
    d[1].Driver = "OTHER.PDR";
    bind_run(&in, d, 4, &r);
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 1), NUSB_B_SKIP,
             "a unit under the package's device");
    CHECK(in.StorOther == 0 && in.UnitOther == 0 && in.Split == 0,
          "neither counted");
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "coherent");
    /* A failed read. */
    files(&in, NUSB_P_33);
    stick(d);
    d[1].Unread = 1;
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.Unread, 1, "counted unread");
    CHECK_EQ(in.Split, 0, "no split read from an unread half");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    CHECK_EQ(inst_nusb_dev_bound(&in, d, 4, 9), NUSB_B_UNREAD,
             "an index outside");
    CHECK_EQ(inst_nusb_dev_bound(&in, NULL, 0, 0), NUSB_B_UNREAD, "no list");
    /* More INF copies than the list holds: a name not in it cannot be
     * told. */
    files(&in, NUSB_P_33);
    for (p = in.InfSeenCount; p <= NUSB_INF_SEEN; p++) {
        inst_nusb_inf_copy(&in, "OEMX.INF", inst_nusb_index("NTMAP.INF"),
                           NUSB_PRESENT, instNusbFile[inst_nusb_index(
                               "NTMAP.INF")].Hash[NUSB_P_33]);
    }
    CHECK(in.InfSeenMore > 0, "the list overflowed");
    CHECK_EQ(inst_nusb_inf_named(&in, "OEM77.INF"), -2, "cannot be told");
    CHECK_EQ(inst_nusb_inf_named(&in, "USBSTOR.INF"),
             inst_nusb_index("USBSTOR.INF"), "one in the list still told");
    stick(d);
    d[0].InfPath = "OEM77.INF";
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.Unread, 1, "an InfPath that cannot be told is unread");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    /* A copy not found, and a kind that is no INF, keep no name. */
    files(&in, NUSB_P_33);
    p = in.InfSeenCount;
    inst_nusb_inf_copy(&in, "OEM1.INF", inst_nusb_index("USBSTOR.INF"),
                       NUSB_ABSENT, NULL);
    inst_nusb_inf_copy(&in, "OEM2.INF", inst_nusb_index("USBSTOR.SYS"),
                       NUSB_PRESENT, H_OTHER);
    inst_nusb_inf_copy(&in, "OEM2.INF", -1, NUSB_PRESENT, H_OTHER);
    CHECK_EQ(in.InfSeenCount, p, "no name kept");
    CHECK_EQ(in.File[inst_nusb_index("USBSTOR.SYS")].Differ, 0,
             "a binary untouched");

    /* Filters. */
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Lower = lowAuth;
    d[0].LowerBytes = sizeof(lowAuth);
    bind_run(&in, d, 4, &r);
    CHECK_EQ(r.Outcome, NUSB_COHERENT, "USBAUTH.SYS, NUSB's lower filter");
    files(&in, NUSB_P_33);
    put(&in, "USBAUTH.SYS", NUSB_NO);
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.FilterGone, 1, "USBAUTH.SYS named, not there");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Upper = upVendor;
    d[0].UpperBytes = sizeof(upVendor);
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.StorNusb, 1, "still on NUSB");
    CHECK_EQ(in.FilterForeign, 1, "a filter of no profile");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    CHECK(has_item(&r, "1 device filter(s) on NUSB's drivers naming a file "
                   "of no NUSB profile"), "the filter's item");
    /* The same filter on a maker's driver is that driver's own. */
    files(&in, NUSB_P_33);
    stick(d);
    d[0].Driver = "VENDSTOR.SYS";
    d[0].Upper = upVendor;
    d[0].UpperBytes = sizeof(upVendor);
    bind_run(&in, d, 1, &r);
    CHECK_EQ(in.FilterForeign, 0, "not counted on another driver");
    CHECK_EQ(in.StorOther, 1, "the device counted on another driver");
    /* Blanks and commas separate names too; a name too long for a file of
     * the table is foreign. */
    {
        static const char list[] = " USBNTMAP.SYS , USBAUTH.SYS ";
        static const char longName[] =
            "USBNTMAP.SYS\0AVERYLONGNAMEAVERYLONGNAMEAVERYLONGNAMEAVERYLONG"
            "NAMEAVERYLONGNAME.SYS\0";

        files(&in, NUSB_P_33);
        stick(d);
        d[0].Upper = list;
        d[0].UpperBytes = sizeof(list) - 1;
        bind_run(&in, d, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_COHERENT, "names with blanks and commas");
        files(&in, NUSB_P_33);
        d[0].Upper = longName;
        d[0].UpperBytes = sizeof(longName);
        bind_run(&in, d, 4, &r);
        CHECK_EQ(in.FilterForeign, 1, "a long name");
    }

    /* What NUSB's own uninstall leaves, read from the devices: the
     * controllers still name USBEHCI.SYS, which is not there. */
    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        files(&in, p);
        put(&in, "USBPORT.SYS", NUSB_NO);
        put(&in, "USBEHCI.SYS", NUSB_NO);
        put(&in, "USBHUB20.SYS", NUSB_NO);
        put(&in, "USB2.INF", NUSB_NO);
        put(&in, "_USB2UN.INF", NUSB_NO);
        stick(d);
        bind_run(&in, d, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_LEFT, "the uninstall's leaving, from devices");
        CHECK_EQ(r.EhciLeft, 2, "both controllers left");
    }
    /* An EHCI controller on another's driver is not NUSB's. */
    files(&in, NUSB_P_33);
    stick(d);
    d[2].Driver = "VIAEHCI.SYS";
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.EhciNusb, 1, "one of two");
    /* The filters of an EHCI controller are read as a storage device's. */
    files(&in, NUSB_P_33);
    stick(d);
    d[2].Upper = upVendor;
    d[2].UpperBytes = sizeof(upVendor);
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.FilterForeign, 1, "a filter of no profile on NUSB's EHCI");
    CHECK_EQ(in.EhciNusb, 2, "still counted");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    files(&in, NUSB_P_33);
    put(&in, "USBAUTH.SYS", NUSB_NO);
    stick(d);
    d[3].Lower = lowAuth;
    d[3].LowerBytes = sizeof(lowAuth);
    bind_run(&in, d, 4, &r);
    CHECK_EQ(in.FilterGone, 1, "an EHCI filter naming an absent file");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    CHECK_EQ(in.Split, 0, "no split from a controller");

    /* 98 SE alone, a stick with no driver: cleanly absent. */
    clean(&in);
    stick(d);
    d[0].HasDriver = 0;
    d[0].Upper = NULL;
    d[1].HasDriver = 0;
    bind_run(&in, d, 2, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "98 SE alone, a stick with no driver");
    /* A filter left naming NUSB's file, which is not there: a device that
     * would not start (section 7.5, item 4). */
    clean(&in);
    d[0].Upper = upNtmap;
    bind_run(&in, d, 2, &r);
    CHECK_EQ(in.FilterGone, 1, "98 SE alone, a filter left behind");
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "unknown");
    clean(&in);
    stick(d);
    d[0].Driver = "VENDSTOR.SYS";
    d[0].Upper = NULL;
    d[1].Driver = "VENDSTOR.PDR";
    bind_run(&in, d, 2, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "98 SE alone, a maker's driver");
    /* Odd and split alone keep it from cleanly absent. */
    clean(&in);
    in.StorOdd = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "an odd binding alone");
    clean(&in);
    in.Split = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a split alone");
    clean(&in);
    in.FilterForeign = 1;
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a foreign filter alone");
}

/* ---- The engine's wiring (task 11.22; design record 0002, section 7.7) -- */

/* A read as the engine makes it of a device whose driver key and values
 * are all there. */
static void read_all(NUSB_READ *r, int role, const char *loader,
                     const char *driver, const char *inf)
{
    memset(r, 0, sizeof(*r));
    r->Role = role;
    r->Key = NUSB_RD_READ;
    r->LoaderRd = NUSB_RD_READ;
    r->Loader = loader;
    r->DriverRd = NUSB_RD_READ;
    r->Driver = driver;
    r->InfRd = NUSB_RD_READ;
    r->InfPath = inf;
    r->UpperRd = NUSB_RD_NOT;
    r->LowerRd = NUSB_RD_NOT;
    r->ParentRd = role == NUSB_ROLE_DISK ? NUSB_RD_READ : NUSB_RD_NOT;
}

static void test_wiring_rules(void)
{
    NUSB_READ r;
    NUSB_DEV d;
    static const char *const ids[3] = {
        "USB\\VID_0781&PID_5567\\1", NULL, "USBSTOR\\DISK&VEN_X\\1"
    };
    static const char *const idsEmpty[2] = { "", "USB\\VID_1\\1" };

    /* The role: EHCI before the storage kinds; none, no record. */
    CHECK_EQ(inst_nusb_role(1, 0, 0), NUSB_ROLE_EHCI, "role: EHCI");
    CHECK_EQ(inst_nusb_role(1, 1, 1), NUSB_ROLE_EHCI, "role: EHCI first");
    CHECK_EQ(inst_nusb_role(0, 1, 0), NUSB_ROLE_USB, "role: Bulk-Only");
    CHECK_EQ(inst_nusb_role(0, 1, 1), NUSB_ROLE_USB, "role: USB first");
    CHECK_EQ(inst_nusb_role(0, 0, 1), NUSB_ROLE_DISK, "role: disk unit");
    CHECK_EQ(inst_nusb_role(0, 0, 0), -1, "role: none");

    /* Everything read. */
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "OEM3.INF");
    r.Package = 1;
    r.Problem = 28UL;
    r.UpperRd = NUSB_RD_READ;
    r.Upper = upNtmapMulti;
    r.UpperBytes = sizeof(upNtmapMulti);
    r.LowerRd = NUSB_RD_READ;
    r.Lower = lowAuth;
    r.LowerBytes = sizeof(lowAuth);
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Role, NUSB_ROLE_USB, "fill: the role");
    CHECK_EQ(d.Parent, -1, "fill: no parent yet");
    CHECK_EQ(d.Package, 1, "fill: the package's");
    CHECK_EQ(d.Rdc, 0, "fill: not the RDC driver");
    CHECK_EQ(d.Unread, 0, "fill: nothing failed");
    CHECK_EQ(d.HasDriver, 1, "fill: a driver key");
    CHECK_EQ((int)d.Problem, 28, "fill: the problem");
    CHECK(strcmp(d.DevLoader, "*NTKERN") == 0, "fill: the loader");
    CHECK(strcmp(d.Driver, "USBSTOR.SYS") == 0, "fill: the driver file");
    CHECK(strcmp(d.InfPath, "OEM3.INF") == 0, "fill: InfPath");
    CHECK(d.Upper == upNtmapMulti && d.UpperBytes == sizeof(upNtmapMulti),
          "fill: the upper filters");
    CHECK(d.Lower == lowAuth && d.LowerBytes == sizeof(lowAuth),
          "fill: the lower filters");

    /* On this project's storage driver (design record 0002, section
     * 7.8.1): the USB device's NTMPDriver rdcumsc.sys alone through
     * rdcumsc.inf, or the disk unit's PortDriver rdcumsio.pdr alone through
     * rdcumsio.inf. */
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "rdcumsc.sys", "rdcumsc.inf");
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Rdc, 1, "fill: this project's, the USB device");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN",
             "C:\\WINDOWS\\SYSTEM32\\DRIVERS\\rdcumsc.sys",
             "C:\\WINDOWS\\INF\\rdcumsc.inf");
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Rdc, 1, "fill: the file and INF with their paths");
    read_all(&r, NUSB_ROLE_DISK, "*IOS", "rdcumsio.pdr", "rdcumsio.inf");
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Rdc, 1, "fill: this project's, the disk unit");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "rdcumsc.sys", "OEM9.INF");
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Rdc, 0, "fill: not through another INF");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "wdmstub.sys,rdcumsc.sys",
             "rdcumsc.inf");
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Rdc, 0, "fill: not in a list with another file");
    read_all(&r, NUSB_ROLE_EHCI, "*NTKERN", "rdcumsc.sys", "rdcumsc.inf");
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Rdc, 0, "fill: not for an EHCI controller");

    /* No driver key named, or one not there: no driver, its values not
     * taken, and nothing failed though they were never read. */
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.Key = NUSB_RD_NOT;
    r.LoaderRd = NUSB_RD_UNREAD;
    r.DriverRd = NUSB_RD_UNREAD;
    r.InfRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.HasDriver, 0, "no key: no driver");
    CHECK_EQ(d.Unread, 0, "no key: its values are not failed reads");
    CHECK(d.DevLoader[0] == '\0' && d.Driver[0] == '\0' &&
          d.InfPath[0] == '\0', "no key: no values");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.Key = NUSB_RD_NOT;
    inst_nusb_dev_fill(&d, &r);
    CHECK(d.HasDriver == 0 && d.DevLoader[0] == '\0' &&
          d.Driver[0] == '\0' && d.InfPath[0] == '\0',
          "no key: values said read are not taken");

    /* A driver key that will not open, and each value that fails. */
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.Key = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "the key unread");
    CHECK_EQ(d.HasDriver, 0, "the key unread: no driver taken");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.LoaderRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "the loader unread");
    CHECK(d.DevLoader[0] == '\0', "the loader unread: not taken");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.DriverRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "the driver file unread");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.InfRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "InfPath unread");
    read_all(&r, NUSB_ROLE_EHCI, "*NTKERN", "USBEHCI.SYS", "USB2.INF");
    r.UpperRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "the upper filters unread");
    CHECK(d.Upper == NULL, "the upper filters unread: not taken");
    read_all(&r, NUSB_ROLE_EHCI, "*NTKERN", "USBEHCI.SYS", "USB2.INF");
    r.LowerRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "the lower filters unread");
    /* With no driver key the filters are still the Enum key's. */
    read_all(&r, NUSB_ROLE_USB, "", "", "");
    r.Key = NUSB_RD_NOT;
    r.UpperRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "no key, the filters unread");

    /* Values not there: empty, not failed. */
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.LoaderRd = NUSB_RD_NOT;
    r.InfRd = NUSB_RD_NOT;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 0, "values absent: not failed");
    CHECK(d.DevLoader[0] == '\0' && d.InfPath[0] == '\0' &&
          strcmp(d.Driver, "USBSTOR.SYS") == 0, "values absent: empty");
    CHECK(d.Upper == NULL && d.Lower == NULL, "no filters: none");

    /* A disk unit whose parent could not be read; a USB device's parent
     * is not asked. */
    read_all(&r, NUSB_ROLE_DISK, "*IOS", "USBMPHLP.PDR", "USBNTMAP.INF");
    r.ParentRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 1, "a disk unit's parent unread");
    read_all(&r, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "USBSTOR.INF");
    r.ParentRd = NUSB_RD_UNREAD;
    inst_nusb_dev_fill(&d, &r);
    CHECK_EQ(d.Unread, 0, "a USB device's parent is not read");

    /* The parent by its id. */
    CHECK_EQ(inst_nusb_parent(ids, 3, "usb\\vid_0781&pid_5567\\1"), 0,
             "parent: any case");
    CHECK_EQ(inst_nusb_parent(ids, 3, "USBSTOR\\DISK&VEN_X\\1"), 2,
             "parent: past an empty slot");
    CHECK_EQ(inst_nusb_parent(ids, 3, "PCI\\VEN_8086"), -1, "parent: none");
    CHECK_EQ(inst_nusb_parent(ids, 3, ""), -1, "parent: unread");
    CHECK_EQ(inst_nusb_parent(idsEmpty, 2, ""), -1,
             "parent: unread, never a record with no id");
    CHECK_EQ(inst_nusb_parent(ids, 3, NULL), -1, "parent: NULL");
    CHECK_EQ(inst_nusb_parent(ids, 0, "USB\\VID_0781&PID_5567\\1"), -1,
             "parent: no records");

    /* The verdicts' names. */
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_NONE), "no driver") == 0,
          "name: none");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_NUSB),
                 "NUSB's, as its INF sets it") == 0, "name: NUSB's");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_OTHER), "another driver") == 0,
          "name: another");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_ODD),
                 "NUSB's file, not as NUSB's INF sets it") == 0, "name: odd");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_RDC),
                 "the RDC storage driver") == 0, "name: RDC");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_UNREAD), "not read") == 0,
          "name: unread");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_SKIP), "this package's") == 0,
          "name: the package's");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_ME), "Windows ME inbox storage") == 0,
          "name: ME inbox");
    CHECK(strcmp(inst_nusb_bound_name(NUSB_B_ME + 1), "?") == 0 &&
          strcmp(inst_nusb_bound_name(-1), "?") == 0, "name: out of range");
}

/* The engine's sequence on a model machine: the files, every INF copy by
 * its name, one record per device filled from what was read, the parent
 * found by id, the bindings, the outcome. */
typedef struct WDEV {
    const char *Id;
    const char *ParentId;   /* a disk unit: its parent's id as read; ""
                               unread                                  */
    NUSB_READ R;
} WDEV;

static void wire_run(NUSB_INPUT *in, WDEV *w, int n, NUSB_RESULT *r)
{
    NUSB_DEV d[8];
    const char *ids[8];
    int i;

    for (i = 0; i < n && i < 8; i++) {
        inst_nusb_dev_fill(&d[i], &w[i].R);
        ids[i] = w[i].Id;
    }
    for (i = 0; i < n && i < 8; i++) {
        if (d[i].Role == NUSB_ROLE_DISK) {
            d[i].Parent = inst_nusb_parent(ids, n, w[i].ParentId);
        }
    }
    inst_nusb_bindings(in, d, n);
    inst_nusb_classify(in, r);
}

/* A profile's files with USBSTOR.INF found as the renamed copy OEM3.INF in
 * INF\OTHER and the others under their own names. */
static void files_renamed(NUSB_INPUT *in, int p)
{
    int i;
    int k = inst_nusb_index("USBSTOR.INF");

    files(in, p);
    /* files() kept USBSTOR.INF by its own name; read again as the
     * renamed copy alone. */
    in->File[k].State = NUSB_ABSENT;
    in->File[k].Copies = 0;
    for (i = 0; i < in->InfSeenCount; i++) {
        if (in->InfSeenKind[i] == k) {
            in->InfSeenKind[i] = in->InfSeenKind[in->InfSeenCount - 1];
            memcpy(in->InfSeen[i], in->InfSeen[in->InfSeenCount - 1],
                   NUSB_INF_NAME);
            in->InfSeenCount--;
            break;
        }
    }
    inst_nusb_inf_copy(in, "OEM3.INF", k, NUSB_PRESENT,
                       instNusbFile[k].Hash[p]);
}

static void stick_read(WDEV *w)
{
    memset(w, 0, 4 * sizeof(*w));
    w[0].Id = "USB\\VID_0781&PID_5567\\4C53";
    read_all(&w[0].R, NUSB_ROLE_USB, "*NTKERN", "USBSTOR.SYS", "OEM3.INF");
    w[0].R.UpperRd = NUSB_RD_READ;
    w[0].R.Upper = upNtmapMulti;
    w[0].R.UpperBytes = sizeof(upNtmapMulti) - 1;
    w[1].Id = "USBSTOR\\DISK&VEN_SANDISK\\4C53";
    w[1].ParentId = "usb\\vid_0781&pid_5567\\4c53";
    read_all(&w[1].R, NUSB_ROLE_DISK, "*IOS", "USBMPHLP.PDR",
             "USBNTMAP.INF");
    w[2].Id = "PCI\\VEN_8086&DEV_24CD\\0";
    read_all(&w[2].R, NUSB_ROLE_EHCI, "*NTKERN", "USBEHCI.SYS", "USB2.INF");
    w[3] = w[2];
    w[3].Id = "PCI\\VEN_8086&DEV_24CD\\1";
}

static void test_wiring_run(void)
{
    NUSB_INPUT in;
    NUSB_RESULT r;
    WDEV w[6];
    int p;

    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        /* The main case: NUSB installed, its USBSTOR.INF in effect as a
         * renamed copy, a stick on it and two EHCI controllers. */
        files_renamed(&in, p);
        stick_read(w);
        wire_run(&in, w, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_COHERENT, "wired: the main case");
        CHECK_EQ(r.Profile, p, "wired: its profile");
        CHECK(in.StorNusb == 1 && in.UnitNusb == 1 && in.EhciNusb == 2 &&
              in.Split == 0 && in.StorOdd == 0 && in.Unread == 0,
              "wired: the counts");
        CHECK(r.StorByNusb, "wired: NUSB serves the stick");

        /* InfPath naming an INF not among the copies read. */
        files_renamed(&in, p);
        stick_read(w);
        w[0].R.InfPath = "OEM9.INF";
        wire_run(&in, w, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "wired: InfPath names no copy");
        CHECK_EQ(in.StorOdd, 1, "wired: InfPath names no copy, odd");
        CHECK_EQ(in.Split, 1, "wired: InfPath names no copy, split");

        /* The upper filter missing on the USB device. */
        files_renamed(&in, p);
        stick_read(w);
        w[0].R.UpperRd = NUSB_RD_NOT;
        wire_run(&in, w, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "wired: no USBNTMAP.SYS");

        /* The disk unit's parent not read. */
        files_renamed(&in, p);
        stick_read(w);
        w[1].ParentId = "";
        w[1].R.ParentRd = NUSB_RD_UNREAD;
        wire_run(&in, w, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "wired: the parent unread");
        CHECK(in.Unread >= 1, "wired: the parent unread, a failed read");

        /* The disk unit under 98 SE's own NTMAP: a split. */
        files_renamed(&in, p);
        stick_read(w);
        w[1].R.Driver = "NTMAPHLP.PDR";
        w[1].R.InfPath = "NTMAP.INF";
        wire_run(&in, w, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "wired: the unit on NTMAP");
        CHECK(in.Split == 1 && in.UnitOther == 1, "wired: split, the unit's");

        /* A driver key that will not open. */
        files_renamed(&in, p);
        stick_read(w);
        w[0].R.Key = NUSB_RD_UNREAD;
        wire_run(&in, w, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "wired: a driver key unread");

        /* An EHCI controller's filter value unread. */
        files_renamed(&in, p);
        stick_read(w);
        w[2].R.LowerRd = NUSB_RD_UNREAD;
        wire_run(&in, w, 4, &r);
        CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "wired: a filter unread");
    }

    /* A 98 SE that never had NUSB: a stick with no driver (no key named),
     * a disk unit nowhere; and a UAS drive of this package's with its disk
     * unit on another driver beneath it. */
    clean(&in);
    memset(w, 0, sizeof(w));
    w[0].Id = "USB\\VID_1234&PID_0001\\1";
    read_all(&w[0].R, NUSB_ROLE_USB, "", "", "");
    w[0].R.Key = NUSB_RD_NOT;
    w[1].Id = "USB\\VID_1234&PID_0002\\1";
    read_all(&w[1].R, NUSB_ROLE_USB, "*NTKERN", "RDCUAS.SYS", "OEM5.INF");
    w[1].R.Package = 1;
    w[2].Id = "USBSTOR\\DISK&VEN_UAS\\1";
    w[2].ParentId = "USB\\VID_1234&PID_0002\\1";
    read_all(&w[2].R, NUSB_ROLE_DISK, "*IOS", "OTHER.PDR", "OTHER.INF");
    wire_run(&in, w, 3, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "wired: clean, the package's skipped");
    CHECK(in.StorFree == 1 && in.UnitOther == 0 && in.Unread == 0,
          "wired: clean, the counts");

    /* The rerun after this project's install: 98 SE alone, a stick on this
     * project's driver, reads cleanly absent (design record 0072, section
     * 3), so the next run stages the front end again. */
    clean(&in);
    memset(w, 0, sizeof(w));
    w[0].Id = "USB\\VID_0781&PID_5567\\1";
    read_all(&w[0].R, NUSB_ROLE_USB, "*NTKERN", "rdcumsc.sys",
             "rdcumsc.inf");
    w[1].Id = "USBSTOR\\DISK&VEN_SANDISK\\1";
    w[1].ParentId = "USB\\VID_0781&PID_5567\\1";
    read_all(&w[1].R, NUSB_ROLE_DISK, "*IOS", "rdcumsio.pdr",
             "rdcumsio.inf");
    wire_run(&in, w, 2, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "wired: 98 SE alone with its own install");
    CHECK(in.StorOurs == 1 && in.Split == 0 && in.StorOther == 0,
          "wired: the stick on this project's driver, no split");

    /* The same machine with a stick on another driver: not clean. */
    clean(&in);
    w[0].R.Key = NUSB_RD_READ;
    w[0].R.Driver = "VENDOR.SYS";
    w[0].R.Loader = "*NTKERN";
    wire_run(&in, w, 3, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "wired: a stick on another driver");

    /* What NUSB 3.3's own uninstall leaves, the controllers still set to
     * the deleted USBEHCI.SYS: the fourth outcome. */
    files_renamed(&in, NUSB_P_33);
    in.File[inst_nusb_index("USBPORT.SYS")].State = NUSB_ABSENT;
    in.File[inst_nusb_index("USBEHCI.SYS")].State = NUSB_ABSENT;
    in.File[inst_nusb_index("USBHUB20.SYS")].State = NUSB_ABSENT;
    in.File[inst_nusb_index("USB2.INF")].State = NUSB_ABSENT;
    in.File[inst_nusb_index("_USB2UN.INF")].State = NUSB_ABSENT;
    stick_read(w);
    wire_run(&in, w, 4, &r);
    CHECK_EQ(r.Outcome, NUSB_LEFT, "wired: left by the uninstall");
    CHECK_EQ(r.EhciLeft, 2, "wired: the controllers still set");
}

/* ---- The reading itself, inst_nusb_read_devs, on a registry of tables -- */

typedef struct SKEY { const char *Path; int State; } SKEY;
typedef struct SVAL {
    const char *Path;
    const char *Name;
    int State;
    const char *Text;
} SVAL;
typedef struct SFLT {
    const char *Id;
    const char *Name;
    int State;
    const char *Bytes;
    size_t N;
    size_t Copy;            /* bytes the reader writes, 0: N            */
} SFLT;
typedef struct SPAR { const char *Id; const char *Parent; } SPAR;

typedef struct STUB {
    NUSB_DEVIN Dev[8];
    int Skip[8];            /* not a present devnode                    */
    int Count;
    SKEY Key[8];
    int NKey;
    SVAL Val[32];
    int NVal;
    SFLT Flt[16];
    int NFlt;
    SPAR Par[8];
    int NPar;
    int KeyCalls;
    int AllocFail;          /* the n-th allocation fails (1-based)      */
    int Allocs;
    int Frees;
    char Log[64][400];
    int NLog;
} STUB;

static STUB stub;

static int s_dev(void *ctx, int i, NUSB_DEVIN *out)
{
    STUB *s = (STUB *)ctx;

    if (i < 0 || i >= s->Count || s->Skip[i]) {
        return 0;
    }
    *out = s->Dev[i];
    return 1;
}

static int s_key(void *ctx, const char *path)
{
    STUB *s = (STUB *)ctx;
    int i;

    s->KeyCalls++;
    for (i = 0; i < s->NKey; i++) {
        if (strcmp(s->Key[i].Path, path) == 0) {
            return s->Key[i].State;
        }
    }
    return NUSB_RD_NOT;
}

static int s_text(void *ctx, const char *path, const char *name, char *buf,
                  size_t cap)
{
    STUB *s = (STUB *)ctx;
    int i;

    for (i = 0; i < s->NVal; i++) {
        if (strcmp(s->Val[i].Path, path) == 0 &&
            strcmp(s->Val[i].Name, name) == 0) {
            if (s->Val[i].Text != NULL) {
                strncpy(buf, s->Val[i].Text, cap);
            }
            return s->Val[i].State;
        }
    }
    return NUSB_RD_NOT;
}

static int s_filter(void *ctx, const char *id, const char *name, char *buf,
                    size_t cap, size_t *bytes)
{
    STUB *s = (STUB *)ctx;
    int i;

    for (i = 0; i < s->NFlt; i++) {
        if (strcmp(s->Flt[i].Id, id) == 0 &&
            strcmp(s->Flt[i].Name, name) == 0) {
            if (s->Flt[i].Bytes != NULL) {
                size_t c = s->Flt[i].Copy != 0 ? s->Flt[i].Copy :
                           s->Flt[i].N;

                memcpy(buf, s->Flt[i].Bytes, c < cap ? c : cap);
            }
            *bytes = s->Flt[i].N;
            return s->Flt[i].State;
        }
    }
    return NUSB_RD_NOT;
}

static int s_parent(void *ctx, const char *id, char *buf, size_t cap)
{
    STUB *s = (STUB *)ctx;
    int i;

    for (i = 0; i < s->NPar; i++) {
        if (strcmp(s->Par[i].Id, id) == 0) {
            strncpy(buf, s->Par[i].Parent, cap);
            return 1;
        }
    }
    return 0;
}

static void *s_alloc(size_t n)
{
    void *p;

    stub.Allocs++;
    if (stub.AllocFail == stub.Allocs) {
        return NULL;
    }
    p = malloc(n);
    if (p != NULL) {
        memset(p, 0, n);
    }
    return p;
}

static void s_free(void *p)
{
    stub.Frees++;
    free(p);
}

static void s_log(void *ctx, const char *line)
{
    STUB *s = (STUB *)ctx;

    if (s->NLog < 64) {
        strncpy(s->Log[s->NLog], line, sizeof(s->Log[0]) - 1);
        s->Log[s->NLog][sizeof(s->Log[0]) - 1] = '\0';
        s->NLog++;
    }
}

static int s_logged(const char *text)
{
    int i;

    for (i = 0; i < stub.NLog; i++) {
        if (strstr(stub.Log[i], text) != NULL) {
            return 1;
        }
    }
    return 0;
}

static void s_reg(NUSB_REG *reg)
{
    memset(reg, 0, sizeof(*reg));
    reg->Ctx = &stub;
    reg->Count = stub.Count;
    reg->Dev = s_dev;
    reg->Key = s_key;
    reg->Text = s_text;
    reg->Filter = s_filter;
    reg->Parent = s_parent;
    reg->Alloc = s_alloc;
    reg->Free = s_free;
    reg->Log = s_log;
}

static void s_val(const char *path, const char *name, int state,
                  const char *text)
{
    SVAL *v = &stub.Val[stub.NVal++];

    v->Path = path;
    v->Name = name;
    v->State = state;
    v->Text = text;
}

static SVAL *s_find(const char *path, const char *name)
{
    int i;

    for (i = 0; i < stub.NVal; i++) {
        if (strcmp(stub.Val[i].Path, path) == 0 &&
            strcmp(stub.Val[i].Name, name) == 0) {
            return &stub.Val[i];
        }
    }
    return NULL;
}

#define K_STICK "System\\CurrentControlSet\\Services\\Class\\USB\\0003"
#define K_DISK  "System\\CurrentControlSet\\Services\\Class\\DiskDrive\\0001"
#define K_EHCI  "System\\CurrentControlSet\\Services\\Class\\USB\\0001"
#define I_STICK "USB\\VID_0781&PID_5567\\4C53"
#define I_DISK  "USBSTOR\\DISK&VEN_SANDISK&PROD_CRUZER\\4C53"

static const char flUpper[] = "USBNTMAP.SYS\0";

/* As the readings found it under NUSB (section 7.6): the stick, its disk
 * unit, two EHCI controllers, a PCI bridge (no role) and a devnode that is
 * not present. */
static void s_main(void)
{
    memset(&stub, 0, sizeof(stub));
    stub.Count = 6;
    stub.Dev[0].Id = I_STICK;
    stub.Dev[0].Bulk = 1;
    stub.Dev[0].DriverNamed = 1;
    stub.Dev[0].KeyPath = K_STICK;
    stub.Dev[1].Id = I_DISK;
    stub.Dev[1].Unit = 1;
    stub.Dev[1].DriverNamed = 1;
    stub.Dev[1].KeyPath = K_DISK;
    stub.Dev[2].Id = "PCI\\VEN_8086&DEV_24CD&SUBSYS_00000000\\0";
    stub.Dev[2].Ehci = 1;
    stub.Dev[2].DriverNamed = 1;
    stub.Dev[2].KeyPath = K_EHCI;
    stub.Dev[3] = stub.Dev[2];
    stub.Dev[3].Id = "PCI\\VEN_8086&DEV_24CD&SUBSYS_00000000\\1";
    stub.Dev[4].Id = "PCI\\VEN_8086&DEV_244E\\0";
    stub.Dev[4].DriverNamed = 1;
    stub.Dev[4].KeyPath = "System\\CurrentControlSet\\Services\\Class\\System\\0009";
    stub.Dev[5].Id = "USB\\VID_1234&PID_0001\\GONE";
    stub.Dev[5].Bulk = 1;
    stub.Skip[5] = 1;
    stub.Key[0].Path = K_STICK;
    stub.Key[0].State = NUSB_RD_READ;
    stub.Key[1].Path = K_DISK;
    stub.Key[1].State = NUSB_RD_READ;
    stub.Key[2].Path = K_EHCI;
    stub.Key[2].State = NUSB_RD_READ;
    stub.NKey = 3;
    s_val(K_STICK, "DevLoader", NUSB_RD_READ, "*NTKERN");
    s_val(K_STICK, "NTMPDriver", NUSB_RD_READ, "USBSTOR.SYS");
    s_val(K_STICK, "InfPath", NUSB_RD_READ, "OEM3.INF");
    s_val(K_DISK, "DevLoader", NUSB_RD_READ, "*IOS");
    s_val(K_DISK, "PortDriver", NUSB_RD_READ, "USBMPHLP.PDR");
    s_val(K_DISK, "InfPath", NUSB_RD_READ, "USBNTMAP.INF");
    s_val(K_EHCI, "DevLoader", NUSB_RD_READ, "*NTKERN");
    s_val(K_EHCI, "NTMPDriver", NUSB_RD_READ, "USBEHCI.SYS");
    s_val(K_EHCI, "InfPath", NUSB_RD_READ, "USB2.INF");
    stub.Flt[0].Id = I_STICK;
    stub.Flt[0].Name = "UpperFilters";
    stub.Flt[0].State = NUSB_RD_READ;
    stub.Flt[0].Bytes = flUpper;
    stub.Flt[0].N = sizeof(flUpper) - 1;
    stub.NFlt = 1;
    stub.Par[0].Id = I_DISK;
    stub.Par[0].Parent = "usb\\vid_0781&pid_5567\\4c53";
    stub.NPar = 1;
}

static int s_run(NUSB_INPUT *in, NUSB_RESULT *r)
{
    NUSB_REG reg;
    int n;

    s_reg(&reg);
    n = inst_nusb_read_devs(&reg, in);
    inst_nusb_classify(in, r);
    return n;
}

static void test_wiring_reader(void)
{
    static char big[NUSB_FILTER_BYTES + 8];
    NUSB_INPUT in;
    NUSB_RESULT r;
    int p;
    int k;
    int n;

    /* Win32's answers as numbers. */
    CHECK_EQ(inst_nusb_rd_key(0UL), NUSB_RD_READ, "key: opened");
    CHECK_EQ(inst_nusb_rd_key(2UL), NUSB_RD_NOT, "key: not there");
    CHECK_EQ(inst_nusb_rd_key(5UL), NUSB_RD_UNREAD, "key: access denied");
    CHECK_EQ(inst_nusb_rd_key(3UL), NUSB_RD_UNREAD, "key: path not found");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 7UL, 14UL, 1024UL), NUSB_RD_READ,
             "filter: a multi-string");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 1UL, 13UL, 1024UL), NUSB_RD_READ,
             "filter: a string");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 3UL, 13UL, 1024UL), NUSB_RD_READ,
             "filter: binary");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 4UL, 4UL, 1024UL), NUSB_RD_UNREAD,
             "filter: a DWORD");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 2UL, 13UL, 1024UL), NUSB_RD_UNREAD,
             "filter: an expandable string");
    CHECK_EQ(inst_nusb_rd_filter(2UL, 0UL, 0UL, 1024UL), NUSB_RD_NOT,
             "filter: not there");
    CHECK_EQ(inst_nusb_rd_filter(234UL, 7UL, 2000UL, 1024UL), NUSB_RD_UNREAD,
             "filter: more data");
    CHECK_EQ(inst_nusb_rd_filter(5UL, 7UL, 0UL, 1024UL), NUSB_RD_UNREAD,
             "filter: another failure");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 7UL, 1021UL, 1024UL), NUSB_RD_READ,
             "filter: the longest kept whole");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 7UL, 1022UL, 1024UL), NUSB_RD_UNREAD,
             "filter: one byte more");
    CHECK_EQ(inst_nusb_rd_filter(0UL, 7UL, 0UL, 2UL), NUSB_RD_UNREAD,
             "filter: no room for the NULs");

    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        /* The main case, read through the readers. */
        files_renamed(&in, p);
        s_main();
        n = s_run(&in, &r);
        CHECK_EQ(n, 4, "read: four records, the bridge and the absent "
                 "devnode none");
        CHECK_EQ(r.Outcome, NUSB_COHERENT, "read: the main case coherent");
        CHECK_EQ(r.Profile, p, "read: its profile");
        CHECK(in.StorNusb == 1 && in.UnitNusb == 1 && in.EhciNusb == 2 &&
              in.Split == 0 && in.Unread == 0, "read: the counts");
        CHECK_EQ(stub.Allocs, stub.Frees, "read: everything freed");
        CHECK(s_logged("nusb: " I_STICK " role 0, problem 0, loader *NTKERN, "
                       "driver USBSTOR.SYS, InfPath OEM3.INF, parent -: "
                       "NUSB's, as its INF sets it"), "read: the stick logged");
        CHECK(s_logged("nusb: " I_DISK " role 1, problem 0, loader *IOS, "
                       "driver USBMPHLP.PDR, InfPath USBNTMAP.INF, parent "
                       I_STICK ": NUSB's"), "read: the disk unit logged");
        CHECK(s_logged("nusb: " I_STICK " UpperFilters: USBNTMAP.SYS"),
              "read: the filter logged");
        CHECK(!s_logged("PID_0001\\GONE") && !s_logged("DEV_244E"),
              "read: no record logged for the others");

        /* The disk unit's driver file is its PortDriver, not NTMPDriver. */
        files_renamed(&in, p);
        s_main();
        s_find(K_DISK, "PortDriver")->Name = "NTMPDriver";
        s_run(&in, &r);
        CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "read: the disk unit's PortDriver");

        /* The stick's key not there: no driver, a split with its unit. */
        files_renamed(&in, p);
        s_main();
        stub.Key[0].State = NUSB_RD_NOT;
        s_run(&in, &r);
        CHECK(in.StorFree == 1 && in.Split == 1 && in.Unread == 0,
              "read: a key not there is no driver");
        /* Unreadable: a failed read. */
        files_renamed(&in, p);
        s_main();
        stub.Key[0].State = NUSB_RD_UNREAD;
        s_run(&in, &r);
        CHECK(r.Outcome == NUSB_UNKNOWN && in.Unread >= 1,
              "read: a key that will not open");
        /* An answer outside the three: a failed read. */
        files_renamed(&in, p);
        s_main();
        stub.Key[0].State = 7;
        s_run(&in, &r);
        CHECK(in.Unread >= 1, "read: a key's odd answer");
        /* A path that cannot be built: a failed read, the key not asked. */
        files_renamed(&in, p);
        s_main();
        stub.Dev[0].KeyPath = NULL;
        s_run(&in, &r);
        CHECK(in.Unread >= 1, "read: no path");
        /* The disk unit's and the two controllers' keys alone; the
         * bridge, of no role, is not read. */
        CHECK_EQ(stub.KeyCalls, 3, "read: no path, its key not opened");

        /* Each value unread. */
        for (k = 0; k < 3; k++) {
            static const char *const nm[3] = {
                "DevLoader", "NTMPDriver", "InfPath"
            };
            files_renamed(&in, p);
            s_main();
            s_find(K_STICK, nm[k])->State = NUSB_RD_UNREAD;
            s_run(&in, &r);
            CHECK(r.Outcome == NUSB_UNKNOWN && in.Unread >= 1, nm[k]);
        }
        /* A value not there: empty, not a failed read. */
        files_renamed(&in, p);
        s_main();
        s_find(K_STICK, "InfPath")->State = NUSB_RD_NOT;
        s_run(&in, &r);
        CHECK(r.Outcome == NUSB_UNKNOWN && in.Unread == 0 && in.StorOdd == 1,
              "read: no InfPath, odd");

        /* The filters: unread, too long for the buffer, the longest. */
        files_renamed(&in, p);
        s_main();
        stub.Flt[0].State = NUSB_RD_UNREAD;
        s_run(&in, &r);
        CHECK(r.Outcome == NUSB_UNKNOWN && in.Unread >= 1,
              "read: the upper filters unread");
        files_renamed(&in, p);
        s_main();
        memset(big, 'A', sizeof(big));
        stub.Flt[0].Bytes = big;
        stub.Flt[0].N = NUSB_FILTER_BYTES - 1;
        s_run(&in, &r);
        CHECK(in.Unread >= 1, "read: a filter past the buffer");
        files_renamed(&in, p);
        s_main();
        stub.Flt[0].Bytes = big;
        stub.Flt[0].N = NUSB_FILTER_BYTES - 2;
        s_run(&in, &r);
        CHECK(in.Unread == 0 && in.StorOdd == 1,
              "read: the longest filter, terminated, no USBNTMAP.SYS");
        /* The filter's string left without its NULs by the reader, bytes
         * beyond its count written. */
        files_renamed(&in, p);
        s_main();
        stub.Flt[0].Bytes = "USBNTMAP.SYSXX";
        stub.Flt[0].N = 12;
        stub.Flt[0].Copy = 14;
        s_run(&in, &r);
        CHECK_EQ(r.Outcome, NUSB_COHERENT, "read: the bytes counted alone");
        CHECK(s_logged("UpperFilters: USBNTMAP.SYS") &&
              !s_logged("USBNTMAP.SYSXX"), "read: the value ended at its count");
        /* The lower filters on an EHCI controller unread. */
        files_renamed(&in, p);
        s_main();
        stub.Flt[1].Id = stub.Dev[2].Id;
        stub.Flt[1].Name = "LowerFilters";
        stub.Flt[1].State = NUSB_RD_UNREAD;
        stub.NFlt = 2;
        s_run(&in, &r);
        CHECK(in.Unread >= 1, "read: an EHCI filter unread");

        /* The parent unread, and a parent that is no record. */
        files_renamed(&in, p);
        s_main();
        stub.NPar = 0;
        s_run(&in, &r);
        CHECK(r.Outcome == NUSB_UNKNOWN && in.Unread >= 1,
              "read: the parent unread");
        CHECK(s_logged("parent unread"), "read: the parent unread logged");
        files_renamed(&in, p);
        s_main();
        stub.Par[0].Parent = "USB\\ROOT_HUB20\\4&1";
        s_run(&in, &r);
        CHECK(r.Outcome == NUSB_COHERENT && in.Split == 0,
              "read: a parent of no record, the unit alone");
    }

    /* A 98 SE that never had NUSB: a stick whose key is not named, a UAS
     * drive of the package's, its disk unit on another driver beneath. */
    clean(&in);
    s_main();
    stub.Count = 3;
    stub.Dev[0].DriverNamed = 0;
    stub.Dev[1].PackageInf = 1;     /* a disk unit: not taken as one */
    stub.Dev[2] = stub.Dev[0];
    stub.Dev[2].Id = "USB\\VID_1234&PID_0002\\1";
    stub.Dev[2].DriverNamed = 1;
    stub.Dev[2].PackageInf = 1;
    stub.Dev[2].KeyPath = "System\\CurrentControlSet\\Services\\Class\\USB\\0009";
    stub.Par[0].Parent = "USB\\VID_1234&PID_0002\\1";
    s_find(K_DISK, "PortDriver")->Text = "OTHER.PDR";
    stub.NFlt = 0;
    s_run(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "read: clean, the package's skipped");
    CHECK(in.StorFree == 1 && in.UnitOther == 0 && in.Unread == 0,
          "read: clean, the counts");
    /* The disk unit's key and the UAS drive's: none for the stick. */
    CHECK_EQ(stub.KeyCalls, 2, "read: no key asked where none is named");
    /* The same disk unit under a device that is not the package's. */
    clean(&in);
    stub.Dev[2].PackageInf = 0;
    stub.Allocs = stub.Frees = 0;
    stub.NLog = 0;
    s_run(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "read: a disk unit on another driver");

    /* An allocation that fails, each of the three. */
    for (k = 1; k <= 3; k++) {
        files_renamed(&in, NUSB_P_33);
        s_main();
        stub.AllocFail = k;
        n = s_run(&in, &r);
        CHECK(n == 0 && in.Unread == 1 && r.Outcome == NUSB_UNKNOWN,
              "read: no memory, a failed read");
        CHECK_EQ(stub.Allocs - 1, stub.Frees, "read: no memory, freed");
        CHECK(s_logged("no memory"), "read: no memory logged");
    }
}

/* A source file whole, NULL where it cannot be read. */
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
    if (b == NULL || fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        fclose(f);
        return NULL;
    }
    b[n] = '\0';
    fclose(f);
    return b;
}

/* rdcu_inst_eng.c beside this suite: the staged test folder has it as
 * ../installer, the worktree as ../../src/installer. */
static char *slurp_engine(void)
{
    static const char *const rel[2] = {
        "../installer/rdcu_inst_eng.c",
        "../../src/installer/rdcu_inst_eng.c"
    };
    char path[1024];
    const char *f = __FILE__;
    const char *slash = NULL;
    const char *p;
    char *b;
    size_t n;
    int i;

    for (p = f; *p != '\0'; p++) {
        if (*p == '\\' || *p == '/') {
            slash = p;
        }
    }
    n = slash == NULL ? 0 : (size_t)(slash - f + 1);
    for (i = 0; i < 2; i++) {
        if (n + strlen(rel[i]) + 1 > sizeof(path)) {
            continue;
        }
        memcpy(path, f, n);
        path[n] = '\0';
        strcat(path, rel[i]);
        b = slurp(path);
        if (b != NULL) {
            return b;
        }
    }
    return NULL;
}

/* The body of the function whose definition starts with head, cut at its
 * closing brace; NULL not found. */
static char *body_of(char *b, const char *head)
{
    char *s = strstr(b, head);
    char *e;

    /* A forward declaration ends with ';' before any brace. */
    while (s != NULL) {
        e = s + strlen(head);
        while (*e == ' ' || *e == '\r' || *e == '\n') {
            e++;
        }
        if (*e == '{') {
            break;
        }
        s = strstr(s + 1, head);
    }
    e = s != NULL ? strstr(s, "\n}") : NULL;
    if (e == NULL) {
        return NULL;
    }
    e[1] = '\0';
    return s;
}

/* The engine as it stands: its reading goes through these rules, and it
 * counts no binding itself. */
static void test_wiring_engine(void)
{
    char *b = slurp_engine();
    char *s;

    CHECK(b != NULL, "rdcu_inst_eng.c read");
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static void nusb_read_infs(void)");
    CHECK(s != NULL, "nusb_read_infs found");
    if (s != NULL) {
        CHECK(strstr(s, "inst_nusb_inf_copy(&nusbIn, fd.cFileName, k, "
                        "NUSB_PRESENT") != NULL,
              "each INF copy kept by its name");
        CHECK(strstr(s, "inst_nusb_inf_copy(&nusbIn, fd.cFileName, k, "
                        "NUSB_UNREAD") != NULL,
              "an unread copy kept by its name");
        CHECK(strstr(s, "inst_nusb_file(") == NULL,
              "no INF copy read without its name");
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static void uas_map_print_plan(void)");
    CHECK(s != NULL && strstr(s, "if (opts.Uninstall ||") != NULL,
          "uninstall omits the UAS install assessment");
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static int helper_install(DEVREC *d)");
    CHECK(s != NULL && strstr(s, "reg_text3(HKEY_LOCAL_MACHINE, key, \"InfSection\"") &&
          strstr(s, "inst_di_uas_section(bound, d->Service, current, &section)") &&
          strstr(s, "helper_job_section(INST_DI_INSTALL, d, inf, section, force, &r)"),
          "the install helper reads and passes the current UAS section");
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static int nusb_reg_dev(void *ctx, int i, NUSB_DEVIN *out)");
    CHECK(s != NULL, "nusb_reg_dev found");
    if (s != NULL) {
        CHECK(strstr(s, "!d->Present || d->RegOnly") != NULL,
              "present devnodes alone");
        CHECK(strstr(s, "dev_has_id(d, \"PCI\\\\CC_0C0320\")") != NULL &&
              strstr(s, "kind == INST_STOR_KIND_BULK") != NULL &&
              strstr(s, "kind == INST_STOR_KIND_UNIT") != NULL,
              "the three roles' facts given");
        CHECK(strstr(s, "out->PackageInf = d->Inf >= 0;") != NULL,
              "a device of this package's INFs marked");
        CHECK(strstr(s, "out->DriverNamed = d->Driver[0] != '\\0';") != NULL &&
              strstr(s, "driver_key_path(d, path, sizeof(path))") != NULL,
              "the driver key as the Enum entry names it");
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static int nusb_reg_key(void *ctx, const char *keyPath)");
    CHECK(s != NULL && strstr(s, "KEY_READ") != NULL &&
          strstr(s, "return inst_nusb_rd_key((unsigned long)e);") != NULL,
          "the key opened for reading, its answer by the rule");
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    /* Its head spans two lines: cut at its closing brace alone. */
    s = strstr(b, "static int nusb_reg_filter(void *ctx, const char *id, "
                  "const char *name,");
    if (s != NULL && strstr(s, "\n}") != NULL) {
        strstr(s, "\n}")[1] = '\0';
    }
    CHECK(s != NULL && strstr(s, "KEY_QUERY_VALUE") != NULL &&
          strstr(s, "DWORD n = (DWORD)cap - 2;") != NULL &&
          strstr(s, "return inst_nusb_rd_filter((unsigned long)r, "
                    "(unsigned long)type,") != NULL,
          "the filter read with room for its NULs, its answer by the rule");
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static int nusb_reg_parent(void *ctx, const char *id, "
                   "char *buf, size_t cap)");
    CHECK(s != NULL && strstr(s, "parent_id(id, buf, cap);") != NULL,
          "the parent from the device tree");
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static void nusb_read_devs(void)");
    CHECK(s != NULL, "nusb_read_devs found");
    if (s != NULL) {
        CHECK(strstr(s, "reg.Count = devCount;") != NULL &&
              strstr(s, "reg.Dev = nusb_reg_dev;") != NULL &&
              strstr(s, "reg.Key = nusb_reg_key;") != NULL &&
              strstr(s, "reg.Text = nusb_reg_text;") != NULL &&
              strstr(s, "reg.Filter = nusb_reg_filter;") != NULL &&
              strstr(s, "reg.Parent = nusb_reg_parent;") != NULL &&
              strstr(s, "reg.Alloc = nusb_reg_alloc;") != NULL &&
              strstr(s, "reg.Free = nusb_reg_free;") != NULL &&
              strstr(s, "reg.Log = nusb_reg_log;") != NULL,
              "every device and every reader given");
        CHECK(strstr(s, "inst_nusb_read_devs(&reg, &nusbIn);") != NULL,
              "the records made and counted by the module");
        CHECK(strstr(s, "nusbIn.StorNusb") == NULL &&
              strstr(s, "nusbIn.EhciNusb") == NULL,
              "no count of its own");
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    /* No reader of the device reading writes. */
    s = strstr(b, "static int nusb_reg_dev(void *ctx");
    {
        char *e = s != NULL ? strstr(s, "static void nusb_read_devs(void)") :
                  NULL;

        CHECK(s != NULL && e != NULL, "the readers found");
        if (s != NULL && e != NULL) {
            *e = '\0';
            CHECK(strstr(s, "Reg" "SetValue") == NULL &&
                  strstr(s, "Reg" "DeleteValue") == NULL &&
                  strstr(s, "Reg" "CreateKey") == NULL &&
                  strstr(s, "Reg" "DeleteKey") == NULL &&
                  strstr(s, "KEY_ALL_ACCESS") == NULL &&
                  strstr(s, "KEY_WRITE") == NULL &&
                  strstr(s, "KEY_SET_VALUE") == NULL,
                  "nothing written");
        }
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static void nusb_read(void)");
    CHECK(s != NULL, "nusb_read found");
    if (s != NULL) {
        char *fi = strstr(s, "nusb_read_files();");
        char *in = strstr(s, "nusb_read_infs();");
        char *dv = strstr(s, "nusb_read_devs();");
        char *cl = strstr(s, "inst_nusb_classify(");

        CHECK(fi != NULL && in != NULL && dv != NULL && cl != NULL &&
              fi < dv && in < dv && dv < cl,
              "the files and INFs read before the devices are judged");
        CHECK(strstr(s, "inst_nusb_log_line(") != NULL,
              "the outcome in the log");
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = body_of(b, "static void stor_note(char *out, size_t cap)");
    CHECK(s != NULL && strstr(s, "inst_nusb_note(&nusbRes") != NULL &&
          strstr(s, "stor_will_install()") != NULL,
          "the storage row says the outcome and the decision");
    free(b);
}

static void test_me_mapper(void)
{
    static const char sys[] =
        "d1595cdbfdc22925c4e47d1720f117fe6c9beda36417ba41a1fd7398878cc6e4";
    static const char pdr[] =
        "0cf971891bae64ee35e90181b3659da0a6a4dc0556ba09beaafb5790ebbca836";
    static const char inf[] =
        "1f3c8bf9887db9d69a31ccecf3fdfcef5bb8082935ec251c69c5ea27d4956326";
    int k = inst_nusb_index("USBNTMAP.INF");
    NUSB_INPUT in;
    NUSB_RESULT result;

    inst_nusb_input_clear(&in);
    in.Me = 1;
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN, "ME before storage setup");
    put(&in, "USBNTMAP.SYS", sys);
    put(&in, "USBMPHLP.PDR", pdr);
    inst_nusb_inf_copy(&in, "Microsoft USBNTMAP.INF", k, NUSB_PRESENT, inf);
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_COHERENT && result.Profile == NUSB_P_ME &&
          inst_nusb_inf_named(&in, "Microsoft USBNTMAP.INF") == k,
          "ME media hashes with an installed renamed mapper INF");
    in.StorNusb = 1;
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN, "ME refuses NUSB storage bindings");
    in.StorNusb = 0;
    in.UnitNusb = 1;
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN, "ME refuses NUSB disk bindings");
    in.UnitNusb = 0;
    in.EhciNusb = 1;
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN, "ME refuses NUSB EHCI bindings");
    in.EhciNusb = 0;
    in.StorOdd = 1;
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN, "ME with an inconsistent live binding");
    in.StorOdd = 0;
    s_main();
    stub.Count = 2;
    s_find(K_DISK, "InfPath")->Text = "Microsoft USBNTMAP.INF";
    put(&in, "USBSTOR.SYS", instNusbFile[inst_nusb_index("USBSTOR.SYS")].Hash[NUSB_P_33]);
    inst_nusb_inf_copy(&in, "OEM3.INF", inst_nusb_index("USBSTOR.INF"),
                      NUSB_PRESENT,
                      "9917c2476296cde348554ea5e7d8a4be469cc8eb23162d2cff8493987f51b818");
    s_run(&in, &result);
    CHECK(result.Outcome == NUSB_COHERENT && in.StorNusb == 0 &&
          in.UnitNusb == 0 && in.Split == 0,
          "normal ME Bulk-Only parent and disk stay inbox");
    inst_nusb_inf_copy(&in, "OEM3.INF", inst_nusb_index("USBSTOR.INF"),
                      NUSB_PRESENT, instNusbFile[inst_nusb_index("USBSTOR.INF")]
                                                .Hash[NUSB_P_33]);
    s_run(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN && in.StorNusb == 1,
          "a live NUSB model on ME is foreign even with the shared USBSTOR.SYS");
    in.StorNusb = 0;
    inst_nusb_inf_copy(&in, "conflict.inf", k, NUSB_PRESENT, H_OTHER);
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN, "ME with conflicting INF copies");
    put(&in, "USBNTMAP.INF", inf);
    put(&in, "USBMPHLP.PDR", H_OTHER);
    inst_nusb_classify(&in, &result);
    CHECK(result.Outcome == NUSB_UNKNOWN, "ME with a foreign port driver");
}

static const char *uas_oem_text;

static int s_uas_inf(void *ctx, const char *name, int role)
{
    (void)ctx;
    return role == NUSB_ROLE_UAS && strcmp(name, "OEM24.INF") == 0 &&
           inst_inf_rdc_driver(uas_oem_text, "NTMPDriver", "rdcuas.sys");
}

static void test_uas_oem_binding(void)
{
    static const char valid[] = "[Version]\r\nProvider=%RDC%\r\n"
        "[Uas.AddReg]\r\nHKR,,NTMPDriver,,rdcuas.sys\r\n"
        "[Strings]\r\nRDC=\"Retro Driver Consortium\"\r\n";
    static const char otherProvider[] = "[Version]\r\nProvider=Other\r\n"
        "[Uas.AddReg]\r\nHKR,,NTMPDriver,,rdcuas.sys\r\n";
    static const char otherDriver[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
        "[Uas.AddReg]\r\nHKR,,NTMPDriver,,other.sys\r\n";
    NUSB_INPUT in;
    NUSB_REG reg;

    s_main();
    stub.Count = 1;
    stub.Dev[0].Bulk = 0;
    stub.Dev[0].Uas = 1;
    s_find(K_STICK, "InfPath")->Text = "OEM24.INF";
    s_find(K_STICK, "NTMPDriver")->Text = "rdcuas.sys";
    s_reg(&reg);
    reg.RdcInf = s_uas_inf;
    installed(&in, NUSB_P_33);
    uas_oem_text = valid;
    inst_nusb_read_devs(&reg, &in);
    CHECK(s_logged("the RDC storage driver"), "OEM-renamed UAS INF with matching content");
    stub.NLog = 0;
    uas_oem_text = otherProvider;
    inst_nusb_read_devs(&reg, &in);
    CHECK(!s_logged("the RDC storage driver"), "OEM INF with foreign provider");
    stub.NLog = 0;
    uas_oem_text = otherDriver;
    inst_nusb_read_devs(&reg, &in);
    CHECK(!s_logged("the RDC storage driver"), "OEM INF without the expected driver entry");
    stub.NLog = 0;
    uas_oem_text = valid;
    s_find(K_STICK, "NTMPDriver")->Text = "foreign.sys";
    inst_nusb_read_devs(&reg, &in);
    CHECK(!s_logged("the RDC storage driver"), "OEM INF does not override the live driver");
}

/* The state of issue 0126: Microsoft's later versions of 98 SE's own
 * drivers, and drives Windows' device installer bound to this project's
 * storage driver from a folder, their INFs in INF\\OTHER by short names. */
static const char *stor_oem_text[2];

static int s_rdc_inf(void *ctx, const char *name, int role)
{
    int k = strcmp(name, "RETROD~4.INF") == 0 ? 0 :
            strcmp(name, "RETROD~5.INF") == 0 ? 1 : -1;

    (void)ctx;
    return k >= 0 && inst_nusb_rdc_file(role) != NULL &&
           inst_inf_rdc_driver(stor_oem_text[k], k == 0 ? "NTMPDriver" :
                               "PortDriver", inst_nusb_rdc_file(role));
}

static void later_files(NUSB_INPUT *in)
{
    static const char *const names[] = {
        "NTMAP.SYS", "USBD.SYS", "USBHUB.SYS", "UHCD.SYS", "OPENHCI.SYS"
    };
    int i;

    clean(in);
    for (i = 0; i < 5; i++) {
        put(in, names[i], H_OTHER);
    }
}

static void test_later_files(void)
{
    static const char msc[] = "[Version]\r\nProvider=%P%\r\n[A]\r\n"
        "HKR,,NTMPDriver,,rdcumsc.sys\r\n[Strings]\r\n"
        "P=\"Retro Driver Consortium\"\r\n";
    static const char unit[] = "[Version]\r\nProvider=%P%\r\n[A]\r\n"
        "HKR,,PortDriver,,RDCUMSIO.PDR\r\n[Strings]\r\n"
        "P=\"Retro Driver Consortium\"\r\n";
    static const char alien[] = "[Version]\r\nProvider=Other\r\n[A]\r\n"
        "HKR,,NTMPDriver,,rdcumsc.sys\r\n";
    NUSB_INPUT in;
    NUSB_RESULT r;
    NUSB_BOX b;
    NUSB_REG reg;
    char line[200];
    int i;

    /* A first install: nothing of a storage driver is there. */
    later_files(&in);
    inst_nusb_classify(&in, &r);
    CHECK(r.Outcome == NUSB_CLEAN && r.ItemCount == 0,
          "later USB files alone are no storage install");
    inst_nusb_box(&r, 1, 0, &b);
    CHECK(b.Available && b.Ticked, "later USB files: the box is ticked");
    in.Fe = 1;
    put(&in, "NTMAP.SYS", "");
    inst_nusb_classify(&in, &r);
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "the same on 98 first edition");
    /* What still stops Setup: a storage file, a USB 2.0 file, a profile's
     * file on its own, one not read, one with differing copies. */
    for (i = 0; i < NUSB_FILES; i++) {
        const NUSB_FILE *f = &instNusbFile[i];

        if (f->SeMayLack) {
            later_files(&in);
            in.File[i].Differ = 1;
            inst_nusb_classify(&in, &r);
            CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "later file, copies differ");
            later_files(&in);
            inst_nusb_file(&in, i, NUSB_UNREAD, NULL);
            inst_nusb_classify(&in, &r);
            CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "later file, not read");
            if (f->Hash[NUSB_P_36][0] != '\0' && f->Hash[NUSB_P_36][0] != '*') {
                later_files(&in);
                put(&in, f->Name, f->Hash[NUSB_P_36]);
                inst_nusb_classify(&in, &r);
                CHECK_EQ(r.Outcome, NUSB_UNKNOWN, "a file of NUSB 3.6 alone");
            }
        } else if (f->Se[0] == '\0') {
            later_files(&in);
            put(&in, f->Name, H_OTHER);
            inst_nusb_classify(&in, &r);
            CHECK(r.Outcome == NUSB_UNKNOWN && r.ItemCount == 1 &&
                  strstr(r.Item[0], f->Name) == r.Item[0],
                  "another file is named, the later ones are not");
        }
    }
    /* NUSB's storage with later USB 1.1 files stays NUSB's. */
    installed(&in, NUSB_P_33);
    put(&in, "USBD.SYS", H_OTHER);
    inst_nusb_classify(&in, &r);
    CHECK(r.Outcome == NUSB_UNKNOWN && r.Profile == NUSB_P_33,
          "NUSB with a later USBD.SYS is not clean");

    /* The drive and its unit on this project's driver by short names. */
    s_main();
    stub.Count = 2;
    s_find(K_STICK, "NTMPDriver")->Text = "rdcumsc.sys";
    s_find(K_STICK, "InfPath")->Text = "RETROD~4.INF";
    s_find(K_DISK, "PortDriver")->Text = "RDCUMSIO.PDR";
    s_find(K_DISK, "InfPath")->Text = "RETROD~5.INF";
    stub.NFlt = 0;
    s_reg(&reg);
    reg.RdcInf = s_rdc_inf;
    stor_oem_text[0] = msc;
    stor_oem_text[1] = unit;
    later_files(&in);
    inst_nusb_read_devs(&reg, &in);
    inst_nusb_classify(&in, &r);
    CHECK(in.StorOurs == 1 && in.StorOther == 0 && in.UnitOther == 0 &&
          in.Split == 0, "both are this project's by the INFs' text");
    CHECK_EQ(r.Outcome, NUSB_CLEAN, "an earlier install of this project's");
    inst_nusb_short(&r, 1, 1, line, sizeof(line));
    CHECK(strcmp(line, "The RDC USB storage driver is here; it will be updated.") == 0,
          "ours, short");
    inst_nusb_note(&r, 1, 1, line, sizeof(line));
    CHECK(strcmp(line, "The RDC USB storage driver is here; it will be updated.") == 0,
          "ours, note");
    stor_oem_text[0] = alien;
    later_files(&in);
    inst_nusb_read_devs(&reg, &in);
    inst_nusb_classify(&in, &r);
    CHECK(in.StorOther == 1 && r.Outcome == NUSB_UNKNOWN && r.ItemCount == 1,
          "another maker's INF with the file name is not");
    reg.RdcInf = NULL;
    stor_oem_text[0] = msc;
    later_files(&in);
    inst_nusb_read_devs(&reg, &in);
    CHECK(in.StorOther == 1 && in.UnitOther == 1, "no reader: not ours");
    s_find(K_STICK, "InfPath")->Text = "Retro Driver Consortiumrdcumsc.inf";
    s_find(K_DISK, "InfPath")->Text = "Retro Driver Consortiumrdcumsio.inf";
    later_files(&in);
    inst_nusb_read_devs(&reg, &in);
    CHECK(in.StorOurs == 1 && in.StorOther == 0 && in.UnitOther == 0,
          "ours by the long name in INF\\OTHER");
}

static void test_uas_bindings(void)
{
    static const char parentIds[] = "USB\\Class_08&SubClass_06&Prot_62\0";
    static const char childIds[] = "RDCUUAS\\DiskVENPRODREV\0USBSTOR\\GenDisk\0";
    static const char filter[] = "USBNTMAP.SYS";
    NUSB_INPUT in;
    NUSB_RESULT result;
    NUSB_READ read;
    NUSB_DEV dev[2];
    int k = inst_nusb_index("USBNTMAP.INF");
    int p;

    CHECK(inst_stor_kind(NULL, 0, parentIds, sizeof(parentIds)) ==
          INST_STOR_KIND_UAS, "UAS compatible parent ID");
    CHECK(inst_stor_kind(childIds, sizeof(childIds), NULL, 0) ==
          INST_STOR_KIND_UAS_UNIT, "RDC disk identity before generic mapper ID");

    memset(&read, 0, sizeof(read));
    read.Role = NUSB_ROLE_UAS;
    read.Package = 1;
    read.Key = read.LoaderRd = read.DriverRd = read.InfRd = NUSB_RD_READ;
    read.Loader = "*NTKERN";
    read.Driver = "rdcuas.sys";
    read.InfPath = "Retro Driver Consortiumrdcuas.inf";
    read.UpperRd = NUSB_RD_READ;
    read.Upper = filter;
    read.UpperBytes = sizeof(filter);
    inst_nusb_dev_fill(&dev[0], &read);
    CHECK(dev[0].Rdc, "RDC UAS parent on the installed OEM INF");
    read.Role = NUSB_ROLE_UAS_UNIT;
    read.Package = 0;
    read.ParentRd = NUSB_RD_READ;
    read.UpperRd = NUSB_RD_NOT;
    read.Loader = "*IOS";
    read.Driver = "rdcuasio.pdr";
    read.InfPath = "rdcuasio.inf";
    inst_nusb_dev_fill(&dev[1], &read);
    CHECK(dev[1].Rdc, "own-IOS UAS child on the RDC port driver");

    read.Driver = "USBMPHLP.PDR";
    read.InfPath = "effective.inf";
    inst_nusb_dev_fill(&dev[1], &read);
    dev[1].Parent = 0;
    for (p = NUSB_P_33; p <= NUSB_P_36; p++) {
        installed(&in, p);
        inst_nusb_inf_copy(&in, "effective.inf", k, NUSB_PRESENT,
                            instNusbFile[k].Hash[p]);
        CHECK(inst_nusb_dev_bound(&in, dev, 2, 1) == NUSB_B_RDC,
              "mapped RDC unit stays RDC-owned");
        inst_nusb_bindings(&in, dev, 2);
        inst_nusb_classify(&in, &result);
        CHECK(result.Outcome == NUSB_COHERENT && result.Profile == p &&
              in.UnitNusb == 1 && in.Split == 0, "coherent NUSB with RDC UAS");
    }
    dev[0].Upper = NULL;
    CHECK(inst_nusb_dev_bound(&in, dev, 2, 1) == NUSB_B_ODD,
          "mapped unit with no parent mapper filter");
    dev[0].Upper = filter;
    dev[1].InfPath = "other.inf";
    CHECK(inst_nusb_dev_bound(&in, dev, 2, 1) == NUSB_B_ODD,
          "mapped unit on an unexpected INF");
}

static void test_uas_group_plan(void)
{
    NUSB_RESULT result;
    int fixed;
    int optical;
    int removable;

    memset(&result, 0, sizeof(result));
    result.Outcome = NUSB_COHERENT;
    result.Profile = NUSB_P_33;
    CHECK(inst_nusb_uas_profile(&result, 0), "NUSB 3.3 qualifies on 98 SE");
    result.Profile = NUSB_P_36;
    CHECK(inst_nusb_uas_profile(&result, 0), "NUSB 3.6 qualifies on 98 SE");
    CHECK(!inst_nusb_uas_profile(&result, 1), "NUSB cannot stand in for ME");
    result.Profile = NUSB_P_ME;
    CHECK(inst_nusb_uas_profile(&result, 1), "ME inbox profile qualifies");
    CHECK(!inst_nusb_uas_profile(&result, 0), "ME profile cannot qualify 98");
    result.Outcome = NUSB_UNKNOWN;
    CHECK(!inst_nusb_uas_profile(&result, 1), "mixed or unread profile refused");
    result.Profile = NUSB_P_36;
    result.Outcome = NUSB_LEFT;
    CHECK(!inst_nusb_uas_profile(&result, 0), "NUSB remnants refused");

    fixed = inst_nusb_uas_unit("RDCUUAS\\IosDisk\\ABC", 0);
    CHECK(fixed == NUSB_UAS_FIXED, "readable fixed IOS disk");
    CHECK(inst_nusb_uas_unit("RDCUUAS\\Disk&Ven_RDC\\ABC", 0) == fixed,
          "readable fixed mapper disk");
    CHECK(inst_nusb_uas_unit("ESDI\\Disk\\ABC", 0) == NUSB_UAS_UNKNOWN,
          "generic disk does not identify a UAS LUN");
    CHECK(inst_nusb_uas_unit("RDCUUAS\\Disk&Ven_RDC\\ABC", -1) ==
          NUSB_UAS_UNKNOWN, "absent or unread removable flag");
    optical = inst_nusb_uas_unit("RDCUUAS\\IosCdRom\\ABC", -1);
    CHECK(optical == NUSB_UAS_OPTICAL &&
          inst_nusb_uas_unit("RDCUUAS\\CdRom&Ven_RDC\\ABC", -1) == optical,
          "both optical child families");
    removable = inst_nusb_uas_unit("RDCUUAS\\IosDisk\\ABC", 1);
    CHECK(removable == NUSB_UAS_REMOVABLE, "removable disk flag");
    CHECK(strstr(inst_nusb_uas_plan(0, fixed | optical, 1, 0, 1),
                 "optical drive") != NULL, "optical sibling governs the parent");
    CHECK(strstr(inst_nusb_uas_plan(0, fixed | removable, 1, 0, 1),
                 "removable storage") != NULL, "removable sibling governs the parent");
    CHECK(strstr(inst_nusb_uas_plan(0, fixed, 1, 1, 1), "could not verify") &&
          strstr(inst_nusb_uas_plan(0, 0, 0, 0, 1), "could not verify"),
          "unread sibling or empty group cannot qualify");
    CHECK(strstr(inst_nusb_uas_plan(0, fixed, 1, 0, 0), "verified Windows mapper"),
          "fixed disks alone cannot qualify the stack");
    CHECK(strstr(inst_nusb_uas_plan(1, fixed | optical, 1, 1, 0), "is configured"),
          "an existing mapper reports its fixed-only publication");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_me_mapper();
    test_uas_bindings();
    test_uas_oem_binding();
    test_later_files();
    test_uas_group_plan();
    CHECK(inst_uas_fix_9x(0, 90, 0, 0, 2, 0) == INST_UASFIX_NONE &&
          inst_uas_fix_9x(0, 90, 0, 1, 2, 0) == INST_UASFIX_ME_STICK &&
          inst_uas_fix_9x(0, 10, 0, 1, 2, 0) == INST_UASFIX_NUSB &&
          inst_uas_fix_9x(0, 90, 0, 1, 2, 1) == INST_UASFIX_NONE,
          "Code 2 advice needs the mapper binding and a missing mapper binary");
    test_table();
    test_outcomes();
    test_owner();
    test_inf_kind();
    test_rdc_inf_scan();
    test_box();
    test_texts();
    test_ntmap_lack();
    test_se_media();
    test_bindings();
    test_wiring_rules();
    test_wiring_run();
    test_wiring_reader();
    test_wiring_engine();
    printf("test_nusb: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
