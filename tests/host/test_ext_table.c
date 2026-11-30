/* test_ext_table.c - pure external policy facts, record 0002 section 9.7. */
#include <stdio.h>
#include <string.h>
#include "test_harness.h"
#include "../installer/rdcu_inst_ext.h"

static void generated_control(void)
{
    static const char *const lines[] = {
#include "ext_control_lines.h"
    };
    const char *unsupported = "wifi/rtl8192cu/wxp-7/WinX64/RTLBt.inf";
    INST_STAGE_LINE stage;
    INST_STAGE_META meta;
    int i;
    int stages = 0;
    int packages = 0;
    int unsupported_seen = 0;
    int audio_seen = 0;
    for (i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) {
        int s = inst_stage_parse(lines[i], "external", &stage);
        int m = inst_stage_meta(lines[i], &meta);
        CHECK((s == 1 && m == 0) || (s == 0 && m == 1), lines[i]);
        stages += s == 1;
        packages += m == 1;
        if (s == 1 && strcmp(stage.Inf, unsupported) == 0) {
            CHECK(!stage.Stage && stage.Systems == (1UL << INST_SYS_COUNT) - 1,
                  "unsupported INF is inventory-only COPY with every token");
            unsupported_seen++;
        }
        if (m == 1 && strcmp(meta.A, "audio/us122") == 0) {
            CHECK(strcmp(meta.Desc, "TASCAM US-122 USB audio and MIDI interface") == 0,
                  "package metadata supplies the label");
            audio_seen++;
        }
    }
    CHECK_EQ(stages, 158, "each pinned INF parsed");
    CHECK_EQ(packages, 27, "each pinned package has metadata");
    CHECK_EQ(unsupported_seen, 1, "unsupported INF retained in inventory");
    CHECK_EQ(audio_seen, 1, "audio package labelled once");
}

