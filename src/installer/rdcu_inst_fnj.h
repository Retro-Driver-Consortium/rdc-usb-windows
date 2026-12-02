#ifndef RDCU_INST_FNJ_H
#define RDCU_INST_FNJ_H

#include <windows.h>
#include <string.h>
#include "rdcu_inst_regstr.h"

static int fn_journal_missing_key(LONG status)
{
    return status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
}

/* 1 read, 0 absent, -1 unreadable. Keep the actual Win32 status for the log. */
static int fn_journal_read(const char *key, const char *name, char *text,
                           DWORD cap, LONG *status, const char **operation)
{
    HKEY h;
    DWORD type, bytes = cap;

    *operation = "RegOpenKeyExA";
    *status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &h);
    if (*status != ERROR_SUCCESS) {
        return fn_journal_missing_key(*status) ? 0 : -1;
    }
    *operation = "RegQueryValueExA";
    *status = RegQueryValueExA(h, name, NULL, &type, (LPBYTE)text, &bytes);
    RegCloseKey(h);
    if (*status == ERROR_FILE_NOT_FOUND) {
        return 0;
    }
    if (*status != ERROR_SUCCESS) {
        return -1;
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ) {
        *operation = "RegQueryValueExA (wrong type)";
        return -1;
    }
    if (!inst_reg_terminate(text, bytes, cap) ||
        (bytes > 1 && memchr(text, '\0', bytes - 1) != NULL)) {
        *operation = "RegQueryValueExA (invalid string)";
        return -1;
    }
    return 1;
}

#endif
