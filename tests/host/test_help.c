/*
 * test_help.c - the windowed installer's Help texts and their routes
 * (src/installer/rdcu_inst_help.c; design record 0002, section 11.1;
 * xHCI98's design record 0026, section 5.10; roadmap task 11.12's page help).
 * This project's own suite, not one of xHCI98's.
 *
 * The texts are the installer's wording and are the maintainers' to
 * change; what this suite holds is what a program relies on: every topic
 * has a non-empty title and text, a topic out of
 * range answers an empty string rather than reading past the table, every
 * route from a page's kind to a topic lands on a page that exists, and
 * every page's text is reachable by some route. The text itself is checked
 * only for the form the window needs: ASCII, no control byte but a line
 * feed, and no line feed in a title.
 */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"

/* Capture the console usage format without linking the installer engine. */
#define INST_MY_NAME "RDCUINST.EXE"
static const char *usage = "";

static void out(const char *format, ...)
{
    usage = format;
}

static void out_flush(void)
{
}

#include "inst_usage.h"

/* 1 when s is plain ASCII with no control byte but a line feed. */
static int plain(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;

    for (; *p != '\0'; p++) {
        if (*p >= 0x80) {
            return 0;
        }
        if (*p < 0x20 && *p != (unsigned char)'\n') {
            return 0;
        }
    }
    return 1;
}

