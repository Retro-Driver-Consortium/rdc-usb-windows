/*
 * test_silreg.c - the silent install's list as the package carries it
 * (src/installer/rdcusil.reg, which the Tree embeds and the 98 SE and ME
 * script merges) held to the bus driver's admission of a SilentClasses
 * value (src/wdm/rdcu_silent.c, XhciSilentAdd) and to the six entries
 * test_silent.c works its vectors against.
 *
 * Each "n"=hex:... line under the SilentClasses key is read from the file
 * as it stands in the tree and handed to XhciSilentAdd as the registry
 * query would hand it, a REG_BINARY value of its bytes: every one must be
 * kept, none ignored or dropped, and the list must be the six, in order.
 * So the file the user merges and the rule the driver applies cannot
 * drift apart unseen.
 *
 * The names are held too: the k-th value is named "k". The key is shared
 * (docs/design/notes-silentclasses.md): "0", "1" and "2" are the names
 * Windows 98 SE's and ME's own USB.INF and NUSB 3.6's USB.INF write, with
 * the bytes of the first three entries below, and the merge writes a value
 * only where it differs (inst_silent_merge). With the same name and the
 * same bytes the merge leaves those three as Windows or NUSB wrote them,
 * and those INFs, rewriting the three, write what this list holds; a name
 * or bytes changed here would overwrite theirs, or be overwritten by them.
 *
 * Run from the suite's stage folder (tests\run-host-tests.ps1), where the
 * file is ..\installer\rdcusil.reg. C89, the host build's dialect.
 */

#include <stdio.h>
#include <string.h>
#include "../wdm/rdcu_silent.h"
#include "test_harness.h"

static const UCHAR six[6][4] = {
    { 0x80, 0x09, 0x00, 0x00 },
    { 0x43, 0x03, 0x01, 0x01 },
    { 0x43, 0x03, 0x01, 0x02 },
    { 0xC3, 0x08, 0x06, 0x50 },
    { 0x83, 0x03, 0x01, 0x01 },
    { 0x83, 0x03, 0x01, 0x02 } };

static int hexval(int c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

/* The bytes of a hex: value, at most cap of them; -1 when malformed. */
static int parse_hex(const char *p, UCHAR *out, int cap)
{
    int n = 0;

    for (;;) {
        int hi = hexval((unsigned char)p[0]);
        int lo = hi < 0 ? -1 : hexval((unsigned char)p[1]);
        if (hi < 0 || lo < 0 || n >= cap) {
            return -1;
        }
        out[n++] = (UCHAR)(hi * 16 + lo);
        p += 2;
        if (*p == ',') {
            p++;
            continue;
        }
        if (*p == '\0' || *p == '\r' || *p == '\n') {
            return n;
        }
        return -1;
    }
}

/* The download has no copy of the list: Setup's programs carry it. */
static int carried(const char *rc)
{
    static const char want[] = "IDR_SILENT_LIST RCDATA \"rdcusil.reg\"";
    FILE *f = fopen(rc, "r");
    char line[512];
    int n = 0;

    while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
        n += strncmp(line, want, sizeof(want) - 1) == 0;
    }
    if (f != NULL) {
        fclose(f);
    }
    return n == 1;
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    static const char key[] =
        "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\USB\\SilentClasses]";
    FILE *f = fopen("..\\installer\\rdcusil.reg", "r");
    char line[256];
    int inKey = 0;
    int values = 0;
    int malformed = 0;
    XHCI_SILENT table;
    ULONG i;

    XhciSilentReset(&table);
    CHECK(f != NULL, "the package's list, src/installer/rdcusil.reg, is read");
    if (f != NULL) {
        CHECK(fgets(line, sizeof(line), f) != NULL && strncmp(line, "REGEDIT4", 8) == 0,
              "its first line is REGEDIT4");
        while (fgets(line, sizeof(line), f) != NULL) {
            const char *eq;
            UCHAR data[16];
            int n;

            if (line[0] == '[') {
                inKey = strncmp(line, key, sizeof(key) - 1) == 0;
                CHECK(inKey, "every key it writes is SilentClasses");
                continue;
            }
            if (line[0] != '"' || !inKey) {
                continue;
            }
            /* "k" for the k-th value, k from 0 */
            CHECK(values < 10 && line[1] == (char)('0' + values) && line[2] == '"',
                  "the k-th value is named \"k\", as Windows' and NUSB's are");
            values++;
            eq = strstr(line, "\"=hex:");
            n = eq == NULL ? -1 : parse_hex(eq + 6, data, (int)sizeof(data));
            if (n < 0) {
                malformed++;
                continue;
            }
            CHECK(XhciSilentAdd(&table, XHCI_SILENT_REG_BINARY, data, (ULONG)n) == XHCI_SILENT_KEPT,
                  "each value is one the driver keeps");
        }
        fclose(f);
    }
    CHECK(carried("..\\installer\\rdcuinst.rc") && carried("..\\installer\\rdcuwiz.rc"),
          "each Setup program carries the list");
    CHECK(malformed == 0, "every value is a hex: list");
    CHECK(values == 6, "six values");
    CHECK(table.Count == 6 && table.Ignored == 0 && table.Dropped == 0,
          "the driver keeps all six, ignores none and drops none");
    for (i = 0; i < 6 && i < table.Count; i++) {
        CHECK(memcmp(table.Entry[i], six[i], 4) == 0, "the entries are the six, in order");
    }
    printf("test_silreg: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
