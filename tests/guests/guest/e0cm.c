/*
 * e0cm.c - the guest readings' device tool (tests/guests/README.md):
 * lists the device tree with each device's state, and makes the four
 * changes Device Manager offers on a device: disable, enable, remove,
 * and scan for hardware changes. Win32, built with MSVC 6.0 by build-e0cm.cmd;
 * runs on Windows 98 SE, ME and 2000 to 7. Configuration Manager and
 * SetupAPI entry points are looked up at run time. The key mode uses
 * linked USER32 functions available on these systems.
 *
 *   E0CM tree                   every device: status, problem, id, name
 *   E0CM find   <id-prefix>     the instance ids that start with the prefix
 *   E0CM disable <id-prefix>    the first such device
 *   E0CM enable  <id-prefix>
 *   E0CM remove  <id-prefix>
 *   E0CM rescan                 scan for hardware changes from the root
 *   E0CM nusbmx-tree-eject-serial <tree> <output> <serial>
 *                               run the Tree's /eject for the matching USB ID
 *   E0CM nusbmx-key-ready <script> <output>
 *                               run the composite key script and announce focus
 *   E0CM nusbmx-storage-ready <composite|fallback> <volume-batch>
 *                               wait for the fixture and write its live binding
 *   E0CM settle-run <capture-stem> <installer> [args]
 *                               run the installer and relay the live settle
 *
 * How each change is made:
 *   2000 to 7: as Device Manager makes it, through the device's class
 *     installer: DIF_PROPERTYCHANGE with DICS_DISABLE or DICS_ENABLE,
 *     DICS_FLAG_GLOBAL; DIF_REMOVE with DI_REMOVEDEVICE_GLOBAL; the scan
 *     is CM_Reenumerate_DevNode on the root. A change Windows defers to
 *     a restart is said ("restart needed").
 *   98 SE and ME: through the configuration manager (CFGMGR32.DLL):
 *     CM_Disable_DevNode, CM_Enable_DevNode followed by a reenumeration
 *     of its parent, CM_Query_Remove_SubTree and CM_Remove_SubTree
 *     followed by the deletion of the device's key under HKLM\Enum (what
 *     Device Manager's Remove deletes), and CM_Reenumerate_DevNode on the
 *     root. Device Manager's own disable on these systems also sets the
 *     device's disabled flag in the hardware profile; this tool does not.
 *
 * Exit codes: 0 done, 1 bad arguments or no such device, 2 the system
 * refused (the CR_ or Win32 error is printed), 3 done, restart needed.
 * The eject and key modes return the child's exit code on normal
 * completion. The key mode terminates a script still running after
 * 120 seconds and returns 2. Storage readiness returns 0 after writing
 * the volume batch for two matching live reads, or 2 if readiness does
 * not converge within 600 seconds or the volume batch cannot be written.
 */

#include <windows.h>
#include <setupapi.h>
#include <share.h>
#include <stdio.h>
#include <string.h>

typedef DWORD DEVINST;
typedef DWORD CONFIGRET;
#define CR_SUCCESS 0
#define CM_LOCATE_DEVNODE_NORMAL 0
#define CM_DRP_DEVICEDESC 0x00000001
#define CM_DRP_FRIENDLYNAME 0x0000000D
#define CM_REENUMERATE_NORMAL 0
#define DN_DRIVER_LOADED 0x00000002UL
#define DN_STARTED 0x00000008UL

typedef CONFIGRET (WINAPI *PF_LOCATE)(DEVINST *, char *, ULONG);
typedef CONFIGRET (WINAPI *PF_REL)(DEVINST *, DEVINST, ULONG);
typedef CONFIGRET (WINAPI *PF_ID)(DEVINST, char *, ULONG, ULONG);
typedef CONFIGRET (WINAPI *PF_STATUS)(ULONG *, ULONG *, DEVINST, ULONG);
typedef CONFIGRET (WINAPI *PF_DN)(DEVINST, ULONG);
typedef CONFIGRET (WINAPI *PF_PROP)(DEVINST, ULONG, ULONG *, void *, ULONG *, ULONG);

