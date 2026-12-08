/* rdcu_inst_upg.c - the upgrade from xHCI98, its first stage, as the engine
 * runs it: the pure half (design record 0056; rdcu_inst_upg.h). Pure C, no
 * Windows header; tests\host\test_upg.c runs it on fixtures. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_upg.h"
#include "rdcu_inst_x98.h"

/* ---- small helpers --------------------------------------------------------- */

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

static int eq_i(const char *a, const char *b)
{
    while (*a != '\0' && lower((unsigned char)*a) == lower((unsigned char)*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int eq_in(const char *a, const char *b, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (lower((unsigned char)a[i]) != lower((unsigned char)b[i])) {
            return 0;
        }
        if (a[i] == '\0') {
            return 1;
        }
    }
    return 1;
}

static int hexval(int c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

static void copy_cut(char *dst, size_t cap, const char *src)
{
    size_t n = strlen(src);

    if (cap == 0) {
        return;
    }
    if (n >= cap) {
        n = cap - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

/* ---- the texts --------------------------------------------------------------- */

static int put_text(char *buf, size_t cap, const char *a, const char *b,
                    const char *c)
{
    size_t n = strlen(a) + (b != NULL ? strlen(b) : 0) +
               (c != NULL ? strlen(c) : 0);

    if (n + 1 > cap) {
        if (cap > 0) {
            buf[0] = '\0';
        }
        return 0;
    }
    strcpy(buf, a);
    if (b != NULL) {
        strcat(buf, b);
    }
    if (c != NULL) {
        strcat(buf, c);
    }
    return 1;
}

static const char upgNothing[] = "\nNothing was changed.";

int inst_upg_stop_text(int row, unsigned long missing, char *buf,
                       size_t cap)
{
    static const struct { unsigned long Bit; const char *Name; } parts[] = {
        { X98_P_UAS, "its UAS disk driver" },
        { X98_P_CM, "its Thunderbolt / USB4 connection manager" },
        { X98_P_PFW, "its PCI-port filter" },
        { X98_P_MARK, "its mark service" },
        { X98_P_NET, "its USB4 networking" },
        { X98_P_USB, "its USB driver" },
        { X98_P_HLPR, "its USB helper" },
        { X98_P_TOOLS, "its tools" }
    };
    char names[300];
    size_t line;
    unsigned i;

    switch (row) {
    case X98_D_UNREAD:
        return put_text(buf, cap, "Setup could not read whether xHCI98 is "
                        "installed, or whether a restart is\nowed for it "
                        "(see the log).", upgNothing, NULL);
    case X98_D_NEWER:
        return put_text(buf, cap, "The xHCI98 installed is a release this "
                        "Setup does not know (it knows\n3.6.0.0 and "
                        "earlier), or the version of one of its files could "
                        "not be read.\nUninstall xHCI98 with its own "
                        "uninstall, then run Setup again.", upgNothing, NULL);
    case X98_D_RESTART:
        return put_text(buf, cap, "Windows has a restart owed for xHCI98. "
                        "Restart Windows, then run Setup\nagain.", upgNothing,
                        NULL);
    case X98_D_PART:
        /* The names wrapped within 78 columns, after a line of their own
         * head. */
        names[0] = '\0';
        line = 0;
        for (i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
            size_t n = strlen(parts[i].Name);

            if ((missing & parts[i].Bit) == 0 ||
                strlen(names) + n + 4 >= sizeof(names)) {
                continue;
            }
            if (names[0] != '\0') {
                strcat(names, ",");
                line++;
                if (line + n + 2 > 78) {
                    strcat(names, "\n");
                    line = 0;
                } else {
                    strcat(names, " ");
                    line++;
                }
            }
            strcat(names, parts[i].Name);
            line += n;
        }
        if (names[0] == '\0') {
            strcpy(names, "a part of it");
        }
        return put_text(buf, cap, "This package does not replace every part "
                        "of the xHCI98 installed yet:\n", names,
                        ".\nUninstall xHCI98 with its own uninstall first, "
                        "then run Setup again.\nNothing was changed.");
    case X98_D_SWITCH:
        return put_text(buf, cap, "xHCI98 is installed. The unattended mode "
                        "and the script installer upgrade\nit only with "
                        "/upgrade.", upgNothing, NULL);
    case X98_D_MATERIAL:
        return put_text(buf, cap, "xHCI98 cannot be upgraded here: what "
                        "Setup needs to put it back, if the\nupgrade fails, "
                        "is missing or could not be read (see the log).",
                        upgNothing, NULL);
    case X98_D_ROLLED:
        return put_text(buf, cap, "An earlier upgrade from xHCI98 was put "
                        "back. The unattended mode and the\nscript installer "
                        "try again only with /force.", upgNothing, NULL);
    default:
        if (cap > 0) {
            buf[0] = '\0';
        }
        return 0;
    }
}

int inst_upg_plan_text(const X98_REL *rel, const char *found, char *buf,
                       size_t cap)
{
    char head[400];
    char ver[48];

    if (rel != NULL && rel->Read > 0) {
        sprintf(ver, "%lu.%lu.%lu.%lu", rel->Top[0] & 0xFFFFUL,
                rel->Top[1] & 0xFFFFUL, rel->Top[2] & 0xFFFFUL,
                rel->Top[3] & 0xFFFFUL);
    } else {
        strcpy(ver, "(its version was not read)");
    }
    if (strlen(found != NULL ? found : "") + 80 > sizeof(head)) {
        found = "(see the log)";
    }
    sprintf(head, "xHCI98 %s is installed (%s).\n", ver,
            found != NULL && found[0] != '\0' ? found : "found");
    return put_text(buf, cap, head,
                    "Setup upgrades it in place: this package's drivers are "
                    "put on the USB\ncontrollers xHCI98 serves, and xHCI98 is "
                    "kept from starting; its files are\nkept until the "
                    "restart. After the restart Setup checks the controllers "
                    "and\nremoves xHCI98; if the check fails, it puts xHCI98 "
                    "back and removes this\npackage. ",
                    "USB keyboards and mice on\nthose controllers stop for "
                    "a moment while each controller changes driver.\nStor98 "
                    "and NUSB's files are kept. Windows must be restarted to "
                    "finish.\n");
}

/* ---- a journal found by a Setup run ---------------------------------------- */

int inst_upg_after_take(int outcome)
{
    switch (outcome) {
    case JRN_T_NONE:
    case JRN_T_DONE:
    case JRN_T_ROLLED:
    case JRN_T_CLOSED:
        return UPG_GO_ON;
    case JRN_T_SPENT:
        return UPG_OFFER;
    default:
        /* A restart owed, steps left, a failed rollback, a journal not
         * read: nothing else is done in this run. */
        return UPG_STOP;
    }
}

int inst_upg_offer_here(int window, int yes, int unattended)
{
    return !window && !yes && !unattended;
}

/* ---- the facts ---------------------------------------------------------------- */

int inst_upg_rolled(const char *result)
{
    const char *semi;

    if (result == NULL) {
        return 0;
    }
    semi = strchr(result, ';');
    if (semi == NULL) {
        return 0;
    }
    return strncmp(semi + 1, "put back:", 9) == 0;
}

int inst_upg_id(unsigned long hi, unsigned long lo, unsigned long pid,
                char *buf, size_t cap)
{
    char t[48];

    sprintf(t, "%08lx%08lx-%lx", hi & 0xFFFFFFFFUL, lo & 0xFFFFFFFFUL,
            pid & 0xFFFFFFFFUL);
    if (strlen(t) + 1 > cap || strlen(t) + 1 > JRN_ID_CHARS) {
        return 0;
    }
    strcpy(buf, t);
    return 1;
}

/* ---- the controllers and the devices beneath -------------------------------- */

int inst_upg_binding(const char *image, char *out, size_t cap)
{
    size_t n = 0;

    while (image[n] != '\0' && image[n] != '.') {
        n++;
    }
    if (n == 0 || n + 1 > cap) {
        return 0;
    }
    memcpy(out, image, n);
    out[n] = '\0';
    for (n = 0; out[n] != '\0'; n++) {
        out[n] = (char)lower((unsigned char)out[n]);
    }
    return 1;
}

int inst_upg_x98_root(const char *id)
{
    static const char *const roots[] = {
        "USB\\XHCI98_ROOT_HUB", "XHCI98\\ROOT_HUB"
    };
    unsigned i;

    for (i = 0; i < sizeof(roots) / sizeof(roots[0]); i++) {
        size_t n = strlen(roots[i]);

        /* The id itself, or one of its forms (_ROOT_HUB30, &..) after it,
         * then its instance part. */
        if (strlen(id) >= n && eq_in(id, roots[i], n) &&
            strchr(id + n, '\\') != NULL) {
            return 1;
        }
    }
    return 0;
}

int inst_upg_x98_uas_child(const char *id)
{
    static const char prefix[] = "XHCIUAS\\";
    return eq_in(id, prefix, sizeof(prefix) - 1);
}

int inst_upg_dev_part(const char *id, char *out, size_t cap)
{
    const char *last = strrchr(id, '\\');
    size_t n;

    if (last == NULL || last == id) {
        return 0;
    }
    n = (size_t)(last - id);
    if (n + 1 > cap) {
        return 0;
    }
    memcpy(out, id, n);
    out[n] = '\0';
    return 1;
}

int inst_upg_list_add(char *list, size_t cap, const char *devId)
{
    if (devId[0] == '\0' || strchr(devId, '\t') != NULL ||
        strlen(list) + strlen(devId) + 2 > cap) {
        return 0;
    }
    strcat(list, devId);
    strcat(list, "\t");
    return 1;
}

/* How many entries of list equal the entry at e (n characters). */
static unsigned list_count(const char *list, const char *e, size_t n)
{
    const char *p = list;
    unsigned c = 0;

    while (*p != '\0') {
        const char *t = strchr(p, '\t');
        size_t m = t != NULL ? (size_t)(t - p) : strlen(p);

        if (m == n && eq_in(p, e, n)) {
            c++;
        }
        if (t == NULL) {
            break;
        }
        p = t + 1;
    }
    return c;
}

int inst_upg_below_met(const char *kept, const char *now, const char **missing)
{
    const char *p = kept;

    if (missing != NULL) {
        *missing = NULL;
    }
    while (*p != '\0') {
        const char *t = strchr(p, '\t');
        size_t m = t != NULL ? (size_t)(t - p) : strlen(p);

        if (m > 0 && list_count(now, p, m) < list_count(kept, p, m)) {
            if (missing != NULL) {
                *missing = p;
            }
            return 0;
        }
        if (t == NULL) {
            break;
        }
        p = t + 1;
    }
    return 1;
}

/* ---- the data texts ------------------------------------------------------------ */

int inst_upg_dword(unsigned long v, char *buf, size_t cap)
{
    if (cap < 11) {
        return 0;
    }
    sprintf(buf, "4:%02lx%02lx%02lx%02lx", v & 0xFFUL, (v >> 8) & 0xFFUL,
            (v >> 16) & 0xFFUL, (v >> 24) & 0xFFUL);
    return 1;
}

int inst_upg_copy_add(char *buf, size_t cap, const char *name,
                      unsigned long type, const unsigned char *data,
                      size_t n)
{
    size_t have = strlen(buf);
    size_t len = strlen(name);
    char head[40];
    size_t i;

    sprintf(head, "%lu:", (unsigned long)len);
    /* head, name, '=', the type and ':', the hex, ';', the end. */
    if (have + strlen(head) + len + 1 + 12 + 2 * n + 2 > cap) {
        return 0;
    }
    strcat(buf, head);
    strcat(buf, name);
    sprintf(buf + strlen(buf), "=%lx:", type);
    for (i = 0; i < n; i++) {
        sprintf(buf + strlen(buf), "%02x", (unsigned)data[i]);
    }
    strcat(buf, ";");
    return 1;
}

/* One value of a copy at p: its name's place and length, and the end of
 * the whole value (after its ';'). 1 parsed; 0 the end of the text; -1
 * not a value of that form. */
static int copy_at(const char *p, const char **name, size_t *nameLen,
                   const char **type, const char **next)
{
    unsigned long len = 0;
    const char *q = p;
    const char *semi;

    if (*p == '\0') {
        return 0;
    }
    while (*q >= '0' && *q <= '9') {
        len = len * 10 + (unsigned long)(*q - '0');
        if (len > 16383UL) {
            return -1;
        }
        q++;
    }
    if (q == p || *q != ':') {
        return -1;
    }
    q++;
    if (strlen(q) < len + 1 || q[len] != '=') {
        return -1;
    }
    *name = q;
    *nameLen = (size_t)len;
    *type = q + len + 1;
    semi = strchr(*type, ';');
    if (semi == NULL || strchr(*type, ':') == NULL ||
        strchr(*type, ':') > semi) {
        return -1;
    }
    *next = semi + 1;
    return 1;
}

/* Names compared as the registry compares them: without regard to case. */
static int name_cmp(const char *a, size_t an, const char *b, size_t bn)
{
    size_t i;

    for (i = 0; i < an && i < bn; i++) {
        int x = lower((unsigned char)a[i]);
        int y = lower((unsigned char)b[i]);

        if (x != y) {
            return x < y ? -1 : 1;
        }
    }
    if (an == bn) {
        return 0;
    }
    return an < bn ? -1 : 1;
}

int inst_upg_copy_sort(char *text)
{
    static const char *at[UPG_COPY_MAX];
    static size_t len[UPG_COPY_MAX];
    static const char *nm[UPG_COPY_MAX];
    static size_t nl[UPG_COPY_MAX];
    static char tmp[JRN_DATA_CHARS];
    const char *p = text;
    const char *type;
    const char *next;
    /* MSVC 6 /O2 scales the backwards loop's index before testing it
     * against zero. Its translated lower bound must stay signed. */
    int count = 0;
    int i;
    int k;
    int r;

    if (strlen(text) >= sizeof(tmp)) {
        return 0;
    }
    while ((r = copy_at(p, &nm[count], &nl[count], &type, &next)) == 1) {
        at[count] = p;
        len[count] = (size_t)(next - p);
        p = next;
        if (++count >= UPG_COPY_MAX && *p != '\0') {
            return 0;
        }
    }
    if (r < 0) {
        return 0;
    }
    /* Insertion sort: a key holds few values. */
    for (i = 1; i < count; i++) {
        const char *a = at[i];
        size_t al = len[i];
        const char *an = nm[i];
        size_t anl = nl[i];

        for (k = i; k > 0 && name_cmp(nm[k - 1], nl[k - 1], an, anl) > 0;
             k--) {
            at[k] = at[k - 1];
            len[k] = len[k - 1];
            nm[k] = nm[k - 1];
            nl[k] = nl[k - 1];
        }
        at[k] = a;
        len[k] = al;
        nm[k] = an;
        nl[k] = anl;
    }
    tmp[0] = '\0';
    for (i = 0; i < count; i++) {
        strncat(tmp, at[i], len[i]);
    }
    strcpy(text, tmp);
    return 1;
}

int inst_upg_copy_item(const char *text, unsigned index, char *name,
                       size_t nameCap, unsigned long *type, char *data,
                       size_t dataCap)
{
    const char *p = text;
    const char *nm;
    const char *ty;
    const char *next;
    const char *colon;
    size_t nl;
    unsigned i = 0;
    unsigned long t = 0;
    int r;

    while ((r = copy_at(p, &nm, &nl, &ty, &next)) == 1) {
        if (i == index) {
            colon = strchr(ty, ':');
            if (nl + 1 > nameCap || (size_t)(next - 1 - (colon + 1)) + 1 >
                                        dataCap) {
                return -1;
            }
            for (; ty < colon; ty++) {
                if (hexval((unsigned char)*ty) < 0) {
                    return -1;
                }
                t = t * 16 + (unsigned long)hexval((unsigned char)*ty);
            }
            memcpy(name, nm, nl);
            name[nl] = '\0';
            memcpy(data, colon + 1, (size_t)(next - 1 - (colon + 1)));
            data[next - 1 - (colon + 1)] = '\0';
            *type = t;
            return 1;
        }
        i++;
        p = next;
    }
    return r < 0 ? -1 : 0;
}

/* ---- DevicePath ------------------------------------------------------------------ */

/* 1 when entry (n characters) is dir or a folder under it. */
static int under(const char *entry, size_t n, const char *dir)
{
    size_t d;

    if (dir == NULL || dir[0] == '\0') {
        return 0;
    }
    d = strlen(dir);
    while (d > 0 && dir[d - 1] == '\\') {
        d--;
    }
    while (n > 0 && entry[n - 1] == '\\') {
        n--;
    }
    if (d == 0 || n < d || !eq_in(entry, dir, d)) {
        return 0;
    }
    return n == d || entry[d] == '\\';
}

int inst_upg_devicepath(const char *former, const char *windir,
                        const char *x98Dir, char *out, size_t cap)
{
    static char text[JRN_DATA_CHARS / 2 + 2];
    static char kept[JRN_DATA_CHARS / 2 + 2];
    char winX98[UPG_PATH_CHARS];
    const char *p;
    const char *start;
    unsigned long type = 0;
    size_t n = 0;
    size_t i;
    int nul = 0;
    int took = 0;
    int first = 1;

    for (p = former; hexval((unsigned char)*p) >= 0; p++) {
        type = type * 16 + (unsigned long)hexval((unsigned char)*p);
    }
    if (p == former || *p != ':' ||
        (type != UPG_REG_SZ && type != UPG_REG_EXPAND_SZ)) {
        return 0;
    }
    for (p++; p[0] != '\0'; p += 2) {
        int hi = hexval((unsigned char)p[0]);
        int lo = hexval((unsigned char)p[1]);

        if (hi < 0 || lo < 0 || n + 1 >= sizeof(text)) {
            return 0;
        }
        text[n++] = (char)(hi * 16 + lo);
    }
    text[n] = '\0';
    if (n > 0 && text[n - 1] == '\0') {
        nul = 1;
    }
    if (strlen(windir) + 8 > sizeof(winX98)) {
        return 0;
    }
    strcpy(winX98, windir);
    strcat(winX98, "\\XHCI98");
    kept[0] = '\0';
    start = text;
    for (;;) {
        const char *end = strchr(start, ';');
        size_t len = end != NULL ? (size_t)(end - start) : strlen(start);

        if (under(start, len, "C:\\XHCI98") || under(start, len, winX98) ||
            under(start, len, x98Dir)) {
            took = 1;
        } else {
            if (strlen(kept) + len + 2 > sizeof(kept)) {
                return 0;
            }
            if (!first) {
                strcat(kept, ";");
            }
            strncat(kept, start, len);
            first = 0;
        }
        if (end == NULL) {
            break;
        }
        start = end + 1;
    }
    if (!took) {
        if (strlen(former) + 1 > cap) {
            return 0;
        }
        strcpy(out, former);
        return 1;
    }
    n = strlen(kept);
    if (12 + 2 * (n + 1) > cap) {
        return 0;
    }
    sprintf(out, "%lx:", type);
    for (i = 0; i < n; i++) {
        sprintf(out + strlen(out), "%02x", (unsigned)(unsigned char)kept[i]);
    }
    if (nul) {
        strcat(out, "00");
    }
    return 1;
}

/* ---- the rollback material: an INF's files ---------------------------------- */

#define UPG_LINE 600

/* The next line of t from *p: copied into line with its comment taken off
 * and its spaces trimmed. 0 at the end of the text. */
static int next_line(const char **p, char *line, size_t cap)
{
    const char *s = *p;
    const char *e;
    size_t n;
    size_t i;
    int quote = 0;

    if (*s == '\0') {
        return 0;
    }
    e = s;
    while (*e != '\0' && *e != '\n' && *e != '\r') {
        e++;
    }
    n = (size_t)(e - s);
    if (n >= cap) {
        n = cap - 1;
    }
    memcpy(line, s, n);
    line[n] = '\0';
    for (i = 0; line[i] != '\0'; i++) {
        if (line[i] == '"') {
            quote = !quote;
        } else if (line[i] == ';' && !quote) {
            line[i] = '\0';
            break;
        }
    }
    while (*e == '\r' || *e == '\n') {
        e++;
    }
    *p = e;
    /* Trim. */
    n = strlen(line);
    while (n > 0 && (line[n - 1] == ' ' || line[n - 1] == '\t')) {
        line[--n] = '\0';
    }
    i = 0;
    while (line[i] == ' ' || line[i] == '\t') {
        i++;
    }
    if (i > 0) {
        memmove(line, line + i, strlen(line + i) + 1);
    }
    return 1;
}

/* The text after the section's header line, or NULL. */
static const char *section_at(const char *inf, const char *name)
{
    static char line[UPG_LINE];
    const char *p = inf;
    const char *after;

    while (next_line(&p, line, sizeof(line))) {
        size_t n = strlen(line);

        after = p;
        if (n >= 2 && line[0] == '[' && line[n - 1] == ']') {
            line[n - 1] = '\0';
            if (eq_i(line + 1, name)) {
                return after;
            }
        }
    }
    return NULL;
}

/* The key and value of an entry line "key = value": 1 when the line is
 * one, key and value trimmed in place. */
static int entry_of(char *line, char **key, char **value)
{
    char *eq = strchr(line, '=');
    char *k;
    size_t n;

    if (eq == NULL || line[0] == '[') {
        return 0;
    }
    *eq = '\0';
    k = line;
    n = strlen(k);
    while (n > 0 && (k[n - 1] == ' ' || k[n - 1] == '\t')) {
        k[--n] = '\0';
    }
    *key = k;
    *value = eq + 1;
    while (**value == ' ' || **value == '\t') {
        (*value)++;
    }
    return 1;
}

/* The next comma-separated field of *p, trimmed, into out; 0 at the end. */
static int next_field(const char **p, char *out, size_t cap)
{
    const char *s = *p;
    const char *e;
    size_t n;

    if (s == NULL) {
        return 0;
    }
    e = strchr(s, ',');
    n = e != NULL ? (size_t)(e - s) : strlen(s);
    while (n > 0 && (*s == ' ' || *s == '\t')) {
        s++;
        n--;
    }
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) {
        n--;
    }
    if (n >= cap) {
        return -1;
    }
    memcpy(out, s, n);
    out[n] = '\0';
    *p = e != NULL ? e + 1 : NULL;
    return 1;
}

/* [DestinationDirs]'s entry for a list (or DefaultDestDir): its directory
 * id and subfolder. 1 found and known; 0 none; -1 an id not known. */
static int dest_of(const char *inf, const char *list, int *dirid, char *sub,
                   size_t cap)
{
    static char line[UPG_LINE];
    char field[UPG_PATH_CHARS];
    const char *p = section_at(inf, "DestinationDirs");
    const char *v;
    char *key;
    char *value;
    long id;
    char *endp;

    if (p == NULL) {
        return 0;
    }
    while (next_line(&p, line, sizeof(line))) {
        if (line[0] == '[') {
            break;
        }
        if (!entry_of(line, &key, &value) || !eq_i(key, list)) {
            continue;
        }
        v = value;
        if (next_field(&v, field, sizeof(field)) != 1) {
            return -1;
        }
        id = strtol(field, &endp, 10);
        if (endp == field || *endp != '\0' ||
            (id != UPG_DIRID_WINDIR && id != UPG_DIRID_SYSTEM &&
             id != UPG_DIRID_DRIVERS && id != UPG_DIRID_INF)) {
            return -1;
        }
        *dirid = (int)id;
        sub[0] = '\0';
        if (v != NULL && next_field(&v, sub, cap) != 1) {
            return -1;
        }
        return 1;
    }
    return 0;
}

static int give(void (*fn)(void *, int, const char *), void *arg, int dirid,
                const char *sub, const char *name)
{
    char path[UPG_PATH_CHARS];

    if (name[0] == '\0' || strlen(sub) + strlen(name) + 2 > sizeof(path)) {
        return 0;
    }
    path[0] = '\0';
    if (sub[0] != '\0') {
        strcpy(path, sub);
        strcat(path, "\\");
    }
    strcat(path, name);
    fn(arg, dirid, path);
    return 1;
}

int inst_upg_inf_files(const char *inf, const char *section,
                       void (*fn)(void *arg, int dirid, const char *path),
                       void *arg)
{
    static char line[UPG_LINE];
    static char vals[UPG_LINE];
    static char fline[UPG_LINE];
    char list[UPG_PATH_CHARS];
    char sub[UPG_PATH_CHARS];
    char name[UPG_PATH_CHARS];
    const char *p;
    const char *v;
    const char *q;
    char *key;
    char *value;
    size_t run = 0;
    int dirid;
    int r;

    /* A line too long for the reader would be cut, and a file named past
     * the cut not checked: such an INF is not read. */
    for (q = inf; *q != '\0'; q++) {
        run = (*q == '\r' || *q == '\n') ? 0 : run + 1;
        if (run >= UPG_LINE) {
            return -1;
        }
    }
    p = section_at(inf, section);
    if (p == NULL) {
        return 0;
    }
    while (next_line(&p, line, sizeof(line))) {
        if (line[0] == '[') {
            break;
        }
        if (!entry_of(line, &key, &value) || !eq_i(key, "CopyFiles")) {
            continue;
        }
        copy_cut(vals, sizeof(vals), value);
        v = vals;
        while ((r = next_field(&v, list, sizeof(list))) != 0) {
            if (r < 0) {
                return -1;
            }
            if (list[0] == '\0') {
                continue;
            }
            if (list[0] == '@') {
                if (dest_of(inf, "DefaultDestDir", &dirid, sub,
                            sizeof(sub)) != 1 ||
                    !give(fn, arg, dirid, sub, list + 1)) {
                    return -1;
                }
                continue;
            }
            r = dest_of(inf, list, &dirid, sub, sizeof(sub));
            if (r == 0) {
                r = dest_of(inf, "DefaultDestDir", &dirid, sub, sizeof(sub));
            }
            if (r != 1) {
                return -1;
            }
            q = section_at(inf, list);
            if (q == NULL) {
                return -1;
            }
            while (next_line(&q, fline, sizeof(fline))) {
                const char *f = fline;

                if (fline[0] == '[') {
                    break;
                }
                if (fline[0] == '\0') {
                    continue;
                }
                if (next_field(&f, name, sizeof(name)) != 1 ||
                    !give(fn, arg, dirid, sub, name)) {
                    return -1;
                }
            }
        }
    }
    return 1;
}

/* ---- stage 1's steps ---------------------------------------------------------------- */

static JRN_ENTRY upgE;
static char upgCur[JRN_DATA_CHARS];

static void why_set(char *why, size_t cap, const char *a, const char *b)
{
    if (why == NULL || cap == 0) {
        return;
    }
    why[0] = '\0';
    if (strlen(a) + strlen(b) + 1 <= cap) {
        strcpy(why, a);
        strcat(why, b);
    } else {
        copy_cut(why, cap, a);
    }
}

/* Win98 DDK inc/win98/REGSTR.H: ConfigFlags, REINSTALL, FAILEDINSTALL.
 * This value gets its own write-ahead entry so either half of the move
 * can be undone after an interruption. */
#define UPG_CFG_REINSTALL      0x20
#define UPG_CFG_FAILEDINSTALL  0x40
#define UPG_REG_BINARY         3UL

static int upg_uas_reinstall(JRN *j, const char *target)
{
    const char *bar = strchr(target, '|');
    const JRN_IO *io = j->Io;
    unsigned char flags[4] = {0, 0, 0, 0};
    unsigned long type = UPG_REG_BINARY;
    size_t idLen;
    size_t n;

    if (bar == NULL || bar == target) {
        return 0;
    }
    idLen = (size_t)(bar - target);
    if (idLen + sizeof("Enum\\|ConfigFlags") > sizeof(upgE.Target)) {
        return 0;
    }
    memset(&upgE, 0, sizeof(upgE));
    upgE.Kind = JRN_K_VALUE;
    sprintf(upgE.Target, "Enum\\%.*s|ConfigFlags", (int)idLen, target);
    if (io->Read(io->Ctx, upgE.Kind, upgE.Target, upgE.Former,
                 sizeof(upgE.Former)) != JRN_PRESENT) {
        return 0;
    }
    if (strcmp(upgE.Former, "-") != 0 &&
        (!inst_upg_value_bytes(upgE.Former, &type, flags, sizeof(flags), &n) ||
         n != sizeof(flags) ||
         (type != UPG_REG_BINARY && type != UPG_REG_DWORD))) {
        return 0;
    }
    flags[0] = (unsigned char)((flags[0] & ~UPG_CFG_FAILEDINSTALL) |
                               UPG_CFG_REINSTALL);
    sprintf(upgE.New, "%lx:%02x%02x%02x%02x", type, (unsigned)flags[0],
            (unsigned)flags[1], (unsigned)flags[2], (unsigned)flags[3]);
    return strcmp(upgE.Former, upgE.New) == 0 || inst_jrn_change(j, &upgE);
}

int inst_upg_stage1(JRN *j, const UPG_STEP *steps, unsigned count,
                    const UPG_CTX *ctx, unsigned *changed, char *why,
                    size_t cap)
{
    const JRN_IO *io = j->Io;
    unsigned i;

    if (changed != NULL) {
        *changed = 0;
    }
    if (j->State != JRN_S_OPEN) {
        why_set(why, cap, "the journal is not open", "");
        return 0;
    }
    for (i = 0; i < count; i++) {
        const UPG_STEP *s = &steps[i];

        if (strlen(s->Target) >= sizeof(upgE.Target)) {
            why_set(why, cap, "a target too long: ", "");
            return 0;
        }
        if (io->Read(io->Ctx, s->Kind, s->Target, upgCur, sizeof(upgCur)) !=
                JRN_PRESENT) {
            why_set(why, cap, "not read: ", s->Target);
            return 0;
        }
        memset(&upgE, 0, sizeof(upgE));
        upgE.Kind = s->Kind;
        strcpy(upgE.Target, s->Target);
        strcpy(upgE.Former, upgCur);
        switch (s->Rule) {
        case UPG_R_DEVICE:
        case UPG_R_HOSTIF: {
            const char *ours = s->Rule == UPG_R_DEVICE ? UPG_SVC_OURS
                                                       : UPG_CM_OURS;
            const char *theirs = s->Rule == UPG_R_DEVICE ? UPG_SVC_THEIRS
                                                         : UPG_CM_THEIRS;

            if (eq_i(upgCur, ours)) {
                continue;               /* moved already */
            }
            if (!eq_i(upgCur, theirs)) {
                why_set(why, cap, s->Rule == UPG_R_DEVICE ?
                        "a controller is on another driver now: " :
                        "a host interface is on another driver now: ",
                        s->Target);
                return 0;
            }
            strcpy(upgE.New, ours);
            break;
        }
        case UPG_R_UAS:
            if (!eq_i(upgCur, UPG_UAS_THEIRS) ||
                (s->New != NULL && strcmp(s->New, "-") != 0)) {
                why_set(why, cap, "a UAS device binding changed: ", s->Target);
                return 0;
            }
            strcpy(upgE.New, s->New != NULL ? s->New : UPG_UAS_OURS);
            break;
        case UPG_R_TREEOFF: {
            static char cmd[JRN_DATA_CHARS / 2];
            static unsigned char raw[JRN_DATA_CHARS / 2];
            unsigned long vt = 0;
            size_t vn = 0;
            int own = 0;

            if (strcmp(upgCur, "-") == 0) {
                continue;               /* absent */
            }
            if (s->Kind == JRN_K_OTHER) {
                own = inst_upg_copy_text(upgCur, "command", cmd,
                                         sizeof(cmd)) == 1 &&
                      inst_x98_run_is_theirs(cmd);
            } else if (inst_upg_value_bytes(upgCur, &vt, raw, sizeof(raw) - 1,
                                            &vn) &&
                       (vt == 1 || vt == 2)) {
                raw[vn] = 0;
                own = inst_x98_run_is_theirs((const char *)raw);
            }
            if (!own) {
                continue;               /* not xHCI98's: left */
            }
            strcpy(upgE.New, "-");
            break;
        }
        case UPG_R_SET:
            if (s->New == NULL || strlen(s->New) >= sizeof(upgE.New)) {
                why_set(why, cap, "no data for: ", s->Target);
                return 0;
            }
            if (strcmp(upgCur, "-") == 0 || strcmp(upgCur, s->New) == 0) {
                continue;               /* absent, or already so */
            }
            strcpy(upgE.New, s->New);
            break;
        case UPG_R_FILTERS:
            /* The list as read now, not as the sweep read it, so that a
             * name another program added since is kept (record 0056,
             * section 8). */
            if (!inst_upg_filters_out(upgCur, upgE.New, sizeof(upgE.New))) {
                why_set(why, cap, "a filter list not read: ", s->Target);
                return 0;
            }
            if (strcmp(upgE.New, upgCur) == 0) {
                continue;
            }
            break;
        case UPG_R_DEVICEPATH:
            if (strcmp(upgCur, "-") == 0) {
                continue;
            }
            if (ctx == NULL || ctx->Windir == NULL ||
                !inst_upg_devicepath(upgCur, ctx->Windir, ctx->X98Dir,
                                     upgE.New, sizeof(upgE.New))) {
                why_set(why, cap, "DevicePath not read: ", s->Target);
                return 0;
            }
            if (strcmp(upgE.New, upgCur) == 0) {
                continue;
            }
            break;
        default:
            why_set(why, cap, "a step of no known rule: ", s->Target);
            return 0;
        }
        if (!inst_jrn_change(j, &upgE)) {
            why_set(why, cap, "a change failed: ", s->Target);
            return 0;
        }
        if (s->Rule == UPG_R_UAS && s->New != NULL &&
            !upg_uas_reinstall(j, s->Target)) {
            why_set(why, cap, "a change failed: ", s->Target);
            return 0;
        }
        if (changed != NULL) {
            (*changed)++;
        }
    }
    return 1;
}

/* ---- a key given its copy ------------------------------------------------------------ */

static char upgKeyA[JRN_DATA_CHARS];
static char upgKeyB[JRN_DATA_CHARS];

/* 1 when the copy has a value of that name (any case). */
static int copy_has(const char *copy, const char *name)
{
    static char nm[JRN_TARGET_CHARS];
    static char hex[JRN_DATA_CHARS];
    unsigned long t;
    unsigned i;
    int r;

    for (i = 0; (r = inst_upg_copy_item(copy, i, nm, sizeof(nm), &t, hex,
                                        sizeof(hex))) == 1; i++) {
        if (eq_i(nm, name)) {
            return 1;
        }
    }
    return 0;
}

int inst_upg_key_put(const UPG_KEYIO *io, const char *copy)
{
    static char nm[JRN_TARGET_CHARS];
    static char hex[JRN_DATA_CHARS];
    unsigned long t;
    unsigned i;
    int r;

    if (strlen(copy) >= sizeof(upgKeyA)) {
        return 0;
    }
    strcpy(upgKeyA, copy);
    if (!inst_upg_copy_sort(upgKeyA)) {
        return 0;
    }
    for (i = 0; (r = inst_upg_copy_item(upgKeyA, i, nm, sizeof(nm), &t, hex,
                                        sizeof(hex))) == 1; i++) {
        if (!io->Set(io->Ctx, nm, t, hex)) {
            return 0;
        }
    }
    if (r < 0) {
        return 0;
    }
    /* The values the copy does not have, deleted. */
    if (io->Read(io->Ctx, upgKeyB, sizeof(upgKeyB)) != JRN_PRESENT) {
        return 0;
    }
    for (i = 0; (r = inst_upg_copy_item(upgKeyB, i, nm, sizeof(nm), &t, hex,
                                        sizeof(hex))) == 1; i++) {
        if (!copy_has(upgKeyA, nm) && !io->Del(io->Ctx, nm)) {
            return 0;
        }
    }
    if (r < 0) {
        return 0;
    }
    /* Read back whole. */
    if (io->Read(io->Ctx, upgKeyB, sizeof(upgKeyB)) != JRN_PRESENT ||
        !inst_upg_copy_sort(upgKeyB)) {
        return 0;
    }
    return strcmp(upgKeyA, upgKeyB) == 0;
}

/* ---- the steps and keys by xHCI98's names ---------------------------------------------- */

#define UPG_SVC_KEY "SYSTEM\\CurrentControlSet\\Services\\"

int inst_upg_key_target(const char *target, const char **path)
{
    if (strncmp(target, "key|", 4) != 0 || target[4] == '\0') {
        return 0;
    }
    *path = target + 4;
    return 1;
}

unsigned inst_upg_tail_steps(int nt, UPG_STEP *steps, unsigned cap)
{
    static const char start4[] = "4:04000000";
    unsigned n = 0;

#define UPG_ADD(rule, kind, target, data) \
    do { \
        if (n < cap) { \
            steps[n].Rule = (rule); \
            steps[n].Kind = (kind); \
            steps[n].Target = (target); \
            steps[n].New = (data); \
            n++; \
        } \
    } while (0)

    if (nt) {
        /* Step 8: the boot-start helpers kept from starting; then the
         * PCI-port filters, whose names step 6 took out of every root bus
         * before (record 0056, section 8). */
        UPG_ADD(UPG_R_SET, JRN_K_VALUE, UPG_SVC_KEY "xhcihlpr|Start", start4);
        UPG_ADD(UPG_R_SET, JRN_K_VALUE, UPG_SVC_KEY "xhcimsi|Start", start4);
        UPG_ADD(UPG_R_SET, JRN_K_VALUE, UPG_SVC_KEY "xhcipfw|Start", start4);
        UPG_ADD(UPG_R_SET, JRN_K_VALUE, UPG_SVC_KEY "xhcipff|Start", start4);
    } else {
        /* Step 8 on 98 SE and ME: xHCI98's folders off DevicePath; XHCIPFW's
         * static VxD kept from loading, its key and file kept for the
         * rollback (design record 0002, section 6.4). */
        UPG_ADD(UPG_R_DEVICEPATH, JRN_K_VALUE,
                "Software\\Microsoft\\Windows\\CurrentVersion|DevicePath",
                NULL);
        UPG_ADD(UPG_R_SET, JRN_K_VALUE,
                "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW|StaticVxD",
                "-");
    }
    /* Step 9: the Tree's value at login, the copies a turned-off entry
     * leaves of it (an absent one is skipped, a deleted one restored by
     * the rollback as it was), the uninstall entry. */
    UPG_ADD(UPG_R_SET, JRN_K_VALUE,
            "Software\\Microsoft\\Windows\\CurrentVersion\\Run|"
            UPG_TREE_NAME, "-");
    if (nt) {
        UPG_ADD(UPG_R_SET, JRN_K_VALUE, UPG_TREE_APPROVED "|" UPG_TREE_NAME,
                "-");
        UPG_ADD(UPG_R_TREEOFF, JRN_K_OTHER, "key|" UPG_TREE_OFF_NT, "-");
    } else {
        UPG_ADD(UPG_R_TREEOFF, JRN_K_VALUE, UPG_TREE_OFF_9X "|" UPG_TREE_NAME,
                "-");
    }
    UPG_ADD(UPG_R_SET, JRN_K_OTHER,
            "key|Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\"
            "xhci98", "-");
#undef UPG_ADD
    return n;
}

int inst_upg_late_target(int kind, const char *target)
{
    UPG_STEP s[UPG_TAIL_MAX];
    unsigned n;
    unsigned i;
    int nt;

    if (target == NULL) {
        return 0;
    }
    /* Step 9's entries of either family: the steps from the Tree's Run
     * value on. */
    for (nt = 0; nt <= 1; nt++) {
        n = inst_upg_tail_steps(nt, s, UPG_TAIL_MAX);
        for (i = 0; i < n; i++) {
            if (strcmp(s[i].Target, "Software\\Microsoft\\Windows\\"
                                    "CurrentVersion\\Run|" UPG_TREE_NAME)
                    == 0) {
                break;
            }
        }
        for (; i < n; i++) {
            if (s[i].Kind == kind && eq_i(s[i].Target, target)) {
                return 1;
            }
        }
    }
    return 0;
}

unsigned inst_upg_tail_part(int nt, int late, UPG_STEP *steps, unsigned cap)
{
    UPG_STEP all[UPG_TAIL_MAX];
    unsigned n = inst_upg_tail_steps(nt, all, UPG_TAIL_MAX);
    unsigned i;
    unsigned k = 0;

    for (i = 0; i < n; i++) {
        if (!inst_upg_late_target(all[i].Kind, all[i].Target) == !late) {
            if (k < cap) {
                steps[k++] = all[i];
            }
        }
    }
    return k;
}

int inst_upg_theirs(const char *name)
{
    return name != NULL && (eq_i(name, UPG_SVC_THEIRS) ||
                            eq_i(name, UPG_CM_THEIRS));
}

int inst_upg_ours(const char *name)
{
    return name != NULL && (eq_i(name, UPG_SVC_OURS) ||
                            eq_i(name, UPG_CM_OURS));
}

int inst_upg_uas_sample(const char *binding, int state, int last)
{
    /* Absent: nothing of it runs, on either stack, whatever its key reads. */
    if (state == UPG_DEV_ABSENT) {
        return UPG_UAS_PASSED;
    }
    if (binding != NULL && state == UPG_DEV_STARTED &&
        eq_i(binding, UPG_UAS_OURS)) {
        return UPG_UAS_PASSED;
    }
    if (!last) {
        return UPG_UAS_WAIT;
    }
    /* A UAS drive is never a reason to give every controller back to
     * xHCI98 (the maintainers' decision refining Q2258): one still on
     * xhciuas, one on rdcuas that did not start, or one not read, is
     * reinstalled by Windows after xHCI98's removals (design record 0056,
     * section 11). */
    if (binding == NULL || state == UPG_DEV_UNREAD ||
        eq_i(binding, UPG_UAS_THEIRS) || eq_i(binding, UPG_UAS_OURS)) {
        return UPG_UAS_REINSTALL;
    }
    return UPG_UAS_ACCEPTED;
}

/* ---- the UAS drives Windows reinstalls (record 0056, section 11) ---------- */

#define UPG_REDO_ID 512             /* an id or a parent, at most  */

static int redo_usable(const char *s)
{
    return strchr(s, '|') == NULL && strchr(s, ';') == NULL;
}

/* Where entry i starts in list and how long it is (its ';' included); 0
 * none. */
static const char *redo_at(const char *list, unsigned i, size_t *len)
{
    const char *p = list;
    const char *end;

    for (;;) {
        if (*p == '\0') {
            return NULL;
        }
        end = strchr(p, ';');
        if (end == NULL) {
            *len = strlen(p);
            return i == 0 ? p : NULL;
        }
        if (i == 0) {
            *len = (size_t)(end - p) + 1;
            return p;
        }
        i--;
        p = end + 1;
    }
}

int inst_upg_redo_get(const char *list, unsigned i, char *mark, char *id,
                      size_t idCap, char *parent, size_t parentCap)
{
    size_t len;
    const char *p = redo_at(list, i, &len);
    const char *a;
    const char *b;

    if (p == NULL) {
        return 0;
    }
    if (len < 4 || p[len - 1] != ';' || p[1] != '|') {
        return -1;
    }
    a = p + 2;
    b = memchr(a, '|', len - 2);
    if (b == NULL || b == a || (size_t)(b - a) >= idCap ||
        (size_t)(p + len - 1 - (b + 1)) >= parentCap) {
        return -1;
    }
    *mark = p[0];
    memcpy(id, a, (size_t)(b - a));
    id[b - a] = '\0';
    memcpy(parent, b + 1, (size_t)(p + len - 1 - (b + 1)));
    parent[p + len - 1 - (b + 1)] = '\0';
    return 1;
}

static int redo_find(const char *list, const char *id, unsigned *at)
{
    char mark;
    char got[UPG_REDO_ID];
    char parent[UPG_REDO_ID];
    unsigned i;
    int r;

    for (i = 0; (r = inst_upg_redo_get(list, i, &mark, got, sizeof(got),
                                       parent, sizeof(parent))) != 0; i++) {
        if (r == 1 && eq_i(got, id)) {
            *at = i;
            return 1;
        }
    }
    return 0;
}

int inst_upg_redo_add(char *list, size_t cap, const char *id)
{
    unsigned at;
    size_t used = strlen(list);

    if (id[0] == '\0' || !redo_usable(id) || strlen(id) >= UPG_REDO_ID) {
        return 0;
    }
    if (redo_find(list, id, &at)) {
        return 1;
    }
    if (used + strlen(id) + 5 > cap) {
        return 0;
    }
    sprintf(list + used, "%c|%s|;", UPG_REDO_NOTED, id);
    return 1;
}

int inst_upg_redo_set(char *list, size_t cap, const char *id, char mark,
                      const char *parent)
{
    char out[UPG_REDO_CHARS];
    char m;
    char got[UPG_REDO_ID];
    char par[UPG_REDO_ID];
    unsigned at;
    unsigned i;
    size_t used = 0;
    size_t need;
    int r;

    if (!redo_find(list, id, &at) ||
        (parent != NULL &&
         (!redo_usable(parent) || strlen(parent) >= UPG_REDO_ID))) {
        return 0;
    }
    out[0] = '\0';
    for (i = 0; (r = inst_upg_redo_get(list, i, &m, got, sizeof(got), par,
                                       sizeof(par))) != 0; i++) {
        if (r < 0) {
            return 0;
        }
        if (i == at) {
            m = mark;
            if (parent != NULL) {
                strcpy(par, parent);
            }
        }
        need = strlen(got) + strlen(par) + 4;
        if (used + need + 1 > sizeof(out) || used + need + 1 > cap) {
            return 0;
        }
        sprintf(out + used, "%c|%s|%s;", m, got, par);
        used += need;
    }
    strcpy(list, out);
    return 1;
}

int inst_upg_redo_said(const char *list, char *buf, size_t cap)
{
    static const char note[] = "a UAS drive has no working driver: unplug "
                               "it and plug it in again (see the log)";
    char m;
    char id[UPG_REDO_ID];
    char parent[UPG_REDO_ID];
    char one[UPG_REDO_ID + 80];
    unsigned i;
    size_t room = cap;
    int replugs = 0;
    int omitted = 0;
    int pass;
    int r;

    if (cap == 0) {
        return 0;
    }
    buf[0] = '\0';
    for (i = 0; (r = inst_upg_redo_get(list, i, &m, id, sizeof(id), parent,
                                       sizeof(parent))) != 0; i++) {
        if (r > 0 && m == UPG_REDO_REPLUG) {
            replugs++;
        }
    }
    /* Room kept for the short notice, so that a drive to unplug and plug
     * in again is never left unsaid. */
    if (replugs > 0 && cap > sizeof(note) + 2) {
        room = cap - sizeof(note) - 2;
    }
    /* The drives to unplug first, then those reinstalled. */
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; (r = inst_upg_redo_get(list, i, &m, id, sizeof(id),
                                           parent, sizeof(parent))) != 0;
             i++) {
            if (r < 0 ||
                m != (pass == 0 ? UPG_REDO_REPLUG : UPG_REDO_WORKS)) {
                continue;
            }
            sprintf(one, m == UPG_REDO_WORKS ?
                             "UAS drive %s reinstalled by Windows" :
                             "UAS drive %s has no working driver: unplug "
                             "it and plug it in again", id);
            if (strlen(buf) + strlen(one) + (buf[0] != '\0' ? 2 : 0) + 1 >
                    room) {
                omitted |= m == UPG_REDO_REPLUG;
                continue;
            }
            if (buf[0] != '\0') {
                strcat(buf, "; ");
            }
            strcat(buf, one);
        }
    }
    if (omitted &&
        strlen(buf) + sizeof(note) + (buf[0] != '\0' ? 2 : 0) <= cap) {
        if (buf[0] != '\0') {
            strcat(buf, "; ");
        }
        strcat(buf, note);
    }
    return buf[0] != '\0';
}

/* ---- stage 1's steps 4 to 6 (record 0056, section 8) ---------------------- */

unsigned inst_upg_mark_steps(int nt, UPG_STEP *steps, unsigned cap)
{
    static const char start4[] = "4:04000000";

    if (!nt || cap == 0) {
        return 0;
    }
    steps[0].Rule = UPG_R_SET;
    steps[0].Kind = JRN_K_VALUE;
    steps[0].Target = UPG_SVC_KEY UPG_MARK_SVC "|Start";
    steps[0].New = start4;
    return 1;
}

int inst_upg_filter_name(const char *name)
{
    return name != NULL && (eq_i(name, UPG_CM_THEIRS) ||
                            eq_i(name, "xhcipfw") || eq_i(name, "xhcipff"));
}

int inst_upg_filters_out(const char *former, char *out, size_t cap)
{
    static char name[JRN_DATA_CHARS / 2];
    static char kept[JRN_DATA_CHARS];
    const char *p;
    size_t n = 0;
    size_t k = 0;
    int taken = 0;
    int hi;
    int lo;

    if (former == NULL || out == NULL || cap == 0) {
        return 0;
    }
    if (strcmp(former, "-") == 0) {
        if (cap < 2) {
            return 0;
        }
        strcpy(out, "-");
        return 1;
    }
    if (strncmp(former, "7:", 2) != 0) {
        return 0;
    }
    strcpy(kept, "7:");
    k = 2;
    for (p = former + 2;; p += 2) {
        int c;

        if (*p == '\0') {
            c = 0;              /* a list not ended by its NULs ends here */
        } else {
            hi = hexval((unsigned char)p[0]);
            lo = p[1] != '\0' ? hexval((unsigned char)p[1]) : -1;
            if (hi < 0 || lo < 0) {
                return 0;
            }
            c = hi * 16 + lo;
        }
        if (c != 0) {
            if (n + 1 >= sizeof(name)) {
                return 0;
            }
            name[n++] = (char)c;
        } else if (n > 0) {
            name[n] = '\0';
            if (inst_upg_filter_name(name)) {
                taken = 1;
            } else {
                size_t i;

                if (k + 2 * (n + 1) + 3 > sizeof(kept)) {
                    return 0;
                }
                for (i = 0; i <= n; i++) {
                    sprintf(kept + k, "%02x", (unsigned)(unsigned char)name[i]);
                    k += 2;
                }
            }
            n = 0;
        }
        if (*p == '\0') {
            break;
        }
    }
    if (!taken) {
        if (strlen(former) + 1 > cap) {
            return 0;
        }
        strcpy(out, former);
        return 1;
    }
    if (k == 2) {
        if (cap < 2) {
            return 0;
        }
        strcpy(out, "-");
        return 1;
    }
    strcpy(kept + k, "00");
    if (strlen(kept) + 1 > cap) {
        return 0;
    }
    strcpy(out, kept);
    return 1;
}

int inst_upg_prop_target(const char *target, char *id, size_t idCap,
                         int *upper)
{
    const char *bar;
    size_t n;

    if (target == NULL || strncmp(target, "prop|", 5) != 0) {
        return 0;
    }
    bar = strrchr(target + 5, '|');
    if (bar == NULL || bar == target + 5 ||
        !(strcmp(bar, "|U") == 0 || strcmp(bar, "|L") == 0)) {
        return 0;
    }
    n = (size_t)(bar - (target + 5));
    if (n >= idCap) {
        return 0;
    }
    memcpy(id, target + 5, n);
    id[n] = '\0';
    *upper = bar[1] == 'U';
    return 1;
}

int inst_upg_value_bytes(const char *text, unsigned long *type,
                         unsigned char *out, size_t cap, size_t *n)
{
    const char *p;
    unsigned long t = 0;
    size_t k = 0;
    int hi;
    int lo;

    if (text == NULL || type == NULL || out == NULL || n == NULL) {
        return 0;
    }
    for (p = text; hexval((unsigned char)*p) >= 0; p++) {
        if (t > 0x0FFFFFFFUL) {
            return 0;
        }
        t = t * 16 + (unsigned long)hexval((unsigned char)*p);
    }
    if (p == text || *p != ':') {
        return 0;
    }
    for (p++; p[0] != '\0'; p += 2) {
        hi = hexval((unsigned char)p[0]);
        lo = p[1] != '\0' ? hexval((unsigned char)p[1]) : -1;
        if (hi < 0 || lo < 0 || k >= cap) {
            return 0;
        }
        out[k++] = (unsigned char)(hi * 16 + lo);
    }
    *type = t;
    *n = k;
    return 1;
}

unsigned inst_upg_copy_keys(const char **keys, unsigned cap)
{
    static const char *const all[] = {
        UPG_SVC_KEY "USB",
        "Software\\xhci98",
        UPG_SVC_KEY "xhci98\\Parameters",
        UPG_SVC_KEY "xhcihlpr\\Parameters",
        /* Record 0056, section 8: the mark service's and the filter's
         * (design record 0002, section 6.5). */
        UPG_SVC_KEY UPG_MARK_SVC "\\Parameters",
        UPG_SVC_KEY "xhcipfw\\Parameters",
        "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW"
    };
    unsigned i;

    for (i = 0; i < sizeof(all) / sizeof(all[0]) && i < cap; i++) {
        keys[i] = all[i];
    }
    return i;
}

/* ---- the changed-settings list (design record 0002, section 6.5; --------- */
/* roadmap question 1481) ---------------------------------------------------- */

int inst_upg_psw_ready(int devHas, unsigned long devVal, int mwHas,
                       unsigned long mwVal, int setupDone)
{
    /* xHCI98's own precedence (xhci98 src/hcd_ctl.c hcdReadDwordFrom, with
     * src/xhci_regsrc.c XhciRegPick): Services/USB first, and a value of
     * any type there stands, so a wrong-type value there (Has -1) is the
     * switch's reading, not a DWORD 1, and the driver key is not asked. */
    if (!setupDone) {
        return 0;
    }
    if (mwHas != 0) {
        return mwHas > 0 && mwVal == 1UL;
    }
    return devHas > 0 && devVal == 1UL;
}

int inst_upg_options_minint(const char *text)
{
    const char *p = text;

    /* The driver's XhciPswOptionsMinint (xhci_psw.c): blank-separated
     * words, an optional leading slash, MININT in any case. */
    while (p != NULL && *p != '\0') {
        const char *start;
        size_t n;

        while (*p == ' ' || *p == '\t') {
            p++;
        }
        start = p;
        while (*p != '\0' && *p != ' ' && *p != '\t') {
            p++;
        }
        if (p > start && *start == '/') {
            start++;
        }
        n = (size_t)(p - start);
        if (n == 6 && eq_in(start, "MININT", 6)) {
            return 1;
        }
    }
    return 0;
}

int inst_upg_image_complete(const char *text)
{
    return text != NULL && eq_i(text, "IMAGE_STATE_COMPLETE");
}

int inst_upg_setting_name(const char *name, int notice)
{
    if (name == NULL || strlen(name) < 5) {
        return 0;
    }
    if (notice && eq_i(name, "TrayFasterNotice")) {
        return 1;
    }
    return eq_in(name, "Xhci", 4);
}

/* A value's bytes in hex as the text that ends at its first NUL: 1 every
 * byte printable ASCII (0x20 to 0x7E) and the text not empty; 0 anything
 * else. */
static int set_text(const char *hex, char *out, size_t cap)
{
    size_t n = 0;

    if (out == NULL || cap == 0) {
        return 0;
    }
    out[0] = '\0';
    for (; hex[0] != '\0' && hex[1] != '\0'; hex += 2) {
        int hi = hexval((unsigned char)hex[0]);
        int lo = hexval((unsigned char)hex[1]);
        int c;

        if (hi < 0 || lo < 0) {
            return 0;
        }
        c = hi * 16 + lo;
        if (c == 0) {
            break;
        }
        if (c < 0x20 || c > 0x7E) {
            return 0;
        }
        if (n + 1 >= cap) {
            return 0;
        }
        out[n++] = (char)c;
    }
    out[n] = '\0';
    return n > 0;
}

/* A DWORD's four bytes, low first, as their value: 1 exactly four bytes. */
static int set_dword(const char *hex, unsigned long *v)
{
    unsigned long t = 0;
    size_t n = 0;

    for (; hex[0] != '\0' && hex[1] != '\0'; hex += 2) {
        int hi = hexval((unsigned char)hex[0]);
        int lo = hexval((unsigned char)hex[1]);

        if (hi < 0 || lo < 0 || n >= 4) {
            return 0;
        }
        t |= (unsigned long)(hi * 16 + lo) << (8 * n);
        n++;
    }
    if (hex[0] != '\0' || n != 4) {
        return 0;
    }
    *v = t;
    return 1;
}

/* 1 when a string's data is its text whole: set_text reads it, the data
 * ends with the one NUL after the text and holds nothing else, and the
 * text has no space at either end; so the text alone gives the value back
 * (data without its NUL is written as its bytes). */
static int set_text_whole(const char *hex, char *out, size_t cap)
{
    size_t n;
    size_t h = strlen(hex);

    if (!set_text(hex, out, cap)) {
        return 0;
    }
    n = strlen(out);
    if (h != 2 * n + 2 || hex[2 * n] != '0' || hex[2 * n + 1] != '0') {
        return 0;
    }
    return out[0] != ' ' && out[n - 1] != ' ';
}

/* A value as its data, whole, in a form no other value shares: a DWORD
 * (four bytes) in decimal digits alone; a string (REG_SZ) whose text gives
 * it back (set_text_whole) and holds no double quote as that text between
 * double quotes; anything
 * else, an expandable string among them, as its type in decimal, a colon
 * and every byte in hex. 1 when it fits. */
static int set_value(const char *hex, unsigned long type, char *out,
                     size_t cap)
{
    unsigned long v = 0;
    char head[24];
    size_t n;

    if (type == UPG_REG_DWORD && set_dword(hex, &v)) {
        sprintf(head, "%lu", v);
        if (strlen(head) + 1 > cap) {
            return 0;
        }
        strcpy(out, head);
        return 1;
    }
    if (type == UPG_REG_SZ && cap > 2 &&
        set_text_whole(hex, out + 1, cap - 2) &&
        strchr(out + 1, '"') == NULL) {
        n = strlen(out + 1);
        out[0] = '"';
        out[n + 1] = '"';
        out[n + 2] = '\0';
        return 1;
    }
    n = (size_t)sprintf(head, "%lu:", type);
    if (n + strlen(hex) + 1 > cap) {
        return 0;
    }
    strcpy(out, head);
    strcpy(out + n, hex);
    return 1;
}

/* The defaults an INF writes in a device's driver key are those of the
 * AddReg sections its install section names (the key's InfSection, with
 * InfSectionExt after it where the key holds one): an HKR line with no
 * subkey. A section the install section does not name (another system's,
 * another device's) writes no default for this key. */

#define SET_ADDREG_MAX  32
#define SET_SECTION     256

/* The line at p, its comment (a ';' outside quotes) cut and its ends
 * trimmed, in line; *whole 0 when it did not fit or goes on in the next
 * line (a '\' at its end): no default is read from such a line or from a
 * section that holds one. The next line's start. */
static const char *set_inf_next(const char *p, char *line, size_t cap,
                                int *whole)
{
    size_t n = strcspn(p, "\r\n");
    size_t i;
    size_t k = 0;
    int quoted = 0;

    *whole = 1;
    for (i = 0; i < n; i++) {
        if (p[i] == '"') {
            quoted = !quoted;
        }
        if (p[i] == ';' && !quoted) {
            break;
        }
        if (k + 1 >= cap) {
            *whole = 0;
            break;
        }
        line[k++] = p[i];
    }
    while (k > 0 && (line[k - 1] == ' ' || line[k - 1] == '\t')) {
        k--;
    }
    if (k > 0 && line[k - 1] == '\\') {
        *whole = 0;     /* it goes on in the next line */
    }
    line[k] = '\0';
    i = strspn(line, " \t");
    if (i > 0) {
        memmove(line, line + i, k - i + 1);
    }
    p += n;
    while (*p == '\r' || *p == '\n') {
        p++;
    }
    return p;
}

/* 1 and the section's name when line is a section's head ([name]). */
static int set_inf_head(const char *line, char *name, size_t cap)
{
    const char *e;
    size_t n;

    if (line[0] != '[' || (e = strchr(line, ']')) == NULL) {
        return 0;
    }
    n = (size_t)(e - line - 1);
    while (n > 0 && (line[n] == ' ' || line[n] == '\t')) {
        n--;
    }
    if (n + 1 > cap) {
        name[0] = '\0';
        return 1;
    }
    memcpy(name, line + 1, n);
    name[n] = '\0';
    return 1;
}

/* A strict number: 0x and one to eight hex digits, or one to ten decimal
 * digits no greater than 4294967295. */
static int set_inf_number(const char *s, unsigned long *v)
{
    unsigned long t = 0;
    int digits = 0;

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        for (s += 2; *s != '\0'; s++) {
            int d = hexval((unsigned char)*s);

            if (d < 0 || ++digits > 8) {
                return 0;
            }
            t = (t << 4) | (unsigned long)d;
        }
    } else {
        for (; *s != '\0'; s++) {
            if (*s < '0' || *s > '9' || ++digits > 10 ||
                t > (0xFFFFFFFFUL - (unsigned long)(*s - '0')) / 10UL) {
                return 0;
            }
            t = t * 10UL + (unsigned long)(*s - '0');
        }
    }
    if (digits == 0) {
        return 0;
    }
    *v = t;
    return 1;
}

/* The default the INF writes for name in a driver key whose install
 * section is section: 1 with its flags and data fields, from the one HKR
 * line with no subkey that names it in the AddReg sections the install
 * section names (several such lines agreeing). 0 no such line, or no
 * default that can be told: the install section not found, its AddReg
 * list too long, a line too long, lines that disagree, or more fields. */
static int set_inf_default(const char *text, const char *section,
                           const char *name, char *flags, char *data,
                           size_t cap)
{
    static char secs[SET_ADDREG_MAX][SET_SECTION];
    static char line[INST_LINE_CHARS];
    static char field[INST_LINE_CHARS];
    static char cur[SET_SECTION];
    static char seen[INST_LINE_CHARS];
    const char *p;
    const char *q;
    unsigned count = 0;
    unsigned i;
    int found = 0;
    int in = 0;
    int whole;
    size_t n;

    /* The install section's AddReg lines. */
    for (p = text; *p != '\0';) {
        p = set_inf_next(p, line, sizeof(line), &whole);
        if (set_inf_head(line, cur, sizeof(cur))) {
            in = eq_i(cur, section);
            continue;
        }
        if (!in) {
            continue;
        }
        if (!whole) {
            return 0;
        }
        q = strchr(line, '=');
        if (q == NULL) {
            continue;
        }
        n = (size_t)(q - line);
        while (n > 0 && (line[n - 1] == ' ' || line[n - 1] == '\t')) {
            n--;
        }
        if (n != 6 || !eq_in(line, "AddReg", 6)) {
            continue;
        }
        for (i = 0; inst_inf_field(q + 1, (int)i, field, sizeof(field));
             i++) {
            if (field[0] == '\0') {
                continue;
            }
            if (count >= SET_ADDREG_MAX || strlen(field) + 1 > SET_SECTION) {
                return 0;
            }
            strcpy(secs[count++], field);
        }
    }
    if (count == 0) {
        return 0;
    }
    /* Their HKR lines for name. */
    in = 0;
    for (p = text; *p != '\0';) {
        p = set_inf_next(p, line, sizeof(line), &whole);
        if (set_inf_head(line, cur, sizeof(cur))) {
            in = 0;
            for (i = 0; i < count; i++) {
                if (eq_i(cur, secs[i])) {
                    in = 1;
                }
            }
            continue;
        }
        if (!in) {
            continue;
        }
        if (!whole) {
            return 0;
        }
        if (!inst_inf_field(line, 0, field, sizeof(field)) ||
            !eq_i(field, "HKR") ||
            !inst_inf_field(line, 2, field, sizeof(field)) ||
            !eq_i(field, name)) {
            continue;
        }
        if (!inst_inf_field(line, 1, field, sizeof(field)) ||
            field[0] != '\0') {
            continue;   /* a subkey's value, not the key's own */
        }
        if (inst_inf_field(line, 5, field, sizeof(field))) {
            return 0;   /* data over more fields */
        }
        if (found) {
            if (strcmp(seen, line) != 0) {
                return 0;
            }
            continue;
        }
        if (!inst_inf_field(line, 3, field, sizeof(field)) ||
            strlen(field) + 1 > cap) {
            return 0;
        }
        strcpy(flags, field);
        if (!inst_inf_field(line, 4, field, sizeof(field)) ||
            strlen(field) + 1 > cap) {
            return 0;
        }
        strcpy(data, field);
        strcpy(seen, line);
        found = 1;
    }
    return found;
}

/* 1 when the value is the default its device's INF writes in its driver
 * key (set_inf_default): the same registry type, and the same data whole
 * (a DWORD's four bytes; a string's text, exactly, ended by its one NUL
 * with nothing after it). 0 it differs, no INF writes it there (the Tree's
 * or Setup's own value), the key names no install section, or the default
 * cannot be told or compared: such a value is listed. */
static int set_default(const UPG_SETSCAN *s, const char *name,
                       unsigned long type, const char *hex)
{
    static char section[2 * SET_SECTION];
    static char ext[SET_SECTION];
    static char flags[INST_LINE_CHARS];
    static char def[INST_LINE_CHARS];
    static char text[UPG_SET_TEXT];
    unsigned long f = 0;
    unsigned long d = 0;
    unsigned long v = 0;
    unsigned long want;
    unsigned i;

    if (s->InfCount == 0 ||
        !inst_upg_copy_value(s->Copy, "InfSection", section, SET_SECTION)) {
        return 0;
    }
    if (inst_upg_copy_value(s->Copy, "InfSectionExt", ext, sizeof(ext))) {
        strcat(section, ext);
    }
    for (i = 0; i < s->InfCount; i++) {
        if (s->InfTexts[i] != NULL &&
            set_inf_default(s->InfTexts[i], section, name, flags, def,
                            sizeof(def))) {
            break;
        }
    }
    if (i >= s->InfCount || strchr(def, '%') != NULL ||
        strchr(def, '"') != NULL ||
        (flags[0] != '\0' && !set_inf_number(flags, &f))) {
        return 0;
    }
    if ((f & 0x0000003CUL) != 0) {
        return 0;   /* a delete, an append, a key alone: no value written */
    }
    switch (f & 0xFFFF0001UL) {
    case 0x00000000UL:
        want = UPG_REG_SZ;
        break;
    case 0x00020000UL:
        want = UPG_REG_EXPAND_SZ;
        break;
    case 0x00010001UL:
        want = UPG_REG_DWORD;
        break;
    default:
        return 0;
    }
    if (want != type) {
        return 0;
    }
    if (type == UPG_REG_DWORD) {
        return set_dword(hex, &v) && set_inf_number(def, &d) && d == v;
    }
    return set_text_whole(hex, text, sizeof(text)) &&
           strlen(hex) == 2 * strlen(text) + 2 &&
           strcmp(text, def) == 0;
}

int inst_upg_settings_scan(const UPG_SETSCAN *s, UPG_SET *set, unsigned cap,
                           unsigned *n)
{
    static char data[JRN_DATA_CHARS];
    static char name[JRN_DATA_CHARS];
    unsigned long type = 0;
    unsigned k = 0;
    unsigned i;
    int r;

    if (s == NULL || s->Scope == NULL || s->Copy == NULL || set == NULL ||
        n == NULL || (s->InfCount != 0 && s->InfTexts == NULL)) {
        return 0;
    }
    *n = 0;
    if (strlen(s->Scope) + 1 > sizeof(set[0].Scope)) {
        return 0;
    }
    for (i = 0;; i++) {
        r = inst_upg_copy_item(s->Copy, i, name, sizeof(name), &type, data,
                               sizeof(data));
        if (r == 0) {
            break;
        }
        if (r < 0) {
            return 0;
        }
        if (!inst_upg_setting_name(name, s->Notice) ||
            set_default(s, name, type, data)) {
            continue;
        }
        if (k >= cap || strlen(name) + 1 > sizeof(set[k].Name)) {
            return 0;
        }
        strcpy(set[k].Scope, s->Scope);
        strcpy(set[k].Name, name);
        set[k].Item = i;
        k++;
    }
    *n = k;
    return 1;
}

int inst_upg_settings_value(const char *copy, const UPG_SET *e, char *out,
                            size_t cap)
{
    static char data[JRN_DATA_CHARS];
    static char name[JRN_DATA_CHARS];
    unsigned long type = 0;

    if (copy == NULL || e == NULL || out == NULL || cap == 0) {
        return 0;
    }
    out[0] = '\0';
    if (inst_upg_copy_item(copy, e->Item, name, sizeof(name), &type, data,
                           sizeof(data)) != 1 ||
        !eq_i(name, e->Name)) {
        return 0;
    }
    return set_value(data, type, out, cap);
}

int inst_upg_settings_line(const UPG_SET *e, const char *value, unsigned part,
                           char *out, size_t cap)
{
    static char name[2 * UPG_SET_NAME + 2];
    INST_UPG_SET s;
    size_t i;

    if (e == NULL || value == NULL) {
        return -1;
    }
    /* A name of letters, digits and '_' alone as itself; any other as '#'
     * and its bytes in hex, so that no name reads as another, or as part of
     * the line around it. */
    for (i = 0; e->Name[i] != '\0'; i++) {
        unsigned char c = (unsigned char)e->Name[i];

        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_')) {
            break;
        }
    }
    if (e->Name[i] != '\0' || i == 0) {
        if (1 + 2 * strlen(e->Name) + 1 > sizeof(name)) {
            return -1;
        }
        name[0] = '#';
        for (i = 0; e->Name[i] != '\0'; i++) {
            sprintf(name + 1 + 2 * i, "%02x",
                    (unsigned)(unsigned char)e->Name[i]);
        }
        name[1 + 2 * i] = '\0';
    } else {
        strcpy(name, e->Name);
    }
    s.Scope = e->Scope;
    s.Name = name;
    s.Value = value;
    return inst_upg_setting_line(&s, part, out, cap);
}

