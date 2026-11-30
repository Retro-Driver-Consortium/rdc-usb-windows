/* Check the guest keyboard caption and run the storage gate against a
 * scripted Configuration Manager tree, registry, and volume. */
#include <windows.h>
#include <setupapi.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static HMODULE WINAPI gate_library(LPCSTR name);
static FARPROC WINAPI gate_proc(HMODULE module, LPCSTR name);
static LSTATUS WINAPI gate_open_key(HKEY root, LPCSTR path, DWORD options,
                                    REGSAM access, PHKEY result);
static LSTATUS WINAPI gate_query(HKEY key, LPCSTR name, LPDWORD reserved,
                                 LPDWORD type, LPBYTE data, LPDWORD size);
static LSTATUS WINAPI gate_close_key(HKEY key);
static BOOL WINAPI gate_windows(WNDENUMPROC callback, LPARAM context);
static BOOL WINAPI gate_visible(HWND window);
static int WINAPI gate_title(HWND window, LPSTR text, int size);
static HANDLE WINAPI gate_open_file(LPCSTR name, DWORD access, DWORD share,
                                    LPSECURITY_ATTRIBUTES attrs, DWORD create,
                                    DWORD flags, HANDLE template_file);
static BOOL WINAPI gate_read_file(HANDLE file, LPVOID buffer, DWORD size,
                                  LPDWORD read, LPOVERLAPPED overlapped);
static BOOL WINAPI gate_close_file(HANDLE file);
static DWORD WINAPI gate_clock(void);
static void WINAPI gate_sleep(DWORD delay);

#define LoadLibraryA gate_library
#define GetProcAddress gate_proc
#define RegOpenKeyExA gate_open_key
#define RegQueryValueExA gate_query
#define RegCloseKey gate_close_key
#define EnumWindows gate_windows
#define IsWindowVisible gate_visible
#define GetWindowTextA gate_title
#define CreateFileA gate_open_file
#define ReadFile gate_read_file
#define CloseHandle gate_close_file
#define GetTickCount gate_clock
#define Sleep gate_sleep
#define main e0cm_main
#include "../guest/e0cm.c"
#undef main

enum { ROOT = 1, HID, USB, PORT, DISK, EXTRA, NODE_COUNT };
static const char *const composite_id[] = {
    NULL, "USB\\RDCUXHCI_COMPOSITE&VID_46F4&PID_FF01\\E0STICK0001",
    "USB\\VID_46F4&PID_FF01&MI_01\\E0STICK0001&01",
    "USB\\VID_46F4&PID_FF01&MI_00\\E0STICK0001&00",
    "RDCUMS\\GENDISK\\UNIT", "ESDI\\DISK\\UNIT", "USB\\UNRELATED"
};
static const char *const fallback_id[] = {
    NULL, NULL, NULL, "USB\\VID_174C&PID_5106\\E0STICK0001&BOT",
    "USBSTOR\\DISK\\UNIT", "SCSI\\DISK\\UNIT", "USB\\UNRELATED"
};
static const char *ids[NODE_COUNT];
static DEVINST parent[NODE_COUNT];
static const char *const keys[] = {
    NULL, "USB\\0002", "HID\\0000", "USB\\0004", "Storage\\0000",
    "DiskDrive\\0003", NULL
};
static const char *usb_driver, *port_driver, *setup_title;
static DEVINST problem_node, stopped_node, unloaded_node, missing_enum_link, missing_class;
static int volume_f, volume_g, reads, change_reads, open_keys, open_files, invisible;
static DWORD ticks;

