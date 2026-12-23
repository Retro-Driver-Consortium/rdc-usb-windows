/* Host fixtures for the installer entry points' 98-up scope gates.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "../bootconv/rdcubcp.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcu_inst_una.h"
#include "../installer/rdcu_inst_wwdm.h"
#include "../installer/di/rdcu_di_core.h"
#include "../installer/rdcu_release.h"
#include "rdcu_nodialog.h"

#define CONTINUE        (-1)
#define INST_MY_ARCH    INST_ARCH_X86
#define INST_MY_NAME    "RDCUINST.EXE"
#define INST_OTHER_NAME "RDCUIN64.EXE"

typedef BOOL (WINAPI *PFN_ISWOW64)(HANDLE, PBOOL);

static int checks, failures;

static OSVERSIONINFOA version;
static OSVERSIONINFOW ntVersion;
static int hasNtModule, hasRtlVersion, rtlQueries;
static LONG rtlStatus;

static BOOL WINAPI fake_version(OSVERSIONINFOA *v)
{
    *v = version;
    return TRUE;
}

static HMODULE WINAPI fake_module(LPCSTR name)
{
    if (_stricmp(name, "ntdll.dll") == 0) {
        return hasNtModule ? (HMODULE)1 : NULL;
    }
    return _stricmp(name, "kernel32.dll") == 0 ? (HMODULE)2 : NULL;
}

static LONG WINAPI fake_rtl_version(OSVERSIONINFOW *v)
{
    rtlQueries++;
    if (v->dwOSVersionInfoSize != sizeof(*v)) {
        return -1;
    }
    if (rtlStatus != 0) {
        return rtlStatus;
    }
    *v = ntVersion;
    return 0;
}

static OSVERSIONINFOA osv;
static int gArgc, writes;
static char **gArgv;
static char output[16384];
#ifdef RDCU_SCOPE_GATE
static int hasNtClose;
static const char *compatibilityRefusal =
    "Turn off compatibility mode for Setup and run it again.";
static int compatibilityMessages;
static int outMirror, messages, pauses, consoleInput, consoleOutput, consoleError;

static int std_is_console(DWORD handle)
{
    if (handle == STD_INPUT_HANDLE) {
        return consoleInput;
    }
    return handle == STD_OUTPUT_HANDLE ? consoleOutput : consoleError;
}

static void wait_for_enter(void)
{
    pauses++;
}

static void say(const char *message)
{
    if (strcmp(message, "This system is supported from release 2") == 0) {
        messages++;
    } else if (strcmp(message, compatibilityRefusal) == 0) {
        compatibilityMessages++;
    }
}

#define una_say say
#define puts say

static void out_flush(void)
{
}

#endif

static INST_OPTS opts;
static INST_ENV envNow;
static int osKind, instWindow;
#ifndef RDCU_SCOPE_98UP
static int w95Calls, wwdmCalls, wwdmKind;
static int w95_begin(void) { w95Calls++; return CONTINUE; }
static int wwdm_gate(int kind) { wwdmCalls++; wwdmKind = kind; return CONTINUE; }
#endif

static void out(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    _vsnprintf(output, sizeof(output) - 1, fmt, args);
    va_end(args);
}

static int fail(const char *message)
{
#ifdef RDCU_SCOPE_GATE
    say(message);
#else
    (void)message;
#endif
    return INST_EXIT_REFUSED;
}

#ifdef RDCU_SCOPE_GATE
static int reads;
static const char root[] = "fixture";

static int locate(void)
{
    reads++;
    return 1;
}

static int offers(const char *dir, unsigned family, int nt)
{
    (void)dir;
    (void)family;
    (void)nt;
    reads++;
    return 1;
}

static int hasConsoleList, hasToolHelp;
static DWORD consoleProcesses;
static const char *parentName;
enum snapshot_mode { SNAP_OK, SNAP_FAILED, SNAP_EMPTY, SNAP_NO_SELF, SNAP_NO_PARENT };
static enum snapshot_mode snapshotMode;
static int snapshots, closes, wrongClose;
static const HANDLE snapshotHandle = (HANDLE)3;

static BOOL WINAPI fake_close(HANDLE handle)
{
    closes++;
    if (handle != snapshotHandle) {
        wrongClose++;
        return FALSE;
    }
    return TRUE;
}

static DWORD WINAPI list_console(LPDWORD pid, DWORD cap)
{
    if (cap == 1 && consoleProcesses == 1) {
        *pid = GetCurrentProcessId();
    }
    return consoleProcesses;
}

static HANDLE WINAPI snapshot_processes(DWORD flags, DWORD pid)
{
    snapshots++;
    if (flags != TH32CS_SNAPPROCESS || pid != 0 || snapshotMode == SNAP_FAILED) {
        return INVALID_HANDLE_VALUE;
    }
    return snapshotHandle;
}

static BOOL WINAPI first_process(HANDLE snapshot, LPPROCESSENTRY32 entry)
{
    if (snapshot != snapshotHandle || entry->dwSize != sizeof(*entry) ||
        snapshotMode == SNAP_EMPTY) {
        return FALSE;
    }
    entry->th32ParentProcessID = 1;
    entry->th32ProcessID = snapshotMode == SNAP_NO_PARENT ? GetCurrentProcessId() : 1;
    strcpy(entry->szExeFile, parentName);
    return TRUE;
}

static BOOL WINAPI next_process(HANDLE snapshot, LPPROCESSENTRY32 entry)
{
    if (snapshot != snapshotHandle || entry->th32ProcessID != 1 ||
        snapshotMode == SNAP_NO_SELF) {
        return FALSE;
    }
    entry->th32ProcessID = GetCurrentProcessId();
    entry->th32ParentProcessID = 1;
    return TRUE;
}

#endif

static FARPROC fake_proc_address(HMODULE module, LPCSTR name)
{
    if (module == (HMODULE)1) {
#ifdef RDCU_SCOPE_GATE
        if (hasNtClose && strcmp(name, "NtClose") == 0) {
            return (FARPROC)fake_close;
        }
#endif
        return hasRtlVersion && strcmp(name, "RtlGetVersion") == 0
            ? (FARPROC)fake_rtl_version : NULL;
    }
#ifdef RDCU_SCOPE_GATE
    if (hasConsoleList && strcmp(name, "GetConsoleProcessList") == 0) {
        return (FARPROC)list_console;
    }
    if (hasToolHelp) {
        if (strcmp(name, "CreateToolhelp32Snapshot") == 0) {
            return (FARPROC)snapshot_processes;
        }
        if (strcmp(name, "Process32First") == 0) {
            return (FARPROC)first_process;
        }
        if (strcmp(name, "Process32Next") == 0) {
            return (FARPROC)next_process;
        }
    }
#endif
    return NULL;
}

#undef GetVersionExA
#define GetVersionExA fake_version
#undef GetModuleHandleA
#define GetModuleHandleA fake_module
#define GetProcAddress fake_proc_address
#include "../installer/rdcu_inst_os.h"

#ifdef RDCU_SCOPE_GATE
/* The runner treats real stderr output as an error. */
static int fixture_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream;
    (void)format;
    return 0;
}

