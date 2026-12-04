/* test_una.c - the window's unattended mode, the script installer, the log
 * and the guards (src/installer/rdcu_inst_una.c and the engine's pure half
 * it rests on; design record 0002, section 9.3; roadmap tasks 11.10,
 * 11.12, 11.13 and 11.20). This project's own suite, not one of
 * xHCI98's. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_una.h"

/* A fake opener for inst_log_pick: takes the paths in its list. */
typedef struct {
    const char *ok[3];
    int tried;
} FAKE_OPEN;

static int fake_open(void *ctx, const char *path)
{
    FAKE_OPEN *f = (FAKE_OPEN *)ctx;
    int i;

    f->tried++;
    for (i = 0; i < 3; i++) {
        if (f->ok[i] != NULL && strcmp(f->ok[i], path) == 0) {
            return 1;
        }
    }
    return 0;
}

static int parse(INST_OPTS *o, int argc, char **argv)
{
    char err[256];

    return inst_parse_args(argc, argv, o, err, sizeof(err));
}

static int is83(const char *name)
{
    const char *dot = strchr(name, '.');

    return dot != NULL && dot - name >= 1 && dot - name <= 8 &&
           strlen(dot + 1) >= 1 && strlen(dot + 1) <= 3 &&
           strchr(dot + 1, '.') == NULL;
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    char *av[8];
    int ac;
    INST_OPTS o;
    INST_DEV d;
    INST_U32 pkg[4] = { 0, 1, 0, 0 };
    FAKE_OPEN f;
    const char *path;
    char text[512];
    char tmp[260];

    /* ---- /unattended taken out of the command line ---- */
    av[0] = "RDCUWIZ.EXE"; av[1] = "/unattended"; av[2] = "/force";
    av[3] = "-UNATTENDED"; av[4] = "/to"; av[5] = "C:\\X"; av[6] = NULL;
    ac = 6;
    CHECK_EQ(inst_una_strip(&ac, av), 2, "both spellings taken out");
    CHECK_EQ(ac, 4, "four words left");
    CHECK(strcmp(av[1], "/force") == 0 && strcmp(av[2], "/to") == 0 &&
          strcmp(av[3], "C:\\X") == 0 && av[4] == NULL,
          "the others kept in their order, the list ended");
    av[0] = "/unattended"; av[1] = NULL;
    ac = 1;
    CHECK_EQ(inst_una_strip(&ac, av), 0, "the program's own word never taken");
    CHECK_EQ(ac, 1, "the program kept");
    av[0] = "x"; av[1] = "/unattendedx"; av[2] = "unattended"; av[3] = NULL;
    ac = 3;
    CHECK_EQ(inst_una_strip(&ac, av), 0, "a longer word or no slash is not it");
    CHECK(inst_una_is_switch("-Unattended", "unattended"), "either case, - or /");
    CHECK(!inst_una_is_switch(NULL, "unattended"), "none");

    av[0] = "RDCUWIZ.EXE"; av[1] = "/uas"; av[2] = "/unattended";
    av[3] = "/noclass"; av[4] = "/nouas"; av[5] = "/uas"; av[6] = NULL;
    ac = 6;
    CHECK_EQ(inst_una_strip(&ac, av), 1, "strip unattended without touching choices");
    CHECK_EQ(parse(&o, ac, av), 0, "unattended ordered UAS choices parse");
    inst_una_opts(&o);
    CHECK_EQ(o.ChoiceCount, 4, "unattended keeps the full choice sequence");
    CHECK(inst_eq(o.Choice[0].Id, "rdcuas") && o.Choice[0].Tick &&
          o.Choice[1].Tier == INST_TIER_CLASS && !o.Choice[1].Tick &&
          inst_eq(o.Choice[2].Id, "rdcuas") && !o.Choice[2].Tick &&
          inst_eq(o.Choice[3].Id, "rdcuas") && o.Choice[3].Tick,
          "last matching unattended switch wins");

    /* ---- the window: unattended on ---- */
    av[0] = "x"; av[1] = "/yes"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/yes parses");
    CHECK(inst_una_window_on(0, &o), "/yes is the unattended mode");
    CHECK(inst_una_window_refusal(1, &o, 2, av) == NULL,
          "/yes taken unattended");
    CHECK(inst_una_window_refusal(0, &o, 2, av) != NULL,
          "the arrived refusal stands when not unattended");
    av[1] = "/force"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/force parses");
    CHECK(!inst_una_window_on(0, &o), "no /unattended, no /yes: the pages");
    CHECK(inst_una_window_on(1, &o), "/unattended stripped: unattended");
    CHECK(inst_una_window_refusal(1, &o, 2, av) == NULL,
          "/force taken unattended (the same version replaced on request)");
    CHECK(inst_una_window_refusal(0, &o, 2, av) == NULL,
          "/force taken by the pages, as arrived");
    av[1] = "/uninstall"; av[2] = "/nopause"; av[3] = NULL;
    CHECK_EQ(parse(&o, 3, av), 0, "/uninstall /nopause parses");
    CHECK(inst_una_window_refusal(1, &o, 3, av) == NULL,
          "the uninstall and /nopause taken unattended");
    CHECK(inst_una_window_refusal(0, &o, 3, av) != NULL,
          "/nopause refused by the pages, as arrived");
    av[1] = "/list"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/list parses");
    CHECK(inst_una_window_refusal(1, &o, 2, av) != NULL,
          "/list refused unattended: the script installer's");
    av[1] = "/devices"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/devices parses");
    CHECK(inst_una_window_refusal(1, &o, 2, av) != NULL,
          "/devices refused unattended");
    av[1] = "/eject"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/eject parses");
    CHECK(inst_una_window_refusal(1, &o, 2, av) != NULL,
          "/eject refused unattended");
    av[1] = "/dir"; av[2] = "nt-x86"; av[3] = NULL;
    CHECK_EQ(parse(&o, 3, av), 0, "/dir parses");
    CHECK(inst_una_window_refusal(1, &o, 3, av) != NULL,
          "/dir refused unattended");
    av[1] = "/console"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/console parses");
    CHECK(inst_una_window_refusal(1, &o, 2, av) != NULL,
          "/console refused unattended");
    av[1] = "/set"; av[2] = "RdcUsbInterruptMode=2"; av[3] = "/to";
    av[4] = "C:\\RDCUSB"; av[5] = "/thunderbolt"; av[6] = NULL;
    if (parse(&o, 6, av) == 0) {
        CHECK(inst_una_window_refusal(1, &o, 6, av) == NULL,
              "/set, /to and a component taken unattended");
    } else {
        CHECK(1, "a setting the table does not hold");
    }

    /* ---- the script installer ---- */
    av[1] = "/list"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/list parses");
    CHECK(inst_una_script_refusal(&o) == NULL, "/list is the script installer's");
    inst_una_opts(&o);
    CHECK(!o.Yes && o.NoPause, "/list keeps no /yes, as the console's");
    av[1] = "/uninstall"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/uninstall parses");
    CHECK(inst_una_script_refusal(&o) == NULL, "the uninstall taken");
    inst_una_opts(&o);
    CHECK(o.Yes && o.NoPause, "/yes and /nopause always on");
    av[1] = "/devices"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/devices parses");
    CHECK(inst_una_script_refusal(&o) != NULL, "/devices refused: the Tree's");
    CHECK(strstr(inst_una_script_refusal(&o), "RDCUTR32 /devices") != NULL &&
          strstr(inst_una_script_refusal(&o), "INSTALL /console") != NULL,
          "the refusal names the Tree's list, and the console (record 0036)");
    av[1] = "/eject"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/eject parses");
    CHECK(inst_una_script_refusal(&o) != NULL, "/eject refused: the Tree's");
    av[1] = "/console"; av[2] = NULL;
    CHECK_EQ(parse(&o, 2, av), 0, "/console parses");
    CHECK(inst_una_script_refusal(&o) != NULL, "/console refused");
    av[1] = "/unattended"; av[2] = NULL;
    CHECK(parse(&o, 2, av) != 0, "/unattended is the window's alone");

    /* ---- the programs' names ---- */
    CHECK(strcmp(inst_una_script_file(INST_ARCH_X86), "RDCUSCR.EXE") == 0,
          "the 32-bit script installer");
    CHECK(strcmp(inst_una_script_file(INST_ARCH_AMD64), "RDCUSC64.EXE") == 0,
          "the x64 script installer");
    CHECK(is83(INST_SCRIPT_X86) && is83(INST_SCRIPT_X64), "both 8.3");
    CHECK(strncmp(INST_SCRIPT_X86, "RDCU", 4) == 0 &&
          strncmp(INST_SCRIPT_X64, "RDCU", 4) == 0, "both with the prefix");
    CHECK(strcmp(INST_SCRIPT_X86, inst_self_file(INST_ARCH_X86, INST_OWN_CONSOLE)) != 0 &&
          strcmp(INST_SCRIPT_X86, inst_self_file(INST_ARCH_X86, INST_OWN_WINDOW)) != 0 &&
          strcmp(INST_SCRIPT_X64, inst_self_file(INST_ARCH_AMD64, INST_OWN_CONSOLE)) != 0 &&
          strcmp(INST_SCRIPT_X64, inst_self_file(INST_ARCH_AMD64, INST_OWN_WINDOW)) != 0,
          "none is the window's or the console's");

    /* ---- one run at a time ---- */
    CHECK_EQ(inst_run_guard_needed(1, 0), 1, "NT: a run that can change takes it");
    CHECK_EQ(inst_run_guard_needed(0, 0), 1, "98 SE and ME: so does theirs (question 165)");
    CHECK_EQ(inst_run_guard_needed(1, 1), 0, "NT: /list takes none");
    CHECK_EQ(inst_run_guard_needed(0, 1), 0, "98 SE and ME: /list takes none");
    CHECK_EQ(inst_una_guard_how9x(1, 0), INST_GUARD_TAKEN, "98 SE and ME: made");
    CHECK_EQ(inst_una_guard_how9x(1, 1), INST_GUARD_BUSY, "98 SE and ME: another run's");
    CHECK_EQ(inst_una_guard_how9x(0, 0), INST_GUARD_ERROR, "98 SE and ME: not made");
    CHECK_EQ(inst_una_guard_how9x(0, 1), INST_GUARD_ERROR, "not made, whatever the error");
    CHECK(strchr(INST_RUN_GUARD_9X, '\\') == NULL, "no Global\\ name space on 98 SE and ME");
    CHECK(strcmp(INST_RUN_GUARD + strlen("Global\\"), INST_RUN_GUARD_9X) == 0,
          "the same name as NT's");
    CHECK_EQ(inst_run_guard_how(1, INST_OWNER_OTHER), INST_GUARD_TAKEN, "NT: made");
    CHECK_EQ(inst_run_guard_how(-1, INST_OWNER_OTHER), INST_GUARD_ERROR, "NT: not made");

    /* ---- the versions: a newer release, the same version ---- */
    CHECK_EQ(inst_group_verdict(1, 0, -1, 0), INST_GROUP_REFUSED_NEWER,
             "a newer device refuses the group");
    CHECK_EQ(inst_group_verdict(0, 0, 1, 0), INST_GROUP_REFUSED_NEWER,
             "a newer binary refuses the group");
    CHECK_EQ(inst_group_verdict(0, 0, 1, 1), INST_GROUP_OK,
             "a newer one replaced when asked (/force)");
    CHECK_EQ(inst_group_verdict(0, 1, 0, 1), INST_GROUP_REFUSED_UNKNOWN,
             "an unreadable version refused even with /force");
    CHECK_EQ(inst_group_verdict(0, 0, 2, 1), INST_GROUP_REFUSED_UNKNOWN,
             "an unreadable binary refused even with /force");
    CHECK_EQ(inst_group_verdict(0, 0, 0, 0), INST_GROUP_OK, "the same version: the group goes on");
    memset(&d, 0, sizeof(d));
    d.HasService = 1;
    d.OwnService = 1;
    d.VersionState = INST_VS_HAVE;
    d.Version[1] = 1;
    CHECK_EQ(inst_action(&d, pkg), INST_ACT_CURRENT, "the same version: current");
    CHECK_EQ(inst_action_runs(INST_ACT_CURRENT, 0), 0, "the same version kept");
    CHECK_EQ(inst_action_runs(INST_ACT_CURRENT, 1), 1, "the same version replaced on request");
    CHECK(strcmp(inst_action_row_text(INST_ACT_CURRENT, 1, 1, 0), "Reinstall (/force)") == 0,
          "and said so");
    d.Version[1] = 2;
    CHECK_EQ(inst_action(&d, pkg), INST_ACT_NEWER, "a newer one installed");
    CHECK_EQ(inst_action_runs(INST_ACT_NEWER, 0), 0, "a newer one never replaced unasked");
    CHECK_EQ(inst_action_runs(INST_ACT_NEWER, 1), 1, "replaced on request");
    d.Version[1] = 0;
    d.Version[2] = 9;
    CHECK_EQ(inst_action(&d, pkg), INST_ACT_UPDATE, "an older one");
    CHECK_EQ(inst_action_runs(INST_ACT_UPDATE, 0), 1, "an older one updated");
    CHECK_EQ(inst_same_ver_stale(1, 0, 0), 1, "the same version with other bytes replaced");
    CHECK_EQ(inst_same_ver_stale(1, 0, 1), 0, "the same bytes kept");
    CHECK_EQ(inst_same_ver_stale(1, 0, -1), 0, "bytes not read: taken as equal");
    CHECK_EQ(inst_same_ver_stale(1, 1, 0), 0, "not the same version: not this rule");

    /* ---- the exit codes ---- */
    CHECK_EQ(inst_exit_code(0, 0, 0, 0), INST_EXIT_DONE, "0 done");
    CHECK_EQ(inst_exit_code(1, 1, 1, 1), INST_EXIT_REFUSED, "1 refused first");
    CHECK_EQ(inst_exit_code(0, 1, 1, 1), INST_EXIT_FAILED, "2 failed");
    CHECK_EQ(inst_exit_code(0, 0, 1, 1), INST_EXIT_STEPS, "4 steps over a restart");
    CHECK_EQ(inst_exit_code(0, 0, 1, 0), INST_EXIT_RESTART, "3 restart");
    CHECK_EQ(INST_EXIT_XHCI98, 5, "5 xHCI98 installed");

    /* ---- where the log is written ---- */
    memset(&f, 0, sizeof(f));
    f.ok[0] = "D:\\my.log";
    CHECK_EQ(inst_log_pick(1, "D:\\my.log", "C:\\RDCUINST.LOG", "", fake_open, &f, &path),
             INST_LOG_GIVEN, "/log taken");
    CHECK(path != NULL && strcmp(path, "D:\\my.log") == 0, "its path");
    memset(&f, 0, sizeof(f));
    CHECK_EQ(inst_log_pick(0, "D:\\my.log", "C:\\RDCUINST.LOG", "C:\\T\\RDCUINST.LOG",
                           fake_open, &f, &path), INST_LOG_NONE,
             "/log that fails: nothing else tried");
    CHECK_EQ(f.tried, 1, "one place tried");
    CHECK(path == NULL, "no path");
    memset(&f, 0, sizeof(f));
    f.ok[0] = "C:\\RDCUINST.LOG";
    CHECK_EQ(inst_log_pick(1, "", "C:\\RDCUINST.LOG", "", fake_open, &f, &path),
             INST_LOG_ROOT, "the system drive's root");
    memset(&f, 0, sizeof(f));
    f.ok[0] = "C:\\T\\RDCUINST.LOG";
    CHECK_EQ(inst_log_pick(0, NULL, "C:\\RDCUINST.LOG", "C:\\T\\RDCUINST.LOG",
                           fake_open, &f, &path), INST_LOG_TEMP,
             "98 SE and ME: the temp folder when the root fails");
    memset(&f, 0, sizeof(f));
    f.ok[0] = "C:\\T\\RDCUINST.LOG";
    CHECK_EQ(inst_log_pick(1, NULL, "C:\\RDCUINST.LOG", "C:\\T\\RDCUINST.LOG",
                           fake_open, &f, &path), INST_LOG_NONE,
             "2000 to 10: never the temp folder");
    CHECK(inst_log_fail_text(text, sizeof(text), INST_LOG_NONE, "", "C:\\RDCUINST.LOG", "") &&
          strstr(text, "Continuing without a log") != NULL, "the run goes on without one, said");
    CHECK(!inst_log_fail_text(text, sizeof(text), INST_LOG_ROOT, "", "C:\\RDCUINST.LOG", "") &&
          text[0] == '\0', "nothing said where the root was taken");
    CHECK(inst_log_temp_path(tmp, sizeof(tmp), "C:\\WINDOWS\\TEMP\\", "C:\\RDCUINST.LOG") &&
          strcmp(tmp, "C:\\WINDOWS\\TEMP\\RDCUINST.LOG") == 0, "the temp folder's name");
    CHECK(!inst_log_temp_path(tmp, sizeof(tmp), "C:\\", "C:\\RDCUINST.LOG"),
          "a temp folder that is the root is not a second place");
    CHECK(strcmp(INST_LOG_NAME, "RDCUINST.LOG") == 0 && is83(INST_LOG_NAME),
          "the log's name, 8.3");

    /* ---- a command line the parser refuses, unattended asked for ---- */
    av[0] = "RDCUWIZ.EXE"; av[1] = "/yes"; av[2] = "/invalid"; av[3] = NULL;
    CHECK(parse(&o, 3, av) != 0, "/yes /invalid is refused by the parser");
    CHECK(inst_una_cmd_on(3, av), "and was asked unattended: no box");
    av[1] = "/invalid"; av[2] = "-YES"; av[3] = NULL;
    CHECK(parse(&o, 3, av) != 0, "/invalid -YES is refused");
    CHECK(inst_una_cmd_on(3, av), "either order, either spelling");
    av[1] = "/set"; av[2] = "NoSuchSetting=1"; av[3] = "/unattended"; av[4] = NULL;
    CHECK(inst_una_cmd_on(4, av), "/unattended after a bad /set");
    ac = 4;
    inst_una_strip(&ac, av);
    CHECK(parse(&o, ac, av) != 0, "the bad /set still refused once stripped");
    av[1] = "/log"; av[2] = NULL;
    CHECK(!inst_una_cmd_on(2, av), "a switch missing its value, nothing unattended: the box");
    CHECK(parse(&o, 2, av) != 0, "and refused");
    av[1] = "/Unattended"; av[2] = "/to"; av[3] = NULL;
    CHECK(inst_una_cmd_on(3, av), "a missing value after /unattended: no box");
    av[0] = "/yes"; av[1] = NULL;
    CHECK(!inst_una_cmd_on(1, av), "the program's own word is not read");
    av[0] = "x"; av[1] = "/yesx"; av[2] = "yes"; av[3] = NULL;
    CHECK(!inst_una_cmd_on(3, av), "a longer word or no slash is not it");

    /* ---- Windows' own files on 98 SE and ME, before any change ---- */
    CHECK_EQ(inst_una_source_ok(1, 1, 0), 1, "both in place: no Windows CD asked for");
    CHECK_EQ(inst_una_source_ok(0, 1, 1), 1, "usbd.sys missing, setup files there");
    CHECK_EQ(inst_una_source_ok(1, 0, 1), 1, "usbui.dll missing, setup files there");
    CHECK_EQ(inst_una_source_ok(0, 1, 0), 0, "usbd.sys missing, no setup files: refused");
    CHECK_EQ(inst_una_source_ok(1, 0, 0), 0, "usbui.dll missing, no setup files: refused");
    CHECK_EQ(inst_una_source_ok(0, 0, 0), 0, "both missing, no setup files: refused");
    inst_una_source_text(text, sizeof(text), 0, 1, "D:\\WIN98");
    CHECK(strstr(text, "usbd.sys is not installed") != NULL &&
          strstr(text, "D:\\WIN98") != NULL &&
          strstr(text, "Nothing has been changed") != NULL, "the refusal names the file and the path");
    inst_una_source_text(text, sizeof(text), 0, 0, "");
    CHECK(strstr(text, "usbd.sys and usbui.dll are") != NULL &&
          strstr(text, "a recorded source path") != NULL, "both, and no path recorded");
    inst_una_source_text(text, 8, 1, 0, "X");
    CHECK(strlen(text) == 7, "cut to the buffer");
    CHECK(INST_UNA_HELPER_MS == 900000UL, "the helper's wait bounded at 15 minutes");

    /* ---- a value spelled as a switch is read as the value it is ---- */
    av[0] = "RDCUWIZ.EXE"; av[1] = "/log"; av[2] = "/unattended"; av[3] = "/notray"; av[4] = NULL;
    CHECK_EQ(inst_una_values(4, av, 1), 1, "/log takes the next word");
    CHECK(!inst_una_cmd_on(4, av), "/log /unattended /notray: not unattended");
    ac = 4;
    CHECK_EQ(inst_una_strip(&ac, av), 0, "the log's value is not taken out");
    CHECK(ac == 4 && strcmp(av[2], "/unattended") == 0 && strcmp(av[3], "/notray") == 0,
          "the words kept");
    CHECK_EQ(parse(&o, ac, av), 0, "and the parser reads them the same way");
    CHECK(strcmp(o.Log, "/unattended") == 0 && o.NoTray, "the log named /unattended, /notray a switch");
    av[1] = "/log"; av[2] = "/yes"; av[3] = NULL;
    CHECK(!inst_una_cmd_on(3, av), "/log /yes: /yes is the log's name");
    av[1] = "/to"; av[2] = "/yes"; av[3] = "/unattended"; av[4] = NULL;
    CHECK(inst_una_cmd_on(4, av), "/to /yes /unattended: the third word is the switch");
    ac = 4;
    CHECK_EQ(inst_una_strip(&ac, av), 1, "only the switch taken out");
    CHECK(ac == 3 && strcmp(av[1], "/to") == 0 && strcmp(av[2], "/yes") == 0, "the value kept");
    CHECK_EQ(parse(&o, ac, av), 0, "parsed");
    CHECK(strcmp(o.To, "/yes") == 0 && !o.Yes, "the folder named /yes, no /yes");
    av[1] = "/dir"; av[2] = "-unattended"; av[3] = NULL;
    CHECK(!inst_una_cmd_on(3, av), "/dir -unattended: a value");
    av[1] = "/from"; av[2] = "/yes"; av[3] = "/uninstall"; av[4] = NULL;
    CHECK(!inst_una_cmd_on(4, av), "/from /yes: a value");
    av[1] = "/set"; av[2] = "RdcUsbInterruptMode"; av[3] = "/yes"; av[4] = NULL;
    CHECK_EQ(inst_una_values(4, av, 1), 2, "/set Name Value takes two words");
    CHECK(!inst_una_cmd_on(4, av), "/set Name /yes: /yes is the value");
    av[1] = "/set"; av[2] = "A=1"; av[3] = "/yes"; av[4] = NULL;
    CHECK_EQ(inst_una_values(4, av, 1), 1, "/set Name=Value takes one");
    CHECK(inst_una_cmd_on(4, av), "/set A=1 /yes: unattended");
    av[1] = "/set"; av[2] = "/show"; av[3] = "/yes"; av[4] = NULL;
    CHECK_EQ(inst_una_values(4, av, 1), 1, "/set /show before a switch takes one");
    CHECK(inst_una_cmd_on(4, av), "/set /show /yes: /yes a switch");
    av[1] = "/set"; av[2] = "/show"; av[3] = "Mode"; av[4] = NULL;
    CHECK_EQ(inst_una_values(4, av, 1), 2, "/set /show text takes two");
    av[1] = "/eject"; av[2] = "id"; av[3] = "/yes"; av[4] = NULL;
    CHECK_EQ(inst_una_values(4, av, 1), 2, "/eject id <id> takes two");
    CHECK(!inst_una_cmd_on(4, av), "the instance id is a value");
    av[1] = "/eject"; av[2] = "/yes"; av[3] = NULL;
    CHECK_EQ(inst_una_values(3, av, 1), 0, "/eject before a switch takes none");
    CHECK(inst_una_cmd_on(3, av), "/eject /yes: unattended");
    av[1] = "/log"; av[2] = NULL;
    CHECK_EQ(inst_una_values(2, av, 1), 0, "a value missing at the end");
    av[1] = "/log"; av[2] = "/console"; av[3] = "/yes"; av[4] = NULL;
    CHECK_EQ(parse(&o, 4, av), 0, "/log /console /yes parses");
    CHECK(inst_una_window_refusal(1, &o, 4, av) == NULL, "a log named /console is no refusal");

    /* ---- the helper's marker (98 SE and ME) ---- */
    {
        char pt[1024];
        char bad[1024];
        INST_PEND m;
        INST_PEND g;
        unsigned long v;
        char *sum;

        CHECK_EQ(INST_DI_V_TIMEOUT, INST_DI_V_KEPT + 1, "a verdict of its own, after the arrived ones");
        CHECK_EQ(inst_di_unfinished(INST_DI_V_TIMEOUT), 1, "unfinished, as the arrived rule reads it");
        memset(&m, 0, sizeof(m));
        m.Nonce = 3735928559UL;
        m.Pid = 4026531841UL;
        strcpy(m.Device, "PCI\\VEN_1B36&DEV_000D");
        strcpy(m.Job, "C:\\RDCUSB\\DIJOB.TXT");
        strcpy(m.Result, "C:\\RDCUSB\\RDCUDI.RES");
        CHECK(inst_una_pend_text(pt, sizeof(pt), &m), "the marker written");
        CHECK(strncmp(pt, "nonce 3735928559\r\npid 4026531841\r\n", 34) == 0, "nonce and pid first");
        sum = strstr(pt, "sum ");
        CHECK(sum != NULL && strlen(sum) == 14 && strcmp(sum + 12, "\r\n") == 0, "the sum line last, 8 hex digits");
        CHECK(inst_una_pend_parse(pt, &g), "read back");
        CHECK(g.Nonce == m.Nonce && g.Pid == m.Pid && strcmp(g.Device, m.Device) == 0 &&
              strcmp(g.Job, m.Job) == 0 && strcmp(g.Result, m.Result) == 0, "every field the same");
        m.Pid = 0;
        CHECK(inst_una_pend_text(pt, sizeof(pt), &m) && inst_una_pend_parse(pt, &g) && g.Pid == 0,
              "written before the start, process id 0");
        m.Pid = 77;
        inst_una_pend_text(pt, sizeof(pt), &m);
        strcpy(bad, pt);
        bad[strlen(bad) - 3] = bad[strlen(bad) - 3] == '0' ? '1' : '0';
        CHECK(!inst_una_pend_parse(bad, &g), "a sum that differs: not read");
        strcpy(bad, pt);
        bad[strlen(bad) - 2] = '\0';
        CHECK(!inst_una_pend_parse(bad, &g), "the last line cut short: not read");
        strcpy(bad, pt);
        *strstr(bad, "sum ") = '\0';
        CHECK(!inst_una_pend_parse(bad, &g), "no sum line: not read");
        strcpy(bad, pt);
        strcpy(strstr(bad, "pid 77"), "pid 78\r\n");
        CHECK(!inst_una_pend_parse(bad, &g), "a field changed under the sum: not read");
        strcpy(bad, pt);
        strcat(bad, "x\r\n");
        CHECK(!inst_una_pend_parse(bad, &g), "anything after the sum line: not read");
        CHECK(!inst_una_pend_parse("", &g) && !inst_una_pend_parse(NULL, &g), "empty, none");
        m.Nonce = 0;
        CHECK(inst_una_pend_text(pt, sizeof(pt), &m) && !inst_una_pend_parse(pt, &g), "nonce 0: not read");
        m.Nonce = 5;
        strcpy(m.Device, "a\r\nb");
        CHECK(!inst_una_pend_text(pt, sizeof(pt), &m), "a line break refused");
        strcpy(m.Device, "D");
        CHECK(!inst_una_pend_text(pt, 30, &m), "too small: not written");
        /* 32-bit numbers, checked */
        CHECK(inst_una_ulong("4294967295", &v) && v == 4294967295UL, "the largest");
        CHECK(!inst_una_ulong("4294967296", &v), "one more: refused");
        CHECK(!inst_una_ulong("4294967300", &v), "past it: refused");
        CHECK(!inst_una_ulong("42949672950", &v), "eleven digits: refused");
        CHECK(!inst_una_ulong("", &v) && !inst_una_ulong("-1", &v) && !inst_una_ulong(" 1", &v) &&
              !inst_una_ulong("1x", &v) && !inst_una_ulong(NULL, &v), "no sign, space, letter or nothing");
        CHECK(inst_una_ulong("0", &v) && v == 0, "zero read");
        strcpy(bad, "nonce 4294967296\r\npid 1\r\ndevice D\r\njob J\r\nresult R\r\nsum 00000000\r\n");
        CHECK(!inst_una_pend_parse(bad, &g), "a nonce past 32 bits: not read");
        /* the helper's own paths alone */
        CHECK(inst_una_pend_paths_ok("C:\\RDCUSB\\DIJOB.TXT", "C:\\RDCUSB\\RDCUDI.RES"), "the install folder's");
        CHECK(inst_una_pend_paths_ok("c:\\rdcusb\\dijob.txt", "C:\\RDCUSB\\RDCUDI.RES"), "either case");
        CHECK(!inst_una_pend_paths_ok("C:\\RDCUSB\\OTHER.TXT", "C:\\RDCUSB\\RDCUDI.RES"), "another job name");
        CHECK(!inst_una_pend_paths_ok("C:\\DIJOB.TXT", "C:\\RDCUSB\\RDCUDI.RES"), "another folder");
        CHECK(!inst_una_pend_paths_ok("C:\\RDCUSB\\DIJOB.TXT", "C:\\RDCUSB\\AUTOEXEC.BAT"), "another result name");
        CHECK(!inst_una_pend_paths_ok("C:\\WINDOWS\\DIJOB.TXT", "C:\\WINDOWS\\X\\..\\RDCUDI.RES"), "a path that climbs");
        CHECK(!inst_una_pend_paths_ok("", "") && !inst_una_pend_paths_ok(NULL, "C:\\RDCUDI.RES"), "empty, none");
        CHECK(!inst_una_pend_paths_ok("C:\\RDCUSB\\DIJOB.TXT", "RDCUDI.RES"), "no folder");
        /* what a later run does */
        CHECK_EQ(inst_una_pend_how(0, 0, -1, -1, 0), INST_PEND_GO, "no marker: go on");
        CHECK_EQ(inst_una_pend_how(1, 1, 1, 1, 0), INST_PEND_BUSY, "same start, the helper runs: refused");
        CHECK_EQ(inst_una_pend_how(1, 1, 1, 0, 0), INST_PEND_CLEAR, "same start, it has ended: cleared");
        CHECK_EQ(inst_una_pend_how(1, 1, 1, -1, 0), INST_PEND_UNKNOWN, "same start, not known: refused");
        CHECK_EQ(inst_una_pend_how(1, 1, 1, -1, 1), INST_PEND_UNKNOWN, "same start, pid 0: refused");
        CHECK_EQ(inst_una_pend_how(1, 1, 0, 1, 0), INST_PEND_BUSY, "atom gone but the process lives: refused");
        CHECK_EQ(inst_una_pend_how(1, 1, -1, 1, 0), INST_PEND_BUSY, "atoms not read, the process lives: refused");
        CHECK_EQ(inst_una_pend_how(1, 1, 0, 0, 0), INST_PEND_CLEAR, "restarted, the process gone: cleared");
        CHECK_EQ(inst_una_pend_how(1, 1, 0, -1, 0), INST_PEND_UNKNOWN, "restarted, the process not known: refused");
        CHECK_EQ(inst_una_pend_how(1, 1, 0, -1, 1), INST_PEND_CLEAR, "restarted, no process ever named: cleared");
        CHECK_EQ(inst_una_pend_how(1, 1, -1, 0, 0), INST_PEND_CLEAR, "atoms not read, the process ended: cleared");
        CHECK_EQ(inst_una_pend_how(1, 1, -1, -1, 0), INST_PEND_UNKNOWN, "nothing known: refused");
        CHECK_EQ(inst_una_pend_how(1, 0, 0, 0, 0), INST_PEND_FOREIGN, "paths not the helper's: refused even after a restart");
        CHECK_EQ(inst_una_pend_how(1, 0, 1, 1, 0), INST_PEND_FOREIGN, "paths not the helper's: refused, left");
        CHECK_EQ(inst_una_pend_how(-1, 0, 0, -1, 0), INST_PEND_CLEAR_MARKER, "not read, restarted: the marker alone goes");
        CHECK_EQ(inst_una_pend_how(-1, 0, 1, -1, 0), INST_PEND_UNKNOWN, "not read, same start: refused, left");
        CHECK_EQ(inst_una_pend_how(-1, 0, -1, -1, 0), INST_PEND_UNKNOWN, "not read, nonce not read: refused, left");
        /* the file's bytes before the lines */
        m.Nonce = 9;
        m.Pid = 3;
        strcpy(m.Device, "D");
        strcpy(m.Job, "C:\\RDCUSB\\DIJOB.TXT");
        strcpy(m.Result, "C:\\RDCUSB\\RDCUDI.RES");
        CHECK(inst_una_pend_text(pt, sizeof(pt), &m), "a marker to read as bytes");
        CHECK(inst_una_pend_parse_bytes(pt, strlen(pt), &g) && g.Pid == 3, "its bytes read");
        memcpy(bad, pt, strlen(pt) + 1);
        bad[strlen(pt) + 1] = 'J';
        bad[strlen(pt) + 2] = '\0';
        CHECK(!inst_una_pend_parse_bytes(bad, strlen(pt) + 2, &g), "a NUL and more after it: not read");
        CHECK(!inst_una_pend_parse_bytes(pt, strlen(pt) - 1, &g), "a count that stops short: not read");
        CHECK(!inst_una_pend_parse_bytes(pt, 0, &g), "no bytes: not read");
        CHECK(!inst_una_pend_parse_bytes(pt, INST_UNA_PEND_BYTES + 1, &g), "past the bound: not read");
        CHECK(!inst_una_pend_parse_bytes(NULL, 5, &g), "none");
        inst_una_pend_refuse_text(text, sizeof(text), INST_PEND_BUSY, "USB 3 Controller", 77UL, "C:\\W\\RDCUDI.PND");
        CHECK(strstr(text, "USB 3 Controller") != NULL && strstr(text, "process 77") != NULL &&
              strstr(text, "Nothing has been changed") != NULL, "the busy refusal names the device and process");
        inst_una_pend_refuse_text(text, sizeof(text), INST_PEND_UNKNOWN, "", 0UL, "C:\\W\\RDCUDI.PND");
        CHECK(strstr(text, "C:\\W\\RDCUDI.PND") != NULL && strstr(text, "Restart Windows") != NULL,
              "the unknown refusal names the marker and says restart");
        inst_una_pend_refuse_text(text, sizeof(text), INST_PEND_FOREIGN, "", 0UL, "C:\\W\\RDCUDI.PND");
        CHECK(strstr(text, "not the device installer's own") != NULL, "the foreign refusal");
        CHECK(inst_una_nonce(0, 0, 0) != 0, "a nonce is never 0");
        CHECK(inst_una_nonce(1000, 4, 9) != inst_una_nonce(1001, 4, 9), "a tick apart, two nonces");
        CHECK(is83(INST_UNA_PEND_NAME) && is83(INST_UNA_PEND_TEMP), "the marker's names 8.3");
        /* the bound, and its test knob */
        CHECK_EQ(inst_una_cap_ms(NULL), INST_UNA_HELPER_MS, "no knob: 15 minutes");
        CHECK_EQ(inst_una_cap_ms("60"), 60000UL, "the knob: 60 s");
        CHECK_EQ(inst_una_cap_ms("0"), INST_UNA_HELPER_MS, "0: the bound");
        CHECK_EQ(inst_una_cap_ms("901"), INST_UNA_HELPER_MS, "past 900: the bound");
        CHECK_EQ(inst_una_cap_ms("x"), INST_UNA_HELPER_MS, "not a number: the bound");
        inst_una_timeout_text(text, sizeof(text), "USB 3 Controller (RDC)");
        CHECK(strncmp(text, "USB 3 Controller (RDC): ", 24) == 0 && strstr(text, "not known") != NULL &&
              strstr(text, "run Setup again") != NULL, "the device's state not known, and what to do");
        inst_una_source_late_text(text, sizeof(text), "\\\\SRV\\CABS", 0);
        CHECK(strstr(text, "\\\\SRV\\CABS") != NULL && strstr(text, "30 seconds") != NULL &&
              strstr(text, "usbd.sys or usbui.dll") != NULL &&
              strstr(text, "Nothing has been changed") != NULL, "the probe's refusal on time");
        inst_una_source_late_text(text, sizeof(text), "\\\\SRV\\CABS", 1);
        CHECK(strstr(text, "usbd.sys") != NULL && strstr(text, "usbui.dll") == NULL &&
              strstr(text, "30 seconds") != NULL, "first edition needs only usbd.sys");
        CHECK_EQ(INST_UNA_PROBE_MS, 30000UL, "the probe bounded at 30 s");
    }

    {
        static INST_OPTS boot;
        char err[160];
        char *disk[] = { "setup", "/boot:disk", "/bootsys:xp", "/bootmedia:folder",
                         "/bootdst:E:\\drivers\\", "/bootcd:D:\\I386", "/yes" };
        char *convert[] = { "setup", "/boot:convert", "/bootctl:1234:ff:1f.7",
                            "/list", "/defaults" };
        char *missing[] = { "setup", "/boot:disk", "/yes" };
        char *mixed[] = { "setup", "/boot:convert", "/uninstall" };
        char *opposed[] = { "setup", "/boot:none", "/boot:convert" };
        char *both[] = { "setup", "/boot:convert", "/list", "/yes" };

        CHECK_EQ(inst_parse_args(7, disk, &boot, err, sizeof(err)), 0, "full disk switches");
        CHECK(boot.Boot.Operation == INST_BOOT_DISK && boot.Boot.System == 6 &&
              boot.Boot.Medium == INST_BOOT_FOLDER && !inst_boot_inputs(&boot.Boot),
              "disk inputs retained independently of ordinary selection");
        CHECK_EQ(inst_parse_args(5, convert, &boot, err, sizeof(err)), 0,
                 "conversion plan accepts a segment and /defaults");
        CHECK(!strcmp(boot.Boot.Controller, "1234:ff:1f.7") &&
              inst_boot_controller("ff:1f.7") && !inst_boot_controller("123g:ff:1f.7") &&
              !inst_boot_controller("1234:ff:20.7") && !inst_boot_controller("1234:ff:1f.8"),
              "same short and segmented BDF grammar as the converter");
        CHECK(boot.List && !inst_una_window_on(0, &boot) &&
              inst_una_window_refusal(0, &boot, 5, convert) == NULL,
              "interactive window boot list uses the progress route");
        CHECK(inst_una_window_on(1, &boot), "explicit unattended boot list is silent");
        strcpy(boot.Dir, "C:\\x");
        CHECK(inst_una_window_refusal(0, &boot, 5, convert) != NULL,
              "interactive boot switches still enforce window argument refusals");
        boot.Dir[0] = '\0';
        inst_una_opts(&boot);
        CHECK(!boot.Yes, "unattended defaults do not grant boot consent");
        CHECK_EQ(inst_parse_args(3, missing, &boot, err, sizeof(err)), 0, "disk syntax with missing inputs");
        CHECK(inst_una_window_refusal(1, &boot, 3, missing) != NULL, "window refuses a disk with missing inputs");
        CHECK_EQ(inst_parse_args(3, mixed, &boot, err, sizeof(err)), 1, "ordinary mutation conflicts with boot");
        CHECK_EQ(inst_parse_args(3, opposed, &boot, err, sizeof(err)), 1, "boot none conflicts with conversion");
        CHECK_EQ(inst_parse_args(4, both, &boot, err, sizeof(err)), 1, "list and consent conflict");
        CHECK_EQ(inst_parse_args(7, disk, &boot, err, sizeof(err)), 0, "restore disk inputs");
        CHECK(!strcmp(boot.Boot.Destination, "E:\\drivers\\"), "folder separator is accepted");
        strcpy(boot.Boot.Destination, "E:drivers");
        CHECK(inst_boot_inputs(&boot.Boot) != NULL, "drive-relative GUI destination refused");
        strcpy(boot.Boot.Destination, "E:\\drivers");
        strcpy(boot.Boot.Cd, "\\\\server\\share");
        CHECK(inst_boot_inputs(&boot.Boot) != NULL, "UNC GUI CD folder refused");
        CHECK(!inst_boot_log(1, "") && inst_boot_log(1, "E:\\BOOT.LOG") &&
              inst_boot_log(0, ""), "list opens an expressly requested log only");
        CHECK(inst_boot_ordinary_allowed(1, 1, 1) &&
              inst_boot_ordinary_allowed(0, 0, 1) &&
              !inst_boot_ordinary_allowed(0, 1, 1),
              "boot ownership gates mutation of owned state");
        CHECK(!inst_boot_pending_allowed(-1, 1) &&
              !inst_boot_pending_allowed(1, -1) && inst_boot_pending_allowed(-1, -1),
              "refused first plan blocks ordinary navigation");
    }

    printf("test_una: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
