/*
 * test_silentinst.c - the silent install's list merged into the registry
 * (src/installer/rdcu_inst_silent.c; design record 25 section 22; roadmap
 * task 47.35). This project's own suite.
 *
 * The unit reads SILENT.REG's text and writes each value of the
 * SilentClasses section as REG_BINARY where it is not already the same,
 * reads each back, and counts the values in place. There is no Windows
 * here: fakewin/windows.h puts the shapes first on the compiler's include
 * path and this suite supplies the registry, a table in memory, so every
 * write, kept value and read-back can be seen. The line reader and the
 * string comparison are the installer's own, linked from
 * rdcu_inst_core.c.
 *
 * The cases are the merge's: the key that will not open; a value already
 * there and equal, kept without a write; a value written and read back; a
 * value of another type or other bytes, written; a value of the list that
 * another value's presence must not disturb, and none of the key's values
 * ever deleted; the malformed lines; and the write and the read that fail.
 */

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_silent.h"

#define RS_MAX 8
#define RV_NAME 40
#define RV_DATA 80

typedef struct RVAL {
    int Present;
    char Name[RV_NAME];
    DWORD Type;
    DWORD Len;
    BYTE Data[RV_DATA];
} RVAL;

typedef struct RSTORE {
    RVAL V[RS_MAX];
    int Count;
    int Writes;
    int Opens;
    int Closes;
} RSTORE;

static RSTORE rs;
static int keyAbsent;       /* the key will not be created              */
static int setFailAt;       /* the n-th write fails, 1-based            */
static int readBackBad;     /* a read after a write gives other bytes   */

#define KEY_HANDLE ((HKEY)(DWORD)0x5EEDUL)

static RVAL *find(const char *name)
{
    int i;

    for (i = 0; i < rs.Count; i++) {
        if (rs.V[i].Present && strcmp(rs.V[i].Name, name) == 0) {
            return &rs.V[i];
        }
    }
    return NULL;
}

static void store(const char *name, DWORD type, const BYTE *data, DWORD len)
{
    RVAL *v = find(name);

    if (v == NULL) {
        if (rs.Count >= RS_MAX) {
            return;
        }
        v = &rs.V[rs.Count++];
    }
    memset(v, 0, sizeof(*v));
    v->Present = 1;
    strcpy(v->Name, name);
    v->Type = type;
    v->Len = len;
    if (len <= (DWORD)RV_DATA) {
        memcpy(v->Data, data, (size_t)len);
    }
}

static void reset(void)
{
    memset(&rs, 0, sizeof(rs));
    keyAbsent = 0;
    setFailAt = 0;
    readBackBad = 0;
}

LONG WINAPI RegCreateKeyExA(HKEY key, LPCSTR name, DWORD reserved,
                            LPSTR cls, DWORD options, REGSAM access,
                            LPSECURITY_ATTRIBUTES sa, PHKEY out,
                            LPDWORD disposition)
{
    (void)key;
    (void)reserved;
    (void)cls;
    (void)options;
    (void)access;
    (void)sa;
    (void)disposition;
    rs.Opens++;
    if (keyAbsent || strcmp(name, INST_SILENT_KEY) != 0) {
        return ERROR_ACCESS_DENIED;
    }
    *out = KEY_HANDLE;
    return ERROR_SUCCESS;
}

LONG WINAPI RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved,
                             LPDWORD type, LPBYTE data, LPDWORD len)
{
    RVAL *v;

    (void)reserved;
    if (key != KEY_HANDLE) {
        return ERROR_ACCESS_DENIED;
    }
    v = find(name);
    if (v == NULL) {
        return ERROR_FILE_NOT_FOUND;
    }
    if (type != NULL) {
        *type = v->Type;
    }
    if (readBackBad) {
        if (*len >= 1) {
            data[0] = (BYTE)(v->Data[0] ^ 0xFF);
            if (*len < v->Len) {
                *len = v->Len;
                return ERROR_MORE_DATA;
            }
            *len = 1;
        }
        return ERROR_SUCCESS;
    }
    if (*len < v->Len) {
        if (*len > 0) {
            memcpy(data, v->Data, (size_t)*len);
        }
        *len = v->Len;
        return ERROR_MORE_DATA;
    }
    memcpy(data, v->Data, (size_t)v->Len);
    *len = v->Len;
    return ERROR_SUCCESS;
}

