/* Installer boot-media self-test entry point.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include "../installer/rdcu_inst_btm.h"
#include "../installer/rdcu_release.h"
#include "rdcu_nodialog.h"

#pragma comment(lib, "advapi32.lib")

static unsigned checks, failures;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static void check_scope(void)
{
    static const struct {
        int Nt;
        unsigned long Major, Minor, Build;
        int Kind;
    } native[] = {
        {0, 4, 10, 2222, INST_OS_FULL}, {0, 4, 90, 3000, INST_OS_FULL},
        {1, 5, 0, 2195, INST_OS_FULL}, {1, 5, 1, 2600, INST_OS_FULL},
        {1, 5, 2, 3790, INST_OS_FULL}, {1, 6, 0, 6002, INST_OS_FULL},
        {1, 6, 1, 7601, INST_OS_FULL}, {1, 6, 2, 9200, INST_OS_CMONLY},
        {1, 6, 3, 9600, INST_OS_CMONLY}, {1, 10, 0, 19045, INST_OS_CMONLY}
    };
    char media[] = "/bootmedia:folder", dest[] = "/bootdst:C:\\boot";
    char prog[] = "installer", disk[] = "/boot:disk", system[32], err[256];
    char *args[] = {prog, disk, media, dest, system};
    static INST_OPTS options;
    char convert[] = "/boot:convert", none[] = "/boot:none", controller[] = "-bootctl:00:1d.0";
    char cd[] = "/bootcd:C:\\I386", list[] = "/list";
    char w9x[] = "/w9x", direct[] = "/convert", restore[] = "/restore";
    char directCtl[] = "/controller:00:1d.0", source[] = "/source:C:\\USB";
    char dashW9x[] = "-W9X", dashDirect[] = "-convert", dashRestore[] = "-restore";
    char dashCtl[] = "-controller:00:1d.0", dashSource[] = "-source:C:\\USB";
    char yes[] = "/yes", help[] = "/help", dashHelp[] = "-help", expected[256];
    char *switches[] = { disk, convert, none, controller, cd, media, dest, system,
                         w9x, direct, restore, directCtl, source, dashW9x,
                         dashDirect, dashRestore, dashCtl, dashSource };
    char *helpSwitches[] = { help, dashHelp };
    char *ordinary[] = { list, yes };
    char diagnostic[300], wrapped[300];
    INST_WRAP wrap;
    const char *fe;
    unsigned i;
#ifdef RDCU_SCOPE_98UP
    int scoped = 1;
#else
    int scoped = 0;
#endif

    check(inst_family_of_dir("98-me") == INST_FAM_9X, "98-me folder");
    check(inst_family_of_dir("NT-X86") == INST_FAM_NT86, "nt-x86 folder");
    check(inst_family_of_dir("nt-x64") == INST_FAM_NT64, "nt-x64 folder");
    check(inst_family_of_dir("winwdm") == (scoped ? -1 : INST_FAM_WW),
          "WinWDM folder follows the scope");
    check(inst_family_of_dir("typo") == -1, "unknown /dir is refused");
    check(inst_family_of_dir(NULL) == -1, "absent /dir is refused");

    fe = rdcu_release_refusal(0, 4, 10, 1998);
    check(fe && strstr(fe, "release 2"), "98 First Edition refusal");
    check(!!rdcu_release_refusal(0, 4, 0, 950) == scoped, "Windows 95 scope");
    check(!!rdcu_release_refusal(1, 3, 10, 528) == scoped, "NT 3.1 scope");
    check(!!rdcu_release_refusal(1, 3, 50, 807) == scoped, "NT 3.50 scope");
    check(!!rdcu_release_refusal(1, 3, 51, 1057) == scoped, "NT 3.51 scope");
    check(!!rdcu_release_refusal(1, 4, 0, 1381) == scoped, "NT 4.0 scope");
    for (i = 0; i < sizeof(native) / sizeof(native[0]); ++i) {
        check(!rdcu_release_refusal(native[i].Nt, native[i].Major,
                                   native[i].Minor, native[i].Build),
              "native Setup version is eligible");
        check(inst_os_kind(native[i].Nt, native[i].Major, native[i].Minor,
                           native[i].Build) == native[i].Kind,
              "native Setup version selects its existing route");
    }
    check(!inst_boot_system_allowed(0) &&
          !inst_boot_system_allowed(INST_BOOT_SYSTEMS + 1),
          "Setup disk system index bounds");
    for (i = 0; i < INST_BOOT_SYSTEMS; ++i) {
        int allowed = !scoped || (i >= 4 && i <= 8);
        sprintf(system, "/bootsys:%s", inst_boot_systems[i]);
        check(inst_boot_system_allowed(i + 1) == allowed, system);
        check((inst_parse_args(5, args, &options, err, sizeof(err)) == 0) == !scoped,
              system);
        if (!scoped) check(options.Boot.System == (int)i + 1, "Setup system index");
    }
    if (scoped) {
        for (i = 0; i < sizeof(switches) / sizeof(switches[0]); ++i) {
            args[1] = switches[i];
            sprintf(expected, "USB boot will be available in release 2. Unsupported switch:\n  %s",
                    switches[i]);
            check(inst_parse_args(2, args, &options, err, sizeof(err)) == 1 &&
                  strcmp(err, expected) == 0, switches[i]);
            sprintf(diagnostic, "rdcuinst: %s\n", err);
            inst_wrap_init(&wrap);
            inst_wrap_feed(&wrap, diagnostic, wrapped, sizeof(wrapped));
            check(strcmp(wrapped, diagnostic) == 0, "console preserves both refusal lines");
        }
        for (i = 0; i < sizeof(ordinary) / sizeof(ordinary[0]); ++i) {
            args[1] = ordinary[i];
            check(inst_parse_args(2, args, &options, err, sizeof(err)) == 0,
                  ordinary[i]);
        }
    }
    for (i = 0; i < sizeof(helpSwitches) / sizeof(helpSwitches[0]); ++i) {
        args[1] = helpSwitches[i];
        sprintf(expected, "unknown argument: %s", helpSwitches[i]);
        check(inst_parse_args(2, args, &options, err, sizeof(err)) == 1 &&
              strcmp(err, expected) == 0, helpSwitches[i]);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    check_scope();
    inst_btm_selftest(check);
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