static void reset_gate(int composite)
{
    memcpy(ids, composite ? composite_id : fallback_id, sizeof(ids));
    memset(parent, 0, sizeof(parent));
    if (composite)
        parent[HID] = parent[USB] = ROOT;
    parent[PORT] = USB;
    parent[DISK] = PORT;
    usb_driver = composite ? "RDCUMSC.SYS" : "USBSTOR.SYS";
    port_driver = composite ? "RDCUMSIO.PDR" : "USBMPHLP.PDR";
    setup_title = NULL;
    problem_node = stopped_node = unloaded_node = missing_enum_link = missing_class = 0;
    volume_f = 1;
    volume_g = reads = change_reads = invisible = 0;
    ticks = 0;
    assert(open_keys == 0 && open_files == 0);
}

static CONFIGRET WINAPI locate(DEVINST *node, char *id, ULONG flags)
{
    DEVINST i;
    assert(flags == CM_LOCATE_DEVNODE_NORMAL);
    assert(id != NULL);
    for (i = ROOT; i < NODE_COUNT; i++) {
        if (ids[i] && strcmp(ids[i], id) == 0) {
            *node = i;
            return CR_SUCCESS;
        }
    }
    return 1;
}

static CONFIGRET WINAPI children(DEVINST *node, DEVINST dn, ULONG flags)
{
    DEVINST i;
    assert(flags == 0);
    for (i = ROOT; i < NODE_COUNT; i++) {
        if (parent[i] == dn) {
            *node = i;
            return CR_SUCCESS;
        }
    }
    return 1;
}

static CONFIGRET WINAPI sibling(DEVINST *node, DEVINST dn, ULONG flags)
{
    DEVINST i;
    assert(flags == 0);
    for (i = dn + 1; i < NODE_COUNT; i++) {
        if (parent[i] == parent[dn]) {
            *node = i;
            return CR_SUCCESS;
        }
    }
    return 1;
}

static CONFIGRET WINAPI instance_id(DEVINST dn, char *text, ULONG size, ULONG flags)
{
    assert(ids[dn] && strlen(ids[dn]) < size && flags == 0);
    strcpy(text, ids[dn]);
    return CR_SUCCESS;
}

static CONFIGRET WINAPI status(ULONG *bits, ULONG *problem, DEVINST dn, ULONG flags)
{
    assert(flags == 0);
    *bits = (dn == stopped_node ? 0 : 0x08) | (dn == unloaded_node ? 0 : 0x02);
    if (dn == DISK && change_reads && reads % 2)
        *bits |= 0x80;
    *problem = dn == problem_node ? 2 : 0;
    return CR_SUCCESS;
}

static HMODULE WINAPI gate_library(LPCSTR name)
{
    return strcmp(name, "CFGMGR32.DLL") == 0 ? (HMODULE)1 : NULL;
}

static FARPROC WINAPI gate_proc(HMODULE module, LPCSTR name)
{
    assert(module == (HMODULE)1);
    if (!strcmp(name, "CM_Locate_DevNodeA")) return (FARPROC)locate;
    if (!strcmp(name, "CM_Get_Child")) return (FARPROC)children;
    if (!strcmp(name, "CM_Get_Sibling")) return (FARPROC)sibling;
    if (!strcmp(name, "CM_Get_Device_IDA")) return (FARPROC)instance_id;
    if (!strcmp(name, "CM_Get_DevNode_Status")) return (FARPROC)status;
    return NULL;
}

static LSTATUS WINAPI gate_open_key(HKEY root, LPCSTR path, DWORD options,
                                    REGSAM access, PHKEY result)
{
    static const char enum_prefix[] = "Enum\\";
    static const char class_prefix[] = "System\\CurrentControlSet\\Services\\Class\\";
    DEVINST dn;
    assert(root == HKEY_LOCAL_MACHINE && options == 0 && access == KEY_QUERY_VALUE);
    for (dn = ROOT; dn < EXTRA; dn++) {
        if (ids[dn] && strncmp(path, enum_prefix, sizeof(enum_prefix) - 1) == 0 &&
            strcmp(path + sizeof(enum_prefix) - 1, ids[dn]) == 0) {
            *result = (HKEY)(ULONG_PTR)dn;
            open_keys++;
            return ERROR_SUCCESS;
        }
        if (dn != missing_class && strncmp(path, class_prefix, sizeof(class_prefix) - 1) == 0 &&
            strcmp(path + sizeof(class_prefix) - 1, keys[dn]) == 0) {
            *result = (HKEY)(ULONG_PTR)(NODE_COUNT + dn);
            open_keys++;
            return ERROR_SUCCESS;
        }
    }
    return ERROR_FILE_NOT_FOUND;
}