#define CloseHandle fake_close
#define fprintf fixture_fprintf
#endif
#define refusal_out out
#include "installer_scope_routes.h"
#undef refusal_out
#ifdef RDCU_SCOPE_GATE
#undef fprintf
#endif

static void check(int ok, const char *label)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", label);
    }
}

static void choose(DWORD platform, DWORD major, DWORD minor, DWORD build)
{
    version.dwOSVersionInfoSize = sizeof(version);
    version.dwPlatformId = platform;
    version.dwMajorVersion = major;
    version.dwMinorVersion = minor;
    version.dwBuildNumber = build;
    osv = version;
}

static void check_version_reads(void)
{
    OSVERSIONINFOA actual;

    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 0, 950);
    ntVersion.dwPlatformId = VER_PLATFORM_WIN32_NT;
    ntVersion.dwMajorVersion = 5;
    ntVersion.dwMinorVersion = 1;
    ntVersion.dwBuildNumber = 2600;
    hasNtModule = hasRtlVersion = 1;
    rtlQueries = 0;
    check(rdcu_inst_os_read(&actual) == 1 &&
          actual.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS &&
          actual.dwMajorVersion == 4 && actual.dwMinorVersion == 0 &&
          actual.dwBuildNumber == 950 && rtlQueries == 0,
          "9x version reports bypass the native NT version read");

    choose(VER_PLATFORM_WIN32_NT, 6, 2, 9200);
    ntVersion.dwMajorVersion = 10;
    ntVersion.dwMinorVersion = 0;
    ntVersion.dwBuildNumber = 19045;
    rtlQueries = 0;
    check(rdcu_inst_os_read(&actual) == 1 &&
          actual.dwPlatformId == VER_PLATFORM_WIN32_NT &&
          actual.dwMajorVersion == 10 && actual.dwMinorVersion == 0 &&
          actual.dwBuildNumber == 19045 && rtlQueries == 1,
          "native NT 10.0 replaces the capped NT 6.2 report");

    choose(VER_PLATFORM_WIN32_NT, 5, 1, 2600);
    rtlStatus = -1;
    rtlQueries = 0;
    check(rdcu_inst_os_read(&actual) == 1 &&
          actual.dwPlatformId == VER_PLATFORM_WIN32_NT &&
          actual.dwMajorVersion == 5 && actual.dwMinorVersion == 1 &&
          actual.dwBuildNumber == 2600 && rtlQueries == 1,
          "failed native version query keeps the NT 5.1 report");
    rtlStatus = 0;
    hasNtModule = hasRtlVersion = 0;
}

