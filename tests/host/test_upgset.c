/*
 * test_upgset.c - the upgrade's changed-settings list (design record 0002,
 * section 6.5; roadmap task 11.33): the pure table in
 * src/installer/rdcu_inst_core.c that words each changed xHCI98 setting as
 * its scope, its name and its value, not carried, with this project's name
 * where one exists. This project's own suite.
 */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"

static void check_line(const char *scope, const char *name, const char *value,
                       const char *want, const char *what)
{
    INST_UPG_SET s;
    char out[200];

    s.Scope = scope;
    s.Name = name;
    s.Value = value;
    CHECK(inst_upg_setting_line(&s, 0, out, sizeof(out)) == 1, what);
    CHECK(strcmp(out, want) == 0, what);
    CHECK(inst_upg_setting_line(&s, 1, out, sizeof(out)) == 0,
          "a short value has one line");
}

/* A long value's lines: each bounded, the first "scope: name = ", each
 * further one "  (continued) ", their value characters joined in order the
 * value whole, the project name after the last. */
static void check_long(void)
{
    static char value[1201];
    static char joined[1300];
    INST_UPG_SET s;
    char out[400];
    unsigned part;
    size_t n;
    int r;
    int i;

    for (i = 0; i < 1200; i++) {
        value[i] = "0123456789abcdef"[(i * 7) % 16];
    }
    value[1200] = '\0';
    s.Scope = "machine-wide";
    s.Name = "XhciInterruptMode";
    s.Value = value;
    joined[0] = '\0';
    for (part = 0; (r = inst_upg_setting_line(&s, part, out, sizeof(out))) == 1;
         part++) {
        const char *v;

        CHECK(strlen(out) < 300, "a long value's line is bounded");
        if (part == 0) {
            CHECK(strncmp(out, "machine-wide: XhciInterruptMode = ", 34) == 0,
                  "the first line names the scope and the setting");
            v = out + 34;
        } else {
            CHECK(strncmp(out, "  (continued) ", 14) == 0,
                  "a further line says it goes on");
            v = out + 14;
        }
        n = strlen(v);
        if (strstr(v, " (RDC name: ") != NULL) {
            CHECK(strcmp(strstr(v, " (RDC name: "),
                         " (RDC name: RdcUsbInterruptMode)") == 0,
                  "the project name ends the last line");
            n = (size_t)(strstr(v, " (RDC name: ") - v);
        }
        strncat(joined, v, n);
    }
    CHECK(r == 0, "the lines end");
    CHECK_EQ((int)part, (1200 + INST_UPG_SET_CHUNK - 1) / INST_UPG_SET_CHUNK,
             "one line a chunk");
    CHECK(strcmp(joined, value) == 0, "the lines' value is the value whole");
    s.Value = "";
    CHECK(inst_upg_setting_line(&s, 0, out, sizeof(out)) == 1 &&
          strcmp(out, "machine-wide: XhciInterruptMode =  (RDC name: "
                      "RdcUsbInterruptMode)") == 0,
          "an empty value still has its line");
    s.Value = value;
    value[INST_UPG_SET_CHUNK] = '\0';
    CHECK(inst_upg_setting_line(&s, 1, out, sizeof(out)) == 0,
          "a value of exactly one chunk has one line");
    value[INST_UPG_SET_CHUNK] = '0';
    CHECK(inst_upg_setting_line(&s, 0, out, 40) == -1,
          "a line that does not fit answers -1");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    INST_UPG_SET s;
    char out[200];
    char rd[INST_NAME_CHARS];
    int i;

    /* The head (roadmap question 30) names the not-carried rule and the Tree. */
    CHECK(strstr(inst_upg_setting_head(), "not carried over") != NULL,
          "the head says the settings are not carried");
    CHECK(strstr(inst_upg_setting_head(), "RDC USB Tree") != NULL,
          "the head names this project's Tree");

    /* The project name is the shipped settings table's: a controller-specific
     * setting keeps xHCI98's Xhci, every other drops it, and a name the
     * table holds nowhere has no project name. */
    CHECK(inst_upg_setting_rd("XhciInterruptMode", rd, sizeof(rd)) == 1 &&
          strcmp(rd, "RdcUsbInterruptMode") == 0,
          "XhciInterruptMode gives RdcUsbInterruptMode");
    CHECK(inst_upg_setting_rd("XhciCmMode", rd, sizeof(rd)) == 1 &&
          strcmp(rd, "RdcUsbCmMode") == 0,
          "XhciCmMode gives RdcUsbCmMode");
    CHECK(inst_upg_setting_rd("xhcipfwnhiline", rd, sizeof(rd)) == 1 &&
          strcmp(rd, "RdcUsbpfwnhiline") == 0,
          "the prefix is matched in any case, the rest kept");
    CHECK(inst_upg_setting_rd("XhciEventRingTrbs", rd, sizeof(rd)) == 1 &&
          strcmp(rd, "RdcUsbXhciEventRingTrbs") == 0,
          "XhciEventRingTrbs gives RdcUsbXhciEventRingTrbs");
    CHECK(inst_upg_setting_rd("XhciMsiAvoid", rd, sizeof(rd)) == 1 &&
          strcmp(rd, "RdcUsbXhciMsiAvoid") == 0,
          "XhciMsiAvoid gives RdcUsbXhciMsiAvoid");
    CHECK(inst_upg_setting_rd("XhciQemuInject", rd, sizeof(rd)) == 1 &&
          rd[0] == '\0',
          "a test-build setting has no project name");
    CHECK(inst_upg_setting_rd("TrayFasterNotice", rd, sizeof(rd)) == 1 &&
          rd[0] == '\0',
          "a name that does not begin with Xhci has no project name");
    CHECK(inst_upg_setting_rd(NULL, rd, sizeof(rd)) == 1 && rd[0] == '\0',
          "NULL has no project name");
    CHECK(inst_upg_setting_rd("XhciInterruptMode", rd, 3) == 0,
          "a project name that does not fit answers 0");

    /* Every setting of the shipped table maps from its xHCI98 name to its
     * own name (the table is the rename map, held both ways). */
    for (i = 0; i < instValueCount; i++) {
        char back[INST_NAME_CHARS];
        const char *R = instValues[i].Name;

        strcpy(back, "Xhci");
        strcat(back, inst_starts(R, "RdcUsbXhci") ? R + 10 : R + 6);
        CHECK(inst_upg_setting_rd(back, rd, sizeof(rd)) == 1 &&
              strcmp(rd, R) == 0,
              "every shipped setting maps to its own xHCI98 name");
    }

    /* One line, with and without the project name. */
    check_line("machine-wide", "XhciInterruptMode", "1",
               "machine-wide: XhciInterruptMode = 1 (RDC name: "
               "RdcUsbInterruptMode)",
               "a machine-wide value's line");
    check_line("the controller PCI\\VEN_8086&DEV_1E31", "XhciLinkKeep", "0",
               "the controller PCI\\VEN_8086&DEV_1E31: XhciLinkKeep = 0 "
               "(RDC name: RdcUsbLinkKeep)",
               "a controller's value's line");
    check_line("the Tree's notice", "TrayFasterNotice", "1",
               "the Tree's notice: TrayFasterNotice = 1",
               "a value with no project name has no (RDC name: ...) part");
    check_line("machine-wide", "XhciMsiAvoid", "1",
               "machine-wide: XhciMsiAvoid = 1 (RDC name: "
               "RdcUsbXhciMsiAvoid)",
               "a controller-specific value's line");
    check_line("machine-wide", "XhciQemuInject", "1",
               "machine-wide: XhciQemuInject = 1",
               "an unmapped value's line has no project name");

    /* A line that does not fit answers -1. */
    s.Scope = "machine-wide";
    s.Name = "XhciInterruptMode";
    s.Value = "1";
    CHECK(inst_upg_setting_line(&s, 0, out, 10) == -1,
          "a line too long for its buffer");
    CHECK_EQ(inst_upg_setting_line(&s, 0, out, sizeof(out)), 1, "the line fits");
    check_long();

    /* The front ends tell an upgrade from an install by the head. */
    CHECK(inst_upg_text_head("xHCI98 3.6.0.0 is installed (found).") == 1,
          "the upgrade's head is recognised");
    CHECK(inst_upg_text_head("xHCI98driver: something else.") == 0,
          "a word beginning with xHCI98 is not the upgrade's head");
    CHECK(inst_upg_text_head("Every device is current.") == 0,
          "an install's text is not the upgrade's head");
    CHECK(inst_upg_text_head(NULL) == 0, "NULL is not the upgrade's head");

    printf("test_upgset: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
