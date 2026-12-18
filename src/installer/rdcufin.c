/* rdcufin.c - the upgrade's finishing step (design record 0002, sections
 * 6.6 and 6.7; Q35, roadmap question 256; Q44, roadmap question 880),
 * and the Windows 2000 and XP uninstall's resume (section 9.13):
 * RDCUFIN.EXE, and RDCUFN64.EXE on 64-bit Windows, started before
 * anyone logs on, at every start, by the trigger stage 1 registers: on NT
 * the automatic service rdcufin, as the local system; on 98 SE and ME the
 * RunServices value "RDC USB Upgrade", which Windows runs before the logon at
 * every start and does not delete. Each run takes the journal up once
 * (inst_jrn_take_up): the finish, the removals, the rollback or the
 * closing, as the journal's state says; with no journal open it removes
 * its own trigger and ends.
 *
 * A Windows program with no window, so that on 98 SE and ME no console is
 * shown before the logon. Its command line is JRNW_SWITCH; anything else
 * does nothing. The engine's steps, its run guard and the install folder
 * come from the engine (rdcu_inst_jrnw.h, inst_upg_*), written at the
 * wiring: until then this program is not built (section 6.12). */

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_jrn.h"
#include "rdcu_inst_jrnw.h"
#include "rdcu_inst_unjw.h"

typedef DWORD (WINAPI *FIN_REGSVCPROC)(DWORD, DWORD);

static SERVICE_STATUS_HANDLE finStatusHandle;
static SERVICE_STATUS finStatus;
static int finExit = 5;
static int finNodeWaited;

/* The run's lines appended to the installer's log, at the root of the
 * drive Windows is on (Q26 (a)), each marked as the finishing step's. */
static void fin_log(const char *line)
{
    char path[MAX_PATH];
    char text[700];
    HANDLE h;
    DWORD put;
    UINT n = GetWindowsDirectoryA(path, sizeof(path));

    if (n < 2 || n >= sizeof(path) || path[1] != ':') {
        return;
    }
    path[2] = '\0';
    if (strlen(path) + strlen(INST_LOG_NAME) + 2 > sizeof(path)) {
        return;
    }
    strcat(path, "\\");
    strcat(path, INST_LOG_NAME);
    if (strlen(line) + 12 > sizeof(text)) {
        return;
    }
    sprintf(text, "finish: %s\r\n", line);
    h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    SetFilePointer(h, 0, NULL, FILE_END);
    WriteFile(h, text, (DWORD)strlen(text), &put, NULL);
    CloseHandle(h);
}

