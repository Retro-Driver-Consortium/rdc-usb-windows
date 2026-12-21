#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARDS "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards"

typedef struct {
    char path[300];
    HKEY root;
    int controller;
} FAKE_KEY;

typedef struct {
    FAKE_KEY *key;
    char name[64];
    DWORD type;
    DWORD size;
    BYTE data[384];
} FAKE_VALUE;

static FAKE_KEY keys[80];
static FAKE_VALUE values[3072];
static int keyCount, valueCount, writes, checks, failures;
static char saved[512 * 1024];
static size_t savedLen;
static int failInputWrite;
static const char *deniedKey;
static const char *deniedCardValue;
static int failCardEnum;
static char savedPath[MAX_PATH];
static int outputHandle;

#define CHECK(test) do { \
    checks++; \
    if (!(test)) { \
        printf("FAIL line %d: %s\n", __LINE__, #test); \
        failures++; \
    } \
} while (0)

static FAKE_KEY *find_key_at(HKEY root, const char *path, int create)
{
    int i;
    for (i = 0; i < keyCount; i++) {
        if (keys[i].root == root && lstrcmpiA(keys[i].path, path) == 0) {
            return &keys[i];
        }
    }
    if (!create) {
        return NULL;
    }
    if (keyCount == sizeof(keys) / sizeof(keys[0]) ||
        strlen(path) >= sizeof(keys[0].path)) {
        abort();
    }
    keys[keyCount].root = root;
    strcpy(keys[keyCount].path, path);
    return &keys[keyCount++];
}

static FAKE_KEY *find_key(const char *path, int create)
{
    return find_key_at(HKEY_LOCAL_MACHINE, path, create);
}

static FAKE_VALUE *find_value(FAKE_KEY *key, const char *name)
{
    int i;
    for (i = 0; i < valueCount; i++) {
        if (values[i].key == key && lstrcmpiA(values[i].name, name) == 0) {
            return &values[i];
        }
    }
    return NULL;
}

static LONG fake_open(HKEY root, LPCSTR path, DWORD reserved, REGSAM access,
                      PHKEY out)
{
    (void)reserved;
    (void)access;
    CHECK(root == HKEY_LOCAL_MACHINE || root == HKEY_CURRENT_USER);
    if (deniedKey != NULL && lstrcmpiA(path, deniedKey) == 0) {
        return ERROR_ACCESS_DENIED;
    }
    *out = (HKEY)find_key_at(root, path, 0);
    return *out == NULL ? ERROR_FILE_NOT_FOUND : ERROR_SUCCESS;
}

static LONG fake_create(HKEY root, LPCSTR path, DWORD reserved, LPSTR cls,
                        DWORD opts, REGSAM access, LPSECURITY_ATTRIBUTES sa,
                        PHKEY out, LPDWORD disp)
{
    (void)cls;
    (void)opts;
    (void)sa;
    (void)disp;
    find_key_at(root, path, 1);
    return fake_open(root, path, reserved, access, out);
}

static LONG fake_close_key(HKEY key)
{
    (void)key;
    return ERROR_SUCCESS;
}

static LONG fake_enum(HKEY key, DWORD index, LPSTR name, DWORD cap)
{
    if (lstrcmpiA(((FAKE_KEY *)key)->path, CARDS) != 0) {
        return ERROR_NO_MORE_ITEMS;
    }
    if (index == 1 && failCardEnum) {
        return ERROR_ACCESS_DENIED;
    }
    if (index > 1 || (index == 1 && find_key(CARDS "\\2", 0) == NULL)) {
        return ERROR_NO_MORE_ITEMS;
    }
    if (cap < 2) {
        return ERROR_MORE_DATA;
    }
    strcpy(name, index == 0 ? "1" : "2");
    return ERROR_SUCCESS;
}

