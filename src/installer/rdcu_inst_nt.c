/* rdcu_inst_nt.c - the install on Windows NT 3.1 to 4.0 under rdc-winwdm,
 * its pure half (design record 0057, section 6 and step 4; questions 1193
 * and 1318 to 1322). See rdcu_inst_nt.h.
 *
 * The INF is read as rdc-winwdm's HOSTCTL reads it (src/qa/hostctl.c:
 * infLoad, infSection, infExpand, infFields, infValue, infAddReg,
 * infInstall, infModels, infFunction, infIds, importId), so that the keys
 * this installer writes are those HOSTCTL install /inf would write for the
 * same INF (question 1318), the ids of an unticked box left out. Its
 * rules, not its text: this file is this project's own. Where it differs:
 * the raw scan reads a line of any length (HOSTCTL reads 511 characters a
 * line); a second models line of an id already read adds nothing
 * (scripts\check-wwinf.ps1 refuses such an INF); a table here too small
 * for the INF is an error, never a value written in part. C89. */

#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_nt.h"

static int nti_up(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
}

static int nti_eq(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (nti_up((unsigned char)*a) != nti_up((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == *b;
}

static int nti_eqn(const char *a, const char *b, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (nti_up((unsigned char)a[i]) != nti_up((unsigned char)b[i])) {
            return 0;
        }
        if (a[i] == '\0') {
            return 1;
        }
    }
    return 1;
}

static int nti_copy(char *out, size_t cap, const char *s)
{
    size_t n = strlen(s);

    if (cap == 0) {
        return 0;
    }
    if (n >= cap) {
        out[0] = '\0';
        return 0;
    }
    memcpy(out, s, n + 1);
    return 1;
}

/* ======================================================================== */
/* The INF                                                                   */
/* ======================================================================== */

int inst_nt_inf_load(NTI_INF *inf, const char *text, size_t len)
{
    char *p;
    char *q;
    char *e;
    int quoted;

    memset(inf, 0, sizeof(*inf));
    inf->Raw = (char *)malloc(len + 1);
    inf->Text = (char *)malloc(len + 2);
    inf->Line = (char **)malloc(sizeof(char *) * NTI_LINES);
    if (inf->Raw == NULL || inf->Text == NULL || inf->Line == NULL) {
        inst_nt_inf_free(inf);
        return 0;
    }
    memcpy(inf->Raw, text, len);
    inf->Raw[len] = '\0';
    inf->RawLen = len;
    memcpy(inf->Text, text, len);
    inf->Text[len] = '\0';
    for (p = inf->Text; *p != '\0';) {
        if (inf->Count >= NTI_LINES) {
            inf->Cut = 1;
            break;
        }
        quoted = 0;
        q = p;
        while (*q != '\0' && *q != '\n') {
            if (*q == '"') {
                quoted = !quoted;
            }
            if (*q == ';' && !quoted) {
                *q = '\0';      /* a comment: the rest of the line cut */
            }
            q++;
        }
        if (*q != '\0') {
            *q++ = '\0';
        }
        e = p + strlen(p);
        while (e > p && (e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) {
            *--e = '\0';
        }
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p != '\0') {
            inf->Line[inf->Count++] = p;
        }
        p = q;
    }
    return 1;
}

void inst_nt_inf_free(NTI_INF *inf)
{
    free(inf->Raw);
    free(inf->Text);
    free(inf->Line);
    memset(inf, 0, sizeof(*inf));
}

int inst_nt_inf_section(const NTI_INF *inf, const char *name)
{
    int i;
    size_t n = strlen(name);

    for (i = 0; i < inf->Count; i++) {
        const char *l = inf->Line[i];
        const char *e;
        if (l[0] != '[') {
            continue;
        }
        e = strchr(l, ']');
        if (e != NULL && (size_t)(e - l - 1) == n && nti_eqn(l + 1, name, n)) {
            return i + 1;
        }
    }
    return -1;
}

/* A field of length bytes copied into out, %strings% expanded and quotes
 * taken away, then trimmed (HOSTCTL's infExpand). */
static void nti_expand(const NTI_INF *inf, const char *in, size_t length,
                       char *out, size_t cap)
{
    size_t n = 0;
    size_t i = 0;
    size_t j;
    int k;
    int s;

    if (cap == 0) {
        return;
    }
    while (i < length && n + 1 < cap) {
        if (in[i] == '"') {
            i++;
            continue;
        }
        if (in[i] == '%') {
            j = i + 1;
            while (j < length && in[j] != '%') {
                j++;
            }
            if (j < length && j > i + 1 &&
                (s = inst_nt_inf_section(inf, "Strings")) >= 0) {
                for (k = s; k < inf->Count && inf->Line[k][0] != '['; k++) {
                    const char *v;
                    if (!nti_eqn(inf->Line[k], in + i + 1, j - i - 1)) {
                        continue;
                    }
                    v = inf->Line[k] + (j - i - 1);
                    while (*v == ' ' || *v == '\t') {
                        v++;
                    }
                    if (*v == '=') {
                        v++;
                        while (*v == ' ' || *v == '\t') {
                            v++;
                        }
                        while (*v != '\0' && n + 1 < cap) {
                            if (*v != '"') {
                                out[n++] = *v;
                            }
                            v++;
                        }
                        break;
                    }
                }
                i = j + 1;
                continue;
            }
        }
        out[n++] = in[i++];
    }
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '\t')) {
        n--;
    }
    out[n] = '\0';
    for (i = 0; out[i] == ' ' || out[i] == '\t'; i++) {
    }
    if (i > 0) {
        memmove(out, out + i, strlen(out + i) + 1);
    }
}

int inst_nt_inf_fields(const NTI_INF *inf, const char *line,
                       char fields[][NTI_FIELD], int max)
{
    int count = 0;
    int quoted = 0;
    const char *start = line;
    const char *p;

    for (p = line;; p++) {
        if (*p == '"') {
            quoted = !quoted;
        }
        if ((*p == ',' && !quoted) || *p == '\0') {
            if (count < max) {
                nti_expand(inf, start, (size_t)(p - start), fields[count++],
                           NTI_FIELD);
            }
            if (*p == '\0') {
                break;
            }
            start = p + 1;
        }
    }
    return count;
}

int inst_nt_inf_value(const NTI_INF *inf, int section, const char *key,
                      char *out, size_t cap)
{
    int i;
    char k[NTI_FIELD];

    for (i = section; i >= 0 && i < inf->Count && inf->Line[i][0] != '[';
         i++) {
        const char *eq = strchr(inf->Line[i], '=');
        if (eq == NULL) {
            continue;
        }
        nti_expand(inf, inf->Line[i], (size_t)(eq - inf->Line[i]), k,
                   sizeof(k));
        if (nti_eq(k, key)) {
            nti_expand(inf, eq + 1, strlen(eq + 1), out, cap);
            return 1;
        }
    }
    return 0;
}

/* HOSTCTL's infInstall: base.NTX86<suffix>, base.NT<suffix>, then
 * base<suffix>; the first that is a section. */
static int nti_install(const NTI_INF *inf, const char *base,
                       const char *suffix)
{
    static const char *const deco[] = { ".NTX86", ".NT", "" };
    char name[NTI_FIELD + 32];
    int i;
    int s;

    for (i = 0; i < 3; i++) {
        if (strlen(base) + strlen(deco[i]) + strlen(suffix) >= sizeof(name)) {
            return -1;
        }
        strcpy(name, base);
        strcat(name, deco[i]);
        strcat(name, suffix);
        s = inst_nt_inf_section(inf, name);
        if (s >= 0) {
            return s;
        }
    }
    return -1;
}

/* ======================================================================== */
/* One driver's plan                                                         */
/* ======================================================================== */

int inst_nt_id_type(const char *id, int pciType)
{
    if (nti_eqn(id, "PCI\\CC_0C03", 11) && strlen(id) >= 13) {
        if (id[11] == '0' && id[12] == '0') {
            return NTI_T_UHCI;
        }
        if (id[11] == '1' && id[12] == '0') {
            return NTI_T_OHCI;
        }
        if (id[11] == '2' && id[12] == '0') {
            return NTI_T_EHCI;
        }
        if (id[11] == '3' && id[12] == '0') {
            return NTI_T_XHCI;
        }
        return pciType;
    }
    if (nti_eqn(id, "PCI\\", 4)) {
        return pciType;
    }
    return NTI_T_CHILD;
}

/* An id added once (exact compare, as HOSTCTL's addId). Returns its index,
 * or -1 with d->Error set. */
static int nti_add_id(NTI_DRV *d, const char *id, int pciType)
{
    int i;

    for (i = 0; i < d->IdCount; i++) {
        if (strcmp(d->Ids[i].Id, id) == 0) {
            return i;
        }
    }
    if (d->IdCount >= NTI_IDS) {
        d->Error = NTI_E_IDS;
        return -1;
    }
    if (strlen(id) >= NTI_ID) {
        d->Error = NTI_E_LONG;
        return -1;
    }
    strcpy(d->Ids[d->IdCount].Id, id);
    d->Ids[d->IdCount].Sect = -1;
    d->Ids[d->IdCount].Type = inst_nt_id_type(id, pciType);
    d->Ids[d->IdCount].Kept = 1;
    return d->IdCount++;
}

