/* Installer boot-media self-test entry point.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../installer/rdcu_inst_btm.h"
#include "../installer/rdcu_inst_eng.h"
#include "../bootconv/rdcubio.h"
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
        {0, 4, 10, 1998, INST_OS_FULL}, {0, 4, 10, 2222, INST_OS_FULL}, {0, 4, 90, 3000, INST_OS_FULL},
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
    check(inst_family_of_dir("95") == (scoped ? -1 : INST_FAM_95),
          "95 folder follows the scope");
    check(inst_family_of_dir("NT3-4") == (scoped ? -1 : INST_FAM_NT34),
          "nt3-4 folder follows the scope");
    check(inst_family_of_dir("winwdm") == -1,
          "the earlier folder name winwdm is no family");
    check(inst_family_of_dir("typo") == -1, "unknown /dir is refused");
    check(inst_family_of_dir(NULL) == -1, "absent /dir is refused");

    fe = rdcu_release_refusal(0, 4, 10, 1998);
    check(fe == NULL, "98 First Edition is eligible");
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

#ifndef RDCU_SCOPE_98UP
static OSVERSIONINFOA osv;
static const char root[] = "fixture";
static const char w9xFront[] = "BOOT/W9X/SETUP.EXE";
static int launches;
static int instUnattended, instWindow, logTried;
static char stepsText[160];
static INST_OPTS opts;
static INST_ENV envNow;

#define INST_MY_ARCH INST_ARCH_X86

static int inst_eng_os_read(OSVERSIONINFOA *v) { *v = osv; return 1; }
static int package_root(void) { return 1; }
static void log_open(int nt) { (void)nt; logTried = 1; }
static void run_guard_give(void) {}
static int run_guard_take(void) { return 1; }
static void out_flush(void) {}
static void out(const char *format, ...) { (void)format; }
static void boot_line(const char *line) { (void)line; }
static int boot_consent(const char *line) { (void)line; return 1; }

static int carried(const char *source, const char *name)
{
    return source == root && (strcmp(name, w9xFront) == 0 ||
           strcmp(name, "SHA256.TXT") == 0 ||
           strcmp(name, "BOOT/CONVERT/SOURCES.TXT") == 0);
}

static unsigned fixture_targets(const char *source, int medium, int nt)
{
    (void)source; (void)medium; (void)nt;
    return 0;
}

static int path_join(char *path, const char *source, const char *name)
{
    if (source != root || strcmp(name, w9xFront) != 0) return 0;
    strcpy(path, name);
    return 1;
}

static int read_rel(const char *source, const char *name, DWORD limit,
                    RDCUB_VIEW *sums)
{
    (void)limit; (void)sums;
    return carried(source, name);
}

static HANDLE open_file(const char *path)
{
    return strcmp(path, w9xFront) == 0 ? (HANDLE)1 : INVALID_HANDLE_VALUE;
}

static int read_handle(HANDLE h, DWORD limit, RDCUB_VIEW *file)
{
    (void)limit; (void)file;
    return h == (HANDLE)1;
}

static BOOL fixture_close(HANDLE h) { return h == (HANDLE)1; }

static int sum_matches(RDCUB_VIEW sums, const char *name, RDCUB_VIEW file)
{
    (void)sums; (void)file;
    return strcmp(name, w9xFront) == 0;
}

static int fixture_machine(void *unused, unsigned role, RDCUB_VIEW file)
{
    (void)unused; (void)file;
    return role == RDCUB_FRONT ? RDCUB_X86 : 0;
}

static void hash_line(const INST_BOOT_FRONT *front, const char *path, RDCUB_VIEW file)
{
    (void)front; (void)path; (void)file;
}

static int launch(const char *path, char *command, const char *source,
                  int window, int capture, const INST_BOOT_FRONT *front)
{
    (void)window; (void)front;
    launches++;
    return source == root && strcmp(path, w9xFront) == 0 && capture &&
           strstr(command, " /w9x /convert /list ") ? RDCUB_OK : RDCUB_SYNTAX;
}

#define CloseHandle fixture_close
#define RdcubSourceMachine fixture_machine
#define inst_btm_offers fixture_offers
#define inst_btm_targets fixture_targets
#define inst_btm_convert fixture_convert
#include "installer_boot_routes.h"
#undef inst_btm_convert
#undef inst_btm_targets
#undef inst_btm_offers
#undef RdcubSourceMachine
#undef CloseHandle

static void check_98_conversion(void)
{
    char *args[] = { "setup", "/boot:convert", "/list" };
    char err[160];

    osv.dwPlatformId = VER_PLATFORM_WIN32_WINDOWS;
    osv.dwMajorVersion = envNow.Major = 4;
    osv.dwMinorVersion = envNow.Minor = 10;
    check(inst_parse_args(3, args, &opts, err, sizeof(err)) == 0 &&
          opts.Boot.Operation == INST_BOOT_CONVERT, "parse /boot:convert in full scope");

    osv.dwBuildNumber = 0x040007CEUL;
    check(!(inst_eng_boot_offers() & 1), "first-edition wizard hides Convert");
    check(inst_eng_boot_run() == RDCUB_REFUSED && launches == 0,
          "first-edition /boot:convert refuses before launching a child");

    osv.dwBuildNumber = 0x040008AEUL;
    check(inst_eng_boot_offers() & 1, "98 SE wizard offers Convert");
    check(inst_eng_boot_run() == RDCUB_OK && launches == 1,
          "98 SE /boot:convert launches the 9x front end once");
    check(envNow.Build == 2222, "boot route keeps the low word of the OS build");
}
#endif

int main(void)
{
    RdcuHostNoDialogs();
    check_scope();
    inst_btm_selftest(check);
#ifndef RDCU_SCOPE_98UP
    check_98_conversion();
#endif
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