#ifdef RDCU_SCOPE_GATE
static int refusals(void)
{
    return messages + compatibilityMessages;
}

static void check_refusal_pause(void)
{
    static const struct {
        char *Arg, *Value;
        int ConsoleInput, ConsoleOutput, ConsoleError, HasList;
        DWORD Processes;
        const char *Parent;
        int Pause;
        const char *Label;
    } cases[] = {
        {NULL, NULL, 1, 1, 1, 1, 1, NULL, 1, "private interactive console waits"},
        {NULL, NULL, 1, 1, 1, 1, 2, NULL, 0, "existing console or batch does not wait"},
        {NULL, NULL, 1, 1, 1, 1, 4, NULL, 0, "process list larger than the buffer does not wait"},
        {NULL, NULL, 1, 1, 1, 1, 0, "explorer.exe", 0, "failed console list does not wait"},
        {NULL, NULL, 0, 1, 1, 1, 1, NULL, 0, "redirected input does not wait"},
        {"/UnAttended", NULL, 1, 1, 1, 1, 1, NULL, 0, "unattended does not wait"},
        {"/quiet", NULL, 1, 1, 1, 1, 1, NULL, 0, "quiet does not wait"},
        {"-nopause", NULL, 1, 1, 1, 1, 1, NULL, 0, "nopause does not wait"},
        {"/yes", NULL, 1, 1, 1, 1, 1, NULL, 0, "yes does not wait"},
        {NULL, NULL, 1, 1, 1, 0, 0, "C:\\WINDOWS\\EXPLORER.EXE", 1, "legacy Explorer launch waits"},
        {NULL, NULL, 1, 1, 1, 0, 0, "COMMAND.COM", 0, "legacy command prompt or batch does not wait"},
        {NULL, NULL, 1, 1, 1, 0, 0, NULL, 0, "unavailable probes do not wait"},
        {"/quiet", NULL, 1, 1, 1, 0, 0, "explorer.exe", 0, "quiet suppresses the legacy wait"},
        {NULL, NULL, 1, 0, 1, 1, 1, NULL, 0, "redirected output does not wait"},
        {NULL, NULL, 1, 1, 0, 1, 1, NULL, 0, "redirected error does not wait"},
        {"/list", NULL, 1, 1, 1, 1, 1, NULL, 0, "list does not wait"},
        {"/Devices", NULL, 1, 1, 1, 1, 1, NULL, 0, "devices does not wait"},
        {"-set", "/SHOW", 1, 1, 1, 1, 1, NULL, 0, "set show does not wait"},
        {"/selftest", NULL, 1, 1, 1, 1, 1, NULL, 0, "selftest does not wait"},
        {"/log", "/quiet", 1, 1, 1, 1, 1, NULL, 1, "a pause switch used as a log path still waits"},
        {"/log", "/list", 1, 1, 1, 1, 1, NULL, 1, "a read-only switch used as a log path still waits"},
        {"/set", "Setting=1", 1, 1, 1, 1, 1, NULL, 1, "set with an assignment still waits"}
    };
    char *logThenQuiet[] = { "fixture", "/log", "x", "/quiet", NULL };
    char *setListValue[] = { "fixture", "/set", "Name", "/list", NULL };
    unsigned i;

    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 0, 950);