/* HOSTCTL's nextId on an upper-cased line. */
static const char *nti_next_id(const char *p)
{
    const char *a = strstr(p, "PCI\\VEN_");
    const char *b = strstr(p, "USB\\VID_");
    const char *c = strstr(p, "USB\\CLASS_");
    const char *best = a;

    if (b != NULL && (best == NULL || b < best)) {
        best = b;
    }
    if (c != NULL && (best == NULL || c < best)) {
        best = c;
    }
    return best;
}

/* The raw scan (HOSTCTL's infIds): every PCI\VEN_, USB\VID_ and USB\CLASS_
 * id of the file, comments included. */
static int nti_raw_ids(const NTI_INF *inf, NTI_DRV *d, int pciType)
{
    const char *r = inf->Raw;
    char *line;
    size_t i = 0;

    line = (char *)malloc(inf->RawLen + 1);
    if (line == NULL) {
        d->Error = NTI_E_LONG;
        return 0;
    }
    while (i < inf->RawLen) {
        size_t n = 0;
        const char *p;
        while (i < inf->RawLen && r[i] != '\n') {
            line[n++] = (char)nti_up((unsigned char)r[i]);
            i++;
        }
        if (i < inf->RawLen) {
            i++;
        }
        line[n] = '\0';
        p = line;
        while ((p = nti_next_id(p)) != NULL) {
            char id[NTI_ID];
            size_t m = 0;
            while (p[m] != '\0' && p[m] != ',' && p[m] != ' ' &&
                   p[m] != '\t' && p[m] != '\r' && p[m] != '\n' &&
                   p[m] != ';' && m < 127 && m + 1 < sizeof(id)) {
                id[m] = p[m];
                m++;
            }
            id[m] = '\0';
            if (nti_add_id(d, id, pciType) < 0) {
                free(line);
                return 0;
            }
            p += m;
            if (*p == '\0') {
                break;
            }
        }
    }
    free(line);
    return 1;
}

static int nti_put(NTI_DRV *d, const char *key, const char *name,
                   int keyOnly, int del, unsigned long type,
                   const unsigned char *data, unsigned long size)
{
    NTI_VAL *v;

    if (d->ValCount >= NTI_VALS) {
        d->Error = NTI_E_VALS;
        return 0;
    }
    if (strlen(key) >= NTI_KEY || strlen(name) >= NTI_NAME ||
        size > NTI_DATA) {
        d->Error = NTI_E_LONG;
        return 0;
    }
    v = &d->Vals[d->ValCount++];
    memset(v, 0, sizeof(*v));
    strcpy(v->Key, key);
    strcpy(v->Name, name);
    v->KeyOnly = keyOnly;
    v->Delete = del;
    v->Type = type;
    v->Size = size;
    if (size > 0) {
        memcpy(v->Data, data, size);
    }
    return 1;
}

/* HOSTCTL's infAddReg: the HKR lines of each AddReg section the list
 * names, below key. */
