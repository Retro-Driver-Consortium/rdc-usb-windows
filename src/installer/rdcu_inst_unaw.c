/* rdcu_inst_unaw.c - the run of the window's unattended mode and of the
 * script installer, on the engine. See rdcu_inst_unaw.h and
 * rdcu_inst_una.h. */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_eng.h"
#include "rdcu_inst_una.h"
#include "rdcu_inst_unaw.h"

typedef BOOL (WINAPI *PFN_UNA_ISWOW64)(HANDLE, PBOOL);

int inst_una_run(int argc, char **argv)
{
    INST_OPTS *o = inst_eng_opts();
    int r;

    inst_eng_unattended(1);
    if (o->Boot.Operation >= INST_BOOT_CONVERT)
        return inst_eng_end(inst_eng_boot_run(), NULL);
    r = inst_eng_begin(argc, argv);
    if (r >= 0) {
        return inst_eng_end(r, NULL);
    }
    r = inst_eng_read();
    if (r >= 0) {
        return inst_eng_end(r, NULL);
    }
    if (o->Uninstall) {
        r = inst_eng_un_route();
        if (r >= 0) {
            return inst_eng_end(r, NULL);
        }
        return inst_eng_end(inst_eng_uninstall(), NULL);
    }
    /* The console's order (rdcuinst.c): the Thunderbolt question, the
     * plan, the values, the install folder, the confirmation, each
     * answered as /yes answers it. */
    inst_eng_tb_question();
    r = inst_eng_plan();
    if (r >= 0) {
        return inst_eng_end(r, NULL);
    }
    r = inst_eng_ask();
    if (r >= 0) {
        return inst_eng_end(r, NULL);
    }
    /* No Windows CD can be asked for: refused here, before any change. */
    r = inst_eng_una_check();
    if (r >= 0) {
        return inst_eng_end(r, NULL);
    }
    return inst_eng_end(inst_eng_run(), NULL);
}

int inst_una_wow64_start(const char *x64)
{
#ifdef _WIN64
    (void)x64;
    return -1;
#else
    PFN_UNA_ISWOW64 isWow64;
    BOOL wow = FALSE;
    char self[MAX_PATH + 32];
    char *cmd;
    const char *tail;
    char *slash;
    DWORD n;
    BOOL made;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = INST_EXIT_REFUSED;

    isWow64 = (PFN_UNA_ISWOW64)GetProcAddress(
        GetModuleHandleA("kernel32.dll"), "IsWow64Process");
    if (isWow64 == NULL || !isWow64(GetCurrentProcess(), &wow) || !wow) {
        return -1;
    }
    n = GetModuleFileNameA(NULL, self, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return -2;
    }
    self[n] = '\0';
    slash = strrchr(self, '\\');
    if (slash == NULL || strlen(x64) + 1 > sizeof(self) - (size_t)(slash + 1 - self)) {
        return -2;
    }
    strcpy(slash + 1, x64);
    if (GetFileAttributesA(self) == 0xFFFFFFFFUL) {
        return -2;
    }
    /* The command line's tail, everything after the program's own name,
     * passed on whole. */
    tail = GetCommandLineA();
    if (*tail == '"') {
        tail = strchr(tail + 1, '"');
        tail = tail != NULL ? tail + 1 : "";
    } else {
        while (*tail != '\0' && *tail != ' ' && *tail != '\t') {
            tail++;
        }
    }
    cmd = (char *)malloc(strlen(self) + strlen(tail) + 3);
    if (cmd == NULL) {
        return -2;
    }
    cmd[0] = '"';
    strcpy(cmd + 1, self);
    strcat(cmd, "\"");
    strcat(cmd, tail);
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    /* Started by its full path as the program, in this console, with this
     * program's standard handles. */
    made = CreateProcessA(self, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si,
                          &pi);
    free(cmd);
    if (!made) {
        return -2;
    }
    CloseHandle(pi.hThread);
    if (WaitForSingleObject(pi.hProcess, INFINITE) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(pi.hProcess, &code)) {
        code = INST_EXIT_FAILED;
    }
    CloseHandle(pi.hProcess);
    return (int)code;
#endif
}