#ifdef RDCU_SCOPE_NOBOOT
    /* Nothing refuses Windows 95 here; the refusal that is left is the
     * compatibility mode's, a 95 report given on NT. */
    hasNtModule = hasNtClose = 1;
#endif
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char *argv[] = { "fixture", cases[i].Arg, cases[i].Value, NULL };
        int argc = cases[i].Value ? 3 : cases[i].Arg ? 2 : 1;
        int before = refusals();

        consoleInput = cases[i].ConsoleInput;
        consoleOutput = cases[i].ConsoleOutput;
        consoleError = cases[i].ConsoleError;
        hasConsoleList = cases[i].HasList;
        consoleProcesses = cases[i].Processes;
        parentName = cases[i].Parent;
        hasToolHelp = parentName != NULL;
        pauses = 0;
        check(console_begin(argc, argv) == INST_EXIT_REFUSED &&
              refusals() == before + 1 && pauses == cases[i].Pause, cases[i].Label);
    }

    consoleInput = consoleOutput = consoleError = 1;
    hasConsoleList = 1;
    consoleProcesses = 1;
    pauses = 0;
    check(console_begin(4, logThenQuiet) == INST_EXIT_REFUSED && pauses == 0,
          "quiet after the log value does not wait");
    pauses = 0;
    check(console_begin(4, setListValue) == INST_EXIT_REFUSED && pauses == 1,
          "list used as a setting value still waits");
}

static void check_snapshot(void)
{
    static const struct {
        enum snapshot_mode Mode;
        const char *Parent;
        int HasToolHelp, Attempts, Closed, Explorer;
        const char *Label;
    } cases[] = {
        {SNAP_OK, "explorer.exe", 0, 0, 0, 0, "unavailable Tool Help opens nothing"},
        {SNAP_FAILED, "explorer.exe", 1, 1, 0, 0, "failed snapshot has no handle to close"},
        {SNAP_EMPTY, "explorer.exe", 1, 1, 1, 0, "empty snapshot closes"},
        {SNAP_NO_SELF, "explorer.exe", 1, 1, 1, 0, "snapshot without this process closes"},
        {SNAP_NO_PARENT, "explorer.exe", 1, 1, 1, 0, "snapshot without the parent closes"},
        {SNAP_OK, "COMMAND.COM", 1, 1, 1, 0, "non-Explorer snapshot closes"},
        {SNAP_OK, "explorer.exe", 1, 1, 1, 1, "Explorer snapshot closes"}
    };
    unsigned i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        snapshotMode = cases[i].Mode;
        parentName = cases[i].Parent;
        hasToolHelp = cases[i].HasToolHelp;
        snapshots = closes = wrongClose = 0;
        check(launched_by_explorer(fake_module("kernel32.dll")) == cases[i].Explorer &&
              snapshots == cases[i].Attempts && closes == cases[i].Closed && !wrongClose,
              cases[i].Label);
    }
}

#endif

