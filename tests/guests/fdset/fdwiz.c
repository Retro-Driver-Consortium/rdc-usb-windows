/* Read the 98 SE wizard through its standard property-sheet controls.
 * Stop at Summary and cancel. The console run that follows does the install.
 */
#include <windows.h>
#include <prsht.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Components controls in src/installer/rdcuwiz_res.h. */
#define IDC_DETAIL 1007
#define IDC_XHCI 1010
#define IDC_UAS 1023
#define IDC_STORAGE 1025
#define IDC_STORAGE_TEXT 1026
/* Function-driver list base plus INST_FN_STORAGE. */
#define IDC_FUNCTION_STORAGE 1507
#define ID_WIZ_NEXT 0x3024

typedef struct {
    DWORD pid;
    HWND sheet;
} WINDOWS;

static DWORD message(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    DWORD answer = 0;
    SendMessageTimeoutA(w, m, wp, lp, SMTO_ABORTIFHUNG, 2000, &answer);
    return answer;
}

static BOOL CALLBACK find_sheet(HWND w, LPARAM context)
{
    WINDOWS *windows = (WINDOWS *)context;
    DWORD pid;
    GetWindowThreadProcessId(w, &pid);
    if (pid == windows->pid && IsWindowVisible(w) && GetDlgItem(w, ID_WIZ_NEXT)) {
        windows->sheet = w;
        return FALSE;
    }
    return TRUE;
}

static int checked(HWND box)
{
    return message(box, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

static void fact(const char *name, int state)
{
    printf("%s=%d\n", name, state);
}

static BOOL CALLBACK find_storage_choice(HWND w, LPARAM context)
{
    if (GetDlgCtrlID(w) == IDC_FUNCTION_STORAGE && IsWindowVisible(w)) {
        *(int *)context = 1;
        return FALSE;
    }
    return TRUE;
}

static int screenshot(const char *page)
{
    char command[64];
    int status;

    /* Use the same COMMAND.COM redirection as the poller. Opening COM1
     * directly from the Win32 reader stopped the walk on 98 SE. */
    sprintf(command, "echo E0 WIZARD %s>COM1", page);
    status = system(command);
    if (status != 0) {
        printf("wizard-screenshot-error=%s shell status %d\n", page, status);
        return 0;
    }
    Sleep(5000);
    return 1;
}

int main(int argc, char **argv)
{
    static char summary[16384];
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    WINDOWS windows;
    HWND page, detail, xhci, uas, storage, next, last = NULL;
    DWORD began;
    char command[MAX_PATH * 2], caption[32];
    int components_seen = 0, function_storage = 0, ok = 0, screens;

    screens = argc == 3 && strcmp(argv[2], "screens") == 0;

    if ((argc != 2 && !screens) || strlen(argv[1]) >= MAX_PATH) return 2;
    sprintf(command, "\"%s\" /notray /log C:\\E0\\FDWIZ.LOG", argv[1]);
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(argv[1], command, NULL, NULL, FALSE, 0, NULL, NULL,
                        &startup, &child)) {
        printf("wizard start error %lu\n", GetLastError());
        return 2;
    }
    memset(&windows, 0, sizeof(windows));
    windows.pid = child.dwProcessId;
    began = GetTickCount();
    while (GetTickCount() - began < 180000UL &&
           WaitForSingleObject(child.hProcess, 500) == WAIT_TIMEOUT) {
        if (!IsWindow(windows.sheet)) EnumWindows(find_sheet, (LPARAM)&windows);
        if (!windows.sheet) continue;
        page = (HWND)message(windows.sheet, PSM_GETCURRENTPAGEHWND, 0, 0);
        if (!page || page == last) continue;
        if (screens)
            EnumChildWindows(page, find_storage_choice, (LPARAM)&function_storage);
        detail = GetDlgItem(page, IDC_DETAIL);
        if (detail && message(detail, WM_GETTEXT, sizeof(summary), (LPARAM)summary) &&
            strstr(summary, "rdcuas:") != NULL) {
            puts("wizard-summary");
            puts(summary);
            puts("wizard-summary-end");
            if (screens) {
                fact("wizard-function-storage-visible", function_storage);
                if (!screenshot("SUMMARY")) break;
            }
            ok = components_seen;
            break;
        }
        next = GetDlgItem(windows.sheet, ID_WIZ_NEXT);
        if (!next || !IsWindowVisible(next) || !IsWindowEnabled(next) ||
            !message(next, WM_GETTEXT, sizeof(caption), (LPARAM)caption) ||
            strstr(caption, "Next") == NULL) continue;
        xhci = GetDlgItem(page, IDC_XHCI);
        uas = GetDlgItem(page, IDC_UAS);
        storage = GetDlgItem(page, IDC_STORAGE);
        if (IsWindowVisible(xhci) && IsWindowVisible(uas)) {
            if (!checked(xhci) && IsWindowEnabled(xhci)) {
                SendMessageA(xhci, BM_CLICK, 0, 0);
            }
            puts("wizard-page=Components");
            fact("wizard-xhci", checked(xhci));
            fact("wizard-uas", checked(uas));
            fact("wizard-storage-visible", IsWindowVisible(storage) != 0);
            if (IsWindowVisible(storage)) fact("wizard-storage", checked(storage));
            if (screens) {
                HWND note = GetDlgItem(page, IDC_STORAGE_TEXT);
                if (IsWindowVisible(note) &&
                    message(note, WM_GETTEXT, sizeof(summary), (LPARAM)summary))
                    printf("wizard-storage-text=%s\n", summary);
                if (!screenshot("COMPONENTS")) break;
            }
            components_seen = 1;
        }
        last = page;
        PostMessageA(windows.sheet, PSM_PRESSBUTTON, PSBTN_NEXT, 0);
    }
    if (IsWindow(windows.sheet))
        PostMessageA(windows.sheet, PSM_PRESSBUTTON, PSBTN_CANCEL, 0);
    if (WaitForSingleObject(child.hProcess, 15000) != WAIT_OBJECT_0) {
        TerminateProcess(child.hProcess, 2);
        ok = 0;
    }
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    if (ok) puts("wizard-complete");
    return ok ? 0 : 2;
}
