/* test_ext.c - the external drivers' folder in the download, and the page's
 * choice (src/installer/rdcu_inst_ext.c; design record 0002, section 9.6;
 * roadmap task 11.9). This project's own suite, not one of xHCI98's. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_ext.h"

static void test_controls(void)
{
    char text[550], pin[65], hashes[INST_EXT_CONTROL_COUNT][65];
    char pending[200], before[64], name[64], hash[65];
    const char *maker = "maker inventory bytes";
    const char *stage = "STAGE|W2K|external/serial/ftdi/w2k/device.inf|fixture";
    const char *notice = "maker notice";
    char makerHash[65], stageHash[65], noticeHash[65];

    inst_sha256((const unsigned char *)maker, (unsigned long)strlen(maker), makerHash);
    inst_sha256((const unsigned char *)stage, (unsigned long)strlen(stage), stageHash);
    inst_sha256((const unsigned char *)notice, (unsigned long)strlen(notice), noticeHash);
    sprintf(text, "%s  SHA256.TXT\r\n%s  STAGE.TXT\r\n%s  NOTICE.md\r\n",
            makerHash, stageHash, noticeHash);
    inst_sha256((const unsigned char *)text, (unsigned long)strlen(text), pin);
    CHECK(inst_ext_control(text, (unsigned long)strlen(text), pin, hashes) &&
          inst_eq(hashes[0], makerHash) && inst_eq(hashes[1], stageHash) &&
          hashes[3][0] == '\0', "maker and generated inventories authenticate separately");
    text[0] = text[0] == '0' ? '1' : '0';
    CHECK(!inst_ext_control(text, (unsigned long)strlen(text), pin, hashes),
          "a changed control inventory cannot expose its packages");
    sprintf(text, "%s  SHA256.TXT\n%s  SHA256.TXT\n%s  NOTICE.md\n",
            makerHash, stageHash, noticeHash);
    inst_sha256((const unsigned char *)text, (unsigned long)strlen(text), pin);
    CHECK(!inst_ext_control(text, (unsigned long)strlen(text), pin, hashes),
          "a duplicate control line cannot replace a missing STAGE entry");

    sprintf(pending, "pending %s oem1.inf|oem2.inf>oem3.inf", stageHash);
    CHECK(inst_ext_pending(pending, hash, before, sizeof(before), name, sizeof(name)) &&
          inst_eq(name, "oem3.inf") && inst_eq(hash, stageHash) &&
          !inst_ext_inventory_subset(name, before),
          "recovery can identify the newly returned OEM INF");
    CHECK(inst_ext_inventory_subset("OEM2.INF", before),
          "the pre-copy inventory protects a returned foreign OEM INF");
    sprintf(pending, "pending %s oem1.inf|oem2.inf", stageHash);
    CHECK(inst_ext_pending(pending, hash, before, sizeof(before), name, sizeof(name)) &&
          name[0] == '\0' && !inst_ext_inventory_subset("oem1.inf|oem3.inf", before),
          "unidentified new bytes remain unresolved");
    strcat(pending, ">usbstor.inf");
    CHECK(!inst_ext_pending(pending, hash, before, sizeof(before), name, sizeof(name)),
          "a pending OEM identity cannot claim a Windows INF");
}

int main(void)
{
    /* FILE_ATTRIBUTE_DIRECTORY, FILE_ATTRIBUTE_REPARSE_POINT. */
    const unsigned long dir = 0x10UL;
    const unsigned long dirLink = 0x10UL | 0x400UL;

    RdcuHostNoDialogs();
    test_controls();

    /* The folder's attributes (inst_ext_carried). */
    CHECK_EQ(inst_ext_carried(dir, 0UL), INST_EXT_FOLDER,
             "a folder is the external set carried");
    CHECK_EQ(inst_ext_carried(0UL, 0UL), INST_EXT_FOREIGN,
             "a file of that name is not the folder, and is never read");
    CHECK_EQ(inst_ext_carried(dirLink, 0UL), INST_EXT_FOREIGN,
             "a reparse point is never read through");
    CHECK_EQ(inst_ext_carried(0xFFFFFFFFUL, 2UL), INST_EXT_ABSENT,
             "not found: the download does not carry the set");
    CHECK_EQ(inst_ext_carried(0xFFFFFFFFUL, 3UL), INST_EXT_ABSENT,
             "path not found: the same");
    CHECK_EQ(inst_ext_carried(0xFFFFFFFFUL, 5UL), INST_EXT_UNREAD,
             "another error: not known, not absent");

    /* The page's choice (inst_ext_page). */
    CHECK_EQ(inst_ext_page(0, INST_EXT_FOLDER), 0,
             "no USB drivers: the page is skipped");
    CHECK_EQ(inst_ext_page(1, INST_EXT_FOLDER), 1,
             "USB drivers and the set carried: the page is shown");
    CHECK_EQ(inst_ext_page(1, INST_EXT_ABSENT), 0,
             "USB drivers but no set: the page is skipped");
    CHECK_EQ(inst_ext_page(1, INST_EXT_FOREIGN), 0,
             "a file of that name is not carried: skipped");
    CHECK_EQ(inst_ext_page(1, INST_EXT_UNREAD), 0,
             "the folder could not be read: skipped");

    {
        INST_EXT_PKG pkgs[] = {
            { "serial/ftdi", 1, 0, 0 }, { "ccid/chip", 1, 0, 0 },
            { "ethernet/blocked", 0, 0, 0 }
        };
        INST_OPTS opts;
        int installed[] = { 1, 0, 1 };
        char line[200];
        char *args[] = { "setup", "/ext", "/nodrv:SERIAL/FTDI", "/noext",
                         "/drv:ccid/chip" };
        char *bad[] = { "setup", "/drv:unknown/chip" };
        inst_ext_first(pkgs, 3, NULL);
        CHECK_EQ(inst_ext_group_state(pkgs, 3), 0, "external fresh defaults clear");
        inst_ext_first(pkgs, 3, installed);
        CHECK_EQ(inst_ext_group_state(pkgs, 3), 2, "installed set gives partial group");
        CHECK_EQ(pkgs[2].Tick, 0, "installed record cannot bypass eligibility");
        CHECK_EQ(inst_parse_args(5, args, &opts, line, sizeof(line)), 0, "ordered external choices");
        CHECK(inst_ext_validate(&opts, pkgs, 3, INST_EXT_FOLDER, line, sizeof(line)),
              "known applicable ids accepted");
        CHECK(strcmp(opts.Choice[1].Id, "serial/ftdi") == 0, "external id normalized");
        inst_ext_apply(pkgs, 3, &opts);
        CHECK_EQ(pkgs[0].Tick, 0, "last group clear wins for first package");
        CHECK_EQ(pkgs[1].Tick, 1, "later individual selection wins");
        CHECK_EQ(pkgs[2].Tick, 0, "group never enables blocked package");
        CHECK(!inst_ext_validate(&opts, pkgs, 3, INST_EXT_ABSENT, line, sizeof(line)),
              "ext when optional set absent refused");
        CHECK(!inst_ext_validate(&opts, pkgs, 3, INST_EXT_UNREAD, line, sizeof(line)),
              "ext when optional set invalid refused");
        inst_parse_args(2, bad, &opts, line, sizeof(line));
        CHECK(!inst_ext_validate(&opts, pkgs, 3, INST_EXT_FOLDER, line, sizeof(line)) && line[0],
              "unknown external id refused with line");
        bad[1] = "/nodrv:ethernet/blocked";
        inst_parse_args(2, bad, &opts, line, sizeof(line));
        CHECK(!inst_ext_validate(&opts, pkgs, 3, INST_EXT_FOLDER, line, sizeof(line)),
              "other-system or blocked id refused even when clearing");
        pkgs[2].Id = "SERIAL/FTDI";
        CHECK(!inst_ext_validate(&opts, pkgs, 3, INST_EXT_FOLDER, line, sizeof(line)),
              "ambiguous package ids refused");
        pkgs[2].Id = "ethernet/blocked";
        bad[1] = "/noext";
        inst_parse_args(2, bad, &opts, line, sizeof(line));
        CHECK(inst_ext_validate(&opts, pkgs, 3, INST_EXT_ABSENT, line, sizeof(line)),
              "absent set may be cleared");
    }

    {
        static NTI_DRV d;
        char inf[2048];
        char small[8];
        int i;
        const char *id = "USB\\VID_0403&PID_6001";
        CHECK(inst_ext_old_id(id), "exact model accepted");
        CHECK(!inst_ext_old_id("USB\\CLASS_02"), "class binding refused");
        CHECK(!inst_ext_old_id("USB\\VID_0403&PID_6001\\X"), "instance not a hardware id");
        CHECK(!inst_ext_old_id("USB\\VID_0403&PID_60G1"), "nonhex refused");
        CHECK(!inst_ext_old_id("USB\\VID_0403&PID_60a1"), "canonical capitals required");
        CHECK(!inst_ext_old_id(NULL), "no id refused");
        CHECK(inst_ext_old_inf(id, inf, sizeof(inf)), "hosted INF made");
        CHECK(strstr(inf, id) != NULL, "selected id present");
        CHECK(strstr(inf, "Retro Driver Consortium") != NULL, "hosted INF provider");
        CHECK(strstr(inf, "libusb-win32 (RDC)") != NULL, "hosted device display suffix");
        CHECK(strstr(inf, "[ClassInstall]") != NULL, "95 class registration supplied");
        CHECK(strstr(inf, "*WDMKIT") != NULL, "95 host loader selected");
        CHECK(strstr(inf, "AddService=libusb0,2,Service") != NULL, "NT function selected");
        CHECK(strstr(inf, "USB\\CLASS_") == NULL, "no generic claim");
        {
            NTI_INF parsed;
            CHECK(inst_nt_inf_load(&parsed, inf, strlen(inf)), "load hosted INF");
            CHECK(inst_nt_drv_read(&parsed, "libusb0", "libusb0.sys", NTI_T_CHILD, &d), "parse hosted plan");
            CHECK_EQ(d.IdCount, 1, "exactly one device id");
            CHECK(inst_ext_old_select(&d, id), "parsed model selectable");
            CHECK(d.Ids[0].Sect >= 0 && d.Sects[d.Ids[0].Sect].Function == 1, "function driver, not filter");
            inst_nt_inf_free(&parsed);
        }
        CHECK(!inst_ext_old_inf(id, small, sizeof(small)), "short buffer refused");
        CHECK(small[0] == 0, "failed output empty");
        CHECK(!inst_ext_old_inf("x\r\n[Other]", inf, sizeof(inf)), "INF injection refused");
        CHECK(inst_ext_old_instance("USB\\VID_0403&PID_6001\\1-0000:00:05.0-1", inf, sizeof(inf)), "observed 95 instance accepted");
        CHECK(strcmp(inf, id) == 0, "instance gives exact hardware id");
        CHECK(inst_ext_old_instance("USB\\VID_0403&PID_6001\\serial+lower", inf, sizeof(inf)), "registry leaf punctuation and case preserved");
        CHECK(!inst_ext_old_instance("USB\\VID_0403&PID_6001\\", inf, sizeof(inf)), "empty instance refused");
        CHECK(!inst_ext_old_instance("USB\\VID_0403&PID_6001\\a\\b", inf, sizeof(inf)), "nested key refused");
        CHECK(!inst_ext_old_instance("USB\\VID_0403&PID_6001\\a b", inf, sizeof(inf)), "unserializable field refused");
        CHECK(!inst_ext_old_instance("USB\\VID_0403&PID_6001\\a|b", inf, sizeof(inf)), "record separator refused");
        CHECK(!inst_ext_old_instance("USB\\VID_0403&PID_6001\\a", small, sizeof(small)), "short id buffer refused");

        CHECK_EQ(inst_ext_old_pick("", 0), -1, "unticked default");
        CHECK_EQ(inst_ext_old_pick("1", 1), -1, "unattended never opts in");
        CHECK_EQ(inst_ext_old_pick("1", 0), 0, "explicit first choice");
        CHECK_EQ(inst_ext_old_pick("2", 0), 1, "explicit second choice");
        CHECK_EQ(inst_ext_old_pick("12", 0), -1, "trailing data refused");
        for (i = 0; i < INST_EXT_OLD_COUNT; i++) {
            CHECK(inst_ext_old_allowed(i, 1, instExtOld[i].Sha), "audited NT image");
            CHECK(!inst_ext_old_allowed(i, 1, "bad"), "changed image refused");
            {
                char upper[65]; char *p;
                strcpy(upper, instExtOld[i].Sha);
                for (p = upper; *p; p++) if (*p >= 'a' && *p <= 'f') *p -= 'a' - 'A';
                CHECK(inst_ext_old_allowed(i, 1, upper), "installer uppercase digest matches audited pin");
            }
        }
        CHECK(inst_ext_old_allowed(0, 0, instExtOld[0].Sha), "libusb imports answered on 95");
        CHECK(!inst_ext_old_allowed(1, 0, instExtOld[1].Sha), "PsGetVersion excludes 95");
        CHECK(!inst_ext_old_allowed(-1, 1, ""), "bad index refused");
        CHECK(!inst_ext_old_allowed(2, 1, ""), "past table refused");
        memset(&d, 0, sizeof(d));
        d.IdCount = 3;
        strcpy(d.Ids[0].Id, "USB\\VID_1234&PID_5678");
        strcpy(d.Ids[1].Id, id);
        strcpy(d.Ids[2].Id, "USB\\CLASS_02");
        for (i = 0; i < 3; i++) { d.Ids[i].Kept = 1; d.Ids[i].Sect = i; }
        CHECK(inst_ext_old_select(&d, id), "selected vendor model kept");
        CHECK(!d.Ids[0].Kept && d.Ids[1].Kept && !d.Ids[2].Kept, "all other raw and models ids cleared");
        d.Ids[1].Sect = -1;
        CHECK(!inst_ext_old_select(&d, id), "raw-only id cannot bind");
        CHECK(!d.Ids[0].Kept && !d.Ids[1].Kept && !d.Ids[2].Kept, "failed selection clears all ids");
    }

    printf("test_ext: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
