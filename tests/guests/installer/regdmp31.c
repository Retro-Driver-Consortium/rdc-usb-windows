/* REGEDIT4 export for the NT 3.1 and 3.5 installer rig.
 * Build with build_regdmp31.cmd OUT using RDCU_MSVC6.
 * CL /c /O1 /Zl regdmp31.c
 * LINK /ENTRY:mainCRTStartup /NODEFAULTLIB /SUBSYSTEM:CONSOLE,3.10
 *      /OSVERSION:3.10 regdmp31.obj kernel32.lib advapi32.lib
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct KEY_PATH {
    const struct KEY_PATH *parent;
    const WCHAR *name;
} KEY_PATH;

static HANDLE output;
static HANDLE heap;
static char buffer[4096];
static DWORD used;
static BOOL failed;

static void flush(void)
{
    DWORD written;

    if (!failed && used != 0 &&
        (!WriteFile(output, buffer, used, &written, NULL) || written != used)) {
        failed = TRUE;
    }
    used = 0;
}

static void put(char ch)
{
    if (used == sizeof(buffer)) flush();
    buffer[used++] = ch;
}

static void emit(const char *text)
{
    while (*text != '\0') put(*text++);
}

static void emit_wide(const WCHAR *text, int length)
{
    char *encoded;
    int size, i;

    if (length == 0 || failed) return;
    /* No size query (a NULL output asks for the size on later systems; NT 3.1 and 3.5 may
     * answer 0): two bytes a character is the most the ANSI code page gives. */
    encoded = HeapAlloc(heap, 0, (DWORD)length * 2 + 2);
    if (encoded == NULL) {
        failed = TRUE;
        return;
    }
    size = WideCharToMultiByte(CP_ACP, 0, text, length, encoded, length * 2 + 2, NULL, NULL);
    if (size == 0) {
        failed = TRUE;
    } else {
        for (i = 0; i < size; ++i) put(encoded[i]);
    }
    HeapFree(heap, 0, encoded);
}

static void quoted(const WCHAR *text)
{
    const WCHAR *start = text;

    put('"');
    while (*text != 0) {
        /* Escape before converting to ANSI to keep multibyte characters intact. */
        if (*text == L'\\' || *text == L'"') {
            emit_wide(start, (int)(text - start));
            put('\\');
            put((char)*text);
            start = text + 1;
        }
        ++text;
    }
    emit_wide(start, (int)(text - start));
    put('"');
}

static void hex(DWORD value, int digits)
{
    static const char letters[] = "0123456789abcdef";

    while (digits-- > 0) put(letters[(value >> (digits * 4)) & 15]);
}

static int hex_digits(DWORD value)
{
    int digits = 1;

    while ((value >>= 4) != 0) ++digits;
    return digits;
}

static void value_line(const WCHAR *name, DWORD type, const BYTE *data, DWORD size)
{
    DWORD i;

    if (*name != 0) quoted(name);
    else put('@');
    put('=');
    if (type == REG_SZ) {
        quoted((const WCHAR *)data);
    } else if (type == REG_DWORD && size == sizeof(DWORD)) {
        emit("dword:");
        for (i = size; i != 0; --i) hex(data[i - 1], 2);
    } else {
        emit("hex");
        if (type != REG_BINARY) {
            put('(');
            hex(type, hex_digits(type));
            put(')');
        }
        put(':');
        /* The W registry API gives the original bytes for the hex values,
         * including the UTF-16LE strings. */
        for (i = 0; i < size; ++i) {
            if (i != 0) {
                put(',');
                if (i % 24 == 0) emit("\\\r\n  ");
            }
            hex(data[i], 2);
        }
    }
    emit("\r\n");
}

static void emit_path(const KEY_PATH *path)
{
    if (path->parent != NULL) {
        emit_path(path->parent);
        put('\\');
    }
    emit_wide(path->name, lstrlenW(path->name));
}

/* NT 3.1 and 3.5 may dereference the optional out parameters of the enumeration and query
 * calls: every one is given a place. */