static PF_LOCATE pLocate;
static PF_REL pChild, pSibling, pParent;
static PF_ID pGetId;
static PF_STATUS pStatus;
static PF_DN pDisable, pEnable, pReenum, pQueryRemove, pRemove;
static PF_PROP pProp;

typedef HDEVINFO (WINAPI *PF_GCD)(const GUID *, PCSTR, HWND, DWORD);
typedef BOOL (WINAPI *PF_EDI)(HDEVINFO, DWORD, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PF_GIID)(HDEVINFO, PSP_DEVINFO_DATA, PSTR, DWORD, PDWORD);
typedef BOOL (WINAPI *PF_SCIP)(HDEVINFO, PSP_DEVINFO_DATA, PSP_CLASSINSTALL_HEADER, DWORD);
typedef BOOL (WINAPI *PF_CCI)(DI_FUNCTION, HDEVINFO, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PF_GDIP)(HDEVINFO, PSP_DEVINFO_DATA, PSP_DEVINSTALL_PARAMS_A);
typedef BOOL (WINAPI *PF_DDIL)(HDEVINFO);

static int is_nt(void)
{
    OSVERSIONINFOA v;
    v.dwOSVersionInfoSize = sizeof(v);
    GetVersionExA(&v);
    return v.dwPlatformId == VER_PLATFORM_WIN32_NT;
}

static int load_cm(void)
{
    HMODULE h = LoadLibraryA("CFGMGR32.DLL");
    if (!h) {
        printf("E0CM: CFGMGR32.DLL not loaded (error %lu)\n", GetLastError());
        return 0;
    }
    pLocate = (PF_LOCATE)GetProcAddress(h, "CM_Locate_DevNodeA");
    pChild = (PF_REL)GetProcAddress(h, "CM_Get_Child");
    pSibling = (PF_REL)GetProcAddress(h, "CM_Get_Sibling");
    pParent = (PF_REL)GetProcAddress(h, "CM_Get_Parent");
    pGetId = (PF_ID)GetProcAddress(h, "CM_Get_Device_IDA");
    pStatus = (PF_STATUS)GetProcAddress(h, "CM_Get_DevNode_Status");
    pDisable = (PF_DN)GetProcAddress(h, "CM_Disable_DevNode");
    pEnable = (PF_DN)GetProcAddress(h, "CM_Enable_DevNode");
    pReenum = (PF_DN)GetProcAddress(h, "CM_Reenumerate_DevNode");
    pQueryRemove = (PF_DN)GetProcAddress(h, "CM_Query_Remove_SubTree");
    pRemove = (PF_DN)GetProcAddress(h, "CM_Remove_SubTree");
    pProp = (PF_PROP)GetProcAddress(h, "CM_Get_DevNode_Registry_PropertyA");
    if (!pLocate || !pChild || !pSibling || !pGetId || !pStatus) {
        printf("E0CM: CFGMGR32.DLL lacks the tree functions\n");
        return 0;
    }
    return 1;
}

static void name_of(DEVINST dn, char *buf, ULONG len)
{
    ULONG type, n;
    buf[0] = 0;
    if (!pProp)
        return;
    n = len;
    if (pProp(dn, CM_DRP_FRIENDLYNAME, &type, buf, &n, 0) == CR_SUCCESS && buf[0])
        return;
    n = len;
    buf[0] = 0;
    pProp(dn, CM_DRP_DEVICEDESC, &type, buf, &n, 0);
}

static void print_one(DEVINST dn, int depth)
{
    char id[512], nm[512];
    ULONG st = 0, pr = 0;
    CONFIGRET r;
    id[0] = 0;
    pGetId(dn, id, sizeof(id), 0);
    name_of(dn, nm, sizeof(nm));
    r = pStatus(&st, &pr, dn, 0);
    if (r != CR_SUCCESS)
        printf("%d | status-cr=%lu | problem=- | %s | %s\n", depth, r, id, nm);
    else
        printf("%d | status=%08lX | problem=%lu | %s | %s\n", depth, st, pr, id, nm);
}

