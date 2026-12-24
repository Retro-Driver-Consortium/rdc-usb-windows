/* rdcu_inst_wwdmw.c - whether rdc-winwdm is installed, read from the
 * system (design record 0054, section 3; roadmap task 25.7): the key, the
 * service's Start on NT, the path value and the file it names, each read
 * as present, absent (ERROR_FILE_NOT_FOUND or ERROR_PATH_NOT_FOUND) or not
 * read (anything else, a value longer than its buffer, a folder where a
 * file is named), and handed to rdcu_inst_wwdm.c's rules. Read only:
 * nothing is written. */

#include <windows.h>
#include <string.h>

#include "rdcu_inst_wwdm.h"
#include "rdcu_inst_wwdmw.h"

static int ww_absent(LONG e)
{
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

/* A value of the open key k: its type and, for a string, its text (cut
 * at the first NUL); a DWORD's number. */
static int ww_value(HKEY k, const char *name, unsigned long *type,
                    char *text, size_t cap, unsigned long *num)
{
    BYTE b[WWDM_PATH + 2];
    DWORD t = 0;
    DWORD n = WWDM_PATH;
    LONG e;
    size_t i;

    e = RegQueryValueExA(k, name, NULL, &t, b, &n);
    if (ww_absent(e)) {
        return WWDM_ABSENT;
    }
    if (e != ERROR_SUCCESS || n > WWDM_PATH) {
        return WWDM_UNREAD;
    }
    *type = (unsigned long)t;
    if (t == REG_DWORD) {
        if (n != 4) {
            return WWDM_UNREAD;
        }
        if (num != NULL) {
            *num = (unsigned long)*(const DWORD *)b;
        }
        return WWDM_PRESENT;
    }
    if (text != NULL && cap > 0) {
        for (i = 0; i < (size_t)n && i + 1 < cap && b[i] != 0; i++) {
            text[i] = (char)b[i];
        }
        if (i + 1 >= cap && i < (size_t)n && b[i] != 0) {
            return WWDM_UNREAD;
        }
        text[i] = '\0';
    }
    return WWDM_PRESENT;
}

/* A file: present, absent, or not read (a folder by that name too). */
static int ww_file(const char *path)
{
    DWORD a = GetFileAttributesA(path);
    DWORD e;

    if (a != 0xFFFFFFFFUL) {
        return (a & FILE_ATTRIBUTE_DIRECTORY) ? WWDM_UNREAD : WWDM_PRESENT;
    }
    e = GetLastError();
    return ww_absent((LONG)e) ? WWDM_ABSENT : WWDM_UNREAD;
}

static int ww_file_fn(void *ctx, const char *path)
{
    (void)ctx;
    return ww_file(path);
}

int inst_wwdm_serial_95(char *text, size_t cap)
{
    HKEY k;
    LONG e;
    unsigned long type = 0;
    int r;

    text[0] = '\0';
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, WWDM_KIT_KEY, 0, KEY_QUERY_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    r = ww_value(k, "DisplayVersion", &type, text, cap, NULL);
    RegCloseKey(k);
    if (r != WWDM_PRESENT || type != REG_SZ) {
        text[0] = '\0';
        return 0;
    }
    return inst_wwdm_version_from(text, WWDM_SERIAL_MAJOR, WWDM_SERIAL_MINOR);
}

static int ww_check(int kind, char *msg, size_t mcap, char *log, size_t lcap,
                    char *image, size_t cap)
{
    WWDM_SEEN s;
    const char *key = inst_wwdm_key(kind);
    char root[MAX_PATH + 1];
    char where[WWDM_PATH + 32];
    HKEY k;
    LONG e;
    UINT r;
    int v;
    int nt = (kind == WWDM_SYS_NT3 || kind == WWDM_SYS_NT4);

    memset(&s, 0, sizeof(s));
    if (key == NULL) {
        return WWDM_FOUND;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_QUERY_VALUE, &k);
    if (e == ERROR_SUCCESS) {
        s.Key = WWDM_PRESENT;
        if (nt) {
            s.Start = ww_value(k, "Start", &s.StartType, NULL, 0, &s.StartValue);
        }
        s.Path = ww_value(k, nt ? "ImagePath" : "StaticVxD", &s.PathType,
                          s.PathText, sizeof(s.PathText), NULL);
        RegCloseKey(k);
    } else {
        s.Key = ww_absent(e) ? WWDM_ABSENT : WWDM_UNREAD;
    }
    r = GetWindowsDirectoryA(root, sizeof(root));
    if (r == 0 || r >= sizeof(root)) {
        root[0] = '\0';
    }
    if (nt && root[0] != '\0' && strlen(root) + sizeof("\\WINWDM\\KIT.ID") <=
        sizeof(where)) {
        strcpy(where, root);
        strcat(where, "\\WINWDM\\KIT.ID");
        s.Kit = ww_file(where);
    }
    v = inst_wwdm_judge(kind, &s, root, ww_file_fn, NULL, where, sizeof(where));
    if (cap != 0) {
        image[0] = '\0';
        if (v == WWDM_FOUND && strlen(where) < cap) strcpy(image, where);
    }
    if (msg != NULL) inst_wwdm_text(kind, v, where, msg, mcap);
    if (log != NULL) inst_wwdm_log_line(kind, v, where, log, lcap);
    return v;
}

int inst_wwdm_check(int kind, char *msg, size_t mcap, char *log, size_t lcap)
{
    return ww_check(kind, msg, mcap, log, lcap, NULL, 0);
}

int inst_wwdm_95_image(char *image, size_t cap)
{
    return cap != 0 &&
           ww_check(WWDM_SYS_95, NULL, 0, NULL, 0, image, cap) == WWDM_FOUND &&
           image[0] != '\0';
}
