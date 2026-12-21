/* Startup and evidence probe for disposable upgrade guests. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <setupapi.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef DWORD (WINAPI *NODE_LOCATE)(DWORD *, char *, DWORD);
typedef DWORD (WINAPI *NODE_STATUS)(DWORD *, DWORD *, DWORD, DWORD);
static const char class_key[] = "System\\CurrentControlSet\\Services\\Class\\";
static const char services[] = "System\\CurrentControlSet\\Services\\";
static const char keyboard_title[] = "RDC upgrade keyboard";
static char medium, output, windows[MAX_PATH];
static int nine;
static HANDLE serial;
static char typed[32];
static unsigned typed_count;

static void say(const char *value)
{
    char line[256];
    DWORD count;
    if (strlen(value) + 7 >= sizeof(line)) return;
    sprintf(line, "UPG %s\r\n", value);
    WriteFile(serial, line, (DWORD)strlen(line), &count, NULL);
}

static void destination(char *path, const char *name)
{
    sprintf(path, "%c:\\%s", output, name);
}

static int exists(const char *path)
{
    return GetFileAttributesA(path) != (DWORD)-1;
}

static char drive(const char *marker)
{
    char path[MAX_PATH], letter;
    DWORD map = GetLogicalDrives();
    for (letter = 'D'; letter <= 'Z'; ++letter) {
        if (!(map & (1UL << (letter - 'A')))) continue;
        sprintf(path, "%c:\\%s", letter, marker);
        if (exists(path)) return letter;
    }
    return 0;
}

static void value(HKEY key, const char *name, char *data)
{
    DWORD size = MAX_PATH - 1, kind = 0;
    *data = 0;
    if (RegQueryValueExA(key, name, NULL, &kind, (BYTE *)data, &size) != ERROR_SUCCESS ||
        (kind != REG_SZ && kind != REG_EXPAND_SZ)) {
        *data = 0;
        return;
    }
    data[size] = 0;
    data[strcspn(data, "\r\n\t")] = 0;
}

static int open_serial_port(const char *name)
{
    char path[16];
    HANDLE handle;
    if (_strnicmp(name, "COM", 3) || !name[3] || strlen(name) > 6 ||
        strspn(name + 3, "0123456789") != strlen(name + 3)) return 0;
    sprintf(path, "\\\\.\\%s", name);
    handle = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (handle == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(handle);
    return 1;
}

static int device_family(const char *id, const char *family);
static const char serial_parent[] = "USB\\VID_0403&PID_6001";
static const char serial_child[] = "RDCUSER\\PORT";

static unsigned nt_serial_port(void)
{
    HDEVINFO list;
    SP_DEVINFO_DATA node;
    HKEY key;
    DWORD i, size, kind;
    LONG error;
    char id[MAX_PATH], name[MAX_PATH], receipt[2 * MAX_PATH];
    int parent, opened = 0;

    list = SetupDiGetClassDevsA(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (list == INVALID_HANDLE_VALUE) return 2;
    node.cbSize = sizeof(node);
    for (i = 0; SetupDiEnumDeviceInfo(list, i, &node); ++i) {
        if (!SetupDiGetDeviceInstanceIdA(list, &node, id, sizeof(id), NULL)) continue;
        parent = device_family(id, serial_parent);
        if (!parent && !device_family(id, serial_child)) continue;
        *name = 0;
        key = SetupDiOpenDevRegKey(list, &node, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (key == INVALID_HANDLE_VALUE) {
            error = GetLastError();
            if (error == ERROR_KEY_DOES_NOT_EXIST) error = ERROR_FILE_NOT_FOUND;
        } else {
            size = sizeof(name) - 1;
            error = RegQueryValueExA(key, "PortName", NULL, &kind, (BYTE *)name, &size);
            if (error == ERROR_SUCCESS) name[size] = 0;
            RegCloseKey(key);
        }
        if (parent) {
            if (error == ERROR_SUCCESS || error == ERROR_FILE_NOT_FOUND) {
                sprintf(receipt, "serial parent port-name %s %s", id,
                        error == ERROR_FILE_NOT_FOUND ? "absent" : "present");
                say(receipt);
            }
        } else if (error == ERROR_SUCCESS && kind == REG_SZ && open_serial_port(name)) {
            sprintf(receipt, "serial opened %s %s", id, name);
            say(receipt);
            opened = 1;
        }
    }
    SetupDiDestroyDeviceInfoList(list);
    return opened ? 0 : 1;
}

/* 9x removal requires both the enumerator and the VCOMM registration gone. */
static unsigned serial_port(int removed)
{
    static const char children[] = "Enum\\RDCUSER\\PORT";
    static const char ports[] = "System\\CurrentControlSet\\Services\\Class\\Ports";
    char key[MAX_PATH], entry[MAX_PATH], child[MAX_PATH], driver[MAX_PATH];
    char name[MAX_PATH], path[MAX_PATH], receipt[MAX_PATH];
    HKEY parent, port, node;
    LONG error;
    DWORD i;
    int opened = 0;

    if (!nine) return removed ? 2 : nt_serial_port();
    if (removed) {
        error = RegOpenKeyExA(HKEY_LOCAL_MACHINE, children, 0, KEY_READ, &parent);
        if (error == ERROR_SUCCESS) {
            error = RegEnumKeyA(parent, 0, entry, sizeof(entry));
            RegCloseKey(parent);
            if (error != ERROR_NO_MORE_ITEMS) return 1;
        } else if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) {
            return 2;
        }
    }
    sprintf(path, "%s\\SYSTEM\\RDCUSRPD.VXD", windows);
    if (removed) {
        if (exists(path)) return 1;
        error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) return 2;
    } else {
        destination(receipt, "RDCUSRPD.VXD");
        if (!CopyFileA(path, receipt, FALSE)) return 2;
    }
    error = RegOpenKeyExA(HKEY_LOCAL_MACHINE, ports, 0, KEY_READ, &parent);
    if (error != ERROR_SUCCESS) {
        return removed && (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) ? 0 : 2;
    }
    for (i = 0; (error = RegEnumKeyA(parent, i, entry, sizeof(entry))) == ERROR_SUCCESS; ++i) {
        if (RegOpenKeyExA(parent, entry, 0, KEY_READ, &port) != ERROR_SUCCESS) break;
        value(port, "PortDriver", driver);
        value(port, "PortName", name);
        RegCloseKey(port);
        if (lstrcmpiA(driver, "rdcusrpd.vxd")) continue;
        if (removed) break;
        if (!name[0] && strlen(entry) < sizeof(key) - sizeof("Ports\\")) {
            sprintf(key, "Ports\\%s", entry);
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, children, 0, KEY_READ, &node) == ERROR_SUCCESS) {
                DWORD j;
                for (j = 0; RegEnumKeyA(node, j, child, sizeof(child)) == ERROR_SUCCESS; ++j) {
                    HKEY instance;
                    if (RegOpenKeyExA(node, child, 0, KEY_READ, &instance) != ERROR_SUCCESS) continue;
                    value(instance, "Driver", driver);
                    if (!lstrcmpiA(driver, key)) value(instance, "PortName", name);
                    RegCloseKey(instance);
                    if (name[0]) break;
                }
                RegCloseKey(node);
            }
        }
        if (open_serial_port(name)) {
            sprintf(receipt, "serial opened %s", name);
            say(receipt);
            opened = 1;
        }
    }
    RegCloseKey(parent);
    return error == ERROR_NO_MORE_ITEMS && (removed || opened) ? 0 : 1;
}