static void walk(DEVINST dn, int depth)
{
    DEVINST c, s;
    print_one(dn, depth);
    if (pChild(&c, dn, 0) != CR_SUCCESS)
        return;
    for (;;) {
        walk(c, depth + 1);
        if (pSibling(&s, c, 0) != CR_SUCCESS)
            break;
        c = s;
    }
}

/* The first devnode whose id starts with prefix (case-blind), depth first. */
static int find(DEVINST dn, const char *prefix, DEVINST *out, int all)
{
    char id[512];
    DEVINST c, s;
    int found = 0;
    id[0] = 0;
    pGetId(dn, id, sizeof(id), 0);
    if (_strnicmp(id, prefix, strlen(prefix)) == 0) {
        if (all)
            printf("%s\n", id);
        if (!found && out)
            *out = dn;
        found = 1;
        if (!all)
            return 1;
    }
    if (pChild(&c, dn, 0) != CR_SUCCESS)
        return found;
    for (;;) {
        if (find(c, prefix, found ? NULL : out, all)) {
            found = 1;
            if (!all)
                return 1;
        }
        if (pSibling(&s, c, 0) != CR_SUCCESS)
            break;
        c = s;
    }
    return found;
}

static int nt_change(const char *instance, int what)
{
    HMODULE h = LoadLibraryA("SETUPAPI.DLL");
    PF_GCD gcd;
    PF_EDI edi;
    PF_GIID giid;
    PF_SCIP scip;
    PF_CCI cci;
    PF_GDIP gdip;
    PF_DDIL ddil;
    HDEVINFO hdi;
    SP_DEVINFO_DATA d;
    SP_DEVINSTALL_PARAMS_A ip;
    char id[512];
    DWORD i;
    int rc = 1;
    if (!h) {
        printf("E0CM: SETUPAPI.DLL not loaded\n");
        return 2;
    }
    gcd = (PF_GCD)GetProcAddress(h, "SetupDiGetClassDevsA");
    edi = (PF_EDI)GetProcAddress(h, "SetupDiEnumDeviceInfo");
    giid = (PF_GIID)GetProcAddress(h, "SetupDiGetDeviceInstanceIdA");
    scip = (PF_SCIP)GetProcAddress(h, "SetupDiSetClassInstallParamsA");
    cci = (PF_CCI)GetProcAddress(h, "SetupDiCallClassInstaller");
    gdip = (PF_GDIP)GetProcAddress(h, "SetupDiGetDeviceInstallParamsA");
    ddil = (PF_DDIL)GetProcAddress(h, "SetupDiDestroyDeviceInfoList");
    if (!gcd || !edi || !giid || !scip || !cci || !gdip || !ddil) {
        printf("E0CM: SETUPAPI.DLL lacks a function\n");
        return 2;
    }
    hdi = gcd(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (hdi == INVALID_HANDLE_VALUE) {
        printf("E0CM: SetupDiGetClassDevs error %lu\n", GetLastError());
        return 2;
    }
    for (i = 0;; i++) {
        d.cbSize = sizeof(d);
        if (!edi(hdi, i, &d))
            break;
        if (!giid(hdi, &d, id, sizeof(id), NULL))
            continue;
        if (_stricmp(id, instance) != 0)
            continue;
        if (what == 'r') {
            SP_REMOVEDEVICE_PARAMS rp;
            rp.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
            rp.ClassInstallHeader.InstallFunction = DIF_REMOVE;
            rp.Scope = DI_REMOVEDEVICE_GLOBAL;
            rp.HwProfile = 0;
            if (!scip(hdi, &d, &rp.ClassInstallHeader, sizeof(rp)) || !cci(DIF_REMOVE, hdi, &d)) {
                printf("E0CM: DIF_REMOVE error %lu\n", GetLastError());
                rc = 2;
                break;
            }
        } else {
            SP_PROPCHANGE_PARAMS pc;
            pc.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
            pc.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
            pc.StateChange = (what == 'd') ? DICS_DISABLE : DICS_ENABLE;
            pc.Scope = DICS_FLAG_GLOBAL;
            pc.HwProfile = 0;
            if (!scip(hdi, &d, &pc.ClassInstallHeader, sizeof(pc)) || !cci(DIF_PROPERTYCHANGE, hdi, &d)) {
                printf("E0CM: DIF_PROPERTYCHANGE error %lu\n", GetLastError());
                rc = 2;
                break;
            }
        }
        rc = 0;
        ip.cbSize = sizeof(ip);
        if (gdip(hdi, &d, &ip) && (ip.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART))) {
            printf("E0CM: done, restart needed\n");
            rc = 3;
        } else {
            printf("E0CM: done\n");
        }
        break;
    }
    if (rc == 1)
        printf("E0CM: %s not among the present devices\n", instance);
    ddil(hdi);
    return rc;
}