int inst_upg_report_kept(unsigned shown, int complete, int ok)
{
    return complete != 0 && (shown == 0 || ok != 0);
}

int inst_upg_copy_value(const char *copy, const char *name, char *out,
                        size_t cap)
{
    static char data[JRN_DATA_CHARS];
    char got[UPG_SET_NAME];
    unsigned long type = 0;
    unsigned i;
    int r;

    if (copy == NULL || name == NULL || out == NULL || cap == 0) {
        return 0;
    }
    out[0] = '\0';
    for (i = 0;; i++) {
        r = inst_upg_copy_item(copy, i, got, sizeof(got), &type, data,
                               sizeof(data));
        if (r != 1) {
            return 0;
        }
        if (eq_i(got, name)) {
            return (type == UPG_REG_SZ || type == UPG_REG_EXPAND_SZ) &&
                   set_text(data, out, cap);
        }
    }
}

int inst_upg_setting_scope(const char *key, const char **scope, int *notice)
{
    static const char mw[] = UPG_SVC_KEY "USB";
    static const char tree[] = "Software\\xhci98";
    static const char mark[] = UPG_SVC_KEY UPG_MARK_SVC "\\Parameters";
    static const char pfw[] = UPG_SVC_KEY "xhcipfw\\Parameters";
    static const char vxd[] =
        "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW";

    if (key == NULL || scope == NULL || notice == NULL) {
        return 0;
    }
    *notice = 0;
    if (eq_i(key, mw)) {
        *scope = "machine-wide";
        return 1;
    }
    if (eq_i(key, tree)) {
        *scope = "the Tree's notice";
        *notice = 1;
        return 1;
    }
    if (eq_i(key, mark)) {
        *scope = "the mark service";
        return 1;
    }
    if (eq_i(key, pfw) || eq_i(key, vxd)) {
        *scope = "the filter";
        return 1;
    }
    return 0;
}

