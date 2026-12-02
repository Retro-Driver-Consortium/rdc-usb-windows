/* Registry seam for the Windows per-driver journal reader. */
#include <stdio.h>
#include "../installer/rdcu_inst_fnj.h"

static const char rowKey[] = "Software\\RdcUsb\\Class\\Drivers\\rdcuflpn";
static LONG openStatus, queryStatus;
static DWORD valueType, valueBytes;
static const char *valueData;
static int opened, queried, closed;
static int checks, failures;

static void check(int ok, const char *what)
{
    ++checks;
    if (!ok) {
        ++failures;
        printf("FAIL: %s\n", what);
    }
}

LONG WINAPI RegOpenKeyExA(HKEY root, LPCSTR path, DWORD options, REGSAM access,
                          PHKEY key)
{
    ++opened;
    check(root == HKEY_LOCAL_MACHINE && strcmp(path, rowKey) == 0 &&
          options == 0 && access == KEY_READ, "open the row key for reading");
    if (openStatus == ERROR_SUCCESS) {
        *key = (HKEY)&opened;
    }
    return openStatus;
}

LONG WINAPI RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved,
                              LPDWORD type, LPBYTE data, LPDWORD bytes)
{
    ++queried;
    check(key == (HKEY)&opened && strcmp(name, "Intent") == 0 &&
          reserved == NULL, "query Intent on the opened key");
    if (queryStatus == ERROR_SUCCESS) {
        if (type != NULL) {
            *type = valueType;
        }
        if (data != NULL && *bytes < valueBytes) {
            *bytes = valueBytes;
            return ERROR_MORE_DATA;
        }
        if (data != NULL) {
            memcpy(data, valueData, valueBytes);
        }
        if (bytes != NULL) {
            *bytes = valueBytes;
        }
    }
    return queryStatus;
}

LONG WINAPI RegCloseKey(HKEY key)
{
    ++closed;
    check(key == (HKEY)&opened, "close the opened key");
    return ERROR_SUCCESS;
}

static void read_case(LONG open, LONG query, int want, LONG wantStatus,
                      const char *wantOperation, const char *what)
{
    char text[8];
    LONG status;
    const char *operation;
    int result;
    int hasKey = open == ERROR_SUCCESS;

    openStatus = open;
    queryStatus = query;
    opened = queried = closed = 0;
    memset(text, 'x', sizeof(text));
    result = fn_journal_read(rowKey, "Intent", text, sizeof(text),
                             &status, &operation);
    check(result == want, what);
    check(status == wantStatus && strcmp(operation, wantOperation) == 0,
          "keep the API status and operation for diagnostics");
    check(opened == 1 && queried == hasKey && closed == hasKey,
          "query and close only after a successful open");
    if (want == 1) {
        check(strcmp(text, valueData) == 0, "return terminated registry text");
    }
}

int main(void)
{
    read_case(ERROR_FILE_NOT_FOUND, ERROR_SUCCESS, 0, ERROR_FILE_NOT_FOUND,
              "RegOpenKeyExA", "missing driver subkey");
    read_case(ERROR_PATH_NOT_FOUND, ERROR_SUCCESS, 0, ERROR_PATH_NOT_FOUND,
              "RegOpenKeyExA", "missing driver subkey path");
    read_case(ERROR_SUCCESS, ERROR_FILE_NOT_FOUND, 0, ERROR_FILE_NOT_FOUND,
              "RegQueryValueExA", "missing Intent value in an existing key");
    read_case(ERROR_ACCESS_DENIED, ERROR_SUCCESS, -1, ERROR_ACCESS_DENIED,
              "RegOpenKeyExA", "denied key open is unreadable");
    read_case(ERROR_SUCCESS, ERROR_ACCESS_DENIED, -1, ERROR_ACCESS_DENIED,
              "RegQueryValueExA", "denied value read is unreadable");
    read_case(ERROR_SUCCESS, ERROR_PATH_NOT_FOUND, -1, ERROR_PATH_NOT_FOUND,
              "RegQueryValueExA", "missing path only means absent on open");

    valueData = "saved";
    valueBytes = 6;
    valueType = REG_BINARY;
    read_case(ERROR_SUCCESS, ERROR_SUCCESS, -1, ERROR_SUCCESS,
              "RegQueryValueExA (wrong type)", "wrong type is unreadable");
    valueType = REG_SZ;
    read_case(ERROR_SUCCESS, ERROR_SUCCESS, 1, ERROR_SUCCESS,
              "RegQueryValueExA", "read a saved string");
    valueType = REG_EXPAND_SZ;
    valueBytes = 5;
    read_case(ERROR_SUCCESS, ERROR_SUCCESS, 1, ERROR_SUCCESS,
              "RegQueryValueExA", "terminate a saved string by byte count");
    valueData = "1234567";
    valueBytes = 8;
    read_case(ERROR_SUCCESS, ERROR_SUCCESS, 1, ERROR_SUCCESS,
              "RegQueryValueExA", "read a value that fills the buffer with its NUL");
    valueData = "12345678";
    read_case(ERROR_SUCCESS, ERROR_SUCCESS, -1, ERROR_SUCCESS,
              "RegQueryValueExA (invalid string)", "reject a full unterminated value");
    valueBytes = 9;
    read_case(ERROR_SUCCESS, ERROR_SUCCESS, -1, ERROR_MORE_DATA,
              "RegQueryValueExA", "oversized value is unreadable");
    valueData = "saved\0x";
    valueBytes = 7;
    read_case(ERROR_SUCCESS, ERROR_SUCCESS, -1, ERROR_SUCCESS,
              "RegQueryValueExA (invalid string)", "embedded NUL is unreadable");

    printf("test_fnj: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