static void inf_file(const char *name, char *path)
{
    *path = 0;
    if (!*name) return;
    if (name[1] == ':') {
        strcpy(path, name);
        return;
    }
    if (strlen(windows) + strlen(name) + 13 >= MAX_PATH) return;
    sprintf(path, "%s\\INF\\%s", windows, name);
    if (nine && !exists(path))
        sprintf(path, "%s\\INF\\OTHER\\%s", windows, name);
}

static void image_file(const char *service, const char *driver, char *path)
{
    HKEY key;
    char name[2 * MAX_PATH], raw[MAX_PATH], system[MAX_PATH];
    const char *leaf;
    *path = 0;
    if (nine) {
        leaf = strrchr(driver, '\\');
        leaf = leaf ? leaf + 1 : driver;
        if (!*driver || strlen(windows) + strlen(leaf) + 22 >= MAX_PATH) return;
        if (strlen(leaf) > 4 && !_stricmp(leaf + strlen(leaf) - 4, ".pdr"))
            sprintf(path, "%s\\SYSTEM\\IOSUBSYS\\%s", windows, leaf);
        else
            sprintf(path, "%s\\SYSTEM32\\DRIVERS\\%s", windows, leaf);
        return;
    }
    if (!*service) return;
    sprintf(name, "%s%s", services, service);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, name, 0, KEY_READ, &key)) return;
    value(key, "ImagePath", raw);
    RegCloseKey(key);
    if (!_strnicmp(raw, "\\SystemRoot\\", 12)) {
        if (strlen(windows) + strlen(raw + 11) < MAX_PATH)
            sprintf(path, "%s%s", windows, raw + 11);
    } else if (!_strnicmp(raw, "System32\\", 9)) {
        if (strlen(windows) + strlen(raw) + 1 < MAX_PATH)
            sprintf(path, "%s\\%s", windows, raw);
    } else if (!_strnicmp(raw, "\\??\\", 4)) {
        strcpy(path, raw + 4);
    } else if (raw[0]) {
        DWORD size = ExpandEnvironmentStringsA(raw, path, MAX_PATH);
        if (!size || size > MAX_PATH) *path = 0;
    } else if (GetSystemDirectoryA(system, sizeof(system)) &&
               strlen(system) + strlen(service) + 14 < MAX_PATH) {
        sprintf(path, "%s\\DRIVERS\\%s.SYS", system, service);
    }
}

