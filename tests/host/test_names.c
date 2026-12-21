/*
 * test_names.c - the controller names by manufacturer and product, with the
 * suffix " (RDC)" (docs/roadmap.md, task 11.5): the installer's table of
 * names (src/installer/rdcu_inst_core.c, instXhciNames and instNhiNames),
 * the names it builds from that table, its decision to write or remove a
 * controller's FriendlyName (inst_name_action), and the table held to the
 * names the INFs give each controller and to docs/using/controller-names.md.
 * This project's own suite, not one of xHCI98's (xHCI98's test_inst, which
 * read its own INFs and READMEs, is not carried; run-host-tests.ps1).
 *
 * What is read, and why it must agree:
 *   - rdcuxhci.inf names each table controller by its own model line on 98
 *     SE, ME, 2000 and 32-bit XP ([XhciModels], [XhciModels.NTx86.5.1]), so
 *     Device Manager shows the INF's name there; on Vista and later and in
 *     rdcuxhci-amd64.inf the INF names the class alone, and the name with
 *     the product is the one the installer writes from its table. The two
 *     must be the same name, or a controller is named one way on XP and
 *     another on 7.
 *   - rdcucm.inf and rdcucm-amd64.inf name each NHI by its model line on
 *     every system; the installer writes no FriendlyName on an NHI, but the
 *     Tree and the installer's plan show the table's name, which must be the
 *     INF's.
 *   - docs/using/controller-names.md lists what Device Manager shows; every
 *     row must be the INF's name and every INF controller a row.
 *
 * Run from the suite's stage folder: ..\wdm (the xHCI INFs), ..\include\cm
 * (the connection manager's), ..\docs (the user document). A file missing
 * fails the suite by name. C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"

#define SUFFIX " (RDC)"
#define MAX_MODELS 400
#define MAX_STRINGS 600
#define MAX_TEXT 160

typedef struct {
    char Section[64];
    char Key[64];
    char Id[64];
    int HasVenDev;
    INST_U32 Ven;
    INST_U32 Dev;
} MODEL;

typedef struct {
    char Key[64];
    char Value[MAX_TEXT];
} STRDEF;

typedef struct {
    MODEL Models[MAX_MODELS];
    int ModelCount;
    STRDEF Strings[MAX_STRINGS];
    int StringCount;
    int Overflow;
} INF;

/* A row of the user document's tables: one PCI id and its name. */
typedef struct {
    int Table;              /* 0 the xHCI table, 1 the connection manager's */
    INST_U32 Ven;
    INST_U32 Dev;
    char Name[MAX_TEXT];
} DOCROW;

/* The ids of the bus's own children, the only ids other than a controller's
 * and the class line's that an xHCI models section may carry. */
static const char *const xhciChildren[] = {
    "USB\\RDCUXHCI_ROOT_HUB", "USB\\RDCUXHCI_HUB", "USB\\RDCUXHCI_HUB30",
    "USB\\RDCUXHCI_COMPOSITE", NULL
};

static INF infX86;
static INF infA64;
static INF infCm86;
static INF infCmA64;
static DOCROW docRows[MAX_MODELS];
static int docCount;
static int docOverflow;

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *b;

    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0L, SEEK_END);
    n = ftell(f);
    fseek(f, 0L, SEEK_SET);
    b = (char *)malloc((size_t)n + 1);
    if (b != NULL) {
        size_t got = fread(b, 1, (size_t)n, f);
        b[got] = '\0';
    }
    fclose(f);
    return b;
}

/* Copies [s, e) into out, cut to cap - 1, blanks trimmed at both ends. */
static void copy_trim(char *out, size_t cap, const char *s, const char *e)
{
    size_t n;

    while (s < e && (*s == ' ' || *s == '\t')) {
        s++;
    }
    while (e > s && (e[-1] == ' ' || e[-1] == '\t')) {
        e--;
    }
    n = (size_t)(e - s);
    if (n > cap - 1) {
        n = cap - 1;
    }
    memcpy(out, s, n);
    out[n] = '\0';
}

static int eq_nocase(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char x = *a;
        char y = *b;
        if (x >= 'A' && x <= 'Z') {
            x = (char)(x - 'A' + 'a');
        }
        if (y >= 'A' && y <= 'Z') {
            y = (char)(y - 'A' + 'a');
        }
        if (x != y) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == *b;
}