static LONG fake_enum_value(HKEY key, DWORD index, LPSTR name, LPDWORD cap,
                            LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
{
    int i;

    (void)reserved;
    (void)type;
    (void)data;
    (void)size;
    for (i = 0; i < valueCount; i++) {
        if (values[i].key == (FAKE_KEY *)key && index-- == 0) {
            if (strlen(values[i].name) >= *cap) {
                return ERROR_MORE_DATA;
            }
            strcpy(name, values[i].name);
            *cap = (DWORD)strlen(name);
            return ERROR_SUCCESS;
        }
    }
    return ERROR_NO_MORE_ITEMS;
}

static LONG fake_query(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type,
                       LPBYTE data, LPDWORD size)
{
    FAKE_KEY *k = (FAKE_KEY *)key;
    FAKE_VALUE *value = find_value(k, name);
    DWORD number = 4294967295UL;
    DWORD n;
    const BYTE *src;

    (void)reserved;
    if (deniedCardValue != NULL && lstrcmpiA(k->path, CARDS "\\2") == 0 &&
        lstrcmpiA(name, deniedCardValue) == 0) {
        return ERROR_ACCESS_DENIED;
    }
    if (value != NULL) {
        if (type != NULL) {
            *type = value->type;
        }
        n = value->size;
        src = value->data;
    } else if (k->controller && (strncmp(name, "RdcUsbQemu", 10) == 0 ||
                                 strcmp(name, "RdcUsbXhciUasMapPump") == 0)) {
        if (type != NULL) {
            *type = REG_DWORD;
        }
        n = sizeof(number);
        src = (const BYTE *)&number;
    } else {
        return ERROR_FILE_NOT_FOUND;
    }
    if (data != NULL && *size < n) {
        *size = n;
        return ERROR_MORE_DATA;
    }
    *size = n;
    if (data != NULL) {
        memcpy(data, src, n);
    }
    return ERROR_SUCCESS;
}

static LONG fake_set(HKEY key, LPCSTR name, DWORD reserved, DWORD type,
                     const BYTE *data, DWORD n)
{
    FAKE_VALUE *value = find_value((FAKE_KEY *)key, name);

    (void)reserved;
    if (value == NULL) {
        if (valueCount == sizeof(values) / sizeof(values[0])) {
            abort();
        }
        value = &values[valueCount++];
        value->key = (FAKE_KEY *)key;
        strcpy(value->name, name);
    }
    if (n > sizeof(value->data)) {
        abort();
    }
    value->type = type;
    value->size = n;
    memcpy(value->data, data, n);
    writes++;
    return ERROR_SUCCESS;
}

static LONG fake_delete(HKEY key, LPCSTR name)
{
    FAKE_VALUE *value = find_value((FAKE_KEY *)key, name);
    if (value == NULL) {
        return ERROR_FILE_NOT_FOUND;
    }
    *value = values[--valueCount];
    writes++;
    return ERROR_SUCCESS;
}

static HANDLE fake_file(LPCSTR path, DWORD access, DWORD share,
                        LPSECURITY_ATTRIBUTES sa, DWORD disposition,
                        DWORD attrs, HANDLE templateFile)
{
    (void)access;
    (void)share;
    (void)sa;
    (void)disposition;
    (void)attrs;
    (void)templateFile;
    CHECK(strlen(path) < sizeof(savedPath));
    lstrcpynA(savedPath, path, sizeof(savedPath));
    savedLen = 0;
    saved[0] = '\0';
    return &outputHandle;
}

static BOOL fake_write(HANDLE file, LPCVOID src, DWORD n, LPDWORD done,
                       LPOVERLAPPED async)
{
    const char *bytes = (const char *)src;
    (void)async;
    CHECK(file == &outputHandle);
    if (n >= sizeof(saved) - savedLen ||
        (failInputWrite && n >= 10 && memcmp(bytes, "    RdcUsb", 10) == 0)) {
        *done = 0;
        return FALSE;
    }
    memcpy(saved + savedLen, bytes, n);
    savedLen += n;
    saved[savedLen] = '\0';
    *done = n;
    return TRUE;
}

static BOOL fake_close(HANDLE file)
{
    CHECK(file == &outputHandle);
    return TRUE;
}

static DWORD fake_temp(DWORD cap, LPSTR path)
{
    (void)cap;
    (void)path;
    return 0;
}

static FARPROC fake_proc(HMODULE mod, LPCSTR name)
{
    (void)mod;
    (void)name;
    return NULL;
}

static HANDLE fake_mutex(DWORD access, BOOL inherit, LPCSTR name)
{
    (void)access;
    (void)inherit;
    (void)name;
    return NULL;
}

/* Exercise the Windows adapter without touching the real registry or files. */
#define RegOpenKeyExA fake_open
#define RegCreateKeyExA fake_create
#define RegCloseKey fake_close_key
#define RegEnumKeyA fake_enum
#define RegEnumValueA fake_enum_value
#define RegQueryValueExA fake_query
#define RegSetValueExA fake_set
#define RegDeleteValueA fake_delete
#define CreateFileA fake_file
#define WriteFile fake_write
#define CloseHandle fake_close
#define FlushFileBuffers fake_close
#define GetTempPathA fake_temp
#define GetProcAddress fake_proc
#define OpenMutexA fake_mutex
#include "../tree/rdcutree.c"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
/* A console test of the window program's code: /OPT:NOREF keeps the
 * functions the test never calls, so their references into the window
 * libraries stay. */
#pragma comment(linker, "/SUBSYSTEM:CONSOLE")
#pragma comment(linker, "/OPT:NOREF")

static void seed(const char *path, const char *name, DWORD type,
                 const void *data, DWORD n)
{
    fake_set((HKEY)find_key(path, 1), name, 0, type, (const BYTE *)data, n);
    writes--;
}

static void seed_number(const char *path, const char *name, DWORD value)
{
    seed(path, name, REG_DWORD, &value, sizeof(value));
}

static void seed_text(const char *path, const char *name, const char *value)
{
    seed(path, name, REG_SZ, value, (DWORD)strlen(value) + 1);
}

static void assert_value(const char *path, const char *name, DWORD type,
                         const void *data, DWORD n)
{
    FAKE_VALUE *v = find_value(find_key(path, 0), name);
    CHECK(v != NULL && v->type == type && v->size == n &&
          memcmp(v->data, data, n) == 0);
}

static void init_fixture(int nt, int major, int minor)
{
    static DNODE nodes[TR_MAX_CTRL + 4];

    memset(nodes, 0, sizeof(nodes));
    memset(keys, 0, sizeof(keys));
    memset(&gw, 0, sizeof(gw));
    gw.N = nodes;
    keyCount = valueCount = writes = 0;
    failInputWrite = 0;
    deniedKey = NULL;
    deniedCardValue = NULL;
    failCardEnum = 0;
    savedLen = 0;
    memset(&api, 0, sizeof(api));
    envNt = nt;
    envMajor = major;
    envMinor = minor;
}

static DNODE *add_device(const char *service, const char *id, const char *driver)
{
    DNODE *node = &gw.N[gw.Count++];
    strcpy(node->Service, service);
    strcpy(node->Id, id);
    strcpy(node->Driver, driver);
    return node;
}

static TR_WCM hosted;

static DWORD WINAPI fixture_id(DWORD dn, char *id, ULONG len, ULONG flags)
{
    (void)flags;
    lstrcpynA(id, hosted.N[dn].Id, len);
    return TR_CR_SUCCESS;
}

static DWORD WINAPI fixture_status(ULONG *status, ULONG *problem, DWORD dn,
                                    ULONG flags)
{
    (void)flags;
    *status = tr_wcm_status(&hosted.N[dn], problem);
    return TR_CR_SUCCESS;
}

static DWORD WINAPI fixture_property(DWORD dn, ULONG prop, ULONG *type,
                                      void *buf, ULONG *len, ULONG flags)
{
    const TR_WCM_NODE *node = &hosted.N[dn];
    const char *value = NULL;
    (void)flags;

    if (envNt && prop == TR_CM_DRP_DRIVER) value = node->PciKey;
    if (envNt && prop == TR_CM_DRP_SERVICE) value = node->Service;
    if (envNt && prop == TR_CM_DRP_HARDWAREID) value = node->DevId;
    if (value == NULL || *value == '\0') {
        return TR_CR_NO_SUCH_VALUE;
    }
    CHECK(strlen(value) + 2 <= *len);
    *len = (ULONG)strlen(value) + 1;
    *type = REG_SZ;
    memcpy(buf, value, *len);
    return TR_CR_SUCCESS;
}

static void read_hosted(void)
{
    int i;

    gw.Count = 0;
    gw.Bad = hosted.Bad;
    api.DeviceId = fixture_id;
    api.Status = fixture_status;
    api.Property = fixture_property;
    for (i = 0; i < hosted.Count; i++) {
        DNODE *dn = &gw.N[gw.Count++];
        memset(dn, 0, sizeof(*dn));
        dn->Dn = i;
        /* The synthetic root has no Enum entry on Windows 95. */
        if (!dn_read(dn)) {
            CHECK(i == 0 && tr_eq(dn->Id, TR_WCM_ROOT_ID));
        }
    }
}

static void put_word(unsigned char *buf, unsigned long n)
{
    unsigned i;
    for (i = 0; i < 4; i++, n >>= 8) {
        buf[i] = (unsigned char)n;
    }
}

static void stage(TRS_CHANGE *change, const char *name, const char *value)
{
    memset(change, 0, sizeof(*change));
    strcpy(change->Name, name);
    strcpy(change->Value, value);
}

static void check_interrupt(void)
{
    TRS_CHANGE ch[2];
    TRS_SUM sum;
    char msg[1024];
    DWORD result = 2;

    init_fixture(1, 5, 1);
    add_device(tr_level_driver(TR_LV_XHCI98), "PCI\\XHCI", "{XHCI}\\0000");
    add_device(tr_level_driver(TR_LV_XHCICM), "PCI\\CM", "{CM}\\0000");
    seed_number(TR_LV_MACHINE_KEY, "RdcUsbInterruptMode", 0);
    stage(&ch[0], "RdcUsbInterruptMode", "1");
    stage(&ch[1], "cm:RdcUsbInterruptMode", "2");
    CHECK(set_apply(ch, 2, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "conflicting values") != NULL && writes == 0);
    CHECK(set_apply(ch + 1, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    CHECK(writes == 1 && sum.Restart && !sum.CycleAll);
    assert_value(TR_LV_MACHINE_KEY, "RdcUsbInterruptMode", REG_DWORD,
                 &result, sizeof(result));
    /* After an absent machine value is created, the controller change
     * still goes to the controller route checked before the first write. */
    init_fixture(1, 5, 1);
    {
        char controller[300];
        DNODE *node = add_device(tr_level_driver(TR_LV_XHCI98),
                                 "PCI\\XHCI", "{XHCI}\\0000");
        add_device(tr_level_driver(TR_LV_XHCICM), "PCI\\CM", "{CM}\\0000");
        driver_key_path(node, controller, sizeof(controller));
        find_key(controller, 1);
        stage(&ch[0], "cm:RdcUsbInterruptMode", "2");
        stage(&ch[1], "RdcUsbInterruptMode", "1");
        CHECK(set_apply(ch, 2, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
        assert_value(TR_LV_MACHINE_KEY, "RdcUsbInterruptMode", REG_DWORD,
                     &result, sizeof(result));
        result = 1;
        assert_value(controller, "RdcUsbInterruptMode", REG_DWORD,
                     &result, sizeof(result));
    }
}

static void check_windows95(void)
{
    TRS_CHANGE ch, parsed;
    TR_TEXT error;
    static TRS_CHANGE reqChanges[TRS_MAX_CHANGES];
    TRS_SUM sum;
    char msg[1024], net[300], other[300], drive[300], cm[300], req[1024];
    char box[128] = "";
    DNODE *network;
    DNODE *storage;
    DNODE *nhi;
    DWORD result = 1;
    int n = 0;

    init_fixture(0, 4, 0);
    network = add_device("rdcun95", "PCI\\NET", "Net\\0000");
    storage = add_device("rdcumsc", "USB\\DISK", "USB\\0000");
    nhi = add_device(tr_level_driver(TR_LV_XHCICM), "PCI\\CM", "System\\0000");
    strcpy(storage->Compat, "USB\\Class_08&SubClass_06&Prot_62");
    driver_key_path(network, net, sizeof(net));
    driver_key_path(storage, drive, sizeof(drive));
    driver_key_path(nhi, cm, sizeof(cm));
    seed_text(net, "DeviceVxDs", "rdcun95.sys");
    find_key(drive, 1);
    find_key(cm, 1);

    set_env(&setEnv);
    stage(&ch, "RdcUsbNetWaitSeconds", "20");
    tr_text_init(&error, msg, sizeof(msg));
    CHECK(set_request_changes(&ch, 1, reqChanges, &error) == 1);
    CHECK(trs_req_make(reqChanges, 1, req, sizeof(req)));
    strcpy(ch.On, "PCI\\NET");
    CHECK(set_request_changes(&ch, 1, reqChanges, &error) == 1 &&
          tr_eq(reqChanges[0].Drv, "Net\\0000"));
    CHECK(trs_req_parse(req, sizeof(req), &parsed, 1, &n) && n == 1 &&
          tr_eq(parsed.On, "PCI\\NET") && tr_eq(parsed.Drv, "Net\\0000"));
    driver_key_path(add_device("rdcun95", "PCI\\NEW", "Net\\0001"),
                    other, sizeof(other));
    seed_text(other, "DeviceVxDs", "rdcun95.sys");
    strcpy(network->Driver, "Net\\0001");
    CHECK(set_apply(&parsed, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "driver key changed") != NULL && writes == 0);
    strcpy(network->Driver, "Net\\0000");
    CHECK(set_apply(&parsed, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    assert_value(net, "RdcUsbNetWaitSeconds", REG_SZ, "20", sizeof("20"));
    CHECK(writes == 1 && find_value(find_key(other, 0), "RdcUsbNetWaitSeconds") == NULL);

    stage(&ch, "RdcUsbUasNoAtaPassThrough", "1");
    CHECK(set_request_changes(&ch, 1, reqChanges, &error) == 1);
    CHECK(set_apply(reqChanges, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_STEPS);
    assert_value(drive, "RdcUsbUasNoAtaPassThrough", REG_DWORD, &result, sizeof(result));

    add_device("rdcuas", "USB\\NATIVE", "USB\\0001");
    stage(&ch, "RdcUsbUasMaxCommands", "4");
    strcpy(ch.On, storage->Id);
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "The UAS drive") != NULL);

    stage(&ch, "RdcUsbCmNet", "1");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    stage(&ch, "RdcUsbCmNet", "2");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    result = 2;
    assert_value(cm, "RdcUsbCmNet", REG_DWORD, &result, sizeof(result));
    seed_number(SET_HELPER_KEY, "RdcUsbQemuHlprInject", 19);
    seed_number(SET_BOOT_KEY, "RdcUsbBootKeysPending", 73);
    set_snapshot_file("C:\\fake", box, sizeof(box));
    CHECK(strstr(box, "RDCUSET.TXT") != NULL);
    CHECK(strstr(saved, "RdcUsbQemuHlprInject [" SET_HELPER_KEY "]: (REG_DWORD, 4 bytes) 19") != NULL);
    CHECK(strstr(saved, "RdcUsbBootKeysPending") == NULL);
}

static void check_reports(void)
{
    static const char params[] =
        "SYSTEM\\CurrentControlSet\\Services\\RdcuNet7\\Parameters";
    char box[128], msg[1024], path[300], last[400];
    char id[32], driver[32];
    TRS_CHANGE ch;
    TRS_SUM sum;
    DWORD wait = 52, ntWait = 3600;
    int i;

    init_fixture(1, 3, 10);
    seed_number(SET_BOOT_KEY, "RdcUsbBootKeysPending", 73);
    find_key(CARDS, 1);
    seed_text(CARDS "\\1", "ProductName", "RdcuNet31A");
    seed_text(CARDS "\\1", "ServiceName", "RdcuNet7");
    seed_number(params, "RdcUsbNetWaitSeconds", 47);
    seed_number(SET_EHCI_KEY, "RdcUsbEhciSystemOwn", 51);
    stage(&ch, "RdcUsbNetWaitSeconds", "3600");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    assert_value(params, ch.Name, REG_DWORD, &ntWait, sizeof(ntWait));
    stage(&ch, "RdcUsbBootLateWaitS", "52");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    assert_value(SET_BOOT_KEY, "RdcUsbBootLateWaitS", REG_DWORD, &wait, sizeof(wait));

    for (i = 0; i < TR_MAX_CTRL; i++) {
        DNODE *node;
        sprintf(id, "PCI\\XHCI%02d", i);
        sprintf(driver, "Pci.0.%d.%d", i / 8, i % 8);
        node = add_device(tr_level_driver(TR_LV_XHCI98), id, driver);
        driver_key_path(node, path, sizeof(path));
        find_key(path, 1)->controller = 1;
    }
    sprintf(last, "RdcUsbQemuTmrDelayMs [%s]: (REG_DWORD, 4 bytes) 4294967295", path);
    for (i = 0; i < 2; i++) {
        savedLen = 0;
        box[0] = '\0';
        if (i == 0) {
            CHECK(write_report_to(&outputHandle));
        } else {
            set_snapshot_file("C:\\fake", box, sizeof(box));
            CHECK(strstr(box, "RDCUSET.TXT") != NULL);
            CHECK(strcmp(savedPath, "C:\\fake\\RDCUSET.TXT") == 0);
        }
        CHECK(savedLen > 65536 && strstr(saved + 65536, last) != NULL);
        CHECK(strstr(saved, "RdcUsbBootKeysPending [" SET_BOOT_KEY "]: (REG_DWORD, 4 bytes) 73") != NULL);
        CHECK(strstr(saved, "RdcUsbEhciSystemOwn [" SET_EHCI_KEY "]: (REG_DWORD, 4 bytes) 51") != NULL);
        sprintf(last, "RdcUsbNetWaitSeconds [%s]: (REG_DWORD, 4 bytes) 3600", params);
        CHECK(strstr(saved, last) != NULL);
        sprintf(last, "RdcUsbNetWaitSeconds startup wait [%s]: 60 seconds", params);
        CHECK(strstr(saved, last) != NULL);
        CHECK(strstr(saved, last) != NULL);
        sprintf(last, "RdcUsbQemuTmrDelayMs [%s]: (REG_DWORD, 4 bytes) 4294967295", path);
    }
    failInputWrite = 1;
    savedLen = 0;
    CHECK(!write_report_to(&outputHandle));
    box[0] = '\0';
    set_snapshot_file("C:\\fake", box, sizeof(box));
    CHECK(box[0] == '\0');
}

static void check_uas_perf_scope(void)
{
    TRS_CHANGE ch;
    TRS_SUM sum;
    DNODE *node;
    char path[300], msg[1024];
    DWORD enabled = 1;

    init_fixture(1, 5, 1);
    node = add_device(tr_level_driver(TR_LV_XHCI98), "PCI\\XHCI", "{USB}\\0003");
    driver_key_path(node, path, sizeof(path));
    find_key(path, 1);
    stage(&ch, "RdcUsbUasPerf", "1");
    strcpy(ch.On, node->Id);
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    assert_value(path, ch.Name, REG_DWORD, &enabled, sizeof(enabled));
    CHECK(find_key(TR_LV_MACHINE_KEY, 0) == NULL);
}

static void check_legacy_adapter_settings(void)
{
    static const char params[] =
        "SYSTEM\\CurrentControlSet\\Services\\RdcuNet7\\Parameters";
    static const char other[] =
        "SYSTEM\\CurrentControlSet\\Services\\RdcuNet8\\Parameters";
    static TRS_CHANGE pinned[TRS_MAX_CHANGES];
    TRS_CHANGE ch;
    TR_TEXT error;
    TRS_SUM sum;
    DWORD wait = 60;
    char msg[1024];

    init_fixture(1, 4, 0);
    find_key(CARDS, 1);
    seed_text(CARDS "\\1", "ProductName", "RdcuNetA");
    seed_text(CARDS "\\1", "ServiceName", "RdcuNet7");
    seed_number(params, "RdcUsbNetWaitSeconds", 0);
    find_key(other, 1);
    stage(&ch, "RdcUsbNetWaitSeconds", "61");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(writes == 0);
    stage(&ch, "RdcUsbNetWaitSeconds", "60");
    tr_text_init(&error, msg, sizeof(msg));
    CHECK(set_request_changes(&ch, 1, pinned, &error) == 1);
    CHECK(tr_eq(pinned[0].Dest, params) && tr_eq(pinned[0].On, CARDS "\\1"));
    seed_text(CARDS "\\1", "ServiceName", "RdcuNet8");
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(writes == 0);
    seed_text(CARDS "\\1", "ServiceName", "RdcuNet7");
    CHECK(write_report_to(&outputHandle));
    CHECK(strstr(saved, "0 (the driver uses its default, 10)") != NULL);
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    assert_value(params, ch.Name, REG_DWORD, &wait, sizeof(wait));
    CHECK(find_value(find_key(other, 0), ch.Name) == NULL);
}

static DWORD WINAPI fixture_root(PULONG dn, char *id, ULONG flags)
{
    (void)id;
    (void)flags;
    *dn = 0;
    return TR_CR_SUCCESS;
}

static DWORD WINAPI fixture_no_relative(PULONG relative, ULONG dn, ULONG flags)
{
    (void)relative;
    (void)dn;
    (void)flags;
    return TR_CR_NO_SUCH_DEVINST;
}

static void check_incomplete_adapter_scan(void)
{
    static const char first[] =
        "SYSTEM\\CurrentControlSet\\Services\\RdcuNet7\\Parameters";
    static const char second[] =
        "SYSTEM\\CurrentControlSet\\Services\\RdcuNet8\\Parameters";
    TRS_CHANGE ch;
    TRS_SUM sum;
    char msg[1024];
    DWORD wait = 47;
    int i;

    init_fixture(1, 4, 0);
    tr_wcm_parse_tree(&hosted, "", 0, 0);
    read_hosted();
    api.Locate = fixture_root;
    api.Child = fixture_no_relative;
    api.Sibling = fixture_no_relative;
    find_key(CARDS, 1);
    seed_text(CARDS "\\1", "ProductName", "RdcuNetA");
    seed_text(CARDS "\\1", "ServiceName", "RdcuNet7");
    seed_number(first, "RdcUsbNetWaitSeconds", wait);
    seed_text(CARDS "\\2", "ProductName", "RdcuNetA");
    seed_text(CARDS "\\2", "ServiceName", "RdcuNet8");
    seed_number(second, "RdcUsbNetWaitSeconds", wait);
    stage(&ch, "RdcUsbNetWaitSeconds", "60");

    for (i = 0; i < 4; i++) {
        deniedCardValue = i == 0 ? "ProductName" : i == 1 ? "ServiceName" : NULL;
        deniedKey = i == 2 ? second : NULL;
        failCardEnum = i == 3;
        CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
        CHECK(strstr(msg, "adapter list could not be read whole") != NULL);
        CHECK(lvCount[SET_NET] == 1 && tr_eq(setLegacyNet[0].Driver, "RdcuNet7"));
        CHECK(writes == 0);
        CHECK(!set_model_stale(0));
        CHECK(set_model_stale(1));
    }
    assert_value(first, ch.Name, REG_DWORD, &wait, sizeof(wait));
    assert_value(second, ch.Name, REG_DWORD, &wait, sizeof(wait));

    find_key(SET_BOOT_KEY, 1);
    stage(&ch, "RdcUsbBootLateWaitS", "52");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    CHECK(writes == 1);

    failCardEnum = 0;
    seed_text(CARDS "\\2", "ServiceName", "MissingParameters");
    stage(&ch, "RdcUsbNetWaitSeconds", "60");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    CHECK(writes == 2);
}

static int fake_wcm_probe(const char *key)
{
    char path[256];

    sprintf(path, TR_HOST_DEVICES "\\%s", key);
    return set_key_exists(path);
}

static void check_legacy_controller_settings(void)
{
    static const int majors[] = { 3, 3, 3, 4 };
    static const int minors[] = { 10, 50, 51, 0 };
    static const char numeric[] =
        "12 started rdcuehci PCI\\VEN_8086&DEV_24CD [7] \\Device\\WdmPdo7\r\n"
        "  13 started rdcumsc USB\\VID_1234&PID_5678 [A] \\Device\\WdmUsb13\r\n";
    static const char location[] =
        "12 started rdcuehci PCI\\VEN_8086&DEV_24CD [Pci.0.29.7] \\Device\\WdmPdo7\r\n";
    static const char ehciPath[] =
        "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices\\Pci.0.29.7";
    static const char templatePath[] =
        "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuehci"
        "\\AddReg\\PCI#VEN_8086&DEV_24CD\\Driver";
    static const char oldPath[] =
        "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices\\7";
    TRS_CHANGE ch[2];
    static TRS_CHANGE pinned[TRS_MAX_CHANGES];
    TRS_SUM sum;
    TR_TEXT error;
    char msg[1024], now[256];
    unsigned char inventory[76] = { 0 };
    DWORD number;
    int levels[TR_LV_DRIVERS];
    FAKE_VALUE *seeded;
    int i;

    for (i = 0; i < 4; i++) {
        init_fixture(1, majors[i], minors[i]);
        CHECK(tr_wcm_parse_tree(&hosted, "", 0, 0) == 0);
        read_hosted();
        stage(&ch[0], "RdcUsbForceBulkOnly", "1");
        CHECK(find_key(TR_LV_MACHINE_KEY, 0) == NULL);
        CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_STEPS);
        CHECK(sum.Restart && sum.Replug);
        number = 1;
        assert_value(TR_LV_MACHINE_KEY, ch[0].Name, REG_DWORD, &number, sizeof(number));

        stage(&ch[1], "ehci:RdcUsbForceBulkOnly", "0");
        CHECK(set_apply(ch, 2, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
        CHECK(writes == 1);
        CHECK(strstr(msg, "conflicting values") != NULL);
        CHECK(set_apply(&ch[1], 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
        number = 0;
        assert_value(TR_LV_MACHINE_KEY, ch[0].Name, REG_DWORD, &number, sizeof(number));
    }
    init_fixture(1, 4, 0);
    CHECK(tr_wcm_parse_tree(&hosted, "", 0, 0) == 0);
    read_hosted();
    stage(ch, "ehci:RdcUsbInterruptMode", "2");
    tr_text_init(&error, msg, sizeof(msg));
    CHECK(set_request_changes(ch, 1, pinned, &error) == 1);
    CHECK(pinned[0].On[0] == '\0' && tr_eq(pinned[0].Dest, TR_LV_MACHINE_KEY));

    CHECK(tr_wcm_parse_tree(&hosted, numeric, sizeof(numeric) - 1, 0) == 2);
    seed_number(oldPath, "RdcUsbInterruptMode", 1);
    read_hosted();
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "could not confirm every hosted EHCI") != NULL);
    CHECK(writes == 0 && find_key(TR_LV_MACHINE_KEY, 0) == NULL);
    stage(ch, "RdcUsbInterruptMode", "2");
    setRouteNames = 1;
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "could not confirm every hosted EHCI") != NULL);
    strcpy(ch[0].On, gw.N[1].Id);
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "could not confirm every hosted EHCI") != NULL);
    setRouteNames = 0;
    CHECK(writes == 0 && find_key(TR_LV_MACHINE_KEY, 0) == NULL);

    put_word(inventory, sizeof(inventory));
    put_word(inventory + 4, 1);
    put_word(inventory + 8, 32);
    put_word(inventory + 12, 1);
    put_word(inventory + 16, 44);
    put_word(inventory + 24, 28);
    put_word(inventory + 32, 12);
    put_word(inventory + 40, 29);
    put_word(inventory + 44, 7);
    put_word(inventory + 48, 0x8086);
    put_word(inventory + 52, 0x24cd);
    put_word(inventory + 68, 3);
    put_word(inventory + 72, 3);
    tr_wcm_pci_keys(&hosted, inventory, sizeof(inventory), fake_wcm_probe);
    CHECK(hosted.N[1].PciKey[0] == '\0');
    find_key(ehciPath, 1);
    tr_wcm_pci_keys(&hosted, inventory, sizeof(inventory), fake_wcm_probe);
    CHECK(hosted.N[1].PciKey[0] == '\0');
    /* The same inventory on a host with only the location key. */
    strcpy(find_key(oldPath, 0)->path, "Unused numeric key");
    tr_wcm_pci_keys(&hosted, inventory, sizeof(inventory), fake_wcm_probe);
    read_hosted();
    CHECK(tr_eq(gw.N[1].Driver, "Pci.0.29.7"));
    CHECK(gw.N[2].Driver[0] == '\0');
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "restore EHCI installation defaults") != NULL);

    stage(ch, "RdcUsbUasNoAtaPassThrough", "1");
    strcpy(gw.N[2].Compat, "USB\\Class_08&SubClass_06&Prot_62");
    strcpy(ch[0].On, gw.N[2].Id);
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "did not provide the exact driver key") != NULL);
    for (i = 0; i < TR_LV_DRIVERS; i++) {
        levels[i] = -1;
    }
    levels[TR_LV_EHCI] = 2;
    CHECK(lv_set(levels, msg, sizeof(msg)) == INST_EXIT_DONE);
    number = 2;
    assert_value(TR_LV_MACHINE_KEY, "RdcUsbLogVerbosity", REG_DWORD,
                 &number, sizeof(number));
    seed_number(ehciPath, "RdcUsbLogVerbosity", 1);
    seed_number(TR_LV_MACHINE_KEY, "RdcUsbInterruptMode", 2);
    seed_number(templatePath, "RdcUsbInterruptMode", 0);
    seed_number(ehciPath, "RdcUsbInterruptMode", 1);
    set_now(trs_row_find("ehci:RdcUsbInterruptMode"), -1, now, sizeof(now));
    CHECK(now[0] == '1');
    /* Simulate the host copying the model's AddReg DWORD on enumeration. */
    seeded = find_value(find_key(templatePath, 0), "RdcUsbInterruptMode");
    CHECK(seeded != NULL);
    if (seeded != NULL) {
        seed(ehciPath, "RdcUsbInterruptMode", seeded->type, seeded->data, seeded->size);
    }
    set_now(trs_row_find("ehci:RdcUsbInterruptMode"), -1, now, sizeof(now));
    CHECK(now[0] == '0');
    savedLen = 0;
    CHECK(write_report_to(&outputHandle));
    CHECK(strstr(saved, "RdcUsbInterruptMode [" TR_LV_MACHINE_KEY "]: (REG_DWORD, 4 bytes) 2") != NULL);
    CHECK(strstr(saved, "RdcUsbInterruptMode ["
                 "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices\\Pci.0.29.7"
                 "]: (REG_DWORD, 4 bytes) 0") != NULL);
    CHECK(strstr(saved, "RdcUsbLogVerbosity effective [" TR_LV_MACHINE_KEY "]") != NULL);
    CHECK(strstr(saved, "host did not provide the exact driver key") != NULL);
    CHECK(tr_wcm_parse_tree(&hosted, location, sizeof(location) - 1, 0) == 1);
    tr_wcm_pci_keys(&hosted, NULL, 0, NULL);
    read_hosted();
    CHECK(tr_eq(gw.N[1].Driver, "Pci.0.29.7"));
    CHECK(!tr_wcm_pci_key_ok("Pci.0.29.7\\Other"));
    CHECK(!tr_wcm_pci_key_ok("Pci.0.29.8"));
}