static int prefix(const char *text, const char *begin)
{
    return !_strnicmp(text, begin, strlen(begin));
}

static int device_family(const char *id, const char *family)
{
    char next;
    if (!prefix(id, family)) return 0;
    next = id[strlen(family)];
    return next == '\\' || next == '&';
}

static const char uas_start_pending[] = "uas-state controller-not-started";

static const char *read_uas_state(void)
{
    HMODULE cfg;
    NODE_STATUS status;
    HDEVINFO list;
    SP_DEVINFO_DATA node;
    DWORD i, state, problem;
    char id[512];
    int started = 0, parent = 0, unread = 0;
    const char *receipt = "uas-state controller-unread";

    cfg = LoadLibraryA("cfgmgr32.dll");
    if (!cfg) return receipt;
    status = (NODE_STATUS)GetProcAddress(cfg, "CM_Get_DevNode_Status");
    if (status) {
        list = SetupDiGetClassDevsA(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
        if (list != INVALID_HANDLE_VALUE) {
            node.cbSize = sizeof(node);
            for (i = 0; SetupDiEnumDeviceInfo(list, i, &node); ++i) {
                if (!SetupDiGetDeviceInstanceIdA(list, &node, id, sizeof(id), NULL)) {
                    unread = 1;
                    break;
                }
                if (device_family(id, "USB\\VID_46F4&PID_0003")) parent = 1;
                if (!device_family(id, "PCI\\VEN_1B36&DEV_000D")) continue;
                if (status(&state, &problem, node.DevInst, 0)) unread = 1;
                else if ((state & 8) && !problem) started = 1;
            }
            if (!unread && GetLastError() == ERROR_NO_MORE_ITEMS)
                receipt = !started ? uas_start_pending :
                          parent ? "uas-state parent-present" : "uas-state parent-absent";
            SetupDiDestroyDeviceInfoList(list);
        }
    }
    FreeLibrary(cfg);
    return receipt;
}

static void uas_state(int wait)
{
    const char *receipt;
    unsigned tries;
    for (tries = 0; ; ++tries) {
        receipt = read_uas_state();
        if (!wait || receipt != uas_start_pending || tries == 20) break;
        Sleep(1000);
    }
    say(receipt);
}

static int fixture(const char *id)
{
    static const char *const ids[] = {
        "PCI\\VEN_1B36&DEV_000D", "USB\\VID_46F4&PID_0001", "USB\\VID_46F4&PID_0003",
        "USB\\VID_2341&PID_0043", "USB\\VID_1209&PID_0001", "USB\\VID_045E&PID_028E",
        "USB\\VID_045E&PID_02D1",
        "RDCUMS\\GENDISK", "RDCUUAS\\IOSDISK", "USB\\VID_174C&PID_5106"
    };
    unsigned i;
    if (!nine && (device_family(id, serial_parent) || device_family(id, serial_child))) return 1;
    for (i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
        if (prefix(id, ids[i])) return 1;
    return 0;
}

static void copy_evidence(char *blob, const char *path, char tag, DWORD index, char type)
{
    char target[MAX_PATH];
    *blob = 0;
    if (!*path || index > 0xffffff) return;
    sprintf(blob, "%c%06lX.%c", tag, index, type);
    destination(target, blob);
    if (!CopyFileA(path, target, FALSE)) *blob = 0;
}

static void property(HDEVINFO list, SP_DEVINFO_DATA *node, DWORD prop, char *data)
{
    ZeroMemory(data, MAX_PATH);
    if (!SetupDiGetDeviceRegistryPropertyA(list, node, prop, NULL,
                                          (BYTE *)data, MAX_PATH - 1, NULL))
        *data = 0;
}

static int snapshot(char tag)
{
    HMODULE cfg;
    NODE_STATUS status;
    NODE_LOCATE locate;
    HDEVINFO list;
    SP_DEVINFO_DATA node;
    DWORD i, state, problem, live;
    HKEY key;
    FILE *out;
    char path[MAX_PATH], name[32], id[512], service[MAX_PATH], binding[MAX_PATH];
    char driver[MAX_PATH], inf[MAX_PATH], infpath[MAX_PATH], image[MAX_PATH], ib[16], sb[16];
    char cls[MAX_PATH * 2];
    int ok = 0, is_live;
    DWORD error;
    char note[80];
    cfg = LoadLibraryA("cfgmgr32.dll");
    if (!cfg) return 0;
    status = (NODE_STATUS)GetProcAddress(cfg, "CM_Get_DevNode_Status");
    list = SetupDiGetClassDevsA(NULL, NULL, NULL, DIGCF_ALLCLASSES);
    locate = (NODE_LOCATE)GetProcAddress(cfg, "CM_Locate_DevNodeA");
    if (!status || !locate || list == INVALID_HANDLE_VALUE) goto done;
    sprintf(name, "%cNODE.TXT", tag);
    destination(path, name);
    out = fopen(path, "w");
    if (!out) goto done;
    node.cbSize = sizeof(node);
    for (i = 0; SetupDiEnumDeviceInfo(list, i, &node); ++i) {
        if (!SetupDiGetDeviceInstanceIdA(list, &node, id, sizeof(id), NULL)) {
            sprintf(note, "snapshot node %lu id error %lu", i, GetLastError());
            say(note);
            break;
        }
        state = 0;
        problem = 255;
        /* Normal lookup excludes registry-only devnodes. */
        is_live = !locate(&live, id, 0) && !status(&state, &problem, live, 0);
        *driver = *inf = 0;
        property(list, &node, SPDRP_SERVICE, service);
        property(list, &node, SPDRP_DRIVER, binding);
        key = INVALID_HANDLE_VALUE;
        if (nine && *binding) {
            sprintf(cls, "%s%s", class_key, binding);
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, cls, 0, KEY_READ, &key))
                key = INVALID_HANDLE_VALUE;
        } else if (!nine) {
            key = SetupDiOpenDevRegKey(list, &node, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_READ);
        }
        if (key != INVALID_HANDLE_VALUE) {
            value(key, "InfPath", inf);
            if (nine) {
                value(key, "NTMPDriver", driver);
                if (!*driver) value(key, "PortDriver", driver);
                if (!*driver) value(key, "DevLoader", driver);
                if (*driver) {
                    char *ext, *leaf = strrchr(driver, '\\');
                    strcpy(service, leaf ? leaf + 1 : driver);
                    ext = strrchr(service, '.');
                    if (ext) *ext = 0;
                }
            }
            RegCloseKey(key);
        }
        *ib = *sb = *infpath = *image = 0;
        if (fixture(id)) {
            inf_file(inf, infpath);
            image_file(service, driver, image);
            copy_evidence(ib, infpath, tag, i, 'I');
            copy_evidence(sb, image, tag, i, 'S');
        }
        fprintf(out, "node\t%s\t%d\t%08lX\t%lu\t%s\t%s\t%s\t%s\t%s\n",
                id, is_live, state, problem, service, infpath, image, ib, sb);
    }
    error = GetLastError();
    ok = error == ERROR_NO_MORE_ITEMS;
    if (!ok) {
        sprintf(note, "snapshot stopped at %lu error %lu", i, error);
        say(note);
    }
    if (ok) fputs("complete\n", out);
    if (fclose(out)) ok = 0;
done:
    if (list != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(list);
    FreeLibrary(cfg);
    return ok;
}

static int read_disk(const char *role, char tag)
{
    char marker[24], path[MAX_PATH], guest[MAX_PATH], saved[MAX_PATH], name[32];
    char letter = 0, suffix = (char)(!strcmp(role, "uas") ? 'U' : 'B');
    unsigned retries;
    int ok = 0;
    FILE *out;
    sprintf(marker, "%s.TAG", role);
    for (retries = 0; retries < 60 && !(letter = drive(marker)); ++retries) Sleep(1000);
    if (letter) {
        sprintf(guest, "%c:\\UPGRADE.BIN", letter);
        if (tag == 'A') {
            sprintf(path, "%c:\\RAND.BIN", medium);
            ok = CopyFileA(path, guest, TRUE);
        } else ok = 1;
        sprintf(name, "%c%c.BIN", tag, suffix);
        destination(saved, name);
        ok = ok && CopyFileA(guest, saved, FALSE);
    }
    sprintf(name, "%cDISK.TXT", tag);
    destination(path, name);
    out = fopen(path, "a");
    if (!out) return 0;
    fprintf(out, "%s\t%c\t%d\n", role, letter ? letter : '-', ok);
    return fclose(out) == 0;
}

/* Prepare the released FD baseline with the standard single-INF selection.
 * The candidate always uses Setup alone. */
static int bind_previous(const char *id, const char *inf, int manual)
{
    HDEVINFO list;
    SP_DEVINFO_DATA node, serial_node;
    HDEVINFO serial_list = INVALID_HANDLE_VALUE, target;
    SP_DEVINFO_DATA *selected;
    GUID guid;
    char klass[MAX_PATH], guid_text[40];
    SP_DEVINSTALL_PARAMS_A params;
    SP_DRVINFO_DATA_A driver;
    char instance[512];
    DWORD i, list_type = manual ? SPDIT_CLASSDRIVER : SPDIT_COMPATDRIVER;
    int bound = 0, failed = 0;
    char line[256];
    if (strlen(inf) >= sizeof(params.DriverPath)) return 0;
    list = SetupDiGetClassDevsA(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (list == INVALID_HANDLE_VALUE) return 0;
    node.cbSize = sizeof(node);
    for (i = 0; SetupDiEnumDeviceInfo(list, i, &node); ++i) {
        if (!SetupDiGetDeviceInstanceIdA(list, &node, instance, sizeof(instance), NULL) ||
            !prefix(instance, id)) continue;
        selected = &node;
        target = list;
        /* The manual serial model cannot rank against FTDI IDs. An
         * unclassified adapter needs the INF's class for that selection. */
        if (!nine && manual && device_family(instance, serial_parent)) {
            if (!SetupDiGetINFClassA(inf, &guid, klass, sizeof(klass), NULL)) {
                failed = 1;
                continue;
            }
            if (memcmp(&node.ClassGuid, &guid, sizeof(guid))) {
                sprintf(guid_text, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
                        guid.Data1, guid.Data2, guid.Data3, guid.Data4[0], guid.Data4[1],
                        guid.Data4[2], guid.Data4[3], guid.Data4[4], guid.Data4[5],
                        guid.Data4[6], guid.Data4[7]);
                serial_list = SetupDiCreateDeviceInfoList(NULL, NULL);
                serial_node.cbSize = sizeof(serial_node);
                if (serial_list == INVALID_HANDLE_VALUE ||
                    !SetupDiSetDeviceRegistryPropertyA(list, &node, SPDRP_CLASSGUID,
                                                       (BYTE *)guid_text, (DWORD)strlen(guid_text) + 1) ||
                    !SetupDiOpenDeviceInfoA(serial_list, instance, NULL, 0, &serial_node)) {
                    sprintf(line, "bind step serial class failed %lu", GetLastError());
                    say(line);
                    if (serial_list != INVALID_HANDLE_VALUE)
                        SetupDiDestroyDeviceInfoList(serial_list);
                    failed = 1;
                    continue;
                }
                target = serial_list;
                selected = &serial_node;
            }
        }
        ZeroMemory(&params, sizeof(params));
        params.cbSize = sizeof(params);
        if (!SetupDiGetDeviceInstallParamsA(target, selected, &params)) {
            failed = 1;
            goto next;
        }
        params.Flags |= DI_ENUMSINGLEINF;
        /* XP MIDI's decorated INF offers only the manual model. */
        if (manual) params.FlagsEx |= DI_FLAGSEX_ALLOWEXCLUDEDDRVS;
        strcpy(params.DriverPath, inf);
        if (!SetupDiSetDeviceInstallParamsA(target, selected, &params) ||
            !SetupDiBuildDriverInfoList(target, selected, list_type)) {
            failed = 1;
            goto next;
        }
        ZeroMemory(&driver, sizeof(driver));
        driver.cbSize = sizeof(driver);
        if (!SetupDiEnumDriverInfoA(target, selected, list_type, 0, &driver)) {
            sprintf(line, "bind step EnumDriverInfo failed %lu", GetLastError());
            say(line);
            sprintf(line, "bind failed %lu", GetLastError());
            say(line);
            failed = 1;
        } else {
            SP_DRVINFO_DETAIL_DATA_A detail;
            sprintf(line, "bind driver %.100s | %.60s | %.40s", driver.Description, driver.MfgName,
                    driver.ProviderName);
            say(line);
            ZeroMemory(&detail, sizeof(detail));
            detail.cbSize = sizeof(detail);
            if (SetupDiGetDriverInfoDetailA(target, selected, &driver, &detail, sizeof(detail), NULL) ||
                GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
                sprintf(line, "bind inf %.180s", detail.InfFileName);
                say(line);
            }
            if (!SetupDiSetSelectedDriverA(target, selected, &driver)) {
                sprintf(line, "bind step SetSelectedDriver failed %lu", GetLastError());
                say(line);
                sprintf(line, "bind failed %lu", GetLastError());
                say(line);
                failed = 1;
            } else if (!SetupDiCallClassInstaller(DIF_INSTALLDEVICE, target, selected)) {
                sprintf(line, "bind step DIF_INSTALLDEVICE failed %lu", GetLastError());
                say(line);
                sprintf(line, "bind failed %lu", GetLastError());
                say(line);
                failed = 1;
            } else
                ++bound;
        }
        SetupDiDestroyDriverInfoList(target, selected, list_type);
next:
        if (target != list) SetupDiDestroyDeviceInfoList(target);
    }
    SetupDiDestroyDeviceInfoList(list);
    return bound != 0 && !failed;
}

/* The install dialogs Windows XP leaves to the user, also after Setup
 * has exited. The titles are the English system's. */
static BOOL CALLBACK install_dialog(HWND window, LPARAM found)
{
    static const char *const titles[] = {
        "Found New Hardware", "Hardware Installation", "Software Installation", "Insert Disk", "Files Needed"
    };
    char text[128];
    unsigned i;
    if (!IsWindowVisible(window) || !GetClassNameA(window, text, sizeof(text)) ||
        strcmp(text, "#32770") || !GetWindowTextA(window, text, sizeof(text))) return TRUE;
    for (i = 0; i < sizeof(titles) / sizeof(titles[0]); ++i)
        if (!strncmp(text, titles[i], strlen(titles[i]))) *(int *)found = 1;
    return TRUE;
}

/* Wait until no install dialog has been open for the quiet time. The
 * host answers the dialogs. The limit only ends the wait. */
static void install_idle(unsigned quiet, unsigned limit)
{
    unsigned idle = 0, passed;
    for (passed = 0; passed < limit && idle < quiet; ++passed) {
        int found = 0;
        EnumWindows(install_dialog, (LPARAM)&found);
        idle = found ? 0 : idle + 1;
        Sleep(1000);
    }
    say(idle < quiet ? "install-dialog open" : "install-dialog idle");
}

static void focus_keyboard(HWND window)
{
    HWND foreground = GetForegroundWindow();
    DWORD thread = foreground ? GetWindowThreadProcessId(foreground, NULL) : 0;
    DWORD own = GetCurrentThreadId();
    BOOL attached = thread && thread != own && AttachThreadInput(own, thread, TRUE);
    BringWindowToTop(window);
    SetForegroundWindow(window);
    if (GetForegroundWindow() == window) SetFocus(window);
    if (attached) AttachThreadInput(own, thread, FALSE);
}

static LRESULT CALLBACK keyboard_proc(HWND window, UINT message, WPARAM w, LPARAM l)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        RECT block = { 8, 8, 24, 32 };
        int i;
        /* The host confirms these stripes at the reported client origin. */
        for (i = 0; i < 5; ++i) {
            FillRect(dc, &block, (HBRUSH)GetStockObject(i % 2 ? WHITE_BRUSH : BLACK_BRUSH));
            OffsetRect(&block, 16, 0);
        }
        EndPaint(window, &paint);
        return 0;
    }
    if (message == WM_CHAR && w >= 'a' && w <= 'z' && typed_count < sizeof(typed) - 1) {
        typed[typed_count++] = (char)w;
        typed[typed_count] = 0;
        return 0;
    }
    return DefWindowProcA(window, message, w, l);
}

