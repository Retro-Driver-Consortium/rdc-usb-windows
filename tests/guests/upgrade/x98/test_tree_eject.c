#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>

#define TRAY_MAIN ((HWND)1)
#define NEW_MAIN ((HWND)2)
#define CHILD_MAIN ((HWND)3)
#define TRAY ((HWND)4)
#define TREE ((HWND)5)
#define EDIT ((HWND)6)

static DWORD ticks, childStatus, childExit;
static int childWindow, newWindow, trayPresent, trayMainPresent, topmost, positionOK, raises;
static int exitUnread, unresponsive, missingControls, nineTextMode;
static const char *editText = "";
static HWND foreground;

static BOOL mock_enum(WNDENUMPROC callback, LPARAM param)
{
    if (trayMainPresent && !callback(TRAY_MAIN, param))
        return FALSE;
    if (newWindow && ticks >= 200 && !callback(NEW_MAIN, param))
        return FALSE;
    return !childWindow || callback(CHILD_MAIN, param);
}

static BOOL mock_children(HWND window, WNDENUMPROC callback, LPARAM param)
{
    (void)window;
    if (missingControls)
        return callback(TREE, param);
    return callback(TREE, param) && callback(EDIT, param);
}

static DWORD mock_pid(HWND window, LPDWORD pid)
{
    *pid = window == CHILD_MAIN ? 20 : 10;
    return 1;
}

static int mock_class(HWND window, LPSTR name, int size)
{
    (void)size;
    return wsprintfA(name, "%s", window == TREE ? "SysTreeView32" :
                     window == EDIT ? "Edit" : "RdcuTrMain");
}

static int mock_title(HWND window, LPSTR title, int size)
{
    (void)window;
    (void)size;
    return wsprintfA(title, "%s", "RDC USB Tree 0.1.2.0");
}

static HWND mock_tray(LPCSTR className, LPCSTR title)
{
    assert(lstrcmpA(className, "RdcuTrTray") == 0 && lstrcmpA(title, "RDC USB Tree") == 0);
    return trayPresent ? TRAY : NULL;
}

static DWORD mock_wait(HANDLE handle, DWORD ms)
{
    (void)handle;
    if (childStatus == WAIT_TIMEOUT)
        ticks += ms;
    return childStatus;
}