/* ---- the finish and the rollback (record 0056, section 7) ------------------- */

int inst_upg_removed(const UPG_REMOVED *r)
{
    if (r->DevLeft != 0 || r->SetLeft != 0 ||
        r->PlanUnread != 0 ||
        r->PlanFull || r->Failed != 0 || r->Unread != 0) {
        return 0;
    }
    return r->Pending != 0 ? 2 : 1;
}

int inst_upg_remove_rank(const char *id)
{
    if (eq_in(id, "PCI\\XHCI98_", 11)) {
        return 3;
    }
    if (eq_in(id, "USB\\XHCI98_ROOT_HUB", 19) ||
        eq_in(id, "XHCI98\\ROOT_HUB", 15)) {
        return 2;
    }
    if (eq_in(id, "USB\\XHCI98_HUB", 14) || eq_in(id, "XHCI98\\HUB", 10)) {
        return 1;
    }
    return 0;
}

int inst_upg_legacy_node(const char *id, const char *service)
{
    static const char pre[] = "ROOT\\LEGACY_";
    size_t p = sizeof(pre) - 1;
    size_t n;
    const char *rest;

    if (id == NULL || service == NULL || service[0] == '\0' ||
        strchr(service, '\\') != NULL || strlen(id) <= p ||
        !eq_in(id, pre, p)) {
        return 0;
    }
    n = strlen(service);
    if (strlen(id + p) <= n + 1 || !eq_in(id + p, service, n) ||
        id[p + n] != '\\') {
        return 0;
    }
    /* One instance part after the service's name (not empty: the length
     * read above). */
    rest = id + p + n + 1;
    return strchr(rest, '\\') == NULL;
}