static void check_version_gates(void)
{
    static const struct {
        DWORD Platform, Major, Minor, Build;
        const char *Label;
    } accepted[] = {
        {VER_PLATFORM_WIN32_WINDOWS, 4, 10, 2222, "genuine 98 SE passes all five gates"},
        {VER_PLATFORM_WIN32_WINDOWS, 4, 10, 0x040007CEUL, "genuine 98 First Edition passes all five gates"},
        {VER_PLATFORM_WIN32_WINDOWS, 4, 90, 3000, "genuine Me passes all five gates"},
        {VER_PLATFORM_WIN32_NT, 5, 0, 2195, "genuine 2000 passes all five gates"},
        {VER_PLATFORM_WIN32_NT, 5, 1, 2600, "genuine XP passes all five gates"}
    };
    unsigned i;
#ifdef RDCU_SCOPE_GATE
#ifdef RDCU_SCOPE_98UP
    static const DWORD genuine[][2] = {{0, 950}};
    static const char *release2 = "This system is supported from release 2\n";
#endif
    OSVERSIONINFOA actual;
    int before, engineWrites;

    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 0, 950);
    ntVersion.dwPlatformId = VER_PLATFORM_WIN32_NT;
    ntVersion.dwMajorVersion = 5;
    ntVersion.dwMinorVersion = 1;
    ntVersion.dwBuildNumber = 2600;
    hasNtModule = hasNtClose = hasRtlVersion = 1;
    before = compatibilityMessages;
    engineWrites = writes;
    rtlQueries = 0;
    check(setup_begin() == INST_EXIT_REFUSED && compatibilityMessages == before + 1,
          "Setup refuses XP in 95 compatibility mode");
    before = compatibilityMessages;
    check(console_begin(0, NULL) == INST_EXIT_REFUSED && compatibilityMessages == before + 1,
          "console refuses XP in 95 compatibility mode");
    before = compatibilityMessages;
    check(wizard_begin() == INST_EXIT_REFUSED && compatibilityMessages == before + 1,
          "wizard refuses XP in 95 compatibility mode");
    before = compatibilityMessages;
    check(script_begin() == INST_EXIT_REFUSED && compatibilityMessages == before + 1,
          "script refuses XP in 95 compatibility mode");
    check(engine_begin() == INST_EXIT_REFUSED && writes == engineWrites &&
          strncmp(output, compatibilityRefusal, strlen(compatibilityRefusal)) == 0,
          "engine refuses XP in 95 compatibility mode before opening the log");
    check(rtlQueries == 0, "a 9x report is gated without asking RtlGetVersion");

    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 10, 2222);
    hasRtlVersion = 0;
    before = compatibilityMessages;
    check(console_begin(0, NULL) == INST_EXIT_REFUSED && compatibilityMessages == before + 1,
          "NT with a 98 SE report and no RtlGetVersion still refuses");

    hasNtClose = 0;
#ifdef RDCU_SCOPE_98UP
    for (i = 0; i < sizeof(genuine) / sizeof(genuine[0]); i++) {
        hasNtModule = i != 0;
        choose(VER_PLATFORM_WIN32_WINDOWS, 4, genuine[i][0], genuine[i][1]);
        before = messages;
        engineWrites = writes;
        check(setup_begin() == INST_EXIT_REFUSED && console_begin(0, NULL) == INST_EXIT_REFUSED &&
              wizard_begin() == INST_EXIT_REFUSED && script_begin() == INST_EXIT_REFUSED &&
              engine_begin() == INST_EXIT_REFUSED && messages == before + 4 &&
              writes == engineWrites && strcmp(output, release2) == 0,
              "genuine 95 receives the release 2 refusal");
    }
#endif