LONG WINAPI RegSetValueExA(HKEY key, LPCSTR name, DWORD reserved,
                           DWORD type, const BYTE *data, DWORD len)
{
    (void)reserved;
    if (key != KEY_HANDLE) {
        return ERROR_ACCESS_DENIED;
    }
    rs.Writes++;
    if (setFailAt != 0 && rs.Writes == setFailAt) {
        return ERROR_ACCESS_DENIED;
    }
    if (len > (DWORD)RV_DATA) {
        return ERROR_ACCESS_DENIED;
    }
    store(name, type, data, len);
    return ERROR_SUCCESS;
}

LONG WINAPI RegCloseKey(HKEY key)
{
    if (key == KEY_HANDLE) {
        rs.Closes++;
    }
    return ERROR_SUCCESS;
}

/* The text of SILENT.REG's section and the lines given after it. */
static void text(char *out, const char *const *lines, int count)
{
    int i;

    strcpy(out, "REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\" INST_SILENT_KEY "]\n");
    for (i = 0; i < count; i++) {
        strcat(out, lines[i]);
        strcat(out, "\n");
    }
}

static char buf[2048];
static int wrote;
static int values;

static int merge(const char *const *lines, int count)
{
    text(buf, lines, count);
    return inst_silent_merge(buf, &wrote, &values);
}

