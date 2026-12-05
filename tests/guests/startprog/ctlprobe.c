/*
 * ctlprobe.exe: reads which controls the older NT Tree can use
 * (design record 0232, section 8). Test code for the startprog rig.
 *
 * Load the DLL before the first pass to distinguish registration during
 * loading from registration by either explicit initialiser. Keep the DLL
 * loaded until all its windows are gone.
 */
#include <windows.h>
#include <commctrl.h>
#include <winver.h>

typedef void (WINAPI *INITCONTROLS)(void);
typedef BOOL (WINAPI *INITCONTROLSEX)(const INITCOMMONCONTROLSEX *);
typedef DWORD (WINAPI *VERSIONSIZE)(LPCSTR, LPDWORD);
typedef BOOL (WINAPI *VERSIONINFO)(LPCSTR, DWORD, DWORD, LPVOID);
typedef BOOL (WINAPI *VERSIONQUERY)(const void *, LPCSTR, LPVOID *, PUINT);

static HANDLE output;
static HINSTANCE instance;

static const char *const classes[] = {
    "SysTreeView32", "SysListView32", "msctls_statusbar32", "SysTabControl32",
    "msctls_progress32", "msctls_trackbar32", "msctls_updown32",
    "ToolbarWindow32", "ListBox", "ComboBox"
};

static void put(const char *line)
{
    DWORD n;
    WriteFile(output, line, lstrlenA(line), &n, NULL);
    WriteFile(output, "\r\n", 2, &n, NULL);
}

static void fileVersion(HMODULE controls, char *version)
{
    char path[MAX_PATH];
    DWORD length, unused, size;
    HMODULE module;
    VERSIONSIZE versionSize;
    VERSIONINFO versionInfo;
    VERSIONQUERY versionQuery;
    HLOCAL data;
    void *value;
    UINT valueSize;
    VS_FIXEDFILEINFO *info;

    lstrcpyA(version, "unavailable");
    /* Read the version resource of the DLL the loader actually chose. */
    length = GetModuleFileNameA(controls, path, sizeof(path));
    if (!length || length >= sizeof(path)) return;
    module = LoadLibraryA("VERSION.DLL");
    if (!module) return;
    versionSize = (VERSIONSIZE)GetProcAddress(module, "GetFileVersionInfoSizeA");
    versionInfo = (VERSIONINFO)GetProcAddress(module, "GetFileVersionInfoA");
    versionQuery = (VERSIONQUERY)GetProcAddress(module, "VerQueryValueA");
    if (versionSize && versionInfo && versionQuery) {
        size = versionSize(path, &unused);
        data = size ? LocalAlloc(LMEM_FIXED, size) : NULL;
        if (data) {
            if (versionInfo(path, 0, size, data) &&
                versionQuery(data, "\\", &value, &valueSize) &&
                valueSize >= sizeof(*info)) {
                info = (VS_FIXEDFILEINFO *)value;
                if (info->dwSignature == VS_FFI_SIGNATURE)
                    wsprintfA(version, "%u.%u.%u.%u",
                              HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS),
                              HIWORD(info->dwFileVersionLS), LOWORD(info->dwFileVersionLS));
            }
            LocalFree(data);
        }
    }
    FreeLibrary(module);
}

static void itemResult(HWND child, const char *name, char *result)
{
    static char text[] = "probe";
    LRESULT inserted;

    /* Static zero initialisation keeps the unused fields clear without CRT calls. */
    if (lstrcmpA(name, "SysTreeView32") == 0) {
        static TVINSERTSTRUCTA item;
        item.hParent = TVI_ROOT;
        item.hInsertAfter = TVI_LAST;
        item.item.mask = TVIF_TEXT;
        item.item.pszText = text;
        inserted = SendMessageA(child, TVM_INSERTITEMA, 0, (LPARAM)&item);
        wsprintfA(result, " TVM_INSERTITEMA=%s result=0x%08lX",
                  inserted ? "ok" : "failed", (DWORD)inserted);
    } else if (lstrcmpA(name, "SysListView32") == 0) {
        static LVITEMA item;
        item.mask = LVIF_TEXT;
        item.pszText = text;
        inserted = SendMessageA(child, LVM_INSERTITEMA, 0, (LPARAM)&item);
        wsprintfA(result, " LVM_INSERTITEMA=%s result=%ld",
                  inserted == -1 ? "failed" : "ok", (LONG)inserted);
    }
}