/* 1 when s holds c. */
static int has(const char *s, char c)
{
    return strchr(s, c) != NULL;
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    char seen[INST_HELP_COUNT];
    int topic;
    int kind;
    int i;
    int uninstall;
    int variant;

    {
        const char *storage = inst_help_text(INST_HELP_COMP);
        CHECK(strstr(storage, "USB Mass Storage drivers") != NULL &&
              strstr(storage, "the box starts unticked") != NULL &&
              strstr(storage, "Tick it to also install RDC's") != NULL &&
              strstr(storage, "Windows may keep NUSB's binding") != NULL,
              "Components Help covers the NUSB override and existing bindings");
    }

    for (topic = INST_HELP_COMP_95; topic <= INST_HELP_COMP_NT;
         topic += INST_HELP_COMP_NT - INST_HELP_COMP_95) {
        CHECK(strstr(inst_help_text(topic),
                     "USB Mass Storage drivers: USB sticks, disks, floppy "
                     "drives and CD or DVD drives, also UAS drives and those "
                     "in USB4 enclosures that connect over USB.") != NULL,
              "the storage drivers' help names UAS");
    }
    CHECK(strstr(inst_help_text(INST_HELP_COMP), "also UAS drives") == NULL,
          "98 and later have a UAS box of their own");

    CHECK(INST_HELP_COUNT > 0, "some pages");

    for (topic = 0; topic < INST_HELP_COUNT; topic++) {
        const char *title = inst_help_title(topic);
        const char *text = inst_help_text(topic);

        CHECK(title != NULL, "a title pointer");
        CHECK(text != NULL, "a text pointer");
        CHECK(title != NULL && title[0] != '\0', "a title");
        CHECK(text != NULL && text[0] != '\0', "a text");
        CHECK(title != NULL && !has(title, '\n'), "a one-line title");
        CHECK(title != NULL && plain(title), "the title's bytes");
        CHECK(text != NULL && plain(text), "the text's bytes");
        /* The title is the window's caption; a line feed in the text is
         * the paragraph break the page draws. */
        CHECK(title != NULL && strlen(title) < (size_t)120, "a title that fits");
    }

    /* The Finish page's title is used by three of its variants, so a title
     * is not the page's identity; it is what the window shows above the
     * text, and only has to be there. */

    /* Out of range: an empty string, never a table read. */
    CHECK(inst_help_text(-1) != NULL && inst_help_text(-1)[0] == '\0',
          "text before the first page");
    CHECK(inst_help_text(INST_HELP_COUNT) != NULL &&
          inst_help_text(INST_HELP_COUNT)[0] == '\0',
          "text past the last page");
    CHECK(inst_help_title(-1) != NULL && inst_help_title(-1)[0] == '\0',
          "title before the first page");
    CHECK(inst_help_title(INST_HELP_COUNT) != NULL &&
          inst_help_title(INST_HELP_COUNT)[0] == '\0',
          "title past the last page");
    CHECK(inst_help_text(100000) != NULL && inst_help_text(100000)[0] == '\0',
          "a far topic");

    /* The routes the window takes. */
    CHECK_EQ(inst_help_topic(INST_HK_WELCOME, 0, 0), INST_HELP_WELCOME,
             "the Welcome page");
    CHECK_EQ(inst_help_topic(INST_HK_WELCOME, 1, 0), INST_HELP_UWELCOME,
             "the uninstall's Welcome page");
    CHECK_EQ(inst_help_topic(INST_HK_COMP, 0, 0), INST_HELP_COMP,
             "Components");
    CHECK_EQ(inst_help_topic(INST_HK_COMP, 1, 0), INST_HELP_COMP,
             "Components, uninstalling too");
    CHECK_EQ(inst_help_topic(INST_HK_TBT, 0, 0), INST_HELP_TBT,
             "Thunderbolt and USB4");
    CHECK_EQ(inst_help_topic(INST_HK_SET_USB, 0, 0), INST_HELP_SET_USB,
             "the USB settings");
    CHECK_EQ(inst_help_topic(INST_HK_SET_TB, 0, 0), INST_HELP_SET_TB,
             "the Thunderbolt settings");
    CHECK_EQ(inst_help_topic(INST_HK_ADV, 0, 0), INST_HELP_ADV,
             "Advanced");
    CHECK_EQ(inst_help_topic(INST_HK_SUMMARY, 0, 0), INST_HELP_SUMMARY,
             "the summary");
    CHECK_EQ(inst_help_topic(INST_HK_SUMMARY, 1, 0), INST_HELP_USUMMARY,
             "the uninstall's summary");
    CHECK_EQ(inst_help_topic(INST_HK_PROGRESS, 0, INST_PV_NT),
             INST_HELP_PROGRESS, "the progress page on NT");
    CHECK_EQ(inst_help_topic(INST_HK_PROGRESS, 0, INST_PV_9X),
             INST_HELP_PROGRESS_9X, "the progress page on 98 SE and ME");
    CHECK_EQ(inst_help_topic(INST_HK_STEPS, 0, 0), INST_HELP_STEPS,
             "the steps");
    CHECK_EQ(inst_help_topic(INST_HK_CLASS, 0, 0), INST_HELP_CLASS,
             "the class drivers' page");
    CHECK_EQ(inst_help_topic(INST_HK_FINISH, 0, INST_FV_RESTART),
             INST_HELP_FINISH, "the Finish page after a restart");
    CHECK_EQ(inst_help_topic(INST_HK_FINISH, 0, INST_FV_NONE),
             INST_HELP_FINISH_NONE, "the Finish page with nothing done");
    CHECK_EQ(inst_help_topic(INST_HK_FINISH, 1, INST_FV_RESTART),
             INST_HELP_UFINISH, "the uninstall's Finish page");
    CHECK_EQ(inst_help_topic(INST_HK_FINISH, 1, INST_FV_NONE),
             INST_HELP_FINISH_NONE,
             "nothing done, uninstalling included, is the same page");
    CHECK_EQ(inst_help_topic(-1, 0, 0), -1, "a kind before the first");
    CHECK_EQ(inst_help_topic(INST_HK_COUNT, 0, 0), -1, "a kind past the last");
    CHECK_EQ(inst_help_topic(999, 0, 0), -1, "a kind far past");

    /* Every page is reachable, so no text is stranded, and no route leads
     * off the table. */
    memset(seen, 0, sizeof(seen));
    for (kind = 0; kind < INST_HK_COUNT; kind++) {
        for (uninstall = 0; uninstall < 2; uninstall++) {
            for (variant = 0; variant <= INST_CV_NT; variant++) {
                topic = inst_help_topic(kind, uninstall, variant);
                CHECK(topic >= 0 && topic < INST_HELP_COUNT,
                      "a route stays on the table");
                if (topic >= 0 && topic < INST_HELP_COUNT) {
                    seen[topic] = 1;
                }
            }
        }
    }
    for (i = 0; i < INST_HELP_COUNT; i++) {
        CHECK(seen[i] != 0, "every page has a route");
    }

    /* The Finish page's variant is the window's; every other kind lands
     * the same page whatever variant it is given (the summary's uninstall
     * flag apart). */
    for (variant = 0; variant < 3; variant++) {
        CHECK_EQ(inst_help_topic(INST_HK_COMP, 0, variant), INST_HELP_COMP,
                 "a page that has no variant");
    }

    CHECK(inst_help_topic(INST_HK_COMP, 0, INST_CV_95) == INST_HELP_COMP_95 &&
          strstr(inst_help_text(INST_HELP_COMP_95), "(UHCI, OHCI, EHCI)") != NULL &&
          strstr(inst_help_text(INST_HELP_COMP_95), "98 SE") == NULL,
          "Windows 95's Components page has its own help");
    CHECK(inst_help_topic(INST_HK_COMP, 0, INST_CV_NT) == INST_HELP_COMP_NT &&
          strstr(inst_help_text(INST_HELP_COMP_NT), "act as one") != NULL &&
          strstr(inst_help_text(INST_HELP_COMP_NT), "98 SE") == NULL,
          "and so has that of NT 3.1 to 4.0");
    CHECK(strstr(inst_help_text(INST_HELP_COMP_95), "These three start ticked") != NULL &&
          strstr(inst_help_text(INST_HELP_COMP_NT), "These three start ticked") != NULL,
          "both explain the class driver boxes");

    CHECK(strstr(inst_help_text(INST_HELP_CLASS), "Setup remembers earlier selections") &&
          strstr(inst_help_text(INST_HELP_CLASS), "Other manufacturer drivers") &&
          !strstr(inst_help_text(INST_HELP_CLASS), "Select all"),
          "function help explains retained choices");
    CHECK(strstr(inst_help_text(INST_HELP_CLASS), "Basic drivers start selected") &&
          strstr(inst_help_text(INST_HELP_CLASS), "Class drivers start selected") &&
          strstr(inst_help_text(INST_HELP_CLASS), "remaining manufacturer drivers"),
          "function help explains the three pages");
    CHECK(strstr(inst_help_text(INST_HELP_CLASS), "Windows 8 and later") &&
          strstr(inst_help_text(INST_HELP_CLASS), "/basic, /class, /mfr") &&
          strstr(inst_help_text(INST_HELP_CLASS), "/drv:<id>") &&
          strstr(inst_help_text(INST_HELP_CLASS), "/nodrv:<id>, /allclass") &&
          strstr(inst_help_text(INST_HELP_CLASS), "/uas or /nouas") &&
          !strstr(inst_help_text(INST_HELP_COMP), "UAS disk driver:"),
          "function help covers the Basic UAS choice");
    CHECK(strstr(inst_help_text(INST_HELP_CLASS), "copies all drivers") &&
          strstr(inst_help_text(INST_HELP_CLASS), "Have Disk or Update Driver") &&
          strstr(inst_help_text(INST_HELP_CLASS), "Only the ticked drivers are staged"),
          "function help distinguishes manual copies and staging");

    CHECK_EQ(inst_help_topic(INST_HK_BOOT, 0, 0), INST_HELP_BOOT,
             "the Boot from USB page");
#ifdef RDCU_NOBOOT
    CHECK(strcmp(inst_help_text(INST_HELP_BOOT), "USB boot will be available in release 2.") == 0,
          "scoped boot help contains only the release 2 notice");
#else
    CHECK(strstr(inst_help_text(INST_HELP_BOOT), "/boot:convert") != NULL &&
          strstr(inst_help_text(INST_HELP_BOOT), "/bootcd") != NULL &&
          strstr(inst_help_text(INST_HELP_BOOT), "/restore") != NULL,
          "boot help explains operation, CD input and recovery");
    CHECK(strstr(inst_help_text(INST_HELP_BOOT), "dddd:bb:dd.f") != NULL &&
          strstr(inst_help_text(INST_HELP_BOOT), "folder media on Windows 98 SE or ME") != NULL &&
          strstr(inst_help_text(INST_HELP_BOOT), "/bootmedia and /bootdst") != NULL,
          "boot help covers segmented PCI, 9x media and required switches");
#endif

    inst_eng_usage();
    CHECK(strstr(usage, "/list") != NULL, "console usage shows ordinary switches");
    CHECK(strstr(usage, "/drv:rdcuaud or /drv:rdcumidi  select USB audio and MIDI") != NULL &&
          strstr(usage, "Both ids control the same choice.") != NULL,
          "console usage explains the two names for the combined choice");
#ifdef RDCU_NOBOOT
    CHECK(strstr(usage, "/boot") == NULL, "scoped usage omits boot switches");
    CHECK(strstr(usage, "USB boot will be available in release 2.") != NULL,
          "scoped usage points to release 2");
    CHECK(strstr(inst_help_text(INST_HELP_COMP), "USB boot will be available in release 2.") != NULL &&
          strstr(inst_help_text(INST_HELP_COMP), "Boot from USB:") == NULL,
          "scoped Components help points to release 2 and omits boot instructions");
#else
    CHECK(strstr(usage, "/boot:convert") != NULL && strstr(usage, "/boot:disk") != NULL,
          "full usage shows both boot operations");
    CHECK(strstr(inst_help_text(INST_HELP_COMP), "Boot from USB:") != NULL,
          "full Components help explains boot choices");
#endif

    printf("test_help: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