static LSTATUS WINAPI gate_query(HKEY key, LPCSTR name, LPDWORD reserved,
                                 LPDWORD type, LPBYTE data, LPDWORD size)
{
    ULONG_PTR slot = (ULONG_PTR)key;
    const char *value = NULL;
    assert(reserved == NULL);
    if (slot < NODE_COUNT && slot != missing_enum_link && !strcmp(name, "Driver"))
        value = keys[slot];
    if (slot == NODE_COUNT + USB && !strcmp(name, "NTMPDriver"))
        value = usb_driver;
    if (slot == NODE_COUNT + PORT && !strcmp(name, "PortDriver"))
        value = port_driver;
    if (!value)
        return ERROR_FILE_NOT_FOUND;
    assert(strlen(value) < *size);
    *type = REG_SZ;
    *size = (DWORD)strlen(value) + 1;
    memcpy(data, value, *size);
    return ERROR_SUCCESS;
}

static LSTATUS WINAPI gate_close_key(HKEY key)
{
    assert(key && open_keys == 1);
    open_keys--;
    return ERROR_SUCCESS;
}

static BOOL WINAPI gate_windows(WNDENUMPROC callback, LPARAM context)
{
    reads++;
    return !setup_title || callback((HWND)1, context);
}

static BOOL WINAPI gate_visible(HWND window)
{
    assert(window == (HWND)1);
    return !invisible;
}

static int WINAPI gate_title(HWND window, LPSTR text, int size)
{
    assert(window == (HWND)1 && strlen(setup_title) < (size_t)size);
    strcpy(text, setup_title);
    return (int)strlen(text);
}

static HANDLE WINAPI gate_open_file(LPCSTR name, DWORD access, DWORD share,
                                    LPSECURITY_ATTRIBUTES attrs, DWORD create,
                                    DWORD flags, HANDLE template_file)
{
    assert(access == GENERIC_READ && share == (FILE_SHARE_READ | FILE_SHARE_WRITE));
    assert(!attrs && create == OPEN_EXISTING && flags == FILE_ATTRIBUTE_NORMAL && !template_file);
    assert(name[0] >= 'D' && name[0] <= 'N' && !strcmp(name + 1, ":\\TESTDATA.BIN"));
    if ((name[0] == 'F' && volume_f) || (name[0] == 'G' && volume_g)) {
        open_files++;
        return (HANDLE)(ULONG_PTR)name[0];
    }
    return INVALID_HANDLE_VALUE;
}

static BOOL WINAPI gate_read_file(HANDLE file, LPVOID buffer, DWORD size,
                                  LPDWORD read, LPOVERLAPPED overlapped)
{
    assert(size == 1 && !overlapped);
    *(char *)buffer = 'x';
    *read = file == (HANDLE)'F' && volume_f == 2 ? 0 : 1;
    return TRUE;
}

static BOOL WINAPI gate_close_file(HANDLE file)
{
    if (file == (HANDLE)'F' || file == (HANDLE)'G') {
        assert(open_files == 1);
        open_files--;
    }
    return TRUE;
}

static DWORD WINAPI gate_clock(void) { return ticks; }
static void WINAPI gate_sleep(DWORD delay) { ticks += delay; }