static LONG query_info(HKEY key, DWORD *maxSubkey, DWORD *maxName, DWORD *maxData)
{
    WCHAR classText[8];
    DWORD classSize = sizeof(classText) / sizeof(classText[0]);
    DWORD subkeys, maxClass, values, security;
    FILETIME stamp;

    return RegQueryInfoKeyW(key, classText, &classSize, NULL, &subkeys, maxSubkey, &maxClass,
                            &values, maxName, maxData, &security, &stamp);
}

static LONG enum_key(HKEY key, DWORD index, WCHAR *name, DWORD *size)
{
    WCHAR classText[8];
    DWORD classSize = sizeof(classText) / sizeof(classText[0]);
    FILETIME stamp;

    return RegEnumKeyExW(key, index, name, size, NULL, classText, &classSize, &stamp);
}

static BOOL dump_key(HKEY key, const KEY_PATH *path)
{
    WCHAR *name = NULL;
    BYTE *data = NULL;
    DWORD maxSubkey, maxName, maxData, nameSize, dataSize, type, i;
    KEY_PATH childPath;
    HKEY child;
    LONG status;
    BOOL ok = FALSE;

    if (query_info(key, &maxSubkey, &maxName, &maxData) != ERROR_SUCCESS) {
        return FALSE;
    }
    if (maxSubkey > maxName) maxName = maxSubkey;
    name = HeapAlloc(heap, 0, (maxName + 1) * sizeof(*name));
    data = HeapAlloc(heap, 0, maxData + sizeof(WCHAR));
    if (name == NULL || data == NULL) goto done;

    put('[');
    emit_path(path);
    emit("]\r\n");
    for (i = 0; !failed; ++i) {
        nameSize = maxName + 1;
        dataSize = maxData;
        status = RegEnumValueW(key, i, name, &nameSize, NULL, &type, data, &dataSize);
        if (status == ERROR_NO_MORE_ITEMS) break;
        if (status != ERROR_SUCCESS) goto done;
        /* A stored REG_SZ can omit its terminator. */
        data[dataSize] = data[dataSize + 1] = 0;
        value_line(name, type, data, dataSize);
    }
    emit("\r\n");
    childPath.parent = path;
    childPath.name = name;
    for (i = 0; !failed; ++i) {
        nameSize = maxName + 1;
        status = enum_key(key, i, name, &nameSize);
        if (status == ERROR_NO_MORE_ITEMS) break;
        if (status != ERROR_SUCCESS ||
            RegOpenKeyExW(key, name, 0, KEY_READ, &child) != ERROR_SUCCESS) goto done;
        ok = dump_key(child, &childPath);
        RegCloseKey(child);
        if (!ok) goto done;
        ok = FALSE;
    }
    ok = !failed;

done:
    if (data != NULL) HeapFree(heap, 0, data);
    if (name != NULL) HeapFree(heap, 0, name);
    return ok;
}

/* Open one component at a time so the header uses the registry's spelling
 * even if the caller supplied a path with different casing. */
static BOOL open_path(HKEY hive, WCHAR *path, HKEY *key)
{
    WCHAR name[256];
    WCHAR *part, *end;
    HKEY current = hive, child;
    DWORD i, length;
    LONG status;
    WCHAR sep;
    BOOL ok = FALSE;

    for (part = path; *part != 0; part = end + 1) {
        for (end = part; *end != 0 && *end != L'\\'; ++end) {}
        sep = *end;
        *end = 0;
        status = RegOpenKeyExW(current, part, 0, KEY_READ, &child);
        if (status == ERROR_SUCCESS) {
            for (i = 0; ; ++i) {
                length = sizeof(name) / sizeof(name[0]);
                if (enum_key(current, i, name, &length) != ERROR_SUCCESS) break;
                if (length == (DWORD)(end - part) && lstrcmpiW(part, name) == 0) {
                    lstrcpyW(part, name);
                    break;
                }
            }
        }
        *end = sep;
        if (status != ERROR_SUCCESS) goto done;
        if (current != hive) RegCloseKey(current);
        current = child;
        if (sep == 0) break;
    }
    if (current == hive) {
        return RegOpenKeyExW(hive, L"", 0, KEY_READ, key) == ERROR_SUCCESS;
    }
    *key = current;
    ok = TRUE;

done:
    if (!ok && current != hive) RegCloseKey(current);
    return ok;
}