#endif

    for (i = 0; i < sizeof(accepted) / sizeof(accepted[0]); i++) {
        hasNtModule = 1;
        hasRtlVersion = accepted[i].Platform == VER_PLATFORM_WIN32_NT;
#ifdef RDCU_SCOPE_GATE
        hasNtClose = hasRtlVersion;
#endif
        choose(accepted[i].Platform, accepted[i].Major, accepted[i].Minor, accepted[i].Build);
        ntVersion.dwPlatformId = accepted[i].Platform;
        ntVersion.dwMajorVersion = accepted[i].Major;
        ntVersion.dwMinorVersion = accepted[i].Minor;
        ntVersion.dwBuildNumber = accepted[i].Build;
        check(setup_begin() == CONTINUE && console_begin(0, NULL) == CONTINUE &&
              wizard_begin() == CONTINUE && script_begin() == CONTINUE &&
              engine_begin() == CONTINUE, accepted[i].Label);
        check(envNow.Build == (accepted[i].Build & 0xFFFFUL),
              "installer environment keeps the build from the OS read");
    }

#ifdef RDCU_SCOPE_GATE
    choose(VER_PLATFORM_WIN32_NT, 6, 2, 9200);
    hasRtlVersion = 0;
    check(!inst_eng_os_read(&actual) && actual.dwOSVersionInfoSize == sizeof(actual),
          "NT 6.2 without RtlGetVersion is inexact and keeps the version size");
#endif
}

#ifdef RDCU_NOBOOT
static void check_switch(char *arg, const char *message)
{
    char *argv[] = { "fixture", arg };
    char err[256];

    check(inst_eng_parse(2, argv, err, sizeof(err)) != 0 &&
          strstr(err, message) != NULL, arg);
}
#endif

#ifdef RDCU_SCOPE_NOBOOT
/* 0.1.4.0: Windows 95 and NT 3.1 to 4.0 are systems of the scope. Every
 * entry point lets them through; the engine takes the hosted route, whose
 * own check (design record 0054) stops where rdc-winwdm is missing. USB boot
 * stays out, as in release 1. */
static void check_older(DWORD platform, DWORD major, DWORD minor, DWORD build,
                        int kind, const char *label)
{
    int w95Before = w95Calls, wwdmBefore = wwdmCalls, said = refusals();

    choose(platform, major, minor, build);
    hasNtModule = platform == VER_PLATFORM_WIN32_NT;
    hasNtClose = 0;
    hasRtlVersion = 0;
    check(setup_begin() == CONTINUE && console_begin(0, NULL) == CONTINUE &&
          wizard_begin() == CONTINUE && script_begin() == CONTINUE, label);
    check(engine_begin() == CONTINUE && refusals() == said &&
          (kind == WWDM_SYS_95 ? (w95Calls == w95Before + 1 &&
                                  wwdmCalls == wwdmBefore)
                               : (wwdmCalls == wwdmBefore + 1 &&
                                  wwdmKind == kind &&
                                  w95Calls == w95Before)),
          "the engine takes the hosted route on that system");
}

static void check_noboot(void)
{
    char *audio[] = { "setup", "/audio" };
    char err[160];

    check_older(VER_PLATFORM_WIN32_WINDOWS, 4, 0, 950, WWDM_SYS_95,
                "no entry point refuses Windows 95 (first release)");
    check_older(VER_PLATFORM_WIN32_WINDOWS, 4, 0, 1111, WWDM_SYS_95,
                "no entry point refuses Windows 95 OSR2");
    check_older(VER_PLATFORM_WIN32_NT, 3, 10, 511, WWDM_SYS_NT3,
                "no entry point refuses NT 3.1");
    check_older(VER_PLATFORM_WIN32_NT, 3, 50, 807, WWDM_SYS_NT3,
                "no entry point refuses NT 3.5");
    check_older(VER_PLATFORM_WIN32_NT, 3, 51, 1057, WWDM_SYS_NT3,
                "no entry point refuses NT 3.51");
    check_older(VER_PLATFORM_WIN32_NT, 4, 0, 1381, WWDM_SYS_NT4,
                "no entry point refuses NT 4.0");
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 10, 2222);
    check(setup_begin() == CONTINUE && engine_begin() == CONTINUE,
          "98 SE continues");
    check_switch("/boot:convert", "USB boot will be available in release 2.");
    check_switch("/boot:disk", "USB boot will be available in release 2.");
    check_switch("/boot:none", "USB boot will be available in release 2.");
    check(inst_eng_parse(2, audio, err, sizeof(err)) == 0,
          "/audio is taken on the older systems");
    memset(&opts, 0, sizeof(opts));
    inst_eng_usage();
    check(strstr(output, "USB boot will be available in release 2.") &&
          !strstr(output, "/boot:") && strstr(output, "/audio"),
          "the usage hides USB boot and keeps /audio");
}
#endif

