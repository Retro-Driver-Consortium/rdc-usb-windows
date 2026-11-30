/* rdcu_inst_safe.c - the pure half of where programs and libraries are
 * started from, and of the uninstall's private copy. See rdcu_inst_safe.h.
 * Pure C, no Windows header. */

#include <stddef.h>
#include <string.h>

#include "rdcu_inst_safe.h"

static const char hexDigits[] = "0123456789ABCDEF";

void inst_undir_leaf(char *out, size_t cap, unsigned long seed)
{
    char t[INST_UNDIR_LEAF_CHARS];
    int i;

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    if (cap < sizeof(t)) {
        return;
    }
    t[0] = 'R';
    t[1] = 'D';
    t[2] = 'C';
    t[3] = 'U';
    /* Four digits, the dot, three: seven digits, 28 bits. */
    for (i = 0; i < 4; i++) {
        t[4 + i] = hexDigits[(seed >> (24 - 4 * i)) & 0xFUL];
    }
    t[8] = '.';
    for (i = 0; i < 3; i++) {
        t[9 + i] = hexDigits[(seed >> (8 - 4 * i)) & 0xFUL];
    }
    t[12] = '\0';
    memcpy(out, t, sizeof(t));
}

static int is_hex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') ||
           (c >= 'a' && c <= 'f');
}

int inst_undir_leaf_ok(const char *leaf)
{
    int i;

    if (leaf == NULL || strlen(leaf) != INST_UNDIR_LEAF_CHARS - 1) {
        return 0;
    }
    if ((leaf[0] != 'R' && leaf[0] != 'r') ||
        (leaf[1] != 'D' && leaf[1] != 'd') ||
        (leaf[2] != 'C' && leaf[2] != 'c') ||
        (leaf[3] != 'U' && leaf[3] != 'u') || leaf[8] != '.') {
        return 0;
    }
    for (i = 4; i < 12; i++) {
        if (i != 8 && !is_hex(leaf[i])) {
            return 0;
        }
    }
    return 1;
}

unsigned long inst_undir_seed(unsigned long tick, unsigned long pid,
                              unsigned long counter, unsigned long n)
{
    /* FNV-1a over the four values' bytes. */
    unsigned long v[4];
    unsigned long h = 2166136261UL;
    int i;
    int b;

    v[0] = tick;
    v[1] = pid;
    v[2] = counter;
    v[3] = n;
    for (i = 0; i < 4; i++) {
        for (b = 0; b < 4; b++) {
            h ^= (v[i] >> (8 * b)) & 0xFFUL;
            h = (h * 16777619UL) & 0xFFFFFFFFUL;
        }
    }
    return h;
}

int inst_un_child_code(int got, unsigned long code)
{
    if (!got || code > 5UL) {
        return 2;
    }
    return (int)code;
}

int inst_props_cmd(char *out, size_t cap, const char *rundll,
                   const char *devmgr, const char *id)
{
    static const char entry[] = ",DeviceProperties_RunDLL /DeviceID ";
    size_t need;

    if (cap > 0) {
        out[0] = '\0';
    }
    if (rundll == NULL || devmgr == NULL || id == NULL || rundll[0] == '\0' ||
        devmgr[0] == '\0' || id[0] == '\0' || strchr(rundll, '"') != NULL ||
        strchr(devmgr, '"') != NULL || strchr(devmgr, ' ') != NULL ||
        strchr(devmgr, ',') != NULL || strchr(id, '"') != NULL) {
        return 0;
    }
    need = 1 + strlen(rundll) + 2 + strlen(devmgr) + sizeof(entry) - 1 +
           strlen(id) + 1;
    if (need > cap) {
        return 0;
    }
    strcpy(out, "\"");
    strcat(out, rundll);
    strcat(out, "\" ");
    strcat(out, devmgr);
    strcat(out, entry);
    strcat(out, id);
    return 1;
}