static void keyboard(void)
{
    WNDCLASSA wc;
    MSG message;
    HWND window;
    char title[80], line[80];
    POINT origin;
    DWORD start;
    unsigned announced = (unsigned)-1;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = keyboard_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "RdcuUpgradeKeys";
    if (!RegisterClassA(&wc)) {
        say("keyboard-window unavailable");
        return;
    }
    window = CreateWindowA(wc.lpszClassName, keyboard_title, WS_OVERLAPPEDWINDOW,
                           40, 40, 370, 110, NULL, NULL, wc.hInstance, NULL);
    if (!window) {
        say("keyboard-window unavailable");
        return;
    }
    ShowWindow(window, SW_SHOW);
    ShowWindow(window, SW_RESTORE);
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    UpdateWindow(window);
    say("keyboard-pending");
    start = GetTickCount();
    while (GetTickCount() - start < 15000) {
        focus_keyboard(window);
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
        if (GetForegroundWindow() == window && GetFocus() == window) break;
        Sleep(250);
    }
    if (GetForegroundWindow() == window && GetFocus() == window && IsWindowVisible(window) &&
        !IsIconic(window) && GetWindowTextA(window, title, sizeof(title)) && !strcmp(title, keyboard_title)) {
        say("keyboard-window RDC upgrade keyboard");
        start = GetTickCount();
        while (GetTickCount() - start < 30000 && typed_count < 12) {
            if (GetForegroundWindow() != window || GetFocus() != window ||
                !IsWindowVisible(window) || IsIconic(window)) {
                say("keyboard-focus-lost");
                break;
            }
            if (announced != typed_count) {
                origin.x = origin.y = 0;
                if (!ClientToScreen(window, &origin)) {
                    say("keyboard-focus-lost");
                    break;
                }
                sprintf(line, "key-ready %u %ld %ld", typed_count, origin.x, origin.y);
                say(line);
                announced = typed_count;
            }
            while (PeekMessageA(&message, window, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
            Sleep(10);
        }
        say("keyboard-probe-read");
        sprintf(line, "keyboard %s", typed);
        say(line);
    } else say("keyboard-window unavailable");
    DestroyWindow(window);
}

static DWORD execute(char *cmd, const char *name)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    char log[MAX_PATH];
    HANDLE file;
    DWORD code = 999;
    destination(log, name);
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;
    file = CreateFileA(log, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return code;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = si.hStdError = file;
    if (CreateProcessA(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        if (WaitForSingleObject(pi.hProcess, 420000) == WAIT_OBJECT_0)
            GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(file);
    return code;
}

static void shutdown_guest(void)
{
    HANDLE token;
    TOKEN_PRIVILEGES privileges;
    if (nine) {
        STARTUPINFOA startup;
        PROCESS_INFORMATION process;
        char command[] = "rundll32.exe shell32.dll,SHExitWindowsEx 5";
        DWORD error;
        char line[80];
        ZeroMemory(&startup, sizeof(startup));
        startup.cb = sizeof(startup);
        say("shutdown request SHExitWindowsEx 5");
        if (CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) {
            say("shutdown shell launched");
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        } else {
            error = GetLastError();
            sprintf(line, "shutdown failed %lu", error);
            say(line);
        }
        return;
    }
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        privileges.PrivilegeCount = 1;
        privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &privileges.Privileges[0].Luid))
            AdjustTokenPrivileges(token, FALSE, &privileges, 0, NULL, NULL);
        CloseHandle(token);
    }
    if (!ExitWindowsEx(EWX_POWEROFF | EWX_SHUTDOWN | EWX_FORCE, 0)) say("shutdown failed");
}

static int no_rdc_uas(void)
{
    char path[MAX_PATH], target[MAX_PATH], system[MAX_PATH];
    HKEY key;
    FILE *file;
    LONG rc = RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                           "System\\CurrentControlSet\\Services\\rdcuas", 0, KEY_READ, &key);
    int resident;
    if (rc == ERROR_SUCCESS) RegCloseKey(key);
    else if (rc != ERROR_FILE_NOT_FOUND) return 0;
    if (!GetSystemDirectoryA(system, sizeof(system)) ||
        strlen(system) + sizeof("\\drivers\\rdcuas.sys") > sizeof(path)) return 0;
    sprintf(path, "%s\\drivers\\rdcuas.sys", system);
    resident = exists(path);
    if (!resident && GetLastError() != ERROR_FILE_NOT_FOUND) return 0;
    destination(target, "BNOUS.TXT");
    file = fopen(target, "w");
    if (!file) return 0;
    fprintf(file, "%d %d\n", rc == ERROR_SUCCESS, resident);
    return fclose(file) == 0;
}

