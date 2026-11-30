/* test_wpa.c - the WPA supplicant's one plan-and-summary line
 * (src/installer/rdcu_inst_wpa.c; design record 0069). This project's own
 * suite, not one of xHCI98's.
 *
 * Four parts. The names and keys the line reads (section 3). The system's
 * two markers: the four families rdc-winwdm serves (95; 98 and ME; NT 3.1
 * to 4.0; 2000) and the systems no family serves (XP and later, and a 9x
 * version none serves). The line itself for each marker answer (present,
 * absent, unreadable) on each family that shows one, held to the two
 * wordings of section 2. And that both wordings fit in 79 columns. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_wpa.h"

/* The two wordings (section 2), held once. */
static const char *wpa_yes = "WPA supplicant (rdc-winwdm): installed";
static const char *wpa_no = "WPA supplicant (rdc-winwdm): not installed; offered "
                            "by rdc-winwdm's setup";

static int is(const char *a, const char *b)
{
    return a != NULL && b != NULL && strcmp(a, b) == 0;
}

static void names(void)
{
    CHECK(is(INST_WPA_SERVICE, "WKWPASVC"), "the service");
    CHECK(is(INST_WPA_RUNSVC_KEY,
             "Software\\Microsoft\\Windows\\CurrentVersion\\RunServices"),
          "the RunServices key");
    CHECK(is(INST_WPA_RUNSVC_VALUE, "WINWDM WPA"), "the RunServices value");
}

static void sys9x(void)
{
    CHECK_EQ(inst_wpa_sys(0, 4, 0), INST_WPA_SYS_9X, "Windows 95");
    CHECK_EQ(inst_wpa_sys(0, 4, 10), INST_WPA_SYS_9X, "98 and 98 SE");
    CHECK_EQ(inst_wpa_sys(0, 4, 90), INST_WPA_SYS_9X, "ME");
    CHECK_EQ(inst_wpa_sys(0, 4, 1), INST_WPA_SYS_NONE, "a 9x no family serves");
    CHECK_EQ(inst_wpa_sys(0, 3, 51), INST_WPA_SYS_NONE, "a 9x no family serves");
}

static void sysnt(void)
{
    CHECK_EQ(inst_wpa_sys(1, 3, 10), INST_WPA_SYS_NT, "NT 3.1");
    CHECK_EQ(inst_wpa_sys(1, 3, 50), INST_WPA_SYS_NT, "NT 3.5");
    CHECK_EQ(inst_wpa_sys(1, 3, 51), INST_WPA_SYS_NT, "NT 3.51");
    CHECK_EQ(inst_wpa_sys(1, 4, 0), INST_WPA_SYS_NT, "NT 4.0");
    CHECK_EQ(inst_wpa_sys(1, 5, 0), INST_WPA_SYS_NT, "2000");
}

static void sysnone(void)
{
    CHECK_EQ(inst_wpa_sys(1, 5, 1), INST_WPA_SYS_NONE, "XP");
    CHECK_EQ(inst_wpa_sys(1, 5, 2), INST_WPA_SYS_NONE, "Server 2003");
    CHECK_EQ(inst_wpa_sys(1, 6, 0), INST_WPA_SYS_NONE, "Vista");
    CHECK_EQ(inst_wpa_sys(1, 6, 1), INST_WPA_SYS_NONE, "7");
    CHECK_EQ(inst_wpa_sys(1, 6, 2), INST_WPA_SYS_NONE, "8");
    CHECK_EQ(inst_wpa_sys(1, 6, 3), INST_WPA_SYS_NONE, "8.1");
    CHECK_EQ(inst_wpa_sys(1, 10, 0), INST_WPA_SYS_NONE, "10");
}

static void line(void)
{
    CHECK(inst_wpa_line(INST_WPA_SYS_NONE, 1) == NULL, "NONE: no line, present");
    CHECK(inst_wpa_line(INST_WPA_SYS_NONE, 0) == NULL, "NONE: no line, absent");
    CHECK(is(inst_wpa_line(INST_WPA_SYS_9X, 1), wpa_yes), "9x: installed");
    CHECK(is(inst_wpa_line(INST_WPA_SYS_9X, 0), wpa_no), "9x: not installed");
    CHECK(is(inst_wpa_line(INST_WPA_SYS_9X, -1), wpa_no),
          "9x: unreadable reads as not installed");
    CHECK(is(inst_wpa_line(INST_WPA_SYS_NT, 1), wpa_yes), "NT: installed");
    CHECK(is(inst_wpa_line(INST_WPA_SYS_NT, 0), wpa_no), "NT: not installed");
    CHECK(is(inst_wpa_line(INST_WPA_SYS_NT, -1), wpa_no),
          "NT: unreadable reads as not installed");
}

static void shown(void)
{
    /* The routes of Windows 95 and NT 3.1 to 4.0 print the line; the pure
     * unit shows one for those systems, held to the two wordings. */
    CHECK(is(inst_wpa_line(inst_wpa_sys(0, 4, 0), 1), wpa_yes),
          "Windows 95 shows the installed line");
    CHECK(is(inst_wpa_line(inst_wpa_sys(0, 4, 0), 0), wpa_no),
          "Windows 95 shows the not-installed line");
    CHECK(is(inst_wpa_line(inst_wpa_sys(1, 3, 10), 1), wpa_yes),
          "NT 3.1 shows the installed line");
    CHECK(is(inst_wpa_line(inst_wpa_sys(1, 3, 51), 1), wpa_yes),
          "NT 3.51 shows the installed line");
    CHECK(is(inst_wpa_line(inst_wpa_sys(1, 4, 0), 1), wpa_yes),
          "NT 4.0 shows the installed line");
    CHECK(is(inst_wpa_line(inst_wpa_sys(1, 3, 10), 0), wpa_no),
          "NT 3.1 shows the not-installed line");
}

static void columns(void)
{
    CHECK(strlen(inst_wpa_line(INST_WPA_SYS_NT, 1)) <= 79,
          "the installed line within 79 columns");
    CHECK(strlen(inst_wpa_line(INST_WPA_SYS_NT, 0)) <= 79,
          "the not-installed line within 79 columns");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    names();
    sys9x();
    sysnt();
    sysnone();
    line();
    shown();
    columns();
    printf("test_wpa: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