/* One model line, "%Key%=Install,id[,id...]": a MODEL per id. */
static void parse_model(INF *inf, const char *section, const char *s,
                        const char *e)
{
    const char *k;
    const char *ke;
    const char *p;
    char key[64];

    if (s >= e || *s != '%') {
        return;
    }
    k = s + 1;
    ke = k;
    while (ke < e && *ke != '%') {
        ke++;
    }
    if (ke >= e) {
        return;
    }
    copy_trim(key, sizeof(key), k, ke);
    p = ke + 1;
    while (p < e && *p != '=') {
        p++;
    }
    if (p >= e) {
        return;
    }
    /* Skip the install section's name. */
    while (p < e && *p != ',') {
        p++;
    }
    while (p < e) {
        const char *t = p + 1;
        const char *te = t;
        MODEL *m;
        INST_U32 vd;
        while (te < e && *te != ',') {
            te++;
        }
        if (inf->ModelCount >= MAX_MODELS) {
            inf->Overflow = 1;
            return;
        }
        m = &inf->Models[inf->ModelCount];
        copy_trim(m->Section, sizeof(m->Section), section,
                  section + strlen(section));
        strcpy(m->Key, key);
        copy_trim(m->Id, sizeof(m->Id), t, te);
        m->HasVenDev = inst_pci_vendev(m->Id, &vd);
        m->Ven = m->HasVenDev ? (vd & 0xFFFFUL) : 0;
        m->Dev = m->HasVenDev ? (vd >> 16) : 0;
        if (m->Id[0] != '\0') {
            inf->ModelCount++;
        }
        p = te;
    }
}

/* One [Strings] line, Key="Value". */
static void parse_string(INF *inf, const char *s, const char *e)
{
    const char *eq = s;
    const char *q1;
    const char *q2;
    STRDEF *d;

    while (eq < e && *eq != '=') {
        eq++;
    }
    if (eq >= e) {
        return;
    }
    q1 = eq + 1;
    while (q1 < e && *q1 != '"') {
        q1++;
    }
    if (q1 >= e) {
        return;
    }
    q2 = e;
    while (q2 > q1 + 1 && q2[-1] != '"') {
        q2--;
    }
    if (q2 <= q1 + 1) {
        return;
    }
    /* The value between the quotes is taken as it stands, a blank inside
     * included: Device Manager shows it so. One too long for the buffer is
     * an overflow, not a cut name. */
    if (inf->StringCount >= MAX_STRINGS ||
        (size_t)(q2 - 1 - (q1 + 1)) > MAX_TEXT - 1) {
        inf->Overflow = 1;
        return;
    }
    d = &inf->Strings[inf->StringCount++];
    copy_trim(d->Key, sizeof(d->Key), s, eq);
    memcpy(d->Value, q1 + 1, (size_t)(q2 - 1 - (q1 + 1)));
    d->Value[q2 - 1 - (q1 + 1)] = '\0';
}

/* The model lines of every section whose name ends in "Models" or carries
 * "Models." (the INFs' models sections), and [Strings]. A comment runs from
 * ';' to the end of the line; no model or string line of these INFs has a
 * ';' inside quotes. */
static int parse_inf(INF *inf, const char *text)
{
    const char *p = text;
    char section[64];

    section[0] = '\0';
    memset(inf, 0, sizeof(*inf));
    if (text == NULL) {
        return 0;
    }
    while (*p != '\0') {
        const char *eol = p;
        const char *e;
        const char *c;
        while (*eol != '\0' && *eol != '\n') {
            eol++;
        }
        e = eol;
        if (e > p && e[-1] == '\r') {
            e--;
        }
        for (c = p; c < e && *c != ';'; c++) {
        }
        e = c;
        while (p < e && (*p == ' ' || *p == '\t')) {
            p++;
        }
        if (p < e && *p == '[') {
            const char *r = p + 1;
            while (r < e && *r != ']') {
                r++;
            }
            copy_trim(section, sizeof(section), p + 1, r);
        } else if (p < e) {
            if (eq_nocase(section, "Strings")) {
                parse_string(inf, p, e);
            } else if (strstr(section, "Models") != NULL) {
                parse_model(inf, section, p, e);
            }
        }
        p = *eol == '\0' ? eol : eol + 1;
    }
    return !inf->Overflow;
}

static const char *inf_string(const INF *inf, const char *key)
{
    int i;

    for (i = 0; i < inf->StringCount; i++) {
        if (eq_nocase(inf->Strings[i].Key, key)) {
            return inf->Strings[i].Value;
        }
    }
    return NULL;
}

static int ends_with_suffix(const char *s)
{
    size_t n = strlen(s);
    size_t k = strlen(SUFFIX);

    return n >= k && strcmp(s + n - k, SUFFIX) == 0;
}

/* The rows of the user document's two tables of PCI ids: a table row is a
 * line starting "| " with one or more `VVVV:DDDD` ids in its second cell and
 * the name in its last. The xHCI table comes before the first "## "
 * heading; the connection manager's under the heading that names
 * Thunderbolt. */