/* Windows restarted where the rollback owes one (section 6.7, item 3). */
static void fin_restart(void)
{
    HANDLE token;
    TOKEN_PRIVILEGES tp;

    if ((GetVersion() & 0x80000000UL) == 0 &&
        OpenProcessToken(GetCurrentProcess(),
                         TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        if (LookupPrivilegeValueA(NULL, "SeShutdownPrivilege",
                                  &tp.Privileges[0].Luid)) {
            tp.PrivilegeCount = 1;
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            AdjustTokenPrivileges(token, FALSE, &tp, 0, NULL, NULL);
        }
        CloseHandle(token);
    }
    if (!ExitWindowsEx(EWX_REBOOT, 0)) {
        fin_log("the restart owed was not started");
    }
}

static void fin_wait(unsigned long ms)
{
    Sleep(ms);
}

static void fin_remove_node(void)
{
    finNodeWaited = 1;
    inst_unj_wait_remove_fin_node();
}

/* One run: the lock, the journal taken up, the exit code. */
static int fin_run(int service)
{
    static JRNW w;
    static JRN j;
    static UNJW unW;
    static UNJ un;
    JRN_OPS ops;
    JRNW_DEV dev;
    char dir[MAX_PATH];
    char self[MAX_PATH];
    DWORD version = GetVersion();
    int poll = inst_unj_supported((version & 0x80000000UL) == 0,
                                  sizeof(void *) == 4,
                                  LOBYTE(LOWORD(version)), HIBYTE(LOWORD(version)));
    int t;
    int code;

    memset(&ops, 0, sizeof(ops));
    memset(&dev, 0, sizeof(dev));
    if (GetModuleFileNameA(NULL, self, sizeof(self)) == 0) {
        return 5;
    }
    if (!(poll ? inst_unj_lock(inst_upg_lock, fin_wait) : inst_upg_lock())) {
        fin_log("another run holds the lock; left to it");
        return 0;
    }
    inst_unj_set_service_context(service);
    if (!inst_upg_ops(&ops, &dev, dir, sizeof(dir), fin_log)) {
        fin_log("not started: the engine or the paths not read");
        inst_upg_unlock();
        return 5;
    }
    if (inst_unj_fin_supported()) {
        int upgrade = inst_unjw_upgrade();

        if (!inst_unjw_init(&unW, self, fin_log)) {
            inst_upg_unlock();
            return 5;
        }
        inst_unjw_fin_node_mode(&unW, service, fin_remove_node);
        inst_unj_load(&un, &unW.Io);
        if (inst_unj_owns(&un, upgrade)) {
            code = inst_unj_fin(&unW, &un);
            inst_upg_unlock();
            return code;
        }
        if (upgrade == UNJ_ABSENT && un.State == UNJ_NONE) {
            int retired = inst_unjw_retire(&unW);

            if (retired != UNJ_ABSENT) {
                inst_upg_unlock();
                return retired == UNJ_PRESENT ? INST_EXIT_DONE : INST_EXIT_STEPS;
            }
        }
        if (upgrade == UNJ_ABSENT && un.State == UNJ_SPENT) {
            unW.Io.CommentPut(unW.Io.Ctx, UNJ_MANUAL_COMMENT);
        }
    }
    if (!inst_jrnw_init(&w, dir, self, fin_log)) {
        inst_upg_unlock();
        return 5;
    }
    w.Dev = dev;
    inst_upg_io(&w.Io);
    t = inst_jrn_take_up(&j, &w.Io, &ops, JRN_BY_TRIGGER);
    code = inst_jrn_exit(&j, t);
    inst_upg_unlock();
    /* The restart a rollback owes: after its devices are read back, or
     * before the read-back where a device given back asked for one. */
    if ((t == JRN_T_ROLLED && j.Restart) || t == JRN_T_REBOOT) {
        fin_restart();
    }
    return code;
}

static void WINAPI fin_ctrl(DWORD control)
{
    /* Nothing stops a finishing run part-way: the journal is the same
     * whether it ends or the machine goes down (section 6.7). */
    (void)control;
    if (finStatusHandle != 0) {
        SetServiceStatus(finStatusHandle, &finStatus);
    }
}

static void WINAPI fin_service(DWORD argc, LPSTR *argv)
{
    (void)argc;
    (void)argv;
    finStatusHandle = RegisterServiceCtrlHandlerA(JRNW_SERVICE, fin_ctrl);
    if (finStatusHandle == 0) {
        return;
    }
    memset(&finStatus, 0, sizeof(finStatus));
    finStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    finStatus.dwCurrentState = SERVICE_RUNNING;
    SetServiceStatus(finStatusHandle, &finStatus);
    finExit = fin_run(1);
    finStatus.dwCurrentState = SERVICE_STOPPED;
    if (finExit != 0) {
        finStatus.dwWin32ExitCode = ERROR_SERVICE_SPECIFIC_ERROR;
        finStatus.dwServiceSpecificExitCode = (DWORD)finExit;
    }
    SetServiceStatus(finStatusHandle, &finStatus);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    static char name[] = JRNW_SERVICE;
    SERVICE_TABLE_ENTRYA table[2];
    FIN_REGSVCPROC reg;

    (void)inst;
    (void)prev;
    (void)show;
    while (*cmd == ' ') {
        cmd++;
    }
    if (strncmp(cmd, JRNW_UAS_SWITCH, sizeof(JRNW_UAS_SWITCH) - 1) == 0) {
        char *end;
        const char *start = cmd + sizeof(JRNW_UAS_SWITCH) - 1;
        unsigned long nonce = strtoul(start, &end, 10);

        return end != start && *end == '\0' ? inst_uas_finish_9x(nonce, fin_log) : 1;
    }
    if (lstrcmpiA(cmd, JRNW_SWITCH) != 0) {
        return 1;
    }
    if ((GetVersion() & 0x80000000UL) == 0) {
        table[0].lpServiceName = name;
        table[0].lpServiceProc = fin_service;
        table[1].lpServiceName = NULL;
        table[1].lpServiceProc = NULL;
        if (StartServiceCtrlDispatcherA(table)) {
            inst_unjw_fin_dispatch_done(finNodeWaited, finExit);
            return finExit;
        }
        if (GetLastError() != ERROR_FAILED_SERVICE_CONTROLLER_CONNECT) {
            return 5;
        }
        /* Started by hand, not by the service controller. */
        return fin_run(0);
    }
    /* 98 SE and ME: a service process, so that a logoff does not end it
     * part-way. */
    reg = (FIN_REGSVCPROC)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                         "RegisterServiceProcess");
    if (reg != NULL) {
        reg(GetCurrentProcessId(), 1);
    }
    return fin_run(0);
}