static void probe(const char *phase)
{
    char line[256], result[80];
    DWORD error, style;
    HWND parent, child;
    unsigned i;
    const char *name;

    /* The built-in Static class gives the controls a parent without registration. */
    SetLastError(0);
    parent = CreateWindowExA(0, "Static", "", WS_POPUP, 0, 0, 200, 150,
                             NULL, NULL, instance, NULL);
    error = GetLastError();
    wsprintfA(line, "PROBE %s parent=%s error=%lu", phase, parent ? "ok" : "failed", error);
    put(line);
    for (i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i) {
        name = classes[i];
        if (!parent) {
            wsprintfA(line, "PROBE %s %s create=skipped", phase, name);
        } else {
            style = WS_CHILD;
            if (lstrcmpA(name, "ComboBox") == 0) style |= CBS_DROPDOWNLIST;
            SetLastError(0);
            child = CreateWindowExA(0, name, "", style, 0, 0, 120, 100,
                                    parent, NULL, instance, NULL);
            error = GetLastError();
            result[0] = 0;
            if (child) itemResult(child, name, result);
            wsprintfA(line, "PROBE %s %s create=%s error=%lu%s", phase, name,
                      child ? "ok" : "failed", error, result);
            if (child) DestroyWindow(child);
        }
        put(line);
    }
    if (parent) DestroyWindow(parent);
}

void mainStart(void)
{
    char line[256], version[32];
    DWORD os, error;
    HMODULE controls;
    INITCONTROLS init = NULL;
    INITCONTROLSEX initEx = NULL;
    FARPROC propertyPage = NULL;
    INITCOMMONCONTROLSEX groups;
    const char *initExport = "missing";
    BOOL ok;

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    instance = GetModuleHandleA(NULL);
    os = GetVersion();
    wsprintfA(line, "PROBE OS version=%u.%u GetVersion=0x%08lX",
              LOBYTE(LOWORD(os)), HIBYTE(LOWORD(os)), os);
    put(line);

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    SetLastError(0);
    controls = LoadLibraryA("COMCTL32.DLL");
    error = GetLastError();
    lstrcpyA(version, "unavailable");
    if (controls) {
        init = (INITCONTROLS)GetProcAddress(controls, "InitCommonControls");
        if (init) {
            initExport = "named";
        } else {
            /* The Tree imports InitCommonControls as ordinal 17 on these systems. */
            init = (INITCONTROLS)GetProcAddress(controls, MAKEINTRESOURCEA(17));
            if (init) initExport = "ordinal17";
        }
        initEx = (INITCONTROLSEX)GetProcAddress(controls, "InitCommonControlsEx");
        propertyPage = GetProcAddress(controls, "CreatePropertySheetPageA");
        fileVersion(controls, version);
    }
    wsprintfA(line, "PROBE COMCTL32 load=%s error=%lu fileVersion=%s exports=%u/3"
              " InitCommonControls=%s InitCommonControlsEx=%s CreatePropertySheetPageA=%s",
              controls ? "ok" : "failed", error, version,
              (init != NULL) + (initEx != NULL) + (propertyPage != NULL),
              initExport, initEx ? "yes" : "no", propertyPage ? "yes" : "no");
    put(line);

    probe("before-init");
    if (init) {
        init();
        probe("after-InitCommonControls");
    }
    if (initEx) {
        groups.dwSize = sizeof(groups);
        groups.dwICC = ICC_WIN95_CLASSES;
        ok = initEx(&groups);
        wsprintfA(line, "PROBE InitCommonControlsEx result=%s", ok ? "ok" : "failed");
        put(line);
        probe("after-InitCommonControlsEx");
    }
    if (controls) FreeLibrary(controls);
    ExitProcess(0);
}