static int plain(const char *line)
{
    const char *one[1];

    one[0] = line;
    return merge(one, 1);
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    static const BYTE four[4] = { 0x80, 0x09, 0x00, 0x00 };
    static const BYTE other[4] = { 0x43, 0x03, 0x01, 0x01 };
    static const BYTE third[4] = { 0x83, 0x03, 0x01, 0x02 };
    static const BYTE two[2] = { 0xAB, 0xCD };
    static const char line0[] = "\"0\"=hex:80,09,00,00";
    static const char line1[] = "\"1\"=hex:43,03,01,01";
    static const char line2[] = "\"2\"=hex:83,03,01,02";
    char line[256];
    char longData[256];
    static const char *const twoLines[2] = { line0, line1 };
    RVAL *v;
    int i;
    int r;

    /* The key will not open: nothing read or written, nothing closed. */
    reset();
    keyAbsent = 1;
    r = plain(line0);
    CHECK_EQ(r, INST_SM_OPEN, "the key absent: INST_SM_OPEN");
    CHECK_EQ(wrote, 0, "the key absent: nothing written");
    CHECK_EQ(values, 0, "the key absent: no value seen");
    CHECK_EQ(rs.Writes, 0, "the key absent: the registry not asked to write");
    CHECK_EQ(rs.Closes, 0, "the key absent: no handle closed");

    /* A value not there is written and read back. */
    reset();
    r = plain(line0);
    CHECK_EQ(r, INST_SM_DONE, "one value absent: done");
    CHECK_EQ(wrote, 1, "one value absent: written");
    CHECK_EQ(values, 1, "one value absent: one in place");
    CHECK_EQ(rs.Writes, 1, "one value absent: one write");
    CHECK_EQ(rs.Closes, 1, "one value absent: the key closed");
    v = find("0");
    CHECK(v != NULL, "one value absent: the value is there");
    CHECK(v != NULL && v->Type == REG_BINARY && v->Len == 4 &&
          memcmp(v->Data, four, 4) == 0, "one value absent: its bytes");
    CHECK_EQ(r, INST_SM_DONE, "the same value again: done");

    /* The same value again is kept, not written again. */
    reset();
    store("0", REG_BINARY, four, 4);
    r = plain(line0);
    CHECK_EQ(r, INST_SM_DONE, "the value kept: done");
    CHECK_EQ(wrote, 0, "the value kept: nothing written");
    CHECK_EQ(values, 1, "the value kept: one in place");
    CHECK_EQ(rs.Writes, 0, "the value kept: no write");

    /* Other bytes, another type or another length: written again. */
    reset();
    store("0", REG_BINARY, other, 4);
    r = plain(line0);
    CHECK_EQ(r, INST_SM_DONE, "other bytes: done");
    CHECK_EQ(wrote, 1, "other bytes: written");
    v = find("0");
    CHECK(v != NULL && memcmp(v->Data, four, 4) == 0, "other bytes: replaced");
    reset();
    store("0", REG_SZ, four, 4);
    r = plain(line0);
    CHECK_EQ(r, INST_SM_DONE, "another type: done");
    CHECK_EQ(wrote, 1, "another type: written");
    v = find("0");
    CHECK(v != NULL && v->Type == REG_BINARY, "another type: REG_BINARY now");
    reset();
    store("0", REG_BINARY, two, 2);
    r = plain(line0);
    CHECK_EQ(r, INST_SM_DONE, "another length: done");
    CHECK_EQ(wrote, 1, "another length: written");
    v = find("0");
    CHECK(v != NULL && v->Len == 4, "another length: four bytes now");

    /* A value of the key's that the list does not name is not deleted. */
    reset();
    store("9", REG_BINARY, third, 4);
    store("0", REG_BINARY, four, 4);
    r = plain(line0);
    CHECK_EQ(r, INST_SM_DONE, "the list and another value: done");
    CHECK_EQ(wrote, 0, "the list and another value: nothing written");
    v = find("9");
    CHECK(v != NULL && v->Len == 4 && memcmp(v->Data, third, 4) == 0,
          "the other value is still there, unchanged");

    /* Two values, one kept and one written: both counted. */
    reset();
    store("0", REG_BINARY, four, 4);
    r = merge(twoLines, 2);
    CHECK_EQ(r, INST_SM_DONE, "one kept, one written: done");
    CHECK_EQ(wrote, 1, "one kept, one written: one write");
    CHECK_EQ(values, 2, "one kept, one written: two in place");
    CHECK_EQ(rs.Writes, 1, "one kept, one written: the registry asked once");
    v = find("1");
    CHECK(v != NULL && memcmp(v->Data, other, 4) == 0, "the written one");

    /* The section's name is compared without regard to case. */
    reset();
    strcpy(buf, "REGEDIT4\n[hkey_local_machine\\system\\"
                "currentcontrolset\\services\\usb\\silentclasses]\n");
    strcat(buf, line0);
    strcat(buf, "\n");
    r = inst_silent_merge(buf, &wrote, &values);
    CHECK_EQ(r, INST_SM_DONE, "the section in another case: done");
    CHECK_EQ(values, 1, "the section in another case: one in place");

    /* A line under another section, or before any, is not written. */
    reset();
    strcpy(buf, "REGEDIT4\n\"0\"=hex:80,09,00,00\n"
                "[HKEY_LOCAL_MACHINE\\Software\\Elsewhere]\n");
    strcat(buf, line0);
    strcat(buf, "\n[HKEY_LOCAL_MACHINE\\");
    strcat(buf, INST_SILENT_KEY);
    strcat(buf, "]\n");
    strcat(buf, line1);
    strcat(buf, "\n");
    r = inst_silent_merge(buf, &wrote, &values);
    CHECK_EQ(r, INST_SM_DONE, "lines outside the section: done");
    CHECK_EQ(values, 1, "lines outside the section: one in place");
    CHECK(find("0") == NULL, "the value before any section was not written");
    CHECK(find("1") != NULL, "the value in the section was written");

    /* Text read with CRLF and with no newline at the end. */
    reset();
    strcpy(buf, "REGEDIT4\r\n[HKEY_LOCAL_MACHINE\\");
    strcat(buf, INST_SILENT_KEY);
    strcat(buf, "]\r\n");
    strcat(buf, line0);
    strcat(buf, "\r\n");
    r = inst_silent_merge(buf, &wrote, &values);
    CHECK_EQ(r, INST_SM_DONE, "CRLF text: done");
    CHECK_EQ(values, 1, "CRLF text: one in place");
    reset();
    strcpy(buf, "[HKEY_LOCAL_MACHINE\\");
    strcat(buf, INST_SILENT_KEY);
    strcat(buf, "]\n");
    strcat(buf, line0);
    r = inst_silent_merge(buf, &wrote, &values);
    CHECK_EQ(r, INST_SM_DONE, "no newline at the end: done");
    CHECK_EQ(values, 1, "no newline at the end: one in place");
    (void)line2;

    /* Nothing to merge, a section of another key, and a line that is no
     * value: each a mismatch, nothing written. */
    reset();
    text(buf, NULL, 0);
    r = inst_silent_merge(buf, &wrote, &values);
    CHECK_EQ(r, INST_SM_MISMATCH, "no value at all: mismatch");
    CHECK_EQ(wrote, 0, "no value at all: nothing written");
    reset();
    strcpy(buf, "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\"
                "USB\\SilentClasses\\Sub]\n");
    strcat(buf, line0);
    strcat(buf, "\n");
    r = inst_silent_merge(buf, &wrote, &values);
    CHECK_EQ(r, INST_SM_MISMATCH, "a subkey section: mismatch");
    CHECK_EQ(values, 0, "a subkey section: no value");
    reset();
    r = plain("garbage");
    CHECK_EQ(r, INST_SM_MISMATCH, "a line that is no value: mismatch");

    /* Lines the installer's reader refuses. */
    reset();
    r = plain("\"0\"=hex:");
    CHECK_EQ(r, INST_SM_MISMATCH, "no bytes after hex: mismatch");
    reset();
    r = plain("\"0\"=hex:8");
    CHECK_EQ(r, INST_SM_MISMATCH, "half a byte: mismatch");
    reset();
    r = plain("\"0\"=hex:80,,09");
    CHECK_EQ(r, INST_SM_MISMATCH, "an empty byte: mismatch");
    reset();
    r = plain("\"0\"=hex:80,09,");
    CHECK_EQ(r, INST_SM_MISMATCH, "a comma after the last byte: mismatch");
    reset();
    r = plain("\"0\"=hex:80,09,00,0");
    CHECK_EQ(r, INST_SM_MISMATCH, "a half byte at the end: mismatch");
    reset();
    sprintf(line, "\"%s\"=hex:01", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    r = plain(line);
    CHECK_EQ(r, INST_SM_MISMATCH, "a name too long: mismatch");
    reset();
    strcpy(longData, "\"0\"=hex:");
    for (i = 0; i < 65; i++) {
        strcat(longData, i == 0 ? "01" : ",01");
    }
    r = plain(longData);
    CHECK_EQ(r, INST_SM_MISMATCH, "more bytes than the reader takes: mismatch");

    /* A good value then a bad line: the good one is written, the run
     * refuses. */
    reset();
    {
        static const char *const mixed[2] = { line0, "\"1\"=hex:zz" };
        r = merge(mixed, 2);
    }
    CHECK_EQ(r, INST_SM_MISMATCH, "a good value then a bad line: mismatch");
    CHECK_EQ(wrote, 1, "a good value then a bad line: the good one written");
    CHECK_EQ(values, 1, "a good value then a bad line: one counted");
    CHECK(find("0") != NULL, "a good value then a bad line: it is there");

    /* A write that fails, and a read-back that disagrees. */
    reset();
    setFailAt = 1;
    r = plain(line0);
    CHECK_EQ(r, INST_SM_MISMATCH, "a write that fails: mismatch");
    CHECK_EQ(wrote, 0, "a write that fails: the write did not happen");
    CHECK(find("0") == NULL, "a write that fails: no value");
    reset();
    readBackBad = 1;
    r = plain(line0);
    CHECK_EQ(r, INST_SM_MISMATCH, "a read-back that disagrees: mismatch");
    CHECK_EQ(wrote, 1, "a read-back that disagrees: the write happened");
    CHECK_EQ(values, 0, "a read-back that disagrees: none counted");

    printf("test_silentinst: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