static BOOL mock_exit(HANDLE handle, LPDWORD code)
{
    (void)handle;
    if (exitUnread) {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    *code = childExit;
    return TRUE;
}

static DWORD mock_version(void) { return nineTextMode ? 0x80000000UL : 0; }
static DWORD mock_ticks(void) { return ticks; }
static void mock_sleep(DWORD ms) { ticks += ms; }

#if defined(_WIN64)
typedef DWORD_PTR MOCK_REPLY;
#else
typedef DWORD MOCK_REPLY;
#endif

static LRESULT mock_send(HWND window, UINT msg, WPARAM wp, LPARAM lp, UINT flags,
                         UINT timeout, MOCK_REPLY *reply)
{
    (void)window;
    (void)flags;
    (void)timeout;
    *reply = 0;
    if (nineTextMode && msg == WM_GETTEXTLENGTH) {
        *reply = (MOCK_REPLY)strlen(editText);
        return TRUE;
    }
    if (nineTextMode && msg == WM_GETTEXT) {
        /* Windows 9x: a request over 0x7FFF bytes returns nothing. */
        if (wp > 0x7FFF || wp <= strlen(editText))
            return TRUE;
        strcpy((char *)lp, editText);
        *reply = (MOCK_REPLY)strlen(editText);
        return TRUE;
    }
    return !unresponsive;
}

static BOOL mock_show(HWND window, int cmd)
{
    (void)window;
    (void)cmd;
    return TRUE;
}

static BOOL mock_activate(HWND window)
{
    (void)window;
    return FALSE;
}

static HWND mock_foreground(void) { return foreground; }

static LONG mock_style(HWND window, int index)
{
    (void)window;
    (void)index;
    return topmost ? WS_EX_TOPMOST : 0;
}

static BOOL mock_position(HWND window, HWND order, int x, int y, int cx, int cy, UINT flags)
{
    (void)window;
    (void)order;
    (void)x;
    (void)y;
    (void)cx;
    (void)cy;
    (void)flags;
    ++raises;
    return positionOK;
}

#define EnumWindows mock_enum
#define EnumChildWindows mock_children
#define GetWindowThreadProcessId mock_pid
#define GetClassNameA mock_class
#define GetWindowTextA mock_title
#define FindWindowA mock_tray
#define WaitForSingleObject mock_wait
#define GetExitCodeProcess mock_exit
#define GetTickCount mock_ticks
#define Sleep mock_sleep
#define GetVersion mock_version
#define SendMessageTimeoutA mock_send
#define ShowWindow mock_show
#define SetForegroundWindow mock_activate
#define GetForegroundWindow mock_foreground
#define GetWindowLongA mock_style
#define SetWindowPos mock_position
#define main observer_main
#include "tree_eject.c"
#undef main

static void test_rdc_uas_disk_target(void)
{
    static const char usb[] = "USB\\VID_46F4&PID_0003\\X98UAS01";
    static const char disk[] = "RDCUUAS\\DISK&VEN_QEMU&PROD_HARDDISK\\X98UAS01&0";
    char path[MAX_PATH], target[MAX_PATH];
    FILE *f;

    assert(GetTempFileNameA(".", "x98", 0, path));
    f = fopen(path, "w");
    assert(f);
    fprintf(f, "6 | status=0180600A | problem=0 | %s | USB UAS\n"
               "7 | status=0180200A | problem=0 | %s | Disk\n"
               "6 | status=0180200A | problem=0 | %s-other | Unrelated disk\n",
            usb, disk, disk);
    assert(fclose(f) == 0);
    assert(target_id(path, 1, target) && !strcmp(target, disk));
    assert(target_id(path, 0, target) && !strcmp(target, usb));
    assert(DeleteFileA(path));
}

/* RC4 rig: the Tree has no disk row, so Windows 7 and 10 x64 read the
 * disk's Safely Remove state from the USB owner's port row. */
static void test_disk_port_row(void)
{
    static const char owner[] = "USB\\VID_174C&PID_5106\\X98UAS01";
    static const char row[] =
        "USB port 2 on USB 3 Controller (Red Hat QEMU xHCI) (RDC)\r\n"
        "  Safely Remove:   can be stopped here (Action > Safely Remove)\r\n"
        "  Devices that stop with it:\r\n    Volume\r\n    Disk drive\r\n"
        "\r\nDevice Manager entry\r\n"
        "  Instance ID:     USB\\VID_174C&PID_5106\\X98UAS01\r\n  Hardware ID: x\r\n";
    static const char bot[] =
        "USB port 3 on USB 3 Controller (Red Hat QEMU xHCI) (RDC)\r\n"
        "  Devices that stop with it:\r\n    Volume\r\n    Disk drive\r\n"
        "\r\nDevice Manager entry\r\n"
        "  Instance ID:     USB\\VID_46F4&PID_0001\\X98BOT01\r\n";
    static const char nodisk[] =
        "USB port 2 on USB 3 Controller (Red Hat QEMU xHCI) (RDC)\r\n"
        "  Devices that stop with it:\r\n    Volume\r\n"
        "\r\nDevice Manager entry\r\n"
        "  Instance ID:     USB\\VID_174C&PID_5106\\X98UAS01\r\n";
    /* Windows 98 SE names the listed devices by their driver's text, not by
     * the class: "USB Attached SCSI disk (RDC)", never "Disk drive". */
    static const char row9x[] =
        "USB port 2 on USB 3 Controller (Red Hat QEMU xHCI) (RDC)\r\n"
        "  Safely Remove:   can be stopped here (Action > Safely Remove)\r\n"
        "  Devices that stop with it:\r\n    USB Attached SCSI Storage (RDC)\r\n"
        "    USB Attached SCSI disk (RDC)\r\n    StoreJet Transcend\r\n"
        "\r\nDevice Manager entry\r\n"
        "  Instance ID:     USB\\VID_174C&PID_5106\\X98UAS01\r\n  Hardware ID: x\r\n";
    static const char no9xdisk[] =
        "USB port 2 on USB 3 Controller (Red Hat QEMU xHCI) (RDC)\r\n"
        "  Devices that stop with it:\r\n    USB Attached SCSI Storage (RDC)\r\n"
        "\r\nDevice Manager entry\r\n"
        "  Instance ID:     USB\\VID_174C&PID_5106\\X98UAS01\r\n";
    static const char diskOutside[] =
        "USB port 2 on USB 3 Controller (Red Hat QEMU xHCI) (RDC)\r\n"
        "  Devices that stop with it:\r\n    USB Attached SCSI Storage (RDC)\r\n"
        "\r\nDevice Manager entry\r\n  Description: USB disk bridge\r\n"
        "  Instance ID:     USB\\VID_174C&PID_5106\\X98UAS01\r\n";
    static const char hub[] =
        "USB hub on x\r\n  Devices that stop with it:\r\n    Disk drive\r\n"
        "  Instance ID:     USB\\VID_174C&PID_5106\\X98UAS01\r\n";

    assert(is_disk_port_row(row, owner));
    assert(!is_disk_port_row(bot, owner));
    assert(!is_disk_port_row(nodisk, owner));
    assert(!is_disk_port_row(hub, owner));
    assert(!is_disk_port_row(row, ""));
    assert(is_disk_port_row(row9x, owner));
    assert(!is_disk_port_row(no9xdisk, owner));
    assert(!is_disk_port_row(diskOutside, owner));
}

static char bigText[0x8100];

static void test_9x_text_request(void)
{
    char out[131072];

    memset(bigText, 'x', sizeof(bigText) - 1);

    nineTextMode = 1;
    editText = "USB port 2 on USB 3 Controller  Instance ID: X";
    assert(get_text(EDIT, out, sizeof(out)) && !strcmp(out, editText));
    editText = "";
    assert(!get_text(EDIT, out, sizeof(out)) || out[0] == 0);
    /* A text over the 9x limit is not read; NT has no such limit. */
    editText = (const char *)bigText;
    assert(!get_text(EDIT, out, sizeof(out)));
    nineTextMode = 0;
}

int main(void)
{
    DWORD code, error;

    test_rdc_uas_disk_target();
    test_disk_port_row();
    test_9x_text_request();

    treePid = 20;
    trayPresent = 1;
    trayMainPresent = 1;
    priorWindow = main_for(find_tray(), NULL);
    assert(priorWindow == TRAY_MAIN);

    childStatus = WAIT_TIMEOUT;
    childWindow = 1;
    assert(ready(&code, &error) == TREE_READY && mainWindow == CHILD_MAIN);
    unresponsive = 1;
    assert(ready(&code, &error) == TREE_MAIN_UNRESPONSIVE);
    unresponsive = 0;
    missingControls = 1;
    assert(ready(&code, &error) == TREE_CONTROLS_MISSING);
    missingControls = 0;

    childWindow = 0;
    ticks = 0;
    assert(ready(&code, &error) == TREE_NO_MAIN && ticks == 65000);

    ticks = 0;
    childStatus = WAIT_FAILED;
    SetLastError(ERROR_INVALID_HANDLE);
    assert(ready(&code, &error) == TREE_CHILD_WAIT_FAILED && error == ERROR_INVALID_HANDLE);
    childStatus = WAIT_OBJECT_0;
    exitUnread = 1;
    assert(ready(&code, &error) == TREE_CHILD_EXIT_UNREAD && error == ERROR_INVALID_HANDLE);
    exitUnread = 0;
    childExit = 4;
    assert(ready(&code, &error) == TREE_CHILD_EXIT_FAILED && code == 4 && ticks == 0);

    childExit = 0;
    assert(ready(&code, &error) == TREE_ONLY_PRIOR_MAIN && ticks == 3000);
    ticks = 0;
    newWindow = 1;
    assert(ready(&code, &error) == TREE_READY && mainWindow == NEW_MAIN && ticks == 200);

    newWindow = 0;
    trayMainPresent = 0;
    priorWindow = NULL;
    ticks = 0;
    assert(ready(&code, &error) == TREE_TRAY_NO_NEW_MAIN && ticks == 3000);

    ticks = 0;
    trayPresent = 0;
    assert(ready(&code, &error) == TREE_TRAY_MISSING && ticks == 3000);

    mainWindow = CHILD_MAIN;
    foreground = CHILD_MAIN;
    assert(raise_tree() == 0 && raises == 0);
    foreground = NULL;
    topmost = 1;
    assert(raise_tree() == 0 && raises == 0);
    topmost = 0;
    assert(raise_tree() == -1 && raises == 1);
    positionOK = 1;
    assert(raise_tree() == 1 && raises == 2);

    puts("Tree observer readiness and capture checks passed");
    return 0;
}