static int nti_addreg(const NTI_INF *inf, NTI_DRV *d, const char *key,
                      const char *list)
{
    static char names[16][NTI_FIELD];
    static char f[6][NTI_FIELD];
    int n = inst_nt_inf_fields(inf, list, names, 16);
    int i;
    int k;

    for (i = 0; i < n; i++) {
        int s = inst_nt_inf_section(inf, names[i]);
        for (k = s; k >= 0 && k < inf->Count && inf->Line[k][0] != '['; k++) {
            int c = inst_nt_inf_fields(inf, inf->Line[k], f, 6);
            unsigned long flags;
            char sub[NTI_KEY];
            if (c < 3 || !nti_eq(f[0], "HKR")) {
                continue;
            }
            flags = (c > 3 && f[3][0] != '\0') ? strtoul(f[3], NULL, 0) : 0UL;
            if (f[1][0] == '\0') {
                if (!nti_copy(sub, sizeof(sub), key)) {
                    d->Error = NTI_E_LONG;
                    return 0;
                }
            } else {
                if (strlen(key) + 1 + strlen(f[1]) >= sizeof(sub)) {
                    d->Error = NTI_E_LONG;
                    return 0;
                }
                strcpy(sub, key);
                strcat(sub, "\\");
                strcat(sub, f[1]);
            }
            if (flags & 4UL) {
                if (!nti_put(d, sub, f[2], 0, 1, 0UL, NULL, 0UL)) {
                    return 0;
                }
            } else if ((flags & 0x10001UL) == 0x10001UL) {
                unsigned long v = 0;
                unsigned char b4[4];
                int b;
                if (c == 5 && strchr(f[4], ' ') == NULL) {
                    v = strtoul(f[4], NULL, 0);
                }
                for (b = 4; b < c && b < 8; b++) {
                    v |= (strtoul(f[b], NULL, 16) & 0xFFUL) << (8 * (b - 4));
                }
                if (c == 5) {
                    v = strtoul(f[4], NULL, 0);
                }
                v &= 0xFFFFFFFFUL;
                b4[0] = (unsigned char)(v & 0xFF);
                b4[1] = (unsigned char)((v >> 8) & 0xFF);
                b4[2] = (unsigned char)((v >> 16) & 0xFF);
                b4[3] = (unsigned char)((v >> 24) & 0xFF);
                if (!nti_put(d, sub, f[2], 0, 0, NTI_REG_DWORD, b4, 4UL)) {
                    return 0;
                }
            } else if (flags & 1UL) {
                unsigned char data[64];
                unsigned long m = 0;
                int b;
                for (b = 4; b < c && m < 64; b++) {
                    data[m++] = (unsigned char)(strtoul(f[b], NULL, 16) & 0xFF);
                }
                if (!nti_put(d, sub, f[2], 0, 0, NTI_REG_BINARY, data, m)) {
                    return 0;
                }
            } else if (flags & 0x10000UL) {
                unsigned char multi[NTI_DATA];
                unsigned long m = 0;
                int b;
                for (b = 4; b < c; b++) {
                    size_t l = strlen(f[b]);
                    if (m + l + 2 > sizeof(multi)) {
                        d->Error = NTI_E_LONG;
                        return 0;
                    }
                    memcpy(multi + m, f[b], l + 1);
                    m += (unsigned long)l + 1;
                }
                multi[m++] = 0;
                if (!nti_put(d, sub, f[2], 0, 0, NTI_REG_MULTI_SZ, multi, m)) {
                    return 0;
                }
            } else {
                const char *value = c > 4 ? f[4] : "";
                unsigned long type = (flags & 0x20000UL) ? NTI_REG_EXPAND_SZ
                                                         : NTI_REG_SZ;
                if (!nti_put(d, sub, f[2], 0, 0, type,
                             (const unsigned char *)value,
                             (unsigned long)strlen(value) + 1)) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

/* HOSTCTL's infFunction for this driver's service name. */
static int nti_function(const NTI_INF *inf, const char *install,
                        const char *name)
{
    static char a[3][NTI_FIELD];
    char key[NTI_FIELD];
    int s = nti_install(inf, install, ".Services");
    int i;
    int function = -1;

    for (i = s; i >= 0 && i < inf->Count && inf->Line[i][0] != '['; i++) {
        const char *q = strchr(inf->Line[i], '=');
        int c;
        if (q == NULL) {
            continue;
        }
        nti_expand(inf, inf->Line[i], (size_t)(q - inf->Line[i]), key,
                   sizeof(key));
        if (!nti_eq(key, "AddService")) {
            continue;
        }
        c = inst_nt_inf_fields(inf, q + 1, a, 3);
        if (c < 1 || !nti_eq(a[0], name)) {
            continue;
        }
        if (c > 1 && (strtoul(a[1], NULL, 0) & 2UL)) {
            function = 1;
        } else if (function < 0) {
            function = 0;
        }
    }
    return function;
}

/* WDMHOST supplies the registration key to DriverEntry. Its AddReg
 * templates for device keys cannot seed this service value. */
static unsigned long nti_hid_poll(const NTI_INF *inf)
{
    static char fields[5][NTI_FIELD];
    int i = inst_nt_inf_section(inf, "HidMini.Service.AddReg");

    for (; i >= 0 && i < inf->Count && inf->Line[i][0] != '['; i++) {
        if (inst_nt_inf_fields(inf, inf->Line[i], fields, 5) == 5 &&
            nti_eq(fields[0], "HKR") && fields[1][0] == '\0' &&
            nti_eq(fields[2], "RdcUsbHidPollMs") &&
            strtoul(fields[3], NULL, 0) == 0x10003UL) {
            char *end;
            unsigned long value = strtoul(fields[4], &end, 10);
            if (*end == '\0' && value >= 1 && value <= 1000) {
                return value;
            }
        }
    }
    return 0;
}

/* The install section's values (HOSTCTL's importId, the parts read from
 * the INF), once per section. Returns its index, or -1 (d->Error). */
static int nti_sect(const NTI_INF *inf, NTI_DRV *d, const char *install,
                    int firstSect)
{
    static char value[NTI_VALUE];
    static char a[4][NTI_FIELD];
    NTI_SECT *t;
    int i;
    int s;

    for (i = 0; i < d->SectCount; i++) {
        if (nti_eq(d->Sects[i].Name, install)) {
            if (i < firstSect) {
                d->Error = NTI_E_DUPSECT;
                return -1;
            }
            return i;
        }
    }
    if (d->SectCount >= NTI_SECTS) {
        d->Error = NTI_E_SECTS;
        return -1;
    }
    if (strlen(install) >= NTI_NAME) {
        d->Error = NTI_E_LONG;
        return -1;
    }
    t = &d->Sects[d->SectCount];
    strcpy(t->Name, install);
    t->First = d->ValCount;
    s = nti_install(inf, install, "");
    if (s >= 0 && inst_nt_inf_value(inf, s, "AddReg", value, sizeof(value))) {
        if (!nti_put(d, "Driver", "", 1, 0, 0UL, NULL, 0UL) ||
            !nti_addreg(inf, d, "Driver", value)) {
            return -1;
        }
    }
    s = nti_install(inf, install, ".HW");
    if (s >= 0 && inst_nt_inf_value(inf, s, "AddReg", value, sizeof(value))) {
        if (!nti_put(d, "Hardware", "", 1, 0, 0UL, NULL, 0UL) ||
            !nti_addreg(inf, d, "Hardware", value)) {
            return -1;
        }
    }
    s = nti_install(inf, install, ".Interfaces");
    if (s >= 0) {
        for (i = s; i < inf->Count && inf->Line[i][0] != '['; i++) {
            const char *q = strchr(inf->Line[i], '=');
            char key[NTI_KEY];
            int sub;
            if (q == NULL) {
                continue;
            }
            nti_expand(inf, inf->Line[i], (size_t)(q - inf->Line[i]), value,
                       NTI_FIELD);
            if (!nti_eq(value, "AddInterface") ||
                inst_nt_inf_fields(inf, q + 1, a, 4) < 3) {
                continue;
            }
            if (strlen("Interfaces\\") + strlen(a[1]) >= sizeof(key)) {
                d->Error = NTI_E_LONG;
                return -1;
            }
            strcpy(key, "Interfaces\\");
            strcat(key, a[1]);
            if (!nti_put(d, key, "", 1, 0, 0UL, NULL, 0UL)) {
                return -1;
            }
            sub = inst_nt_inf_section(inf, a[2]);
            if (sub >= 0 &&
                inst_nt_inf_value(inf, sub, "AddReg", value, sizeof(value)) &&
                !nti_addreg(inf, d, key, value)) {
                return -1;
            }
        }
    }
    t->Count = d->ValCount - t->First;
    t->Function = nti_function(inf, install, d->Name);
    return d->SectCount++;
}

static int nti_drv_import(const NTI_INF *inf, int pciType, NTI_DRV *d)
{
    static char f[16][NTI_FIELD];
    static char models[1][NTI_FIELD];
    char v[NTI_VALUE];
    int m;
    int vs;
    int models_ids = 0;
    int firstSect = d->SectCount;

    if (inf->Cut) {
        d->Error = NTI_E_CUT;
        return 0;
    }
    if (!nti_raw_ids(inf, d, pciType)) {
        return 0;
    }
    m = inst_nt_inf_section(inf, "Manufacturer");
    for (; m >= 0 && m < inf->Count && inf->Line[m][0] != '['; m++) {
        const char *eq = strchr(inf->Line[m], '=');
        int s;
        int k;
        if (eq == NULL) {
            continue;
        }
        inst_nt_inf_fields(inf, eq + 1, models, 1);
        s = inst_nt_inf_section(inf, models[0]);
        for (k = s; s >= 0 && k < inf->Count && inf->Line[k][0] != '['; k++) {
            const char *e = strchr(inf->Line[k], '=');
            int c;
            int id;
            if (e == NULL) {
                continue;
            }
            c = inst_nt_inf_fields(inf, e + 1, f, 16);
            for (id = 1; id < c; id++) {
                char *p;
                int i;
                int t;
                if (f[id][0] == '\0') {
                    continue;
                }
                for (p = f[id]; *p != '\0'; p++) {
                    *p = (char)nti_up((unsigned char)*p);
                }
                i = nti_add_id(d, f[id], pciType);
                if (i < 0) {
                    return 0;
                }
                models_ids++;
                if (d->Ids[i].Sect >= 0) {
                    continue;   /* a second models line of the id */
                }
                t = nti_sect(inf, d, f[0], firstSect);
                if (t < 0) {
                    return 0;
                }
                d->Ids[i].Sect = t;
            }
        }
    }
    if (models_ids == 0) {
        d->Error = NTI_E_NOMODELS;
        return 0;
    }
    vs = inst_nt_inf_section(inf, "Version");
    if (vs >= 0 && inst_nt_inf_value(inf, vs, "Class", v, sizeof(v))) {
        if (v[0] != '\0' && d->Class[0] != '\0' &&
            !nti_eq(d->Class, v)) {
            d->Error = NTI_E_CLASS;
            return 0;
        }
        if (d->Class[0] == '\0') {
            nti_copy(d->Class, sizeof(d->Class), v);
        }
    }
    if (vs >= 0 && inst_nt_inf_value(inf, vs, "ClassGUID", v, sizeof(v))) {
        if (v[0] != '\0' && d->ClassGuid[0] != '\0' &&
            !nti_eq(d->ClassGuid, v)) {
            d->Error = NTI_E_CLASS;
            return 0;
        }
        if (d->ClassGuid[0] == '\0') {
            nti_copy(d->ClassGuid, sizeof(d->ClassGuid), v);
        }
    }
    if (nti_eq(d->Name, "rdcuhdu")) {
        d->HidPollMs = nti_hid_poll(inf);
    }
    return 1;
}

int inst_nt_drv_read(const NTI_INF *inf, const char *name, const char *image,
                     int pciType, NTI_DRV *d)
{
    memset(d, 0, sizeof(*d));
    if (!nti_copy(d->Name, sizeof(d->Name), name) ||
        !nti_copy(d->Image, sizeof(d->Image), image)) {
        d->Error = NTI_E_LONG;
        return 0;
    }
    return nti_drv_import(inf, pciType, d);
}

int inst_nt_drv_add(const NTI_INF *inf, int pciType, NTI_DRV *d)
{
    return nti_drv_import(inf, pciType, d);
}

int inst_nt_drv_types(const NTI_DRV *d, int has[NTI_TYPES])
{
    int i;
    int n = 0;

    for (i = 0; i < NTI_TYPES; i++) {
        has[i] = 0;
    }
    for (i = 0; i < d->IdCount; i++) {
        int t = d->Ids[i].Type;
        if (t >= 0 && t < NTI_TYPES && !has[t]) {
            has[t] = 1;
            n++;
        }
    }
    return n;
}

int inst_nt_drv_filter(NTI_DRV *d, const int ticked[NTI_TYPES])
{
    int i;
    int kept = 0;

    for (i = 0; i < d->IdCount; i++) {
        int t = d->Ids[i].Type;
        if (t >= 0 && t < NTI_TYPES) {
            d->Ids[i].Kept = ticked[t] ? 1 : 0;
            kept += d->Ids[i].Kept;
        } else {
            d->Ids[i].Kept = 1;
            if (t == NTI_T_HOST) {
                kept++;
            }
        }
    }
    return kept;
}

/* Whether the driver is installed in a run (design record 0071): a
 * controller (a box type's id present) only where a box type of it is
 * kept; a driver with no box type (the connection manager's hosts, or a
 * class driver whose ids are the devices' own) where any id of it is kept.
 * Call after inst_nt_drv_filter, which sets the Kept marks. */
int inst_nt_drv_in(const NTI_DRV *d)
{
    int has[NTI_TYPES];
    int i;

    if (inst_nt_drv_types(d, has) > 0) {
        for (i = 0; i < d->IdCount; i++) {
            if (d->Ids[i].Type >= 0 && d->Ids[i].Type < NTI_TYPES &&
                d->Ids[i].Kept) {
                return 1;
            }
        }
        return 0;
    }
    for (i = 0; i < d->IdCount; i++) {
        if (d->Ids[i].Kept) {
            return 1;
        }
    }
    return 0;
}

size_t inst_nt_hwids(const NTI_DRV *d, char *out, size_t cap)
{
    size_t used = 0;
    int i;

    for (i = 0; i < d->IdCount; i++) {
        size_t n;
        if (!d->Ids[i].Kept) {
            continue;
        }
        n = strlen(d->Ids[i].Id);
        if (used + n + 2 > cap) {
            return 0;
        }
        memcpy(out + used, d->Ids[i].Id, n + 1);
        used += n + 1;
    }
    if (used + 1 > cap) {
        return 0;
    }
    out[used++] = '\0';
    return used;
}

int inst_nt_cmp_write(int state, unsigned long type, unsigned long value)
{
    return state != 1 || type != NTI_REG_DWORD || value != 1UL;
}

int inst_nt_drv_key(const char *name, char *out, size_t cap)
{
    if (strlen(NTI_HOST_KEY) + strlen("\\Drivers\\") + strlen(name) >= cap) {
        return 0;
    }
    strcpy(out, NTI_HOST_KEY);
    strcat(out, "\\Drivers\\");
    strcat(out, name);
    return 1;
}

int inst_nt_addreg_key(const char *name, const char *id, char *out,
                       size_t cap)
{
    size_t n;
    char *p;

    if (!inst_nt_drv_key(name, out, cap)) {
        return 0;
    }
    n = strlen(out);
    if (n + strlen("\\AddReg\\") + strlen(id) >= cap) {
        return 0;
    }
    strcat(out, "\\AddReg\\");
    p = out + strlen(out);
    strcat(out, id);
    for (; *p != '\0'; p++) {
        if (*p == '\\') {
            *p = '#';
        }
    }
    return 1;
}

int inst_nt_image_path(const char *image, char *out, size_t cap)
{
    static const char pre[] = "\\SystemRoot\\System32\\drivers\\";

    if (strlen(pre) + strlen(image) >= cap) {
        return 0;
    }
    strcpy(out, pre);
    strcat(out, image);
    return 1;
}

int inst_nt_set_key(const char *name, char *out, size_t cap)
{
    static const char pre[] = "SYSTEM\\CurrentControlSet\\Services\\RdcUsb\\";

    if (name == NULL || name[0] == '\0' || strlen(pre) + strlen(name) >= cap) {
        return 0;
    }
    strcpy(out, pre);
    strcat(out, name);
    return 1;
}

/* ======================================================================== */
/* The boxes                                                                 */
/* ======================================================================== */

const char *inst_nt_type_name(int type)
{
    switch (type) {
    case NTI_T_UHCI: return "UHCI";
    case NTI_T_OHCI: return "OHCI";
    case NTI_T_EHCI: return "EHCI";
    case NTI_T_XHCI: return "xHCI";
    default:         return "?";
    }
}

static const char *const ntiTick[NTI_TYPES] = {
    "/uhci", "/ohci", "/ehci", "/xhci"
};
static const char *const ntiUntick[NTI_TYPES] = {
    "/nouhci", "/noohci", "/noehci", "/noxhci"
};

int inst_nt_boxes(const int rule[NTI_TYPES], const int tick[NTI_TYPES],
                  const int untick[NTI_TYPES], const int carried[NTI_TYPES],
                  int out[NTI_TYPES], char *why, size_t cap)
{
    int tickOne = 0;
    int untickOne = 0;
    int ruleOne = 1;
    int t;

    if (cap > 0) {
        why[0] = '\0';
    }
    for (t = 0; t < NTI_TYPES; t++) {
        out[t] = 0;
        if (tick[t] && untick[t]) {
            if (cap > 0 && strlen(ntiTick[t]) + strlen(ntiUntick[t]) + 48 < cap) {
                strcpy(why, ntiTick[t]);
                strcat(why, " and ");
                strcat(why, ntiUntick[t]);
                strcat(why, " were both given.");
            }
            return 0;
        }
        if (tick[t] && !carried[t]) {
            if (cap > 0 && strlen(ntiTick[t]) + 64 < cap) {
                strcpy(why, ntiTick[t]);
                strcat(why, ": this package has no driver for that "
                       "controller type here.");
            }
            return 0;
        }
        /* Question 1435 (design record 0061, section 4.3): on these systems
         * the UHCI, OHCI and EHCI boxes act as one; the xHCI box is its
         * own. */
        if (t != NTI_T_XHCI) {
            if (tick[t]) {
                tickOne = 1;
            }
            if (untick[t]) {
                untickOne = 1;
            }
            if (!rule[t]) {
                ruleOne = 0;
            }
        }
    }
    if (tickOne && untickOne) {
        const char *a = NULL;
        const char *b = NULL;

        for (t = 0; t < NTI_TYPES; t++) {
            if (t == NTI_T_XHCI) {
                continue;
            }
            if (tick[t] && a == NULL) {
                a = ntiTick[t];
            }
            if (untick[t] && b == NULL) {
                b = ntiUntick[t];
            }
        }
        if (cap > 0 && a != NULL && b != NULL &&
            strlen(a) + strlen(b) + 80 < cap) {
            strcpy(why, a);
            strcat(why, " and ");
            strcat(why, b);
            strcat(why, " were both given (the UHCI, OHCI and EHCI boxes "
                   "act as one).");
        }
        return 0;
    }
    for (t = 0; t < NTI_TYPES; t++) {
        if (!carried[t]) {
            continue;
        }
        if (t == NTI_T_XHCI) {
            out[t] = untick[t] ? 0 : (tick[t] ? 1 : (rule[t] ? 1 : 0));
        } else {
            out[t] = untickOne ? 0 : (tickOne ? 1 : (ruleOne ? 1 : 0));
        }
    }
    return 1;
}

int inst_nt_gb(const NTI_DRV *d, int installed, const int boxes[NTI_TYPES],
               const int untick[NTI_TYPES])
{
    int has[NTI_TYPES];
    int one;
    int t;
    int i;

    if (!installed || inst_nt_drv_types(d, has) == 0) {
        return NTI_GB_NONE;
    }
    for (i = 0; i < d->IdCount; i++) {
        if (d->Ids[i].Type == NTI_T_HOST) {
            return NTI_GB_NONE;     /* a host no box names keeps it in */
        }
    }
    for (t = 0; t < NTI_TYPES; t++) {
        if (has[t] && boxes[t]) {
            return NTI_GB_NONE;
        }
    }
    /* Question 1435: an untick of UHCI, OHCI or EHCI is one of all three. */
    one = untick[NTI_T_UHCI] || untick[NTI_T_OHCI] || untick[NTI_T_EHCI];
    for (t = 0; t < NTI_TYPES; t++) {
        if (has[t] && !(t == NTI_T_XHCI ? untick[t] : one)) {
            /* Question 1467: unticked by the rule, not by the user. */
            return NTI_GB_LEFT;
        }
    }
    return NTI_GB_OUT;
}

/* ======================================================================== */
/* The reads before any change                                               */
/* ======================================================================== */

int inst_nt_svc_clash(int key, int start, unsigned long startType,
                      unsigned long startValue)
{
    if (key == NTI_ABSENT) {
        return 0;
    }
    if (key != NTI_PRESENT || start == NTI_UNREAD) {
        return 2;
    }
    if (start == NTI_ABSENT) {
        return 0;
    }
    if (startType != 4UL) {
        return 2;
    }
    return startValue == 4UL ? 0 : 1;
}

int inst_nt_svc_value_refused(const char *name)
{
    static const char *const no[] = {
        "ImagePath", "Type", "Start", "ErrorControl", "Group", "Tag",
        "DependOnService", "DependOnGroup"
    };
    size_t i;

    for (i = 0; i < sizeof(no) / sizeof(no[0]); i++) {
        if (nti_eq(name, no[i])) {
            return 1;
        }
    }
    return 0;
}

int inst_nt_host_start(int start, unsigned long type, unsigned long value,
                       unsigned long prior, int enable)
{
    if (enable) {
        if (start != NTI_PRESENT || type != 4UL || value > 3UL) {
            return NTI_HOST_REFUSE;
        }
        return value >= 2UL ? NTI_HOST_PROMOTE : NTI_HOST_NONE;
    }
    if (prior != 2UL && prior != 3UL) {
        return NTI_HOST_NONE;
    }
    if (start == NTI_UNREAD) {
        return NTI_HOST_REFUSE;
    }
    return start == NTI_PRESENT && type == 4UL && value == 1UL ?
           NTI_HOST_RESTORE : NTI_HOST_NONE;
}

int inst_nt_restart(int hostScm, int start, unsigned long startType,
                    unsigned long startValue)
{
    if (hostScm != NTI_SCM_STOPPED) {
        return 1;
    }
    if (start != NTI_PRESENT || startType != 4UL) {
        return 1;
    }
    return startValue == 3UL ? 0 : 1;
}

/* ======================================================================== */
/* usbd.sys                                                                  */
/* ======================================================================== */

int inst_nt_is_ours(const char *company, const char *internal,
                    const char *original, const char *wantInternal,
                    const char *wantOriginal)
{
    if (company == NULL || internal == NULL || original == NULL) {
        return 0;
    }
    return nti_eq(company, "Retro Driver Consortium") &&
           nti_eq(internal, wantInternal) && nti_eq(original, wantOriginal);
}

int inst_nt_audio_os(int nt, unsigned long major, unsigned long minor)
{
    return nt && ((major == 3 && (minor == 1 || minor == 10 || minor == 50 ||
                              minor == 51))
                  || (major == 4 && minor == 0));
}

int inst_nt_audio_set(const int states[NTI_AUDIO_FILES])
{
    int i;
    for (i = 0; i < NTI_AUDIO_FILES; i++) {
        if (states[i] != states[0] || states[i] == NTI_UNREAD) {
            return NTI_UNREAD;
        }
    }
    return states[0];
}

int inst_nt_audio_choice(int set, int select)
{
    if (set == NTI_UNREAD || (select && set != NTI_PRESENT)) {
        return NTI_UNREAD;
    }
    return select ? NTI_PRESENT : NTI_ABSENT;
}

int inst_nt_audio_owned(int state, int recorded, int matches)
{
    return state == NTI_ABSENT ||
           (state == NTI_PRESENT && recorded && matches);
}

int inst_nt_audio_keys_gone(int audio, int midi)
{
    return audio == NTI_ABSENT && midi == NTI_ABSENT;
}

static int winmm_join(char *out, size_t cap, const char *dir,
                      const char *name)
{
    size_t n = strlen(dir);
    size_t m = strlen(name);
    int slash = n != 0 && dir[n - 1] != '\\';

    if (n + (size_t)slash + m >= cap) {
        return 0;
    }
    memcpy(out, dir, n);
    if (slash) {
        out[n] = '\\';
    }
    memcpy(out + n + slash, name, m + 1);
    return 1;
}

int inst_nt_winmm_place(int i, const char *arp, const char *win, char *out,
                        size_t cap)
{
    char dir[NTI_PATH];

    if (i < 0 || i >= NTI_WINMM_PLACES) {
        return 0;
    }
    if (i < 2) {
        if (arp[0] == '\0' || !winmm_join(dir, sizeof(dir), arp, "")) {
            return 0;
        }
    } else if (!winmm_join(dir, sizeof(dir), win, "WINWDM")) {
        return 0;
    }
    return winmm_join(out, cap, dir,
                      (i & 1) ? "HOSTCTL.EXE" : "HOST\\HOSTCTL.EXE");
}

int inst_nt_winmm_image(const unsigned char *image, size_t len)
{
    static const char want[] = "HOSTCTL winmm auto";
    size_t n = sizeof(want) - 1;
    size_t i;

    for (i = 0; n <= len && i <= len - n; i++) {
        if (memcmp(image + i, want, n) == 0) {
            return 1;
        }
    }
    return 0;
}

int inst_nt_winmm_dll(const char *hostctl, char *out, size_t cap)
{
    const char *slash = strrchr(hostctl, '\\');
    size_t n;

    if (slash == NULL) {
        return 0;
    }
    n = (size_t)(slash - hostctl) + 1;
    if (n + sizeof("WDMWAVE.DLL") > cap) {
        return 0;
    }
    memcpy(out, hostctl, n);
    memcpy(out + n, "WDMWAVE.DLL", sizeof("WDMWAVE.DLL"));
    return 1;
}

int inst_nt_own_name(const char *name)
{
    return nti_eq(name, "rdcuhdu.sys") || nti_eq(name, "hidclass.sys") ||
           nti_eq(name, "rdcumsc.sys") || nti_eq(name, "rdcuser.sys") ||
           nti_eq(name, "rdcuprn.sys");
}

int inst_nt_usbd(int present, int ours, const unsigned long have[4],
                 const unsigned long pkg[4])
{
    int i;

    if (present == NTI_ABSENT) {
        return NTI_USBD_COPY;
    }
    if (present != NTI_PRESENT || !ours) {
        return NTI_USBD_LEAVE;
    }
    for (i = 0; i < 4; i++) {
        if (have[i] < pkg[i]) {
            return NTI_USBD_REPLACE;
        }
        if (have[i] > pkg[i]) {
            return NTI_USBD_KEEP;
        }
    }
    return NTI_USBD_KEEP;
}

/* ======================================================================== */
/* The record                                                                */
/* ======================================================================== */

static const char *nti_kind_word(int kind)
{
    switch (kind) {
    case NTI_REC_KEY:  return "key";
    case NTI_REC_FILE: return "file";
    case NTI_REC_USBD: return "usbd";
    case NTI_REC_INF:  return "inf";
    case NTI_REC_SET:  return "set";
    default:           return NULL;
    }
}

static int nti_path_ok(const char *p)
{
    if (*p == '\0') {
        return 0;
    }
    for (; *p != '\0'; p++) {
        if (*p == '|' || (unsigned char)*p < 0x20 ||
            (unsigned char)*p >= 0x7F) {
            return 0;
        }
    }
    return 1;
}

static int nti_hex64(const char *s)
{
    int i;

    for (i = 0; i < 64; i++) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) {
            return 0;
        }
    }
    return s[64] == '\0';
}

/* A hex digit, and its value. */
static int nti_hex_digit(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

static int nti_hex_val(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    return c - 'a' + 10;
}

int inst_nt_rec_line(char *out, size_t cap, int kind, const char *path,
                     unsigned long size, const char *sha)
{
    const char *w = nti_kind_word(kind);
    char num[16];
    size_t n;
    unsigned long v = size;
    int k = 0;
    char rev[16];

    if (w == NULL || !nti_path_ok(path)) {
        return 0;
    }
    if (kind == NTI_REC_KEY) {
        n = strlen(w) + 1 + strlen(path) + 2;
        if (n >= cap) {
            return 0;
        }
        strcpy(out, w);
        strcat(out, "|");
        strcat(out, path);
        strcat(out, "\r\n");
        return 1;
    }
    if (sha == NULL || !nti_hex64(sha)) {
        return 0;
    }
    do {
        rev[k++] = (char)('0' + (int)(v % 10UL));
        v /= 10UL;
    } while (v != 0 && k < 15);
    for (n = 0; n < (size_t)k; n++) {
        num[n] = rev[k - 1 - (int)n];
    }
    num[k] = '\0';
    n = strlen(w) + 1 + strlen(path) + 1 + strlen(num) + 1 + 64 + 2;
    if (n >= cap) {
        return 0;
    }
    strcpy(out, w);
    strcat(out, "|");
    strcat(out, path);
    strcat(out, "|");
    strcat(out, num);
    strcat(out, "|");
    strcat(out, sha);
    strcat(out, "\r\n");
    return 1;
}

int inst_nt_rec_parse(const char *line, int *kind, char *path, size_t pcap,
                      unsigned long *size, char *sha65)
{
    const char *bar = strchr(line, '|');
    const char *p;
    size_t n;
    char w[8];
    int k;
    unsigned long v = 0;

    if (bar == NULL || (size_t)(bar - line) >= sizeof(w)) {
        return 0;
    }
    memcpy(w, line, (size_t)(bar - line));
    w[bar - line] = '\0';
    for (k = NTI_REC_KEY; k <= NTI_REC_SET; k++) {
        if (strcmp(w, nti_kind_word(k)) == 0) {
            break;
        }
    }
    if (k > NTI_REC_SET) {
        return 0;
    }
    p = bar + 1;
    n = strcspn(p, "|\r\n");
    if (n == 0 || n >= pcap) {
        return 0;
    }
    memcpy(path, p, n);
    path[n] = '\0';
    if (!nti_path_ok(path)) {
        return 0;
    }
    p += n;
    *kind = k;
    *size = 0;
    sha65[0] = '\0';
    if (k == NTI_REC_KEY) {
        return *p == '\0' || *p == '\r' || *p == '\n';
    }
    if (k == NTI_REC_SET) {
        /* |<type>|<size>|<hex>: validated whole, the data left to
         * inst_nt_set_parse. */
        unsigned long t = 0;
        if (*p != '|') {
            return 0;
        }
        p++;
        if (*p < '0' || *p > '9') {
            return 0;
        }
        while (*p >= '0' && *p <= '9') {
            if (t > 400000000UL) {
                return 0;
            }
            t = t * 10UL + (unsigned long)(*p - '0');
            p++;
        }
        if (*p != '|') {
            return 0;
        }
        p++;
        if (*p < '0' || *p > '9') {
            return 0;
        }
        v = 0;
        while (*p >= '0' && *p <= '9') {
            if (v > 400000000UL) {
                return 0;
            }
            v = v * 10UL + (unsigned long)(*p - '0');
            p++;
        }
        if (*p != '|' || v > NTI_DATA) {
            return 0;
        }
        p++;
        {
            size_t i;
            for (i = 0; i < 2UL * v; i++) {
                if (!nti_hex_digit(p[i])) {
                    return 0;
                }
            }
            if (!(p[2UL * v] == '\0' || p[2UL * v] == '\r' ||
                  p[2UL * v] == '\n')) {
                return 0;
            }
        }
        *size = v;
        return 1;
    }
    if (*p != '|') {
        return 0;
    }
    p++;
    if (*p < '0' || *p > '9') {
        return 0;
    }
    while (*p >= '0' && *p <= '9') {
        if (v > 400000000UL) {
            return 0;
        }
        v = v * 10UL + (unsigned long)(*p - '0');
        p++;
    }
    if (*p != '|') {
        return 0;
    }
    p++;
    if (strlen(p) < 64) {
        return 0;
    }
    memcpy(sha65, p, 64);
    sha65[64] = '\0';
    if (!nti_hex64(sha65)) {
        return 0;
    }
    p += 64;
    if (!(*p == '\0' || *p == '\r' || *p == '\n')) {
        return 0;
    }
    *size = v;
    return 1;
}

int inst_nt_rec_footer(char *out, size_t cap, int entries)
{
    char num[16];
    char rev[16];
    int k = 0;
    int i;
    unsigned long v = entries < 0 ? 0UL : (unsigned long)entries;

    do {
        rev[k++] = (char)('0' + (int)(v % 10UL));
        v /= 10UL;
    } while (v != 0 && k < 15);
    for (i = 0; i < k; i++) {
        num[i] = rev[k - 1 - i];
    }
    num[k] = '\0';
    if (strlen("end|") + strlen(num) + 2 >= cap) {
        return 0;
    }
    strcpy(out, "end|");
    strcat(out, num);
    strcat(out, "\r\n");
    return 1;
}

int inst_nt_rec_whole(const char *text, size_t len)
{
    size_t pos = 0;
    int line = 0;
    int entries = 0;
    int footer = 0;
    char buf[NTI_REC_LINE];

    if (len == 0) {
        return -1;
    }
    for (pos = 0; pos < len; pos++) {
        if (text[pos] == '\0') {
            return -1;
        }
    }
    pos = 0;
    while (pos < len) {
        size_t e = pos;
        size_t n;
        while (e < len && text[e] != '\n') {
            e++;
        }
        if (e >= len || e == pos || text[e - 1] != '\r') {
            return -1;      /* no LF, or a line not ending in CR LF */
        }
        n = e - 1 - pos;
        if (n >= sizeof(buf) || footer) {
            return -1;      /* too long, or a line after the footer */
        }
        memcpy(buf, text + pos, n);
        buf[n] = '\0';
        if (line == 0) {
            if (strcmp(buf, NTI_REC_HEAD) != 0) {
                return -1;
            }
        } else if (strncmp(buf, "end|", 4) == 0) {
            char want[32];
            if (!inst_nt_rec_footer(want, sizeof(want), entries)) {
                return -1;
            }
            want[strlen(want) - 2] = '\0';
            if (strcmp(buf, want) != 0) {
                return -1;
            }
            footer = 1;
        } else {
            int kind;
            char path[NTI_PATH];
            unsigned long size;
            char sha[65];
            if (!inst_nt_rec_parse(buf, &kind, path, sizeof(path), &size,
                                   sha)) {
                return -1;
            }
            entries++;
        }
        line++;
        pos = e + 1;
    }
    return footer ? entries : -1;
}

/* The entry of one line of text (its CR LF not included, n bytes). */
static int nti_line_entry(const char *line, size_t n, int *kind, char *path,
                          size_t pcap, unsigned long *size, char *sha65)
{
    char one[NTI_REC_LINE];

    if (n >= sizeof(one)) {
        return 0;
    }
    memcpy(one, line, n);
    one[n] = '\0';
    return inst_nt_rec_parse(one, kind, path, pcap, size, sha65);
}

int inst_nt_rec_text_find(const char *text, const char *path, int *kind,
                          unsigned long *size, char *sha65)
{
    const char *line = text;

    while (*line != '\0') {
        const char *end = strstr(line, "\r\n");
        char p[NTI_PATH];
        if (end == NULL) {
            return 0;
        }
        if (nti_line_entry(line, (size_t)(end - line), kind, p, sizeof(p),
                           size, sha65) && nti_eq(p, path)) {
            return 1;
        }
        line = end + 2;
    }
    return 0;
}

int inst_nt_rec_text_count(const char *text)
{
    const char *line = text;
    int n = 0;

    while (*line != '\0') {
        const char *end = strstr(line, "\r\n");
        int kind;
        char p[NTI_PATH];
        unsigned long size;
        char sha[65];
        if (end == NULL) {
            break;
        }
        if (nti_line_entry(line, (size_t)(end - line), &kind, p, sizeof(p),
                           &size, sha)) {
            n++;
        }
        line = end + 2;
    }
    return n;
}

int inst_nt_rec_text_add(char *text, size_t cap, int kind, const char *path,
                         unsigned long size, const char *sha)
{
    char line[NTI_REC_LINE];
    char *at = text;
    size_t drop = 0;
    char *dropAt = NULL;

    if (!inst_nt_rec_line(line, sizeof(line), kind, path, size, sha)) {
        return 0;
    }
    /* The earlier entry of the path, found before anything changes. */
    while (*at != '\0') {
        char *end = strstr(at, "\r\n");
        int k;
        char p[NTI_PATH];
        unsigned long s;
        char h[65];
        if (end == NULL) {
            break;
        }
        if (nti_line_entry(at, (size_t)(end - at), &k, p, sizeof(p), &s, h) &&
            nti_eq(p, path)) {
            dropAt = at;
            drop = (size_t)(end + 2 - at);
            break;
        }
        at = end + 2;
    }
    if (strlen(text) - drop + strlen(line) >= cap) {
        return 0;
    }
    if (dropAt != NULL) {
        memmove(dropAt, dropAt + drop, strlen(dropAt + drop) + 1);
    }
    strcat(text, line);
    return 1;
}

/* One set| line, with its CR LF, into out (cap bytes): the value's bytes in
 * lower-case hex, two per byte. 1 made, 0 a path the record cannot hold or
 * no room. */
int inst_nt_set_line(char *out, size_t cap, const char *path,
                     unsigned long type, unsigned long size,
                     const unsigned char *data)
{
    char line[NTI_REC_LINE];
    char rev[16];
    unsigned long v;
    int k;
    size_t i;
    char *at = line;

    if (path == NULL || !nti_path_ok(path) ||
        strlen(path) + 2UL * size + 32 >= sizeof(line)) {
        return 0;
    }
    strcpy(at, "set|");
    strcat(at, path);
    strcat(at, "|");
    at += strlen(at);
    v = type;
    k = 0;
    do {
        rev[k++] = (char)('0' + (int)(v % 10UL));
        v /= 10UL;
    } while (v != 0 && k < 15);
    for (i = 0; i < (size_t)k; i++) {
        at[i] = rev[k - 1 - (int)i];
    }
    at += k;
    *at++ = '|';
    v = size;
    k = 0;
    do {
        rev[k++] = (char)('0' + (int)(v % 10UL));
        v /= 10UL;
    } while (v != 0 && k < 15);
    for (i = 0; i < (size_t)k; i++) {
        at[i] = rev[k - 1 - (int)i];
    }
    at += k;
    *at++ = '|';
    for (i = 0; i < size; i++) {
        int hi = data[i] >> 4;
        int lo = data[i] & 0x0F;
        at[2 * i] = (char)(hi < 10 ? '0' + hi : 'a' + hi - 10);
        at[2 * i + 1] = (char)(lo < 10 ? '0' + lo : 'a' + lo - 10);
    }
    at += 2UL * size;
    strcpy(at, "\r\n");
    at += 2;
    if ((size_t)(at - line) >= cap) {
        return 0;
    }
    memcpy(out, line, (size_t)(at - line) + 1);
    return 1;
}

/* One set| line read back whole: 1 with its parts. */
int inst_nt_set_parse(const char *line, char *path, size_t pcap,
                      unsigned long *type, unsigned long *size,
                      unsigned char *data, size_t dcap)
{
    const char *bar = strchr(line, '|');
    const char *p;
    size_t n;
    unsigned long t = 0;
    unsigned long v = 0;
    size_t i;

    if (bar == NULL || (size_t)(bar - line) != 3 ||
        memcmp(line, "set", 3) != 0) {
        return 0;
    }
    p = bar + 1;
    n = strcspn(p, "|\r\n");
    if (n == 0 || n >= pcap) {
        return 0;
    }
    memcpy(path, p, n);
    path[n] = '\0';
    if (!nti_path_ok(path)) {
        return 0;
    }
    p += n;
    if (*p != '|') {
        return 0;
    }
    p++;
    if (*p < '0' || *p > '9') {
        return 0;
    }
    while (*p >= '0' && *p <= '9') {
        if (t > 400000000UL) {
            return 0;
        }
        t = t * 10UL + (unsigned long)(*p - '0');
        p++;
    }
    if (*p != '|') {
        return 0;
    }
    p++;
    if (*p < '0' || *p > '9') {
        return 0;
    }
    while (*p >= '0' && *p <= '9') {
        if (v > 400000000UL) {
            return 0;
        }
        v = v * 10UL + (unsigned long)(*p - '0');
        p++;
    }
    if (*p != '|' || v > dcap) {
        return 0;
    }
    p++;
    for (i = 0; i < 2UL * v; i++) {
        if (!nti_hex_digit(p[i])) {
            return 0;
        }
        if ((i & 1UL) == 0) {
            data[i / 2] = (unsigned char)(nti_hex_val(p[i]) << 4);
        } else {
            data[i / 2] = (unsigned char)(data[i / 2] | nti_hex_val(p[i]));
        }
    }
    if (!(p[2UL * v] == '\0' || p[2UL * v] == '\r' || p[2UL * v] == '\n')) {
        return 0;
    }
    *type = t;
    *size = v;
    return 1;
}

/* How many set| entries text holds (task 19.4). */
unsigned long inst_nt_host_prior(const char *text)
{
    const char *line = text;

    while (line != NULL && *line != '\0') {
        char path[NTI_PATH];
        unsigned long type;
        unsigned long size;
        unsigned char data[4];

        if (inst_nt_set_parse(line, path, sizeof(path), &type, &size,
                              data, sizeof(data)) &&
            nti_eq(path, NTI_HOST_START_PATH) && type == 4UL && size == 4UL &&
            (data[0] == 2 || data[0] == 3) &&
            data[1] == 0 && data[2] == 0 && data[3] == 0) {
            return data[0];
        }
        line = strstr(line, "\r\n");
        if (line != NULL) {
            line += 2;
        }
    }
    return 0;
}

int inst_nt_rec_set_count(const char *text)
{
    const char *at = text;
    int n = 0;

    while (*at != '\0') {
        const char *end = strstr(at, "\r\n");
        char p[NTI_PATH];
        unsigned long type;
        unsigned long size;
        unsigned char data[NTI_DATA];
        if (end == NULL) {
            break;
        }
        if (inst_nt_set_parse(at, p, sizeof(p), &type, &size, data,
                              sizeof(data)) && !nti_eq(p, NTI_HOST_START_PATH)) {
            n++;
        }
        at = end + 2;
    }
    return n;
}

/* A set| entry added to a record being made, an earlier set| entry of the
 * same path taken out first, and a new distinct setting refused once
 * NTI_SET_MAX are recorded (task 19.4: successive runs cannot record more). */
int inst_nt_rec_set_add(char *text, size_t cap, const char *path,
                        unsigned long type, unsigned long size,
                        const unsigned char *data)
{
    char line[NTI_REC_LINE];
    char *at = text;
    size_t drop = 0;
    char *dropAt = NULL;

    if (!inst_nt_set_line(line, sizeof(line), path, type, size, data)) {
        return 0;
    }
    while (*at != '\0') {
        char *end = strstr(at, "\r\n");
        int k;
        char p[NTI_PATH];
        unsigned long s;
        char h[65];
        if (end == NULL) {
            break;
        }
        if (nti_line_entry(at, (size_t)(end - at), &k, p, sizeof(p), &s, h) &&
            k == NTI_REC_SET && nti_eq(p, path)) {
            dropAt = at;
            drop = (size_t)(end + 2 - at);
            break;
        }
        at = end + 2;
    }
    if (dropAt == NULL && !nti_eq(path, NTI_HOST_START_PATH) &&
        inst_nt_rec_set_count(text) >= NTI_SET_MAX) {
        return 0;   /* the 16 distinct settings are already recorded */
    }
    if (strlen(text) - drop + strlen(line) >= cap) {
        return 0;
    }
    if (dropAt != NULL) {
        memmove(dropAt, dropAt + drop, strlen(dropAt + drop) + 1);
    }
    strcat(text, line);
    return 1;
}

/* A set| entry set into text (an earlier one of the same path taken out
 * first), then the record saved through save(ctx). Where the save fails,
 * the earlier entry is restored, so the record keeps what its file still
 * holds. Returns 1 set and saved, 0 not added (text unchanged), -1 not
 * saved (the earlier entry restored, or none where there was none). */
int inst_nt_rec_set_put(char *text, size_t cap, const char *path,
                        unsigned long type, unsigned long size,
                        const unsigned char *data,
                        int (*save)(void *ctx), void *ctx)
{
    char prev[NTI_REC_LINE];
    size_t prevAt = 0;
    size_t prevLen = 0;
    char *at = text;
    int have = 0;

    if (save == NULL) {
        return 0;
    }
    /* The earlier entry of the same path, kept aside before the new one
     * takes its place, so that a failed save can put it back. */
    while (*at != '\0') {
        char *end = strstr(at, "\r\n");
        int k;
        char p[NTI_PATH];
        unsigned long s;
        char h[65];
        if (end == NULL) {
            break;
        }
        if (nti_line_entry(at, (size_t)(end - at), &k, p, sizeof(p), &s, h) &&
            k == NTI_REC_SET && nti_eq(p, path)) {
            size_t len = (size_t)(end + 2 - at);
            if (len >= sizeof(prev)) {
                return 0;
            }
            memcpy(prev, at, len);
            prev[len] = '\0';
            prevAt = (size_t)(at - text);
            prevLen = len;
            have = 1;
            break;
        }
        at = end + 2;
    }
    if (!inst_nt_rec_set_add(text, cap, path, type, size, data)) {
        return 0;
    }
    if (save(ctx)) {
        return 1;
    }
    /* The save failed: the new entry goes, the earlier one returns to its
     * place, so the record still matches what its file holds. */
    inst_nt_rec_text_drop(text, path);
    if (have) {
        size_t now = strlen(text);
        if (prevAt > now || now - prevAt + prevLen + 1 > cap) {
            return -1;
        }
        memmove(text + prevAt + prevLen, text + prevAt, now - prevAt + 1);
        memcpy(text + prevAt, prev, prevLen);
    }
    return -1;
}

/* Every recorded set| entry walked (task 19.4): for each, drop(ctx, name)
 * deletes the value. drop returns 1 deleted (the entry is dropped), 0 the
 * deletion failed (the entry stays for a later run, and this run reports
 * the failure), or -1 not a value /defaults clears (the entry stays, no
 * failure). Returns 1 every one deleted (or none recorded), 0 one or more
 * stayed. */
int inst_nt_rec_set_defaults(char *text,
                             int (*drop)(void *ctx, const char *name),
                             void *ctx)
{
    NTI_VAL *vals;
    int n = inst_nt_rec_set_count(text);
    int i;
    int ok = 1;

    if (drop == NULL) {
        return 0;
    }
    if (n == 0) {
        return 1;
    }
    vals = (NTI_VAL *)calloc((size_t)n, sizeof(NTI_VAL));
    if (vals == NULL) {
        return 0;
    }
    n = inst_nt_rec_set_collect(text, vals, n);
    for (i = 0; i < n; i++) {
        int d = drop(ctx, vals[i].Name);
        char path[NTI_PATH];

        if (d < 0) {
            continue;       /* not /defaults': its entry stays, no failure */
        }
        if (d == 0) {
            ok = 0;         /* its entry stays: a later run takes it up */
        } else if (inst_nt_set_key(vals[i].Name, path, sizeof(path))) {
            inst_nt_rec_text_drop(text, path);
        }
    }
    free(vals);
    return ok;
}

/* Every set| entry of text taken out of text (task 19.4: /defaults clears
 * the recorded /set list). */
void inst_nt_rec_set_drop_all(char *text)
{
    char *at = text;

    while (*at != '\0') {
        char *end = strstr(at, "\r\n");
        int k;
        char p[NTI_PATH];
        unsigned long s;
        char h[65];
        if (end == NULL) {
            break;
        }
        if (nti_line_entry(at, (size_t)(end - at), &k, p, sizeof(p), &s, h) &&
            k == NTI_REC_SET && !nti_eq(p, NTI_HOST_START_PATH)) {
            memmove(at, end + 2, strlen(end + 2) + 1);
            /* at stays: the next line moved into its place */
        } else {
            at = end + 2;
        }
    }
}

/* Each set| entry of text, at most max, into vals: each value's name the
 * path's last part, its Key "RdcUsb". Returns how many taken. */
int inst_nt_rec_set_collect(const char *text, NTI_VAL *vals, int max)
{
    const char *at = text;
    int n = 0;

    while (*at != '\0' && n < max) {
        const char *end = strstr(at, "\r\n");
        char p[NTI_PATH];
        unsigned long type;
        unsigned long size;
        unsigned char data[NTI_DATA];
        const char *name;
        if (end == NULL) {
            break;
        }
        if (inst_nt_set_parse(at, p, sizeof(p), &type, &size, data,
                              sizeof(data)) && !nti_eq(p, NTI_HOST_START_PATH)) {
            name = strrchr(p, '\\');
            name = name != NULL ? name + 1 : p;
            if (strlen(name) < sizeof(vals[n].Name)) {
                vals[n].Key[0] = '\0';
                strcpy(vals[n].Name, name);
                vals[n].Type = type;
                vals[n].Size = size;
                memcpy(vals[n].Data, data, size);
                n++;
            }
        }
        at = end + 2;
    }
    return n;
}

/* Every entry of text whose path equals path (without case), of any kind,
 * taken out of text (task 19.4: a set| entry undone). */
void inst_nt_rec_text_drop(char *text, const char *path)
{
    char *at = text;

    while (*at != '\0') {
        char *end = strstr(at, "\r\n");
        int k;
        char p[NTI_PATH];
        unsigned long s;
        char h[65];
        if (end == NULL) {
            break;
        }
        if (nti_line_entry(at, (size_t)(end - at), &k, p, sizeof(p), &s, h) &&
            nti_eq(p, path)) {
            memmove(at, end + 2, strlen(end + 2) + 1);
            /* at stays: the next line moved into its place */
        } else {
            at = end + 2;
        }
    }
}

/* Every entry of a whole record into text; -1 where it is not whole or
 * text has no room. */
static int nti_carry_one(char *text, size_t cap, const char *rec, size_t len,
                         int carryHost)
{
    size_t pos = 0;
    int n = 0;

    if (len == 0) {
        return 0;
    }
    if (inst_nt_rec_whole(rec, len) < 0) {
        return -1;
    }
    while (pos < len) {
        size_t e = pos;
        int kind;
        char p[NTI_PATH];
        unsigned long size;
        char sha[65];
        while (e < len && rec[e] != '\n') {
            e++;
        }
        if (e > pos && nti_line_entry(rec + pos, e - 1 - pos, &kind, p,
                                      sizeof(p), &size, sha)) {
            if (kind == NTI_REC_SET) {
                unsigned long type;
                unsigned char data[NTI_DATA];

                /* Only the registered install owns the host setting when
                 * moving back into a folder with an older record. */
                if (!carryHost && nti_eq(p, NTI_HOST_START_PATH)) {
                    pos = e + 1;
                    continue;
                }
                if (!inst_nt_set_parse(rec + pos, p, sizeof(p), &type, &size,
                                       data, sizeof(data)) ||
                    !inst_nt_rec_set_add(text, cap, p, type, size, data)) {
                    return -1;
                }
            } else if (!inst_nt_rec_text_add(text, cap, kind, p, size,
                                      kind == NTI_REC_KEY ? NULL : sha)) {
                return -1;
            }
            n++;
        }
        pos = e + 1;
    }
    return n;
}

int inst_nt_rec_carry(char *text, size_t cap, const char *prev,
                      size_t prevLen, const char *cur, size_t curLen)
{
    char *keep;
    int a;
    int b;
    size_t n = strlen(text) + 1;

    keep = (char *)malloc(n);
    if (keep == NULL) {
        return -1;
    }
    memcpy(keep, text, n);
    a = nti_carry_one(text, cap, prev, prevLen, 1);
    b = a < 0 ? -1 : nti_carry_one(text, cap, cur, curLen, prevLen == 0);
    if (a < 0 || b < 0) {
        memcpy(text, keep, n);
        free(keep);
        return -1;
    }
    free(keep);
    return a + b;
}

int inst_nt_folders(const char *to, const char *registered, const char *def,
                    char *dir, size_t dcap, char *prev, size_t pcap,
                    int *carryDir)
{
    const char *d;

    if (registered == NULL) {
        registered = "";
    }
    d = (to != NULL && to[0] != '\0') ? to :
        registered[0] != '\0' ? registered : (def != NULL ? def : "");
    if (!nti_copy(dir, dcap, d) || !nti_copy(prev, pcap, registered)) {
        return 0;
    }
    *carryDir = !(registered[0] != '\0' && nti_eq(registered, dir));
    return 1;
}

int inst_nt_install_steps(int *out, int cap)
{
    static const int steps[] = {
        NTI_ST_FOLDER, NTI_ST_RECORD, NTI_ST_INSTALLDIR, NTI_ST_IMAGES,
        NTI_ST_USBD, NTI_ST_KEYS, NTI_ST_INFS, NTI_ST_RECORD_END
    };
    int n = (int)(sizeof(steps) / sizeof(steps[0]));
    int i;

    if (cap < n) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        out[i] = steps[i];
    }
    return n;
}

int inst_nt_pending(const char *multi, size_t size, const char *path)
{
    size_t p = 0;
    int index = 0;

    while (p < size && multi[p] != '\0') {
        const char *s = multi + p;
        size_t n = 0;
        while (p + n < size && s[n] != '\0') {
            n++;
        }
        if ((index & 1) == 0) {
            const char *q = s;
            if (strncmp(q, "\\??\\", 4) == 0) {
                q += 4;
            }
            if (nti_eq(q, path)) {
                return 1;
            }
        }
        index++;
        p += n + 1;
        /* A delete's target is an empty string: the pair's second entry,
         * an empty line, which the walk must not take for the end. */
        if ((index & 1) == 1 && p < size && multi[p] == '\0' &&
            p + 1 < size && multi[p + 1] != '\0') {
            index++;
            p++;
        }
    }
    return 0;
}

int inst_nt_file_remove(int present, int recorded, unsigned long recSize,
                        const char *recSha, unsigned long size,
                        const char *sha, int ours)
{
    if (present == NTI_ABSENT) {
        return NTI_RM_GONE;
    }
    if (present != NTI_PRESENT) {
        return NTI_RM_LEAVE;
    }
    if (recorded) {
        if (sha == NULL || recSha == NULL || recSize != size) {
            return NTI_RM_LEAVE;
        }
        return nti_eq(sha, recSha) ? NTI_RM_REMOVE : NTI_RM_LEAVE;
    }
    return ours ? NTI_RM_REMOVE : NTI_RM_LEAVE;
}

/* ======================================================================== */
/* The package, the texts                                                    */
/* ======================================================================== */

int inst_nt_pkg_root(const char *self, char *out, size_t cap)
{
    static const char tail[] = "\\tools\\rdcuinst";
    const char *slash = strrchr(self, '\\');
    size_t dir;
    size_t t = strlen(tail);

    if (slash == NULL) {
        return 0;
    }
    dir = (size_t)(slash - self);
    if (dir <= t || !nti_eqn(self + dir - t, tail, t)) {
        return 0;
    }
    if (dir - t >= cap) {
        return 0;
    }
    memcpy(out, self, dir - t);
    out[dir - t] = '\0';
    return 1;
}

/* ======================================================================== */
/* A system installed from the NT driver disk (question 1696)                */
/* ======================================================================== */

int inst_nt_boot_source(const char *root, unsigned long major,
                        unsigned long minor, char *out, size_t cap)
{
    static const char image[] = "BOOT\\CONVERT\\NT\\RDCUBOOT.SYS";
    const char *sep;
    size_t len;

    if (root == NULL || root[0] == '\0') {
        return 0;
    }
    if (!(major == 4 && minor == 0) &&
        !(major == 3 && (minor == 10 || minor == 50 || minor == 51))) {
        return 0;
    }
    len = strlen(root);
    sep = root[len - 1] == '\\' ? "" : "\\";
    if (len + strlen(sep) + sizeof(image) > cap) {
        return 0;
    }
    strcpy(out, root);
    strcat(out, sep);
    strcat(out, image);
    return 1;
}

int inst_nt_boot_path(const char *imagePath, const char *windir, char *out,
                      size_t cap)
{
    static const char def[] = "System32\\drivers\\rdcuboot.sys";
    const char *rest = imagePath;
    const char *base;
    const char *p;

    if (imagePath == NULL || windir == NULL || windir[0] == '\0') {
        return 0;
    }
    if (rest[0] == '\0') {
        rest = def;
    } else if (nti_eqn(rest, "\\SystemRoot\\", 12)) {
        rest += 12;
    } else if (nti_eqn(rest, "%SystemRoot%\\", 13)) {
        rest += 13;
    } else if (rest[0] == '\\' || strchr(rest, ':') != NULL) {
        return 0;
    }
    for (p = rest; *p != '\0'; p++) {
        if (p[0] == '.' && p[1] == '.') {
            return 0;
        }
    }
    base = strrchr(rest, '\\');
    base = base != NULL ? base + 1 : rest;
    if (rest[0] == '\\' || !nti_eq(base, NTI_BOOT_IMAGE)) {
        return 0;
    }
    if (strlen(windir) + 1 + strlen(rest) >= cap) {
        return 0;
    }
    strcpy(out, windir);
    strcat(out, "\\");
    strcat(out, rest);
    return 1;
}

int inst_nt_boot_keeps(int boot, int kind)
{
    /* Task 19.4: the machine-wide setting values stay too, beside the
     * hosted drivers' keys (design record 0057, section 14). */
    return boot && (kind == NTI_REC_KEY || kind == NTI_REC_SET);
}