int main(void)
{
    /* Independent expected masks in instSysNames order. */
    const unsigned long masks[] = {
        1536, 256, 384, 64, 96, 16, 24, 4, 80, 40, 12, 504, 508,
        3, 7, 15, 127
    };
    const char *names[] = { "w8", "w7_64", "w7", "wvista64", "wvista",
        "wxp64", "wxp", "w2k", "wxpvis64", "wxpvis", "w2k-xp",
        "wxp-7", "w2k-7", "w98se-me", "w98se-2k", "w98se-xp", "w98se-vista" };
    INST_EXT_ROW rows[INST_EXT_LABEL_COUNT], r, reversed[INST_EXT_LABEL_COUNT];
    INST_STAGE_LINE parsed;
    char huge[INST_LINE_CHARS + 100];
    int i, j, best;
    for (i = 0; i < INST_EXT_LABEL_COUNT; i++) {
        CHECK(strcmp(instExtLabels[i].Name, names[i]) == 0, "total priority table");
        CHECK_EQ(inst_ext_mask(i), masks[i], "every label exact mask");
        rows[i].Id = "ethernet/chip";
        rows[i].Label = names[i];
        rows[i].Systems = 8191;
        rows[i].Candidates = 0;
        rows[i].Mixed = 1;
        rows[i].Stage = 1;
        for (j = 0; j < INST_SYS_COUNT; j++) {
            CHECK_EQ(inst_ext_row_for(&rows[i], j), (masks[i] & (1UL << j)) != 0,
                     "every label and every system token");
        }
        reversed[INST_EXT_LABEL_COUNT - 1 - i] = rows[i];
    }
    for (j = 0; j < INST_SYS_COUNT; j++) {
        best = -1;
        for (i = INST_EXT_LABEL_COUNT - 1; i >= 0; i--) {
            if (masks[i] & (1UL << j)) { best = i; }
        }
        CHECK_EQ(inst_ext_choose(rows, INST_EXT_LABEL_COUNT, "ethernet/chip", j),
                 best, "first applicable label");
        CHECK_EQ(inst_ext_choose(reversed, INST_EXT_LABEL_COUNT, "ethernet/chip", j),
                 best, "priority independent of input order");
    }
    for (i = 0; i < INST_EXT_LABEL_COUNT; i++) {
        r = rows[i];
        r.Systems = 1;
        for (j = 1; j < INST_SYS_COUNT; j++) {
            CHECK_EQ(inst_ext_row_for(&r, j), 0, "actual INF mask limits candidate mask");
        }
        r = rows[i];
        r.Stage = 0;
        CHECK_EQ(inst_ext_choose(&r, 1, r.Id, 0), -1, "COPY unsupported never offered");
    }
    for (i = 0; i < INST_EXT_LABEL_COUNT; i++) {
        if (strcmp(names[i], "wxp") && strcmp(names[i], "wvista") &&
            strcmp(names[i], "w7") && strcmp(names[i], "w98se-vista")) { continue; }
        r = rows[i];
        r.Mixed = 0;
        CHECK_EQ(inst_ext_row_for(&r, 4), 0, "bare label no unverified XP x64");
        CHECK_EQ(inst_ext_row_for(&r, 6), 0, "bare label no unverified Vista x64");
        CHECK_EQ(inst_ext_row_for(&r, 8), 0, "bare label no unverified 7 x64");
    }
    r = rows[11];
    r.Id = "ethernet/dm96xx";
    r.Candidates = masks[11] | 4;
    r.Systems = 4;
    rows[14].Id = r.Id;
    rows[14].Systems = 4;
    reversed[0] = rows[14]; reversed[1] = r;
    CHECK_EQ(inst_ext_choose(reversed, 2, r.Id, 2), 11,
             "explicit DM96xx Win2k exception outranks old 9x range");
    r = rows[16]; r.Id = "ethernet/rtl8150";
    r.Candidates = masks[16] | 384; r.Systems = 384;
    CHECK_EQ(inst_ext_row_for(&r, 7), 1, "RTL8150 explicit 7 path exception");
    r.Candidates = 0;
    CHECK_EQ(inst_ext_row_for(&r, 7), 0, "Vista label alone never gives 7");
    r.Systems = 16;
    CHECK_EQ(inst_ext_row_for(&r, 4), 1, "RTL8150 mixed XP64 fact permitted");
    r.Mixed = 0;
    CHECK_EQ(inst_ext_row_for(&r, 4), 0, "fact does not transfer to another folder");
    CHECK_EQ(inst_ext_label("WXP"), 6, "case insensitive label");
    CHECK_EQ(inst_ext_label("unknown"), -1, "unknown label");
    CHECK_EQ(inst_ext_mask(-1), 0, "invalid label has no mask");
    CHECK_EQ(inst_ext_row_for(&r, -1), 0, "invalid system token");
    CHECK_EQ(inst_ext_row_for(&r, INST_SYS_COUNT), 0, "past last token");
    CHECK_EQ(inst_stage_parse("STAGE | WXP | external/a/b/x.inf | needed driver",
                             "external", &parsed), 1, "stage reason parsed");
    CHECK(strcmp(parsed.Reason, "needed driver") == 0, "field 3 retained");
    CHECK(strcmp(parsed.Inf, "a/b/x.inf") == 0 && parsed.Stage,
          "existing parser fields retained");
    CHECK_EQ(inst_stage_parse("COPY | WXP | external/a/b/x.inf | inventory only",
                             "external", &parsed), 1, "COPY reason retained");
    CHECK(strcmp(parsed.Reason, "inventory only") == 0 && !parsed.Stage, "COPY fields");
    CHECK_EQ(inst_stage_parse("STAGE | WXP64 | "
                             "external/ethernet/rtl8150/w98se-vista/WINXP/NET8150.INF"
                             " | verified mixed-folder INF",
                             "external", &parsed), 1, "mixed x64 generated mask");
    inst_ext_stage_row(&r, "ethernet/rtl8150",
                       inst_ext_label("w98se-vista"), &parsed);
    CHECK_EQ(inst_ext_choose(&r, 1, r.Id, 4), 16, "generated mask offers XP x64");
    CHECK_EQ(inst_ext_choose(&r, 1, r.Id, 3), -1, "generated mask is per INF");
    strcpy(huge, "COPY | WXP | external/a/b/x.inf | ");
    memset(huge + strlen(huge), 'x', INST_LINE_CHARS + 20);
    huge[sizeof(huge) - 1] = '\0';
    CHECK_EQ(inst_stage_parse(huge, "external", &parsed), -1, "reason never truncated");
    generated_control();
    printf("test_ext_table: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
