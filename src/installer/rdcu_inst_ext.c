/* The legacy pending staging receipt, also used by function drivers. */

#include <string.h>
#include "rdcu_inst_ext.h"

int inst_ext_inventory_subset(const char *after, const char *before)
{
    while (*after != '\0') {
        const char *end = strchr(after, '|');
        size_t n = end != NULL ? (size_t)(end - after) : strlen(after);
        const char *p = before;
        int found = 0;
        while (*p != '\0' && !found) {
            const char *sep = strchr(p, '|');
            size_t m = sep != NULL ? (size_t)(sep - p) : strlen(p);
            found = m == n && inst_eqn(p, after, n);
            p += m + (sep != NULL);
        }
        if (!found) {
            return 0;
        }
        after += n + (end != NULL);
    }
    return 1;
}

int inst_ext_pending(const char *data, char *hash, char *before, size_t cap,
                     char *name, size_t nameCap)
{
    const char *returned;
    size_t n;
    if (!inst_starts(data, "pending ") || strlen(data) < 73 ||
        data[72] != ' ' || strspn(data + 8, "0123456789abcdefABCDEF") != 64) {
        return 0;
    }
    data += 8;
    memcpy(hash, data, 64);
    hash[64] = '\0';
    data += 65;
    returned = strchr(data, '>');
    n = returned != NULL ? (size_t)(returned - data) : strlen(data);
    if (n >= cap || nameCap == 0) {
        return 0;
    }
    name[0] = '\0';
    if (returned != NULL) {
        const char *p = returned + 1;
        size_t digits;
        if (!inst_starts(p, "oem")) {
            return 0;
        }
        digits = strspn(p + 3, "0123456789");
        if (digits == 0 || !inst_eq(p + 3 + digits, ".inf") ||
            strlen(p) >= nameCap) {
            return 0;
        }
        strcpy(name, p);
    }
    memcpy(before, data, n);
    before[n] = '\0';
    return 1;
}