int inst_upg_copy_text(const char *copy, const char *name, char *out,
                       size_t cap)
{
    static char nm[UPG_LINE];
    static char hex[UPG_LINE * 2];
    unsigned long type;
    unsigned i;
    size_t n;
    size_t k;
    int r;
    int hi;
    int lo;

    for (i = 0;; i++) {
        r = inst_upg_copy_item(copy, i, nm, sizeof(nm), &type, hex,
                               sizeof(hex));
        if (r <= 0) {
            return r;
        }
        if (eq_i(nm, name)) {
            break;
        }
    }
    if (type != UPG_REG_SZ && type != UPG_REG_EXPAND_SZ) {
        return -1;
    }
    n = strlen(hex);
    if (n % 2 != 0 || cap == 0) {
        return -1;
    }
    for (k = 0; k * 2 < n; k++) {
        hi = hexval((unsigned char)hex[k * 2]);
        lo = hexval((unsigned char)hex[k * 2 + 1]);
        if (hi < 0 || lo < 0) {
            return -1;
        }
        if (hi == 0 && lo == 0) {
            break;
        }
        if (k + 1 >= cap) {
            return -1;
        }
        out[k] = (char)(hi * 16 + lo);
    }
    out[k] = '\0';
    return 1;
}

/* A version's four numbers ("3.6.0.0"; fewer parts are 0): 1, or 0 when
 * the text is not one. */
