/* rdcu_inst_trkeyw.c - the operations of rdcu_inst_trkey.c on
 * HKEY_CURRENT_USER. See rdcu_inst_trkeyw.h.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "rdcu_inst_trkey.h"
#include "rdcu_inst_trkeyw.h"

typedef struct _TRKEYW {
    HKEY Old;
} TRKEYW;

static int w_open_old(void *ctx)
{
    TRKEYW *w = (TRKEYW *)ctx;
    LONG r = RegOpenKeyExA(HKEY_CURRENT_USER, INST_TREE_KEY_OLD, 0, KEY_READ,
                           &w->Old);

    if (r == ERROR_SUCCESS) {
        return 1;
    }
    w->Old = NULL;
    return r == ERROR_FILE_NOT_FOUND ? 0 : -1;
}

static int w_enum_old(void *ctx, unsigned long index, char *name,
                      size_t nameCap, unsigned long *type,
                      unsigned char *data, unsigned long dataCap,
                      unsigned long *size)
{
    TRKEYW *w = (TRKEYW *)ctx;
    DWORD n = (DWORD)nameCap;
    DWORD t = 0;
    DWORD s = (DWORD)dataCap;
    LONG r;

    /* The name's buffer is counted in characters with its NUL, as the
     * SDK documents RegEnumValueA; a name or data too large for the
     * buffers is answered with an error (ERROR_MORE_DATA), and the value
     * is not moved. The length is checked again below, not trusted. */
    r = RegEnumValueA(w->Old, (DWORD)index, name, &n, NULL, &t, data, &s);
    if (r == ERROR_NO_MORE_ITEMS) {
        return 0;
    }
    if (r != ERROR_SUCCESS || n >= (DWORD)nameCap) {
        return -1;
    }
    name[n] = '\0';
    *type = (unsigned long)t;
    *size = (unsigned long)s;
    return 1;
}

static void w_close_old(void *ctx)
{
    TRKEYW *w = (TRKEYW *)ctx;

    if (w->Old != NULL) {
        RegCloseKey(w->Old);
        w->Old = NULL;
    }
}

static int w_have_new(void *ctx, const char *name)
{
    HKEY k;
    LONG r;

    (void)ctx;
    r = RegOpenKeyExA(HKEY_CURRENT_USER, INST_TREE_KEY, 0, KEY_QUERY_VALUE,
                      &k);
    if (r == ERROR_FILE_NOT_FOUND) {
        return 0;
    }
    if (r != ERROR_SUCCESS) {
        return -1;
    }
    r = RegQueryValueExA(k, name, NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    if (r == ERROR_SUCCESS) {
        return 1;
    }
    return r == ERROR_FILE_NOT_FOUND ? 0 : -1;
}

static int w_set_new(void *ctx, const char *name, unsigned long type,
                     const unsigned char *data, unsigned long size)
{
    HKEY k;
    DWORD disp;
    LONG r;

    (void)ctx;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, INST_TREE_KEY, 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return 0;
    }
    r = RegSetValueExA(k, name, 0, (DWORD)type, data, (DWORD)size);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

/* 9x's RegDeleteKey deletes recursively. The Tree owns only its leaf. */
static LONG w_leaf_state(const char *path)
{
    HKEY k;
    char child[2];
    DWORD n = sizeof(child);
    LONG r;

    r = RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_READ, &k);
    if (r != ERROR_SUCCESS) {
        return r;
    }
    r = RegEnumKeyExA(k, 0, child, &n, NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    if (r == ERROR_NO_MORE_ITEMS) {
        return ERROR_SUCCESS;
    }
    return r == ERROR_SUCCESS || r == ERROR_MORE_DATA ? ERROR_ACCESS_DENIED : r;
}

static int w_have_key(void *ctx, const char *path)
{
    LONG r = w_leaf_state(path);

    (void)ctx;
    if (r == ERROR_SUCCESS) {
        return 1;
    }
    return r == ERROR_FILE_NOT_FOUND ? 0 : -1;
}

static int w_delete_key(void *ctx, const char *path, unsigned long *err)
{
    LONG r = w_leaf_state(path);

    if (r == ERROR_SUCCESS) {
        r = RegDeleteKeyA(HKEY_CURRENT_USER, path);
        if (r == ERROR_SUCCESS) {
            return 1;
        }
    }
    /* The error for a key that is not there is not the same on every
     * system: absence is read, not taken from the code. */
    if (r == ERROR_FILE_NOT_FOUND || w_have_key(ctx, path) == 0) {
        return 0;
    }
    *err = (unsigned long)r;
    return -1;
}

static void w_io(INST_TRKEY_IO *io, TRKEYW *w)
{
    w->Old = NULL;
    io->Ctx = w;
    io->OpenOld = w_open_old;
    io->EnumOld = w_enum_old;
    io->CloseOld = w_close_old;
    io->HaveNew = w_have_new;
    io->SetNew = w_set_new;
    io->HaveKey = w_have_key;
    io->DeleteKey = w_delete_key;
}

int inst_trkey_move_user(INST_TRKEY_MOVE *counts)
{
    INST_TRKEY_IO io;
    TRKEYW w;

    w_io(&io, &w);
    return inst_trkey_move(&io, counts);
}

int inst_trkey_remove_user(int listOnly, INST_TRKEY_GONE *gone)
{
    INST_TRKEY_IO io;
    TRKEYW w;

    w_io(&io, &w);
    return inst_trkey_remove(&io, listOnly, gone);
}