static WCHAR *argument(WCHAR **next)
{
    WCHAR *p = *next, *start;
    BOOL inQuotes;

    while (*p == L' ' || *p == L'\t') ++p;
    if (*p == 0) return NULL;
    inQuotes = *p == L'"';
    start = inQuotes ? ++p : p;
    while (*p != 0 && (inQuotes ? *p != L'"' : *p != L' ' && *p != L'\t')) ++p;
    if (inQuotes && *p == 0) return NULL;
    if (*p != 0) *p++ = 0;
    *next = p;
    return start;
}

static BOOL export_key(WCHAR *path, const WCHAR *file)
{
    static const struct {
        const WCHAR *name;
        HKEY key;
    } roots[] = {
        { L"HKEY_LOCAL_MACHINE", HKEY_LOCAL_MACHINE },
        { L"HKEY_CURRENT_USER", HKEY_CURRENT_USER }
    };
    HKEY key;
    WCHAR *part;
    KEY_PATH top;
    unsigned int i;
    int length;
    BOOL ok;

    for (part = path; *part != 0 && *part != L'\\'; ++part) {}
    length = (int)(part - path);
    for (i = 0; i < sizeof(roots) / sizeof(roots[0]); ++i) {
        if (length == lstrlenW(roots[i].name) &&
            CompareStringW(LOCALE_SYSTEM_DEFAULT, NORM_IGNORECASE, path, length,
                           roots[i].name, length) == CSTR_EQUAL) break;
    }
    if (i == sizeof(roots) / sizeof(roots[0])) return FALSE;
    if (!open_path(roots[i].key, *part != 0 ? part + 1 : part, &key)) return FALSE;
    for (length = 0; path + length < part; ++length) path[length] = roots[i].name[length];

    output = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, NULL);
    if (output == INVALID_HANDLE_VALUE) {
        RegCloseKey(key);
        return FALSE;
    }
    top.parent = NULL;
    top.name = path;
    emit("REGEDIT4\r\n\r\n");
    ok = dump_key(key, &top);
    RegCloseKey(key);
    flush();
    ok = CloseHandle(output) && ok && !failed;
    if (!ok) DeleteFileW(file);
    return ok;
}

void mainCRTStartup(void)
{
    const WCHAR *command = GetCommandLineW();
    WCHAR *copy, *next, *path, *file;
    BOOL ok = FALSE;

    heap = GetProcessHeap();
    copy = HeapAlloc(heap, 0, (lstrlenW(command) + 1) * sizeof(*copy));
    if (copy != NULL) {
        next = lstrcpyW(copy, command);
        argument(&next);
        path = argument(&next);
        file = argument(&next);
        if (path != NULL && file != NULL && argument(&next) == NULL) {
            ok = export_key(path, file);
            if (!ok) {
                /* Say why on stdout (the rig appends it to a file): the last error and
                 * whether a write or a conversion failed. */
                DWORD err = GetLastError(), written;

                used = 0;
                emit("REGDMP31 failed: error 0x");
                hex(err, 8);
                emit(failed ? ", write or conversion failed" : ", key or file not opened");
                emit("\r\n");
                WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), buffer, used, &written, NULL);
            }
        } else {
            static const char usage[] =
                "Usage: REGDMP31.EXE \"HKEY_LOCAL_MACHINE\\...\\key\" outfile\r\n";
            DWORD written;

            WriteFile(GetStdHandle(STD_ERROR_HANDLE), usage, sizeof(usage) - 1, &written, NULL);
        }
        HeapFree(heap, 0, copy);
    }
    ExitProcess(ok ? 0 : 1);
}