static int version_of(const char *s, unsigned long v[4])
{
    int i;
    int digits;

    v[0] = v[1] = v[2] = v[3] = 0;
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    for (i = 0; i < 4; i++) {
        digits = 0;
        while (*s >= '0' && *s <= '9') {
            if (v[i] > 6553UL || (v[i] == 6553UL && *s > '5')) {
                return 0;       /* a part above 65535 */
            }
            v[i] = v[i] * 10 + (unsigned long)(*s - '0');
            s++;
            digits++;
        }
        if (digits == 0) {
            return 0;
        }
        if (*s != '.' || i == 3) {
            break;              /* a separator after the fourth: not one */
        }
        s++;
    }
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    return *s == '\0';
}

int inst_upg_version_same(const char *a, const char *b)
{
    unsigned long va[4];
    unsigned long vb[4];

    if (!version_of(a, va) || !version_of(b, vb)) {
        return -1;
    }
    return va[0] == vb[0] && va[1] == vb[1] && va[2] == vb[2] &&
           va[3] == vb[3];
}

int inst_upg_inf_version(const char *inf, char *out, size_t cap)
{
    static char line[UPG_LINE];
    const char *p = section_at(inf, "Version");
    const char *f;
    char *key;
    char *value;
    unsigned long v[4];
    int found = 0;

    if (p == NULL) {
        return 0;
    }
    while (next_line(&p, line, sizeof(line))) {
        if (line[0] == '[') {
            break;
        }
        if (!entry_of(line, &key, &value) || !eq_i(key, "DriverVer")) {
            continue;
        }
        if (found) {
            return -1;          /* two: not one version */
        }
        found = 1;
        /* "mm/dd/yyyy,w.x.y.z": the second field. */
        f = value;
        if (next_field(&f, out, cap) != 1 || f == NULL ||
            next_field(&f, out, cap) != 1 || f != NULL ||
            !version_of(out, v)) {
            return -1;
        }
    }
    return found;
}