static void check_class_settings(void)
{
    TRS_CHANGE ch[2];
    TRS_SUM sum;
    char msg[1024], driver[300], hardware[300], audio[300], expected[500];
    DNODE *pad, *serial, *test, *uas;
    DWORD number;
    BYTE level[8] = { 0 };

    init_fixture(1, 5, 1);
    pad = add_device("rdcupad", "USB\\PAD", "{HID}\\0001");
    serial = add_device("rdcuser", "USB\\SERIAL", "{PORTS}\\0001");
    test = add_device("rdcuuac1", "USB\\TEST", "{MEDIA}\\0001");
    uas = add_device("rdcuas", "USB\\VID_1234&PID_5678\\FIXTURE", "{USB}\\0001");
    strcpy(uas->Hw, "USB\\VID_1234&PID_5678");
    uas->HwBytes = (DWORD)strlen(uas->Hw) + 2;
    set_dev_key_path(uas, expected, sizeof(expected));
    seed_number(expected, "RdcUsbUasDeviceLimit", 65536);
    seed_number("SYSTEM\\CurrentControlSet\\Control\\usbstor\\12345678",
                "MaximumTransferLength", 65536);
    driver_key_path(pad, driver, sizeof(driver));
    set_dev_key_path(pad, hardware, sizeof(hardware));
    driver_key_path(test, audio, sizeof(audio));
    seed_number(driver, "RdcUsbPadDeadzone", 9);
    seed_number(hardware, "RdcUsbPadDeadzone", 17);
    seed(audio, "RdcUsbAudioLevelPFE", REG_BINARY, level, sizeof(level));
    seed_number(INST_TREE_KEY, "QuickSaveSound", 9);
    number = 1;
    fake_set((HKEY)find_key_at(HKEY_CURRENT_USER, INST_TREE_KEY, 1),
             "QuickSaveSound", 0, REG_DWORD, (const BYTE *)&number, sizeof(number));
    writes--;
    seed_number(INST_SILENT_KEY, "08", 1);
    stage(ch, "RdcUsbPadDeadzone", "27");
    strcpy(ch[0].On, pad->Id);
    strcpy(ch[0].Drv, serial->Driver);
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(writes == 0);
    strcpy(ch[0].Drv, pad->Driver);
    stage(&ch[1], "RdcUsbPadDeadzone", "19");
    CHECK(set_apply(ch, 2, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(writes == 0);
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    number = 27;
    assert_value(hardware, ch[0].Name, REG_DWORD, &number, sizeof(number));
    number = 9;
    assert_value(driver, ch[0].Name, REG_DWORD, &number, sizeof(number));
    savedLen = 0;
    failInputWrite = 0;
    CHECK(write_report_to(&outputHandle));
    sprintf(expected, "RdcUsbAudioLevelPFE [%s]: (REG_BINARY, 8 bytes)", audio);
    CHECK(strstr(saved, expected) != NULL);
    CHECK(strstr(saved, "QuickSaveSound [HKCU\\" INST_TREE_KEY "]: (REG_DWORD, 4 bytes) 1") != NULL);
    CHECK(strstr(saved, "08 [" INST_SILENT_KEY "]: (REG_DWORD, 4 bytes) 1") != NULL);
    CHECK(strstr(saved, "MaximumTransferLength "
                        "[SYSTEM\\CurrentControlSet\\Control\\usbstor\\12345678]: (REG_DWORD, 4 bytes) 65536") != NULL);
    CHECK(strstr(saved, "RdcUsbUasDeviceLimit [") != NULL);
    sprintf(expected, "RdcUsbPadDeadzone [%s] %s: 27", hardware, pad->Id);
    CHECK(strstr(saved, expected) != NULL);
}

static void seed_95_node(unsigned char *record, const char *id,
                         const char *hardware, const char *driver,
                         const char *driverPath, const char *image)
{
    char enumPath[128];

    put_word(record, TR_WCM_ST_STARTED);
    strcpy((char *)record + 8, id);
    sprintf(enumPath, "Enum\\%s", id);
    seed_text(enumPath, "HardwareID", hardware);
    seed_text(enumPath, "Driver", driver);
    seed_text(driverPath, "NTMPDriver", image);
}

static void check_95_class(void)
{
    static const char padPath[] = "System\\CurrentControlSet\\Services\\Class\\HIDClass\\0007";
    static const char audioPath[] = "System\\CurrentControlSet\\Services\\Class\\MEDIA\\0004";
    static const char hidPath[] = "System\\CurrentControlSet\\Services\\Class\\HIDClass\\0008";
    static const char hidPath2[] = "System\\CurrentControlSet\\Services\\Class\\HIDClass\\0009";
    static const char padHw[] = "Enum\\USB\\VID_1111&PID_0001\\PAD";
    static unsigned char records[TR_WK_HDR_BYTES + TR_WK_NODE_BYTES * 4];
    static TRS_CHANGE pinned[TRS_MAX_CHANGES];
    TRS_CHANGE ch;
    TR_TEXT error;
    TRS_SUM sum;
    char msg[1024];
    DWORD number;

    init_fixture(0, 4, 0);
    put_word(records, 4);
    put_word(records + 4, sizeof(records));
    seed_95_node(records + TR_WK_HDR_BYTES, "USB\\VID_1111&PID_0001\\PAD",
                  "USB\\VID_1111&PID_0001", "HIDClass\\0007", padPath, "rdcupad.sys");
    seed_95_node(records + TR_WK_HDR_BYTES + TR_WK_NODE_BYTES, "USB\\AUD\\1",
                  "USB\\VID_1111&PID_0002", "MEDIA\\0004", audioPath, "rdcuaud.sys");
    seed_95_node(records + TR_WK_HDR_BYTES + 2 * TR_WK_NODE_BYTES, "USB\\HID\\1",
                  "USB\\VID_1111&PID_0003", "HIDClass\\0008", hidPath, "rdcuhdu.sys");
    seed_95_node(records + TR_WK_HDR_BYTES + 3 * TR_WK_NODE_BYTES, "USB\\HID\\2",
                  "USB\\VID_1111&PID_0004", "HIDClass\\0009", hidPath2, "rdcuhdu.sys");
    CHECK(tr_wcm_parse_nodes(&hosted, records, sizeof(records)) == 4);
    read_hosted();
    seed_number(padPath, "RdcUsbPadDeadzone", 4);
    seed_number(padHw, "RdcUsbPadDeadzone", 6);
    seed_number(audioPath, "RdcUsbAudioUac3", 1);
    seed_number(hidPath, "RdcUsbHidPollMs", 10);
    seed_number(hidPath2, "RdcUsbHidPollMs", 20);
    seed_number(hidPath, "RdcUsbHidTouchHoldTime", 900);
    seed_number(SET_PRINT_KEY, "RdcUsbPrinterResetOnCancel", 0);

    stage(&ch, "RdcUsbPadDeadzone", "17");
    tr_text_init(&error, msg, sizeof(msg));
    CHECK(set_request_changes(&ch, 1, pinned, &error) == 1);
    CHECK(tr_eq(pinned[0].On, "USB\\VID_1111&PID_0001\\PAD") &&
          tr_eq(pinned[0].Dest, padHw));
    CHECK(fake_delete((HKEY)find_key(padHw, 0), ch.Name) == ERROR_SUCCESS);
    writes = 0;
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(writes == 0 && strstr(msg, "destination changed") != NULL);
    seed_number(padHw, "RdcUsbPadDeadzone", 6);
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    number = 17;
    assert_value(padHw, ch.Name, REG_DWORD, &number, sizeof(number));

    stage(&ch, "RdcUsbAudioUac3", "default");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    number = 0;
    assert_value(audioPath, ch.Name, REG_DWORD, &number, sizeof(number));
    CHECK(trs_absent_def(trs_row_find(ch.Name)) == 1);
    stage(&ch, "RdcUsbPrinterResetOnCancel", "1");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_DONE);
    CHECK(!sum.Restart && !sum.Replug);
    stage(&ch, "RdcUsbHidPollMs", "35");
    strcpy(ch.On, "USB\\HID\\2");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "first registering minidriver") != NULL);
    stage(&ch, "RdcUsbHidMouseInterval", "24");
    strcpy(ch.On, "USB\\HID\\1");
    seed_number(hidPath, ch.Name, 12);
    seed_number("Enum\\USB\\HID\\1", ch.Name, 40);
    tr_text_init(&error, msg, sizeof(msg));
    CHECK(set_request_changes(&ch, 1, pinned, &error) == 1);
    CHECK(tr_eq(pinned[0].Dest, "Enum\\USB\\HID\\1"));
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    number = 24;
    assert_value("Enum\\USB\\HID\\1", ch.Name, REG_DWORD, &number, sizeof(number));
    number = 12;
    assert_value(hidPath, ch.Name, REG_DWORD, &number, sizeof(number));
    seed_number("Enum\\USB\\HID\\1", ch.Name, 40);
    seed_number(hidPath2, ch.Name, 9);
    savedLen = 0;
    CHECK(write_report_to(&outputHandle));
    CHECK(strstr(saved, "RdcUsbHidMouseInterval [Enum\\USB\\HID\\1] USB\\HID\\1: 40 (the driver reads it as 32)") != NULL);
    set_snapshot_file("C:\\fake", msg, sizeof(msg));
    CHECK(strstr(saved, "RdcUsbHidMouseInterval [Enum\\USB\\HID\\1] USB\\HID\\1: 40 (the driver reads it as 32)") != NULL);
    CHECK(strstr(saved, "USB\\HID\\2: 9") != NULL);
    stage(&ch, "RdcUsbHidTouchHoldTime", "300");
    strcpy(ch.On, "USB\\HID\\1");
    CHECK(set_apply(&ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_RESTART);
    number = 300;
    assert_value(hidPath, ch.Name, REG_DWORD, &number, sizeof(number));

    savedLen = 0;
    CHECK(write_report_to(&outputHandle));
    CHECK(strstr(saved, "Reader fallback: 1") != NULL);
    CHECK(strstr(saved, hidPath) != NULL && strstr(saved, hidPath2) != NULL);
    CHECK(strstr(saved, "The chosen key and applied interval are unavailable.") != NULL);
}