static int rescan(void)
{
    DEVINST root;
    CONFIGRET r;
    if (!pReenum) {
        printf("E0CM: no CM_Reenumerate_DevNode\n");
        return 2;
    }
    r = pLocate(&root, NULL, CM_LOCATE_DEVNODE_NORMAL);
    if (r == CR_SUCCESS)
        r = pReenum(root, CM_REENUMERATE_NORMAL);
    printf("E0CM: rescan CR %lu\n", r);
    return r == CR_SUCCESS ? 0 : 2;
}

static int w9x_change(DEVINST dn, const char *id, int what)
{
    CONFIGRET r = CR_SUCCESS;
    DEVINST parent = 0;
    if (pParent)
        pParent(&parent, dn, 0);
    if (what == 'd') {
        if (!pDisable)
            return 2;
        r = pDisable(dn, 0);
        printf("E0CM: CM_Disable_DevNode CR %lu\n", r);
    } else if (what == 'e') {
        if (!pEnable)
            return 2;
        r = pEnable(dn, 0);
        printf("E0CM: CM_Enable_DevNode CR %lu\n", r);
        if (r == CR_SUCCESS && parent && pReenum)
            printf("E0CM: parent reenumerated CR %lu\n", pReenum(parent, 0));
    } else {
        char key[600];
        LONG e;
        if (!pQueryRemove || !pRemove)
            return 2;
        r = pQueryRemove(dn, 0);
        printf("E0CM: CM_Query_Remove_SubTree CR %lu\n", r);
        if (r == CR_SUCCESS) {
            r = pRemove(dn, 0);
            printf("E0CM: CM_Remove_SubTree CR %lu\n", r);
        }
        if (r == CR_SUCCESS) {
            _snprintf(key, sizeof(key), "Enum\\%s", id);
            key[sizeof(key) - 1] = 0;
            e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, key);
            printf("E0CM: HKLM\\%s deleted, error %ld\n", key, e);
        }
    }
    return r == CR_SUCCESS ? 0 : 2;
}

/* Count USB devices with this exact serial before asking Windows to stop
 * one. Return the full instance ID that this guest actually assigned. */
static int usb_serial_id(DEVINST dn, const char *serial, char *out)
{
    char id[512];
    const char *tail, *part;
    DEVINST child, next;
    int count = 0;

    if (pGetId(dn, id, sizeof(id), 0) == CR_SUCCESS &&
        _strnicmp(id, "USB\\VID_", 8) == 0) {
        tail = strchr(id + 8, '\\');
        if (tail != NULL && _stricmp(tail + 1, serial) == 0) {
            /* Composite function nodes can reuse the device's serial. */
            for (part = id + 8; part < tail; part++) {
                if (_strnicmp(part, "&MI_", 4) == 0)
                    break;
            }
            if (part == tail) {
                strcpy(out, id);
                count++;
            }
        }
    }
    if (pChild(&child, dn, 0) == CR_SUCCESS) {
        do {
            count += usb_serial_id(child, serial, out);
            if (count > 1 || pSibling(&next, child, 0) != CR_SUCCESS)
                break;
            child = next;
        } while (1);
    }
    return count;
}