static int parse_doc(const char *text)
{
    const char *p = text;
    int table = 0;

    docCount = 0;
    docOverflow = 0;
    if (text == NULL) {
        return 0;
    }
    while (*p != '\0') {
        const char *eol = p;
        const char *e;
        while (*eol != '\0' && *eol != '\n') {
            eol++;
        }
        e = eol;
        if (e > p && e[-1] == '\r') {
            e--;
        }
        if (e - p > 3 && p[0] == '#' && p[1] == '#' && p[2] == ' ') {
            const char *t;
            table = -1;
            for (t = p; t + 11 <= e; t++) {
                if (strncmp(t, "Thunderbolt", 11) == 0) {
                    table = 1;
                    break;
                }
            }
        } else if (table >= 0 && e - p > 2 && p[0] == '|' && p[1] == ' ') {
            const char *c1 = p + 1;
            const char *c2;
            const char *last;
            const char *q;
            char name[MAX_TEXT];
            while (c1 < e && *c1 != '|') {
                c1++;
            }
            c2 = c1 + 1;
            while (c2 < e && *c2 != '|') {
                c2++;
            }
            last = e;
            while (last > p && last[-1] != '|') {
                last--;
            }
            /* last is just past the final '|'; the name cell ends there. */
            if (c2 < e && last > c2 + 1) {
                const char *ns = last - 1;
                while (ns > c2 && ns[-1] != '|') {
                    ns--;
                }
                copy_trim(name, sizeof(name), ns, last - 1);
                for (q = c1; q + 11 <= c2; q++) {
                    INST_U32 v;
                    INST_U32 d;
                    char buf[12];
                    if (q[0] == '`' && q[5] == ':' && q[10] == '`') {
                        memcpy(buf, q + 1, 9);
                        buf[9] = '\0';
                        if (sscanf(buf, "%4lx:%4lx", &v, &d) == 2) {
                            if (docCount >= MAX_MODELS) {
                                docOverflow = 1;
                            } else {
                                docRows[docCount].Table = table;
                                docRows[docCount].Ven = v;
                                docRows[docCount].Dev = d;
                                strcpy(docRows[docCount].Name, name);
                                docCount++;
                            }
                        }
                        q += 10;
                    }
                }
            }
        }
        p = *eol == '\0' ? eol : eol + 1;
    }
    return !docOverflow;
}

/* ------------------------------------------------------------------------ */
/* The table itself and the names built from it                              */
/* ------------------------------------------------------------------------ */

static void table_rows(const INST_NAMEROW *t, int n, const char *what)
{
    int i;
    int j;
    int dup = 0;
    int bad = 0;

    for (i = 0; i < n; i++) {
        const char *s = t[i].Product;
        if (s == NULL || s[0] == '\0' || s[0] == ' ' ||
            s[strlen(s) - 1] == ' ' || strchr(s, '(') != NULL ||
            strchr(s, ')') != NULL) {
            printf("  %s row %04lX:%04lX: product \"%s\"\n", what, t[i].Ven,
                   t[i].Dev, s == NULL ? "(null)" : s);
            bad++;
            continue;
        }
        for (; *s != '\0'; s++) {
            if ((unsigned char)*s < 0x20 || (unsigned char)*s > 0x7E) {
                bad++;
                break;
            }
        }
        for (j = i + 1; j < n; j++) {
            if (t[i].Ven == t[j].Ven && t[i].Dev == t[j].Dev) {
                printf("  %s: %04lX:%04lX twice\n", what, t[i].Ven, t[i].Dev);
                dup++;
            }
        }
    }
    CHECK_EQ(bad, 0, "every product text printable ASCII, no parentheses, "
                     "no outer blank");
    CHECK_EQ(dup, 0, "one row per PCI id");
}