static void check_usbstor(int nt, int major, int minor)
{
    static const char path[] = "SYSTEM\\CurrentControlSet\\Control\\usbstor\\12345678";
    static TRS_CHANGE pinned[TRS_MAX_CHANGES];
    TRS_CHANGE ch[2];
    TR_TEXT error;
    TRS_SUM sum;
    DNODE *first, *second;
    char msg[1024], now[128];
    DWORD stored = 65535;

    init_fixture(nt, major, minor);
    first = add_device("rdcuas", "USB\\VID_1234&PID_5678\\A", "{USB}\\0001");
    second = add_device("rdcuas", "USB\\VID_1234&PID_5678\\B", "{USB}\\0002");
    strcpy(first->Hw, "USB\\VID_1234&PID_5678&REV_1234");
    strcpy(second->Hw, "USB\\VID_1234&PID_5678");
    first->HwBytes = (DWORD)strlen(first->Hw) + 2;
    second->HwBytes = (DWORD)strlen(second->Hw) + 2;
    stage(&ch[0], "MaximumTransferLength", "65534");
    strcpy(ch[0].On, first->Id);
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    tr_copy(ch[0].Value, "2097121", sizeof(ch[0].Value));
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    tr_copy(ch[0].Value, "65535", sizeof(ch[0].Value));
    stage(&ch[1], "MaximumTransferLength", "2097120");
    strcpy(ch[1].On, second->Id);
    CHECK(set_apply(ch, 2, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "conflicting values") != NULL && writes == 0);
    tr_text_init(&error, msg, sizeof(msg));
    CHECK(set_request_changes(ch, 1, pinned, &error) == 1);
    CHECK(tr_eq(pinned[0].Dest, path));
    strcpy(first->Hw + 17, "5679");
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_REFUSED);
    CHECK(strstr(msg, "destination changed") != NULL && writes == 0);
    strcpy(first->Hw + 17, "5678");
    CHECK(set_apply(pinned, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_STEPS);
    assert_value(path, ch[0].Name, REG_DWORD, &stored, sizeof(stored));
    set_now(trs_row_find(ch[0].Name), -1, now, sizeof(now));
    CHECK(strstr(now, "65536 bytes with bus transfer policy") != NULL);
    strcpy(ch[0].Value, "default");
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_STEPS);
    CHECK(find_value(find_key(path, 0), ch[0].Name) == NULL);
    CHECK(set_apply(ch, 1, msg, sizeof(msg), &sum, NULL) == INST_EXIT_DONE);
}