static int pending(char stage)
{
    char path[MAX_PATH], target[MAX_PATH], name[16];
    FILE *empty;
    if (strlen(windows) + sizeof("\\WININIT.INI") > sizeof(path)) return 0;
    sprintf(path, "%s\\WININIT.INI", windows);
    sprintf(name, "%cWIN.TXT", stage);
    destination(target, name);
    if (exists(path)) return CopyFileA(path, target, FALSE) != 0;
    if (GetLastError() != ERROR_FILE_NOT_FOUND) return 0;
    empty = fopen(target, "w");
    return empty && fclose(empty) == 0;
}

static void media_path(const char *name, const char *path)
{
    char short_path[MAX_PATH], target[MAX_PATH];
    DWORD length;
    FILE *file;

    length = GetShortPathNameA(path, short_path, sizeof(short_path));
    if (!length || length >= sizeof(short_path)) return;
    destination(target, name);
    file = fopen(target, "w");
    if (!file) return;
    fprintf(file, "%s\n%s\n", path, short_path);
    fclose(file);
}

int main(int argc, char **argv)
{
    char path[MAX_PATH], alternate[MAX_PATH], line[2048], message[100], *p, *arg, *command;
    FILE *recipe;
    OSVERSIONINFOA version;
    DCB config;
    DWORD code, i;
#ifdef _WIN64
    if (argc != 2 || strcmp(argv[1], "elevated")) {
        HINSTANCE rc;
        if (!GetModuleFileNameA(NULL, path, sizeof(path))) return 1;
        rc = ShellExecuteA(NULL, "runas", path, "elevated", NULL, SW_SHOWNORMAL);
        return (INT_PTR)rc <= 32;
    }
#else
    (void)argc;
    (void)argv;
#endif
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    for (i = 0; i < 120; ++i) {
        medium = drive("UPGRADE.INI");
        output = drive("UPGOUT.TAG");
        if (medium && output) break;
        Sleep(1000);
    }
    if (!medium || !output) return 1;
    version.dwOSVersionInfoSize = sizeof(version);
    if (!GetVersionExA(&version) || !GetWindowsDirectoryA(windows, sizeof(windows))) return 1;
    nine = version.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS;
    sprintf(path, "%c:\\UPGRADE.INI", medium);
    recipe = fopen(path, "r");
    if (!recipe) return 1;
    serial = CreateFileA("COM1", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (serial == INVALID_HANDLE_VALUE) {
        fclose(recipe);
        return 1;
    }
    ZeroMemory(&config, sizeof(config));
    config.DCBlength = sizeof(config);
    if (GetCommState(serial, &config)) {
        config.BaudRate = CBR_115200;
        SetCommState(serial, &config);
    }
    if (!fgets(line, sizeof(line), recipe) || strcmp(line, "probe 2\n")) {
        fclose(recipe);
        say("unsupported recipe protocol");
        CloseHandle(serial);
        return 1;
    }
    say("probe 2");
    while (fgets(line, sizeof(line), recipe)) {
        line[strcspn(line, "\r\n")] = 0;
        p = strchr(line, ' ');
        if (!p) break;
        *p = 0;
        arg = p + 1;
        if (!strcmp(line, "say")) say(arg);
        else if (!strcmp(line, "sleep")) Sleep(1000 * atoi(arg));
        else if (!strcmp(line, "cwd")) {
            sprintf(path, "%c:\\%s", medium, arg);
            if (!SetCurrentDirectoryA(path)) break;
        } else if (!strcmp(line, "bind") || !strcmp(line, "manual-bind")) {
            p = strchr(arg, ' ');
            if (!p) break;
            *p++ = 0;
            if (*p == '@') *p = medium;
            sprintf(message, "attempt %s %s", line, arg);
            say(message);
            code = (DWORD)bind_previous(arg, p, !strcmp(line, "manual-bind"));
            sprintf(message, "previous bind %s %lu", arg, code);
            say(message);
        }
        else if (!strcmp(line, "snapshot")) {
            /* A device can leave while the list is read. Read it again. */
            for (i = 0; !(code = (DWORD)snapshot(*arg)) && i < 5; ++i) Sleep(10000);
            if (!code) break;
        } else if (!strcmp(line, "uas-state")) {
            if (!nine || (strcmp(arg, "read") && strcmp(arg, "wait"))) break;
            uas_state(!strcmp(arg, "wait"));
        } else if (!strcmp(line, "inbox")) {
            if (!no_rdc_uas()) break;
        } else if (!strcmp(line, "pending")) {
            if (!pending(*arg)) break;
        } else if (!strcmp(line, "media-path")) {
            p = strchr(arg, ' ');
            if (!p) break;
            *p++ = 0;
            media_path(arg, p);
        } else if (!strcmp(line, "disk")) {
            p = strchr(arg, ' ');
            if (!p) break;
            *p++ = 0;
            if (!read_disk(arg, *p)) break;
        } else if (!strcmp(line, "install-idle")) {
            p = strchr(arg, ' ');
            if (!p) break;
            install_idle((unsigned)atoi(arg), (unsigned)atoi(p + 1));
        } else if (!strcmp(line, "keyboard")) keyboard();
        else if (!strcmp(line, "exec")) {
            command = strchr(arg, ' ');
            if (!command) break;
            *command++ = 0;
            for (p = command; *p; ++p) if (*p == '@') *p = medium;
            code = execute(command, arg);
            sprintf(message, "exit %s %lu", arg, code);
            say(message);
            if (code == 999) break;
        } else if (!strcmp(line, "serial-port")) {
            if (strcmp(arg, "open") && (!nine || strcmp(arg, "removed"))) break;
            if (!strcmp(arg, "open")) {
                sprintf(message, "exit SEROPEN.TXT %u", serial_port(0));
            } else {
                sprintf(message, "exit SERGONE.TXT %u", serial_port(1));
            }
            say(message);
        } else if (!strcmp(line, "save")) {
            command = strchr(arg, ' ');
            if (!command) break;
            *command++ = 0;
            destination(alternate, arg);
            if (!CopyFileA(command, alternate, FALSE)) say("file missing");
        } else if (!strcmp(line, "off")) {
            fclose(recipe);
            say(arg);
            shutdown_guest();
            CloseHandle(serial);
            return 0;
        } else break;
    }
    fclose(recipe);
    say("recipe stopped");
    CloseHandle(serial);
    return 1;
}