int inst_upg_ready(const UPG_READY_IO *io, unsigned seconds)
{
    UPG_READY_STATE s;
    char details[512];
    unsigned t;
    int bound;

    for (t = 0; ; t++) {
        memset(&s, 0, sizeof(s));
        io->Sample(io->Ctx, &s);
        bound = s.BindingRead && eq_i(s.Binding, io->Expected);
        if ((t == 0 && s.Controller == -1) ||
            (bound && s.Controller == 1 && s.Root && s.RootStarted && s.Below)) {
            return 1;
        }
        if (t == seconds) {
            sprintf(details,
                    "upgrade: check: binding=%s expected=%s match=%d "
                    "controller=%d status=%08lX problem=%lu "
                    "root hub=%d started=%d descendants=%d",
                    s.BindingRead ? s.Binding : "unreadable", io->Expected,
                    bound, s.Controller, s.Status, s.Problem, s.Root,
                    s.RootStarted, s.Below);
            io->Log(io->Ctx, details);
            return 0;
        }
        io->Pause(io->Ctx);
    }
}

int inst_upg_file_same(const char *path, int read, const char *seen,
                        const char *saved, void (*log)(const char *line))
{
    char line[512];
    const char *why;

    if (read == 1 && saved != NULL && eq_i(seen, saved)) {
        return 1;
    }
    why = read == 0 ? "missing" : read != 1 ? "not read" :
          saved == NULL ? "not kept" : "changed";
    sprintf(line, "upgrade: rollback material %s: %.400s", why, path);
    log(line);
    return 0;
}