static void expect_read(int composite, const char *pending)
{
    struct nx_snapshot sample;
    const char *result;
    memset(&sample, 0, sizeof(sample));
    result = nx_read(composite, &sample);
    assert(pending ? result && !strcmp(result, pending) : !result && sample.letter == 'F');
    if (!pending) {
        assert(!strcmp(sample.node[NX_USB].file, usb_driver));
        assert(!strcmp(sample.node[NX_PORT].file, port_driver));
    }
    assert(open_keys == 0 && open_files == 0);
}

int main(int argc, char **argv)
{
    char text[32];
    FILE *batch;
    char *guest_argv[] = { "E0CM", "nusbmx-storage-ready", "fallback", NULL, NULL };
    char *short_argv[] = { "E0CM", "nusbmx-storage-ready", "fallback", NULL };
    assert(argc == 2);
    guest_argv[3] = argv[1];
    assert(key_caption_matches("Composite keyboard"));
    assert(key_caption_matches("VBScript: Composite keyboard"));
    assert(!key_caption_matches("VBScript: Other prompt"));
    assert(!key_caption_matches("VBScript: Composite keyboardx"));
    assert(load_cm());
    reset_gate(1);
    expect_read(1, NULL);
    setup_title = "Add New Hardware Wizard";
    expect_read(1, "setup dialog still visible");
    invisible = 1;
    expect_read(1, NULL);
    reset_gate(1);
    ids[HID] = "USB\\VID_46F4&PID_FF01&MI_01\\E0STICK0001&00";
    expect_read(1, "HID interface not started or class key unread");
    reset_gate(1);
    ids[USB] = "USB\\VID_46F4&PID_FF01&MI_00\\E0STICK0001&01";
    expect_read(1, "storage interface missing under composite parent");
    reset_gate(1);
    stopped_node = HID;
    expect_read(1, "HID interface not started or class key unread");
    reset_gate(1);
    unloaded_node = USB;
    expect_read(1, "USB storage node not started or driver unread");
    reset_gate(1);
    problem_node = USB;
    expect_read(1, "USB storage node not started or driver unread");
    problem_node = 0;
    missing_enum_link = USB;
    expect_read(1, "USB storage node not started or driver unread");
    missing_enum_link = 0;
    missing_class = DISK;
    expect_read(1, "disk not started under port node or class key unread");
    reset_gate(1);
    usb_driver = NULL;
    expect_read(1, "USB storage node not started or driver unread");
    reset_gate(1);
    port_driver = NULL;
    expect_read(1, "port node not started under USB storage or driver unread");

    reset_gate(0);
    expect_read(0, NULL);
    ids[USB] = "USB\\VID_174C&PID_5106\\E0STICK0001";
    expect_read(0, "StoreJet BOT instance missing");
    reset_gate(0);
    parent[DISK] = USB;
    expect_read(0, "disk not started under port node or class key unread");
    reset_gate(0);
    ids[EXTRA] = "USBSTOR\\OTHER\\UNIT";
    parent[EXTRA] = USB;
    expect_read(0, "port node not started under USB storage or driver unread");
    reset_gate(0);
    volume_f = 2;
    expect_read(0, "test volume not readable");
    volume_f = volume_g = 1;
    expect_read(0, "more than one volume has TESTDATA.BIN");

    reset_gate(0);
    assert(e0cm_main(3, short_argv) == 1);
    assert(ticks == 0 && reads == 0);
    change_reads = 1;
    assert(e0cm_main(4, guest_argv) == 2);
    assert(ticks == 600000UL && reads == 120);
    assert(fopen(argv[1], "rt") == NULL);
    reset_gate(1);
    guest_argv[2] = "composite";
    assert(e0cm_main(4, guest_argv) == 0);
    assert(ticks == 5000UL && reads == 2);
    batch = fopen(argv[1], "rt");
    assert(batch && fgets(text, sizeof(text), batch) && !strcmp(text, "@set XS=F\n"));
    assert(fgets(text, sizeof(text), batch) == NULL && fclose(batch) == 0);
    assert(remove(argv[1]) == 0);
    puts("PASS guest readiness gates with scripted host inputs");
    return 0;
}