static void check_policy(void)
{
    static const unsigned long systems[][5] = {
        {0, 4, 0, 950, 1}, {0, 4, 0, 1111, 1},
        {0, 4, 10, 0x040007CEUL, 0}, {0, 4, 10, 1997, 1},
        {0, 4, 10, 0x040008AEUL, 0}, {0, 4, 90, 3000, 0},
        {1, 3, 10, 511, 1}, {1, 3, 50, 807, 1},
        {1, 3, 51, 1057, 1}, {1, 4, 0, 1381, 1},
        {1, 5, 0, 2195, 0}, {1, 5, 1, 2600, 0},
        {1, 5, 2, 3790, 0}, {1, 6, 0, 6002, 0},
        {1, 10, 0, 19045, 0}
    };
    unsigned i;
    for (i = 0; i < sizeof(systems) / sizeof(systems[0]); i++) {
        const unsigned long *v = systems[i];
        const char *reason = rdcu_release_refusal((int)v[0], v[1], v[2], v[3]);
#ifdef RDCU_SCOPE_98UP
        check(v[4] ? reason && strcmp(reason, "This system is supported from release 2") == 0
                   : reason == NULL, "98-up version policy");
#else
        check(reason == NULL, "full version policy");
#endif
    }
}

static void check_xhci_start_settings(void)
{
    static const char *const names[] = {
        "RdcUsbXhciPacketAlign", "RdcUsbXhciDoorbellReadback"
    };
    INST_ENV env;
    INST_OPTS parsed;
    char arg[INST_NAME_CHARS];
    char err[160];
    char *argv[] = { "rdcuinst", "/set", NULL };
    unsigned int i;
    int index, value;

    memset(&env, 0, sizeof(env));
    env.Nt = 1;
    env.Major = 5;
    env.AnyXhci = 1;
    argv[2] = arg;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        index = inst_value_find(names[i]);
        /* 0 off, 1 the listed uPD controllers, 2 every controller. */
        for (value = 0; value <= 2; value++) {
            check(inst_value_allowed(index, &env, (INST_U32)value), names[i]);
            sprintf(arg, "%s=%d", names[i], value);
            check(inst_parse_args(3, argv, &parsed, err, sizeof(err)) == 0 &&
                  parsed.SetCount == 1 && parsed.SetIndex[0] == index &&
                  parsed.SetValue[0] == (INST_U32)value, arg);
        }
        check(!inst_value_allowed(index, &env, 3UL), names[i]);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    check_policy();
    check_xhci_start_settings();
    check_version_reads();
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 10, 0x040007CEUL);
    check(strcmp(package_file_rel("rdcuxhci.inf"), "fe\\rdcuxhci.inf") == 0,
          "98 first edition selects its xHCI INF even with high build bits");
    check(strcmp(package_file_rel("rdcuehci.inf"), "rdcuehci.inf") == 0,
          "98 first edition keeps the ordinary EHCI INF path");
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 10, 1999);
    check(strcmp(package_file_rel("rdcuxhci.inf"), "rdcuxhci.inf") == 0,
          "a later 4.10 build uses the original xHCI INF");
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 10, 2222);
    check(strcmp(package_file_rel("rdcuxhci.inf"), "rdcuxhci.inf") == 0,
          "98 SE uses the original xHCI INF");
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 90, 3000);
    check(strcmp(package_file_rel("rdcuxhci.inf"), "rdcuxhci.inf") == 0,
          "ME uses the original xHCI INF");
    check(di_system_supported("4.10.1998"), "helper accepts 98 first edition");