static void names_built(void)
{
    char out[INST_NAME_MAX + 8];
    int i;
    int bad = 0;
    int longest = 0;

    for (i = 0; i < instXhciNameCount; i++) {
        char want[MAX_TEXT];
        int n;
        sprintf(want, "USB 3 Controller (%s)" SUFFIX, instXhciNames[i].Product);
        n = (int)strlen(want);
        if (n > longest) {
            longest = n;
        }
        if (instXhciNames[i].Base != INST_NB_USB3 ||
            inst_xhci_name(instXhciNames[i].Ven, instXhciNames[i].Dev, out,
                           INST_NAME_MAX + 1) != 1 ||
            strcmp(out, want) != 0) {
            printf("  xHCI %04lX:%04lX: \"%s\", want \"%s\"\n",
                   instXhciNames[i].Ven, instXhciNames[i].Dev, out, want);
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "every xHCI row: USB 3 Controller (<product>) (RDC)");

    bad = 0;
    for (i = 0; i < instNhiNameCount; i++) {
        const INST_NAMEROW *r = &instNhiNames[i];
        const char *base;
        char want[MAX_TEXT];
        int n;
        switch (r->Base) {
        case INST_NB_TB1:
            base = "TB1 Controller";
            break;
        case INST_NB_TB2:
            base = "TB2 Controller";
            break;
        case INST_NB_TB3:
            base = "TB3 Controller";
            break;
        case INST_NB_USB4:
            base = "USB4 Router";
            break;
        default:
            base = NULL;
            break;
        }
        if (base == NULL) {
            printf("  NHI %04lX:%04lX: base %d\n", r->Ven, r->Dev, r->Base);
            bad++;
            continue;
        }
        sprintf(want, "%s (%s)" SUFFIX, base, r->Product);
        n = (int)strlen(want);
        if (n > longest) {
            longest = n;
        }
        if (inst_nhi_name(r->Ven, r->Dev, out, INST_NAME_MAX + 1) != 1 ||
            strcmp(out, want) != 0) {
            printf("  NHI %04lX:%04lX: \"%s\", want \"%s\"\n", r->Ven,
                   r->Dev, out, want);
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "every NHI row: <TBn Controller|USB4 Router> (<product>) (RDC)");
    CHECK(longest <= INST_NAME_MAX, "every name within INST_NAME_MAX");

    /* An id the table does not hold: the plain name, and 0. */
    CHECK_EQ(inst_xhci_name(0xFFFFUL, 0xFFFFUL, out, sizeof(out)), 0,
             "xHCI: an id not in the table returns 0");
    CHECK(strcmp(out, "USB 3 Controller (RDC)") == 0,
          "xHCI: an id not in the table gets USB 3 Controller (RDC)");
    CHECK_EQ(inst_nhi_name(0xFFFFUL, 0xFFFFUL, out, sizeof(out)), 0,
             "NHI: an id not in the table returns 0");
    CHECK(strcmp(out, "USB4 Router (RDC)") == 0,
          "NHI: an id not in the table gets USB4 Router (RDC)");
    CHECK(strcmp(inst_name_base(INST_NB_USB3), INST_NAME_USB3) == 0 &&
              strcmp(inst_name_base(INST_NB_TB1), INST_NAME_TB1) == 0 &&
              strcmp(inst_name_base(INST_NB_TB2), INST_NAME_TB2) == 0 &&
              strcmp(inst_name_base(INST_NB_TB3), INST_NAME_TB3) == 0 &&
              strcmp(inst_name_base(INST_NB_USB4), INST_NAME_USB4) == 0,
          "inst_name_base: each base its plain name");
    CHECK(ends_with_suffix(INST_NAME_USB3) && ends_with_suffix(INST_NAME_TB1) &&
              ends_with_suffix(INST_NAME_TB2) && ends_with_suffix(INST_NAME_TB3) &&
              ends_with_suffix(INST_NAME_USB4),
          "every plain name carries the suffix");

    /* A buffer too small: nothing written but the terminator, and 0. */
    out[0] = 'x';
    CHECK_EQ(inst_xhci_name(0x1B36UL, 0x000DUL, out, 10), 0,
             "xHCI: a buffer too small returns 0");
    CHECK(out[0] == '\0', "xHCI: a buffer too small is left empty");
    CHECK_EQ(inst_xhci_name(0x1B36UL, 0x000DUL, out, sizeof(out)), 1,
             "xHCI: QEMU's controller is a row");
    CHECK(strcmp(out, "USB 3 Controller (Red Hat QEMU xHCI) (RDC)") == 0,
          "xHCI: QEMU's controller's name, as the readings saw it");
}

/* inst_dev_canon: which devnodes get a name, by service and ids. */
static void dev_canon(void)
{
    static const char hwq[] =
        "PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\0"
        "PCI\\VEN_1B36&DEV_000D\0PCI\\CC_0C0330\0";
    static const char hwnc[] =
        "PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\0";
    static const char compat[] = "PCI\\VEN_1B36&CC_0C0330\0PCI\\CC_0C0330\0";
    static const char hwu4[] = "PCI\\VEN_8086&DEV_15D2&REV_02\0PCI\\CC_0880\0";
    static const char hwnone[] = "ACPI\\PNP0A03\0";
    char out[INST_NAME_MAX + 8];

    CHECK_EQ(inst_dev_canon(hwq, sizeof(hwq), NULL, 0, "rdcuxhci", out,
                            sizeof(out)), 1, "canon: rdcuxhci on an xHCI");
    CHECK(strcmp(out, "USB 3 Controller (Red Hat QEMU xHCI) (RDC)") == 0,
          "canon: its table name");
    CHECK_EQ(inst_dev_canon(hwnc, sizeof(hwnc), compat, sizeof(compat),
                            "RDCUXHCI", out, sizeof(out)), 1,
             "canon: the class in the compatible ids, the service in any case");
    CHECK_EQ(inst_dev_canon(hwnc, sizeof(hwnc), NULL, 0, "rdcuxhci", out,
                            sizeof(out)), 0,
             "canon: rdcuxhci on a devnode not of class 0C0330: none");
    CHECK_EQ(inst_dev_canon(hwq, sizeof(hwq), NULL, 0, "usbxhci", out,
                            sizeof(out)), 0, "canon: another service: none");
    CHECK(out[0] == '\0', "canon: none leaves the buffer empty");
    CHECK_EQ(inst_dev_canon(hwq, sizeof(hwq), NULL, 0, NULL, out,
                            sizeof(out)), 0, "canon: no service: none");
    CHECK_EQ(inst_dev_canon(hwu4, sizeof(hwu4), NULL, 0, "rdcucm", out,
                            sizeof(out)), 1, "canon: rdcucm on an NHI");
    CHECK(strcmp(out, "TB3 Controller (Intel Alpine Ridge) (RDC)") == 0,
          "canon: the NHI's table name");
    CHECK_EQ(inst_dev_canon(hwnone, sizeof(hwnone), NULL, 0, "rdcuxhci", out,
                            sizeof(out)), 0, "canon: no PCI id: none");
}

/* inst_name_action: each case of the FriendlyName's reconciliation. */
static void name_action(void)
{
    const char *c = "USB 3 Controller (Red Hat QEMU xHCI) (RDC)";
    int rec = -1;

    CHECK_EQ(inst_name_action(1, c, "", NULL, INST_NAME_X98_OFF, NULL, &rec), INST_NAME_SET,
             "ours, no name: set");
    CHECK_EQ(rec, 1, "ours, no name: recorded");
    CHECK_EQ(inst_name_action(1, c, c, NULL, INST_NAME_X98_OFF, NULL, &rec), INST_NAME_NONE,
             "ours, already the name: nothing written");
    CHECK_EQ(rec, 1, "ours, already the name: recorded");
    CHECK_EQ(inst_name_action(1, c, "USB 3 Controller (Old) (RDC)",
                              "USB 3 Controller (Old) (RDC)", INST_NAME_X98_OFF, NULL, &rec),
             INST_NAME_SET, "ours, a name this installer wrote before: set anew");
    CHECK_EQ(rec, 1, "ours, its own earlier name: recorded");
    CHECK_EQ(inst_name_action(1, c, "My controller", NULL, INST_NAME_X98_OFF, NULL, &rec),
             INST_NAME_NONE, "ours, a name the user gave: kept");
    CHECK_EQ(rec, 0, "ours, the user's name: not recorded");
    CHECK_EQ(inst_name_action(1, c, "My controller", "Another", INST_NAME_X98_OFF, NULL, &rec),
             INST_NAME_NONE, "ours, a name not the one recorded: kept");
    CHECK_EQ(rec, 0, "ours, a name not the one recorded: not recorded");
    CHECK_EQ(inst_name_action(0, NULL, c, c, INST_NAME_X98_OFF, NULL, &rec), INST_NAME_CLEAR,
             "not ours now, the name this installer wrote: removed");
    CHECK_EQ(rec, 0, "not ours now: the record forgotten");
    CHECK_EQ(inst_name_action(0, c, "Vendor name", c, INST_NAME_X98_OFF, NULL, &rec), INST_NAME_NONE,
             "not ours, another's name: kept");
    CHECK_EQ(inst_name_action(0, NULL, "", c, INST_NAME_X98_OFF, NULL, &rec), INST_NAME_NONE,
             "not ours, no name: nothing to remove");
    CHECK_EQ(inst_name_action(1, NULL, "", NULL, INST_NAME_X98_OFF, NULL, &rec), INST_NAME_NONE,
             "ours, an id the table does not hold: nothing written");
}

static void name_upgrade(void)
{
    const char *old = "xHCI98 USB 3 Controller (ASMedia ASM1042)";
    const char *canon = "USB 3 Controller (ASMedia ASM1042) (RDC)";
    int rec;

    CHECK_EQ(inst_name_action(1, canon, "xHCI98 alias", NULL,
                              INST_NAME_X98_READ, "xHCI98 alias", &rec),
             INST_NAME_SET, "upgrade replaces the name in xHCI98's record");
    CHECK_EQ(rec, 1, "upgrade records the replacement");
    CHECK_EQ(inst_name_action(1, canon, old, NULL,
                              INST_NAME_X98_ABSENT, NULL, &rec),
             INST_NAME_SET, "upgrade recognises the canonical name without a record");
    CHECK_EQ(rec, 1, "upgrade records the pattern-based replacement");
    CHECK_EQ(inst_name_action(1, canon, "My controller", NULL,
                              INST_NAME_X98_READ, old, &rec),
             INST_NAME_NONE, "upgrade keeps a user rename");
    CHECK_EQ(inst_name_action(1, canon, old, NULL,
                              INST_NAME_X98_READ, "Another name", &rec),
             INST_NAME_NONE, "a readable mismatch precludes the pattern fallback");
    CHECK_EQ(inst_name_action(1, canon, old, NULL,
                              INST_NAME_X98_UNREAD, NULL, &rec),
             INST_NAME_NONE, "an unreadable legacy record leaves the name alone");
    CHECK_EQ(inst_name_action(1, canon, "xHCI98 USB 3 Controller ()", NULL,
                              INST_NAME_X98_ABSENT, NULL, &rec),
             INST_NAME_NONE, "the pattern requires a product");
    CHECK_EQ(inst_name_action(1, canon, old, NULL,
                              INST_NAME_X98_OFF, NULL, &rec),
             INST_NAME_NONE, "outside the upgrade the name is left alone");
    CHECK_EQ(inst_name_action(1, NULL, old, NULL,
                              INST_NAME_X98_OFF, NULL, &rec),
             INST_NAME_NONE, "an NHI is excluded from migration");
    CHECK_EQ(inst_name_action(1, NULL, old, NULL,
                              INST_NAME_X98_ABSENT, NULL, &rec),
             INST_NAME_CLEAR, "upgrade removes a stale name without a table row");
    CHECK_EQ(rec, 0, "a cleared name needs no record");
    CHECK_EQ(inst_name_action(1, canon, canon, canon,
                              INST_NAME_X98_READ, old, &rec),
             INST_NAME_NONE, "a second upgrade pass leaves the RDC name alone");
    CHECK_EQ(inst_name_action(0, NULL, canon, canon,
                              INST_NAME_X98_OFF, NULL, &rec),
             INST_NAME_CLEAR, "uninstall clears the recorded replacement");
}

static void name_upgrade_from_019(void)
{
    static const struct {
        INST_U32 ven, dev;
        const char *name;
    } controllers[] = {
        { 0x1B21, 0x1042, "xHCI98 USB 3 Controller (ASMedia ASM1042)" },
        { 0x8086, 0x1E31, "xHCI98 USB 3 Controller (Intel 7 Series)" }
    };
    char canon[INST_NAME_MAX + 8];
    int i, rec;

    for (i = 0; i < sizeof(controllers) / sizeof(controllers[0]); i++) {
        const char *old = controllers[i].name;
        CHECK_EQ(inst_xhci_name(controllers[i].ven, controllers[i].dev,
                                canon, sizeof(canon)), 1, "reported controller is in the table");
        CHECK_EQ(inst_name_action(1, canon, old, NULL,
                                  INST_NAME_X98_ABSENT_EXACT, NULL, &rec),
                 INST_NAME_SET, "replace the exact name left by 0.1.9.0");
        CHECK_EQ(rec, 1, "record the repaired name");
        CHECK_EQ(inst_name_action(1, canon, old, NULL, INST_NAME_X98_READ, old, &rec),
                 INST_NAME_SET, "replace the name from a surviving xHCI98 record");
        CHECK_EQ(inst_name_action(1, canon, controllers[1 - i].name, NULL,
                                  INST_NAME_X98_ABSENT_EXACT, NULL, &rec),
                 INST_NAME_NONE, "keep a name that resembles xHCI98 but names another product");
        CHECK_EQ(inst_name_action(1, canon, "My controller", NULL,
                                  INST_NAME_X98_ABSENT_EXACT, NULL, &rec),
                 INST_NAME_NONE, "keep a user rename");
        CHECK_EQ(inst_name_action(1, canon, old, NULL, INST_NAME_X98_UNREAD, NULL, &rec),
                 INST_NAME_NONE, "keep the name when the xHCI98 record is unreadable");
        CHECK_EQ(inst_name_action(1, canon, canon, canon, INST_NAME_X98_OFF, NULL, &rec),
                 INST_NAME_NONE, "the second ordinary run keeps the repaired name");
        CHECK_EQ(rec, 1, "the second ordinary run keeps the RDC name record");
    }
    CHECK_EQ(inst_name_action(1, "USB4 Router (RDC)", controllers[0].name, NULL,
                              INST_NAME_X98_OFF, NULL, &rec),
             INST_NAME_NONE, "ordinary reconciliation leaves an NHI's given name alone");
}

/* ------------------------------------------------------------------------ */
/* The INFs and the document against the table                               */
/* ------------------------------------------------------------------------ */

/* Every model line of a section: an id of the table named as the table
 * names it (base is INST_NB_USB3 for the xHCI INFs; any for the NHI's),
 * a class line (classId) named plain, no other id; and, when wantAll, every
 * table row whose base is not skipBase present. Returns the count of
 * vendor-and-device lines. */
static int section_vs_table(const INF *inf, const char *file,
                            const char *section, const INST_NAMEROW *t,
                            int n, int nhi, const char *classId,
                            const char *className,
                            const char *const *children, int wantAll,
                            int skipBase)
{
    int i;
    int j;
    int lines = 0;
    int venDev = 0;
    int bad = 0;
    int classSeen = 0;
    char what[200];

    for (i = 0; i < inf->ModelCount; i++) {
        const MODEL *m = &inf->Models[i];
        const char *name;
        char want[INST_NAME_MAX + 8];
        if (!eq_nocase(m->Section, section)) {
            continue;
        }
        lines++;
        name = inf_string(inf, m->Key);
        if (name == NULL) {
            printf("  %s [%s]: %%%s%% has no string\n", file, section, m->Key);
            bad++;
            continue;
        }
        if (!ends_with_suffix(name)) {
            printf("  %s [%s]: \"%s\" lacks the suffix\n", file, section, name);
            bad++;
        }
        if (eq_nocase(m->Id, classId)) {
            classSeen++;
            if (strcmp(name, className) != 0) {
                printf("  %s [%s]: %s is \"%s\", want \"%s\"\n", file, section,
                       classId, name, className);
                bad++;
            }
            continue;
        }
        if (!m->HasVenDev) {
            /* Not a controller's line: only the bus's own children (the
             * xHCI INFs' root hub, hubs and composite device) may be here;
             * any other id (another class, a stray child) is a fault. */
            int k;
            int ok = 0;
            for (k = 0; children != NULL && children[k] != NULL; k++) {
                if (eq_nocase(m->Id, children[k])) {
                    ok = 1;
                }
            }
            if (!ok) {
                printf("  %s [%s]: unexpected id %s (\"%s\")\n", file,
                       section, m->Id, name);
                bad++;
            }
            continue;
        }
        venDev++;
        if ((nhi ? inst_nhi_name(m->Ven, m->Dev, want, sizeof(want))
                 : inst_xhci_name(m->Ven, m->Dev, want, sizeof(want))) != 1) {
            printf("  %s [%s]: %04lX:%04lX \"%s\" is no row of the table\n",
                   file, section, m->Ven, m->Dev, name);
            bad++;
        } else if (strcmp(name, want) != 0) {
            printf("  %s [%s]: %04lX:%04lX is \"%s\", the table \"%s\"\n",
                   file, section, m->Ven, m->Dev, name, want);
            bad++;
        }
    }
    if (wantAll) {
        for (j = 0; j < n; j++) {
            int found = 0;
            if (t[j].Base == skipBase) {
                continue;
            }
            for (i = 0; i < inf->ModelCount && !found; i++) {
                const MODEL *m = &inf->Models[i];
                found = eq_nocase(m->Section, section) && m->HasVenDev &&
                        m->Ven == t[j].Ven && m->Dev == t[j].Dev;
            }
            if (!found) {
                printf("  %s [%s]: no line for the table's %04lX:%04lX (%s)\n",
                       file, section, t[j].Ven, t[j].Dev, t[j].Product);
                bad++;
            }
        }
    }
    sprintf(what, "%s [%s] read (%d lines)", file, section, lines);
    CHECK(lines > 0, what);
    sprintf(what, "%s [%s]: one class line %s", file, section, classId);
    CHECK_EQ(classSeen, 1, what);
    sprintf(what, "%s [%s]: every name the table's, with the suffix%s", file,
            section, wantAll ? ", every row present" : "");
    CHECK_EQ(bad, 0, what);
    return venDev;
}

/* The rows of one of the document's tables against the table of names. */
static void doc_vs_table(int table, const INST_NAMEROW *t, int n, int nhi)
{
    int i;
    int j;
    int bad = 0;
    int rows = 0;
    char what[160];

    for (i = 0; i < docCount; i++) {
        char want[INST_NAME_MAX + 8];
        const DOCROW *r = &docRows[i];
        if (r->Table != table) {
            continue;
        }
        rows++;
        if ((nhi ? inst_nhi_name(r->Ven, r->Dev, want, sizeof(want))
                 : inst_xhci_name(r->Ven, r->Dev, want, sizeof(want))) != 1) {
            printf("  controller-names.md: %04lX:%04lX is no row of the table\n",
                   r->Ven, r->Dev);
            bad++;
        } else if (strcmp(r->Name, want) != 0) {
            printf("  controller-names.md: %04lX:%04lX is \"%s\", the table \"%s\"\n",
                   r->Ven, r->Dev, r->Name, want);
            bad++;
        }
        for (j = i + 1; j < docCount; j++) {
            if (docRows[j].Table == table && docRows[j].Ven == r->Ven &&
                docRows[j].Dev == r->Dev) {
                printf("  controller-names.md: %04lX:%04lX twice\n", r->Ven,
                       r->Dev);
                bad++;
            }
        }
    }
    for (j = 0; j < n; j++) {
        int found = 0;
        for (i = 0; i < docCount && !found; i++) {
            found = docRows[i].Table == table && docRows[i].Ven == t[j].Ven &&
                    docRows[i].Dev == t[j].Dev;
        }
        if (!found) {
            printf("  controller-names.md: no row for %04lX:%04lX (%s)\n",
                   t[j].Ven, t[j].Dev, t[j].Product);
            bad++;
        }
    }
    sprintf(what, "controller-names.md, the %s table: %d ids, every one the "
                  "table's name, every row present",
            nhi ? "Thunderbolt and USB4" : "xHCI", rows);
    CHECK_EQ(bad, 0, what);
    CHECK_EQ(rows, n, nhi ? "controller-names.md: as many NHI ids as the table"
                          : "controller-names.md: as many xHCI ids as the table");
}

static void infs_and_doc(void)
{
    char *x86 = slurp("../wdm/rdcuxhci.inf");
    char *a64 = slurp("../wdm/rdcuxhci-amd64.inf");
    char *cm86 = slurp("../include/cm/rdcucm.inf");
    char *cma64 = slurp("../include/cm/rdcucm-amd64.inf");
    char *doc = slurp("../docs/controller-names.md");
    int n;
    int tb1 = 0;
    int i;

    CHECK(x86 != NULL, "rdcuxhci.inf read");
    CHECK(a64 != NULL, "rdcuxhci-amd64.inf read");
    CHECK(cm86 != NULL, "rdcucm.inf read");
    CHECK(cma64 != NULL, "rdcucm-amd64.inf read");
    CHECK(doc != NULL, "controller-names.md read");
    if (x86 == NULL || a64 == NULL || cm86 == NULL || cma64 == NULL ||
        doc == NULL) {
        return;
    }
    CHECK(parse_inf(&infX86, x86), "rdcuxhci.inf parsed within the bounds");
    CHECK(parse_inf(&infA64, a64), "rdcuxhci-amd64.inf parsed within the bounds");
    CHECK(parse_inf(&infCm86, cm86), "rdcucm.inf parsed within the bounds");
    CHECK(parse_inf(&infCmA64, cma64), "rdcucm-amd64.inf parsed within the bounds");
    CHECK(parse_doc(doc), "controller-names.md parsed within the bounds");
    for (i = 0; i < instNhiNameCount; i++) {
        if (instNhiNames[i].Base == INST_NB_TB1) {
            tb1++;
        }
    }

    /* rdcuxhci.inf: by model on 98 SE, ME, 2000 and XP; by class on Vista
     * and later. */
    n = section_vs_table(&infX86, "rdcuxhci.inf", "XhciModels", instXhciNames,
                         instXhciNameCount, 0, "PCI\\CC_0C0330", INST_NAME_USB3,
                         xhciChildren, 1, -1);
    CHECK_EQ(n, instXhciNameCount, "rdcuxhci.inf [XhciModels]: one line per row");
    n = section_vs_table(&infX86, "rdcuxhci.inf", "XhciModels.NTx86.5.1",
                         instXhciNames, instXhciNameCount, 0, "PCI\\CC_0C0330",
                         INST_NAME_USB3, xhciChildren, 1, -1);
    CHECK_EQ(n, instXhciNameCount,
             "rdcuxhci.inf [XhciModels.NTx86.5.1]: one line per row");
    n = section_vs_table(&infX86, "rdcuxhci.inf", "XhciModels.NTx86.6.0",
                         instXhciNames, instXhciNameCount, 0, "PCI\\CC_0C0330",
                         INST_NAME_USB3, xhciChildren, 0, -1);
    CHECK_EQ(n, 0, "rdcuxhci.inf [XhciModels.NTx86.6.0]: the class alone");
    n = section_vs_table(&infA64, "rdcuxhci-amd64.inf", "XhciModels.NTamd64",
                         instXhciNames, instXhciNameCount, 0, "PCI\\CC_0C0330",
                         INST_NAME_USB3, xhciChildren, 0, -1);
    CHECK_EQ(n, 0, "rdcuxhci-amd64.inf [XhciModels.NTamd64]: the class alone");
    n = section_vs_table(&infA64, "rdcuxhci-amd64.inf", "XhciModels.NTamd64.6.0",
                         instXhciNames, instXhciNameCount, 0, "PCI\\CC_0C0330",
                         INST_NAME_USB3, xhciChildren, 0, -1);
    CHECK_EQ(n, 0, "rdcuxhci-amd64.inf [XhciModels.NTamd64.6.0]: the class alone");

    /* rdcucm.inf and rdcucm-amd64.inf: by model on every system; the
     * Thunderbolt 1 NHIs on Vista and later only. */
    n = section_vs_table(&infCm86, "rdcucm.inf", "CmModels", instNhiNames,
                         instNhiNameCount, 1, "PCI\\CC_0C0340", INST_NAME_USB4, NULL,
                         1, INST_NB_TB1);
    CHECK_EQ(n, instNhiNameCount - tb1,
             "rdcucm.inf [CmModels]: one line per row but Thunderbolt 1's");
    n = section_vs_table(&infCm86, "rdcucm.inf", "CmModels.NTx86.6.0",
                         instNhiNames, instNhiNameCount, 1, "PCI\\CC_0C0340",
                         INST_NAME_USB4, NULL, 1, -1);
    CHECK_EQ(n, instNhiNameCount,
             "rdcucm.inf [CmModels.NTx86.6.0]: one line per row");
    n = section_vs_table(&infCmA64, "rdcucm-amd64.inf", "CmModels.NTamd64",
                         instNhiNames, instNhiNameCount, 1, "PCI\\CC_0C0340",
                         INST_NAME_USB4, NULL, 1, INST_NB_TB1);
    CHECK_EQ(n, instNhiNameCount - tb1,
             "rdcucm-amd64.inf [CmModels.NTamd64]: one line per row but "
             "Thunderbolt 1's");
    n = section_vs_table(&infCmA64, "rdcucm-amd64.inf", "CmModels.NTamd64.6.0",
                         instNhiNames, instNhiNameCount, 1, "PCI\\CC_0C0340",
                         INST_NAME_USB4, NULL, 1, -1);
    CHECK_EQ(n, instNhiNameCount,
             "rdcucm-amd64.inf [CmModels.NTamd64.6.0]: one line per row");

    doc_vs_table(0, instXhciNames, instXhciNameCount, 0);
    doc_vs_table(1, instNhiNames, instNhiNameCount, 1);

    free(x86);
    free(a64);
    free(cm86);
    free(cma64);
    free(doc);
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    table_rows(instXhciNames, instXhciNameCount, "instXhciNames");
    table_rows(instNhiNames, instNhiNameCount, "instNhiNames");
    names_built();
    dev_canon();
    CHECK(!inst_name_visit(0, 0), "install preserves names on absent controllers");
    CHECK(inst_name_visit(0, 1), "install reconciles names on live controllers");
    CHECK(inst_name_visit(1, 0), "uninstall reconciles names on absent controllers");
    name_action();
    name_upgrade();
    name_upgrade_from_019();
    infs_and_doc();
    printf("test_names: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