static void check_settings_stream(void)
{
    char path[300], name[96], box[128];
    char longValue[350];
    const char *end, *last;
    int i, j;
    DWORD number = 0;

    init_fixture(1, 4, 0);
    for (i = 0; i < TR_MAX_CTRL; i++) {
        DNODE *dn;
        sprintf(name, "Pci.0.%d.%d", i / 8, i % 8);
        dn = add_device("rdcuehci", "PCI\\VEN_8086&DEV_24CD", name);
        memset(dn->Desc, 'L', sizeof(dn->Desc) - 14);
        sprintf(dn->Desc + sizeof(dn->Desc) - 14, "controller%02d", i);
        sprintf(path, "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices\\%s",
                name);
        for (j = 0; j < trs_row_count(); j++) {
            const TRS_ROW *row = trs_row_at(j);
            if (row->Tab == TRS_TAB_EHCI) {
                seed_number(path, row->Name, (DWORD)(i & 1));
            }
        }
    }
    memset(longValue, 'L', sizeof(longValue) - 1);
    longValue[sizeof(longValue) - 1] = '\0';
    seed(TR_LV_MACHINE_KEY, "RdcUsbQemuTakeOverHold", REG_BINARY, &number, 4);
    seed("SYSTEM\\CurrentControlSet\\Services\\rdcuehci", "RdcUsbEhciSystemOwn",
         REG_SZ, longValue, sizeof(longValue));
    for (i = 0; i < 2; i++) {
        savedLen = 0;
        box[0] = '\0';
        if (i == 0) {
            CHECK(write_report_to(&outputHandle));
        } else {
            set_snapshot_file("C:\\fake", box, sizeof(box));
            CHECK(box[0] != '\0');
        }
        end = strstr(saved, "Registry inputs");
        last = strstr(saved + 65536, "controller63");
        CHECK(savedLen > 65536 && last != NULL && end != NULL && last < end);
        CHECK(strstr(saved, "(REG_SZ, 350 bytes)") != NULL);
        CHECK(strstr(saved, "(REG_BINARY, 4 bytes)") != NULL);
    }
}

int main(void)
{
    check_legacy_controller_settings();
    check_class_settings();
    check_95_class();
    check_usbstor(1, 5, 1);
    check_usbstor(0, 4, 10);
    check_settings_stream();
    check_interrupt();
    check_windows95();
    check_reports();
    check_uas_perf_scope();
    check_legacy_adapter_settings();
    check_incomplete_adapter_scan();
    printf("test_trset_registry: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