#ifdef RDCU_SCOPE_98UP
    check(!di_system_supported("4.00.950") && !di_system_95("4.00.950"),
          "helper refuses the Windows 95 first release");
    check(!di_system_supported(" 4.00.1111 ") && !di_system_95("4.00.1111"),
          "helper refuses Windows 95 OSR2");
    check(di_system_supported("4.10.2222") && di_system_supported("4.90.3000"),
          "helper accepts 98 SE and ME");
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 0, 950);
    check(setup_begin() == INST_EXIT_REFUSED, "Setup refuses Windows 95");
    check(console_begin(0, NULL) == INST_EXIT_REFUSED &&
          wizard_begin() == INST_EXIT_REFUSED && messages == 3,
          "all entry points say the release 2 refusal and stop");
    check(engine_begin() == INST_EXIT_REFUSED && writes == 0,
          "engine refuses the 95 route before the log opens");
    check(engine_boot() == INST_EXIT_REFUSED, "boot run refuses Windows 95");
    choose(VER_PLATFORM_WIN32_NT, 3, 51, 1057);
    check(engine_begin() == INST_EXIT_REFUSED, "engine refuses the hosted NT route");
    choose(VER_PLATFORM_WIN32_NT, 4, 0, 1381);
    check(setup_begin() == INST_EXIT_REFUSED, "Setup refuses NT 4.0");
    check(engine_boot() == INST_EXIT_REFUSED, "boot run refuses NT 4.0");
    check(!boot_nt4_inventory(&version, locate, offers) && !reads,
          "NT 4.0 boot offers stop before reading the package");
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 0, 950);
    {
        char *audio[] = { "setup", "/drv:rdcuaud" };
        char err[160];

        check(inst_eng_parse(2, audio, err, sizeof(err)) == 0 &&
              engine_begin() == INST_EXIT_REFUSED && writes == 0,
              "Windows 95 refuses the native Audio install before writing");
        memset(&opts, 0, sizeof(opts));
    }
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 10, 2222);
    check(setup_begin() == CONTINUE && engine_begin() == CONTINUE, "98 SE continues");
    opts.Boot.Operation = INST_BOOT_CONVERT;
    check(engine_boot() == INST_EXIT_REFUSED, "98 SE conversion cannot dispatch");
    choose(VER_PLATFORM_WIN32_WINDOWS, 4, 90, 3000);
    check(engine_boot() == INST_EXIT_REFUSED, "ME conversion cannot dispatch");
    memset(&opts.Boot, 0, sizeof(opts.Boot));
    choose(VER_PLATFORM_WIN32_NT, 5, 0, 2195);
    check(engine_begin() == CONTINUE, "2000 continues");
    choose(VER_PLATFORM_WIN32_NT, 5, 2, 3790);
    check(setup_begin() == CONTINUE && engine_begin() == CONTINUE, "Server 2003 continues");
    check(engine_boot() == INST_EXIT_REFUSED, "Server 2003 boot run refuses 98-up");
    opts.Audio = 1;
    check(engine_begin() == INST_EXIT_REFUSED, "engine refuses /audio");
    opts.Audio = 0;
    opts.NoAudio = 1;
    check(engine_begin() == INST_EXIT_REFUSED, "engine refuses /noaudio");
    check_switch("/audio", "unavailable in release 1");
    check_switch("/noaudio", "unavailable in release 1");
    check_switch("/boot:convert", "USB boot will be available in release 2.");
    check_switch("/boot:disk", "USB boot will be available in release 2.");
    check_switch("/boot:none", "USB boot will be available in release 2.");
    inst_eng_usage();
    check(strstr(output, "USB boot will be available in release 2.") &&
          !strstr(output, "/boot:") && !strstr(output, "/audio") &&
          !strstr(output, "/noaudio"), "scoped console help hides excluded switches");
#endif
#ifdef RDCU_SCOPE_NOBOOT
    check_noboot();
#endif
#ifdef RDCU_SCOPE_GATE
    check_refusal_pause();
    check_snapshot();
#endif
    check_version_gates();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