/* Pass the file handle directly to the GUI child on Win9x. The instance
 * argument never passes through COMMAND.COM. */
static int tree_eject(const char *tree, const char *output, const char *serial)
{
    char id[512];
    char command[MAX_PATH + sizeof(id) + 16];
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE file;
    DEVINST root;
    DWORD code = 2;

    if (strlen(tree) >= MAX_PATH || !*serial)
        return 1;
    if (!load_cm() || pLocate(&root, NULL, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS)
        return 2;
    if (usb_serial_id(root, serial, id) != 1 || strchr(id, '"') != NULL) {
        printf("E0CM: expected one USB device instance with serial %s\n", serial);
        return 1;
    }
    sprintf(command, "\"%s\" /eject \"id=%s\"", tree, id);
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    file = CreateFileA(output, GENERIC_WRITE, FILE_SHARE_READ, &sa,
                       CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 2;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = file;
    si.hStdError = file;
    if (CreateProcessA(tree, command, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        if (WaitForSingleObject(pi.hProcess, INFINITE) == WAIT_OBJECT_0 &&
            !GetExitCodeProcess(pi.hProcess, &code))
            code = 2;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(file);
    return (int)code;
}

/* Windows Script Host on 98 SE prefixes the NXKEY.VBS InputBox title. */
static int key_caption_matches(const char *caption)
{
    return strcmp(caption, "Composite keyboard") == 0 ||
           strcmp(caption, "VBScript: Composite keyboard") == 0;
}

/* The foreground window must still belong to the script, with its edit
 * field focused, before the host hands the fixture a keystroke. */
static int key_edit_focused(DWORD process)
{
    HWND box = GetForegroundWindow();
    HWND edit;
    DWORD pid;
    DWORD thread;
    DWORD current = GetCurrentThreadId();
    char name[32];

    if (box == NULL)
        return 0;
    thread = GetWindowThreadProcessId(box, &pid);
    if (thread == 0 || pid != process ||
        !GetWindowTextA(box, name, sizeof(name)) ||
        !key_caption_matches(name) ||
        !AttachThreadInput(current, thread, TRUE))
        return 0;
    edit = GetFocus();
    AttachThreadInput(current, thread, FALSE);
    return edit != NULL && IsChild(box, edit) && GetForegroundWindow() == box &&
           GetClassNameA(edit, name, sizeof(name)) && _stricmp(name, "Edit") == 0;
}

static int key_ready(const char *script, const char *output)
{
    char command[2 * MAX_PATH + 32];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    MSG msg;
    DWORD start;
    DWORD code = 2;
    int said = 0;

    if (strlen(script) >= MAX_PATH || strlen(output) >= MAX_PATH)
        return 1;
    sprintf(command, "wscript.exe //nologo \"%s\" \"%s\"", script, output);
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return 2;
    CloseHandle(pi.hThread);
    PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE);
    start = GetTickCount();
    while (WaitForSingleObject(pi.hProcess, 100) == WAIT_TIMEOUT &&
           GetTickCount() - start < 120000UL) {
        if (!said && key_edit_focused(pi.dwProcessId)) {
            puts("E0 READY composite key");
            fflush(stdout);
            said = 1;
        }
    }
    if (WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0) {
        if (!GetExitCodeProcess(pi.hProcess, &code))
            code = 2;
    } else {
        TerminateProcess(pi.hProcess, 2);
        WaitForSingleObject(pi.hProcess, 5000);
    }
    CloseHandle(pi.hProcess);
    return (int)code;
}

enum { NX_ROOT, NX_HID, NX_USB, NX_PORT, NX_DISK, NX_NODES };

struct nx_binding {
    char id[512];
    char key[64];
    char file[MAX_PATH];
    ULONG status;
};

struct nx_snapshot {
    struct nx_binding node[NX_NODES];
    char letter;
};

static int reg_string(HKEY key, const char *name, char *out, DWORD size)
{
    DWORD type, length = size;
    return RegQueryValueExA(key, name, NULL, &type, (BYTE *)out, &length) == ERROR_SUCCESS &&
           type == REG_SZ && length > 1 && length <= size && out[length - 1] == 0 && out[0] != 0;
}

static int nx_binding(DEVINST dn, struct nx_binding *node, const char *driver)
{
    char path[600];
    HKEY key;
    ULONG problem;
    int ok;

    if (pStatus(&node->status, &problem, dn, 0) != CR_SUCCESS || problem != 0 ||
        (node->status & (DN_STARTED | DN_DRIVER_LOADED)) != (DN_STARTED | DN_DRIVER_LOADED) ||
        pGetId(dn, node->id, sizeof(node->id), 0) != CR_SUCCESS)
        return 0;
    sprintf(path, "Enum\\%s", node->id);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return 0;
    ok = reg_string(key, "Driver", node->key, sizeof(node->key));
    RegCloseKey(key);
    if (!ok)
        return 0;
    sprintf(path, "System\\CurrentControlSet\\Services\\Class\\%s", node->key);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return 0;
    ok = driver == NULL || reg_string(key, driver, node->file, sizeof(node->file));
    RegCloseKey(key);
    return ok;
}

/* A role must be a unique direct child. A matching serial in a stale
 * Enum entry or on a different branch cannot stand in for the live link. */
static int nx_child(DEVINST parent, const char *id, const char *other,
                    int exact, DEVINST *out)
{
    DEVINST child, next;
    char found[512];
    int count = 0;

    if (pChild(&child, parent, 0) != CR_SUCCESS)
        return 0;
    do {
        if (pGetId(child, found, sizeof(found), 0) != CR_SUCCESS)
            return 0;
        if ((exact ? _stricmp(found, id) == 0 : _strnicmp(found, id, strlen(id)) == 0) ||
            (other && _strnicmp(found, other, strlen(other)) == 0)) {
            *out = child;
            count++;
        }
        if (pSibling(&next, child, 0) != CR_SUCCESS)
            break;
        child = next;
    } while (1);
    return count == 1;
}

static BOOL CALLBACK nx_no_setup_window(HWND window, LPARAM unused)
{
    char title[80];
    (void)unused;
    if (!IsWindowVisible(window) || !GetWindowTextA(window, title, sizeof(title)))
        return TRUE;
    return strcmp(title, "Add New Hardware Wizard") != 0 &&
           strcmp(title, "Insert Disk") != 0 && strcmp(title, "Copying Files...") != 0 &&
           strcmp(title, "System Settings Change") != 0;
}

static const char *nx_read(int composite, struct nx_snapshot *snap)
{
    char root_id[] = "USB\\RDCUXHCI_COMPOSITE&VID_46F4&PID_FF01\\E0STICK0001";
    char bot_id[] = "USB\\VID_174C&PID_5106\\E0STICK0001&BOT";
    char marker[] = "D:\\TESTDATA.BIN";
    char letter, byte;
    DWORD read;
    HANDLE file;
    DEVINST root, hid, usb, port, disk;
    struct nx_binding *node = snap->node;

    if (!EnumWindows(nx_no_setup_window, 0))
        return "setup dialog still visible";
    if (composite) {
        if (pLocate(&root, root_id, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS ||
            !nx_binding(root, &node[NX_ROOT], NULL))
            return "composite parent not started or class key unread";
        if (!nx_child(root, "USB\\VID_46F4&PID_FF01&MI_01\\E0STICK0001&01", NULL, 1, &hid) ||
            !nx_binding(hid, &node[NX_HID], NULL))
            return "HID interface not started or class key unread";
        if (!nx_child(root, "USB\\VID_46F4&PID_FF01&MI_00\\E0STICK0001&00", NULL, 1, &usb))
            return "storage interface missing under composite parent";
    } else if (pLocate(&usb, bot_id, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) {
        return "StoreJet BOT instance missing";
    }
    if (!nx_binding(usb, &node[NX_USB], "NTMPDriver"))
        return "USB storage node not started or driver unread";
    if (!nx_child(usb, "USBSTOR\\", "RDCUMS\\", 0, &port) ||
        !nx_binding(port, &node[NX_PORT], "PortDriver"))
        return "port node not started under USB storage or driver unread";
    if (!nx_child(port, "SCSI\\", "ESDI\\", 0, &disk) ||
        !nx_binding(disk, &node[NX_DISK], NULL))
        return "disk not started under port node or class key unread";
    for (letter = 'D'; letter <= 'N'; letter++) {
        marker[0] = letter;
        file = CreateFileA(marker, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE)
            continue;
        if (ReadFile(file, &byte, 1, &read, NULL) && read == 1) {
            if (snap->letter) {
                CloseHandle(file);
                return "more than one volume has TESTDATA.BIN";
            }
            snap->letter = letter;
        }
        CloseHandle(file);
    }
    return snap->letter ? NULL : "test volume not readable";
}

static int storage_ready(const char *mode, const char *volume_batch)
{
    static const char *role[] = { "root", "hid", "usb", "port", "disk" };
    struct nx_snapshot sample, previous;
    DWORD start = GetTickCount();
    const char *pending;
    int composite = strcmp(mode, "composite") == 0;
    int have_previous = 0, i;
    FILE *volume;

    if (!composite && strcmp(mode, "fallback") != 0)
        return 1;
    if (!load_cm())
        return 2;
    do {
        memset(&sample, 0, sizeof(sample));
        pending = nx_read(composite, &sample);
        if (!pending && have_previous && memcmp(&sample, &previous, sizeof(sample)) == 0) {
            volume = fopen(volume_batch, "wt");
            if (volume == NULL)
                return 2;
            fprintf(volume, "@set XS=%c\n", sample.letter);
            if (fclose(volume) != 0)
                return 2;
            for (i = composite ? NX_ROOT : NX_USB; i < NX_NODES; i++) {
                const struct nx_binding *n = &sample.node[i];
                int parent = i == NX_PORT || i == NX_DISK ? i - 1 : NX_ROOT;
                printf("%s|%s|%s|%08lX|%s|%s\n", role[i], n->id,
                       i == NX_ROOT || (!composite && i == NX_USB) ? "-" : sample.node[parent].id,
                       n->status, n->key, n->file[0] ? n->file : "-");
            }
            printf("volume|%c:\n", sample.letter);
            return 0;
        }
        have_previous = pending == NULL;
        if (have_previous)
            memcpy(&previous, &sample, sizeof(previous));
        Sleep(5000);
    } while (GetTickCount() - start < 600000UL);
    printf("incomplete|%s\n", pending ? pending : "live reads did not converge");
    return 2;
}

/* A complete line from the installer is the handshake with the QMP host.
 * Scan once more after process exit so a short run cannot lose its marker. */
static void settle_relay(const char *log, int *started, int *finished)
{
    FILE *input = _fsopen(log, "rt", _SH_DENYNO);
    char line[2048];
    if (input == NULL)
        return;
    while (!*finished && fgets(line, sizeof(line), input) != NULL) {
        const char *marker;
        const char *outcome;
        if (strchr(line, '\n') == NULL)
            continue;
        if (!*started && strstr(line, "==== rdcuinst ") != NULL) {
            puts("E0 RUN measured");
            fflush(stdout);
            *started = 1;
        }
        marker = strstr(line, "[settle unsteady after ");
        outcome = "unsteady";
        if (marker == NULL) {
            marker = strstr(line, "[settled after ");
            outcome = "settled";
        }
        if (*started && marker != NULL && strchr(marker, ']') != NULL) {
            printf("E0 FIRST %s\n", outcome);
            fflush(stdout);
            *finished = 1;
        }
    }
    fclose(input);
}

/* Keep the measured 98 SE run in Win32 while the keyboard is changing.
 * The installer gets its own output file and the relay owns serial stdout. */
static int settle_run(int argc, char **argv)
{
    char command[1024];
    char log[MAX_PATH], screen[MAX_PATH];
    size_t used = 0;
    int i, started = 0, finished = 0;
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE output;
    DWORD wait, code;

    if (strlen(argv[2]) + sizeof(".LOG") > sizeof(log) || strchr(argv[2], '"') != NULL)
        return 1;
    sprintf(log, "%s.LOG", argv[2]);
    sprintf(screen, "%s.TXT", argv[2]);
    for (i = 3; i < argc; i++) {
        size_t len = strlen(argv[i]);
        if (used + len + 4 > sizeof(command) || strchr(argv[i], '"') != NULL)
            return 1;
        used += sprintf(command + used, "\"%s\" ", argv[i]);
    }
    if (used + strlen(log) + sizeof("/log \"\"") > sizeof(command))
        return 1;
    sprintf(command + used, "/log \"%s\"", log);
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;
    output = CreateFileA(screen, GENERIC_WRITE, FILE_SHARE_READ, &sa,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (output == INVALID_HANDLE_VALUE)
        return 2;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = si.hStdError = output;
    if (!CreateProcessA(argv[3], command, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(output);
        return 2;
    }
    CloseHandle(output);
    CloseHandle(pi.hThread);
    puts("E0 LAUNCHED measured");
    fflush(stdout);
    do {
        wait = WaitForSingleObject(pi.hProcess, 100);
        if (!finished)
            settle_relay(log, &started, &finished);
    } while (wait == WAIT_TIMEOUT);
    i = wait == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (!i)
        return 2;
    printf("E0 EXIT measured %lu\n", code);
    return 0;
}

int main(int argc, char **argv)
{
    DEVINST root, dn;
    char id[512];
    int what;
    if (argc < 2) {
        printf("usage: E0CM tree | find <prefix> | disable|enable|remove <prefix> | rescan\n"
               "       E0CM nusbmx-tree-eject-serial <tree> <output> <serial>\n"
               "       E0CM nusbmx-key-ready <script> <output>\n"
               "       E0CM nusbmx-storage-ready <composite|fallback> <volume-batch>\n"
               "       E0CM settle-run <capture-stem> <installer> [args]\n");
        return 1;
    }
    if (_stricmp(argv[1], "nusbmx-tree-eject-serial") == 0)
        return argc == 5 ? tree_eject(argv[2], argv[3], argv[4]) : 1;
    if (_stricmp(argv[1], "nusbmx-key-ready") == 0)
        return argc == 4 ? key_ready(argv[2], argv[3]) : 1;
    if (_stricmp(argv[1], "nusbmx-storage-ready") == 0)
        return argc == 4 ? storage_ready(argv[2], argv[3]) : 1;
    if (_stricmp(argv[1], "settle-run") == 0)
        return argc >= 4 ? settle_run(argc, argv) : 1;
    if (!load_cm())
        return 2;
    if (pLocate(&root, NULL, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) {
        printf("E0CM: no root devnode\n");
        return 2;
    }
    if (_stricmp(argv[1], "tree") == 0) {
        walk(root, 0);
        return 0;
    }
    if (_stricmp(argv[1], "rescan") == 0)
        return rescan();
    if (argc < 3)
        return 1;
    if (_stricmp(argv[1], "find") == 0)
        return find(root, argv[2], NULL, 1) ? 0 : 1;
    if (_stricmp(argv[1], "disable") == 0)
        what = 'd';
    else if (_stricmp(argv[1], "enable") == 0)
        what = 'e';
    else if (_stricmp(argv[1], "remove") == 0)
        what = 'r';
    else
        return 1;
    if (!find(root, argv[2], &dn, 0)) {
        printf("E0CM: no device %s\n", argv[2]);
        return 1;
    }
    id[0] = 0;
    pGetId(dn, id, sizeof(id), 0);
    printf("E0CM: %s %s\n", argv[1], id);
    if (is_nt())
        return nt_change(id, what);
    return w9x_change(dn, id, what);
}
