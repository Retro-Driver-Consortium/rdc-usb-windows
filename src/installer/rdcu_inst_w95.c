/* rdcu_inst_w95.c - the install on Windows 95, its rules (design record
 * 0057, section 7; rdcu_inst_w95.h says what each rule is). This
 * project's own file, outside the arrival plan. Pure C89, no Windows
 * header. */

#include <stdio.h>
#include <string.h>

#include "rdcu_inst_w95.h"

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int eq_nocase(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (lower((unsigned char)*a) != lower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int inst_w95_prn_cmd(char *out, size_t cap, const char *exe,
                     const char *shortDll)
{
    static const char entry[] = ",InstallMonitor";
    size_t exeLen = strlen(exe);
    size_t dllLen = strlen(shortDll);
    int drive = lower((unsigned char)shortDll[0]);

    /* RTM's RUNDLL32 includes any quotes on the DLL in its LoadLibrary
     * argument. Keep the absolute path as one unquoted token. */
    if (exeLen == 0 || strchr(exe, '"') != NULL ||
        dllLen <= 3 || drive < 'a' || drive > 'z' ||
        shortDll[1] != ':' || shortDll[2] != '\\' ||
        strpbrk(shortDll, "\" ,\t\r\n") != NULL ||
        cap < sizeof(entry) + 3 || exeLen > cap - sizeof(entry) - 3 ||
        dllLen > cap - sizeof(entry) - 3 - exeLen) {
        return 0;
    }
    sprintf(out, "\"%s\" %s%s", exe, shortDll, entry);
    return 1;
}

static void copy(char *out, size_t cap, const char *in)
{
    size_t n;

    if (cap == 0) {
        return;
    }
    n = strlen(in);
    if (n >= cap) {
        n = cap - 1;
    }
    memcpy(out, in, n);
    out[n] = '\0';
}

int inst_w95_root(const char *self, const char *name, char *out, size_t cap)
{
    char tail[64];
    size_t n;
    size_t t;

    if (cap > 0) {
        out[0] = '\0';
    }
    if (strlen(name) + 17 >= sizeof(tail)) {
        return 0;
    }
    strcpy(tail, "\\tools\\rdcuinst\\");
    strcat(tail, name);
    n = strlen(self);
    t = strlen(tail);
    if (n <= t || !eq_nocase(self + n - t, tail) || n - t >= cap) {
        return 0;
    }
    memcpy(out, self, n - t);
    out[n - t] = '\0';
    return 1;
}

const char *inst_w95_inf(int type)
{
    switch (type) {
    case W95_T_CM:
        return W95_INF_CM;
    case STK_T_XHCI:
        return W95_INF_XHCI;
    case STK_T_EHCI:
    case STK_T_UHCI:
    case STK_T_OHCI:
        return W95_INF_EHCI;
    default:
        return NULL;
    }
}

const char *inst_w95_ours(int type)
{
    switch (type) {
    case W95_T_CM:
        return "rdcucm";
    case STK_T_XHCI:
        return "rdcuxhci";
    case STK_T_EHCI:
    case STK_T_UHCI:
    case STK_T_OHCI:
        return "rdcuehci";
    default:
        return NULL;
    }
}

const char *inst_w95_switches(const INST_OPTS *o)
{
    if (o->Restage || o->Leftovers || o->Upgrade ||
        o->CmOnly || o->NoTray || o->NoUas || o->AllClass || o->Takeover ||
        o->Faster || o->NoFaster ||
        o->Devices ||
        o->Eject || o->To[0] != '\0' ||
        o->From[0] != '\0') {
        return "Cannot continue: on Windows 95 Setup takes only /uninstall, "
               "/list, /yes,\n/thunderbolt, /tbnet, /notbnet, /defaults, /force, /nopause, /log, /set, /rdcupfw, /nordcupfw and "
               "the controller switches /uhci,\n/ohci, /ehci and /xhci (and "
               "their /no forms), /audio and /noaudio, /storage and /nostorage, and\n"
               "/drv: and /nodrv: with rdcumsc, rdcuser or rdcuprn.\n";
    }
    return NULL;
}

/* ---- question 1194 ----------------------------------------------------------- */

int inst_w95_supp(int ntkern)
{
    if (ntkern == 0) {
        return W95_SUPP_NONE;
    }
    return ntkern > 0 ? W95_SUPP_FOUND : W95_SUPP_UNREAD;
}

/* a, b and c one after another into out, cut short where they do not fit */
static void cat3(char *out, size_t cap, const char *a, const char *b,
                 const char *c)
{
    const char *part[3];
    size_t at = 0;
    int i;

    if (cap == 0) {
        return;
    }
    part[0] = a;
    part[1] = b;
    part[2] = c;
    for (i = 0; i < 3; i++) {
        const char *s = part[i];
        while (*s != '\0' && at + 1 < cap) {
            out[at++] = *s++;
        }
    }
    out[at] = '\0';
}

void inst_w95_supp_text(int verdict, const char *path, char *out, size_t cap)
{
    switch (verdict) {
    case W95_SUPP_FOUND:
        cat3(out, cap, "Cannot continue: Windows 95's USB supplement is "
             "installed (found: ", path, ").\nThis package's drivers are "
             "not installed beside it yet. Nothing has been\nchanged.\n");
        break;
    case W95_SUPP_UNREAD:
        cat3(out, cap, "Cannot continue: Setup could not check whether "
             "Windows 95's USB supplement\nis installed (", path, " could "
             "not be read). Nothing has been changed.\n");
        break;
    default:
        cat3(out, cap, "", "", "");
        break;
    }
}

/* ---- the controllers --------------------------------------------------------- */

int inst_w95_type(const char *hw, size_t hwBytes, const char *compat,
                  size_t compatBytes)
{
    return inst_stk_type(hw, hwBytes, compat, compatBytes);
}

/* The next item of a multi-string bytes long: its start, or NULL at the
 * end; *at moves past it. */
static const char *msz_next(const char *msz, size_t bytes, size_t *at)
{
    const char *s;

    if (msz == NULL || *at >= bytes || msz[*at] == '\0') {
        return NULL;
    }
    s = msz + *at;
    while (*at < bytes && msz[*at] != '\0') {
        (*at)++;
    }
    if (*at >= bytes) {
        return NULL;    /* no NUL within bytes: not an item */
    }
    (*at)++;
    return s;
}

static int msz_has_exact(const char *msz, size_t bytes, const char *id)
{
    size_t at = 0;
    const char *s;

    while ((s = msz_next(msz, bytes, &at)) != NULL) {
        if (eq_nocase(s, id)) {
            return 1;
        }
    }
    return 0;
}

int inst_w95_class_only(const char *hw, size_t hwBytes, const char *compat,
                        size_t compatBytes)
{
    if (inst_w95_type(hw, hwBytes, compat, compatBytes) != STK_T_NONE) {
        return 0;
    }
    return msz_has_exact(compat, compatBytes, "PCI\\CC_0C03") ||
           msz_has_exact(hw, hwBytes, "PCI\\CC_0C03");
}

int inst_w95_config_type(INST_U32 config)
{
    unsigned pi = (unsigned)((config >> 8) & 0xFFUL);
    unsigned sub = (unsigned)((config >> 16) & 0xFFUL);
    unsigned base = (unsigned)((config >> 24) & 0xFFUL);

    if (base != 0x0CU || sub != 0x03U) {
        return W95_PCI_NOT_USB;
    }
    switch (pi) {
    case 0x00U:
        return STK_T_UHCI;
    case 0x10U:
        return STK_T_OHCI;
    case 0x20U:
        return STK_T_EHCI;
    case 0x30U:
        return STK_T_XHCI;
    default:
        return STK_T_NONE;
    }
}

const char *inst_w95_inf_section(int type)
{
    switch (type) {
    case W95_T_CM:
        return "Cm.Dev";
    case STK_T_XHCI:
        return "Xhci.Dev";
    case STK_T_EHCI:
    case STK_T_UHCI:
    case STK_T_OHCI:
        return "Ehci.Dev";
    default:
        return NULL;
    }
}

const char *inst_w95_class_id(int type)
{
    switch (type) {
    case STK_T_UHCI:
        return "PCI\\CC_0C0300";
    case STK_T_OHCI:
        return "PCI\\CC_0C0310";
    case STK_T_EHCI:
        return "PCI\\CC_0C0320";
    case STK_T_XHCI:
        return "PCI\\CC_0C0330";
    default:
        return NULL;
    }
}

/* ---- the INF's models (question 1333) ------------------------------------------ */

/* One line of the INF text at p into line (at most cap - 1 characters,
 * the rest of a longer line dropped and *cut set), its comment (from a ';'
 * outside quotes) removed and its ends trimmed; NULL at the end. */
static const char *inf_line(const char *p, char *line, size_t cap, int *cut)
{
    size_t n = 0;
    int quoted = 0;
    int comment = 0;

    if (p == NULL || *p == '\0') {
        return NULL;
    }
    while (*p != '\0' && *p != '\n') {
        char ch = *p++;
        if (ch == '\r') {
            continue;
        }
        if (ch == '"') {
            quoted = !quoted;
        } else if (ch == ';' && !quoted) {
            comment = 1;
        }
        if (comment) {
            continue;
        }
        if (n + 1 < cap) {
            line[n++] = ch;
        } else {
            *cut = 1;
        }
    }
    if (*p == '\n') {
        p++;
    }
    while (n > 0 && (line[n - 1] == ' ' || line[n - 1] == '\t')) {
        n--;
    }
    line[n] = '\0';
    return p;
}

/* The field-th comma-separated field of s, trimmed, into out; 0 when s has
 * fewer fields or the field does not fit. */
static int inf_field(const char *s, int field, char *out, size_t cap)
{
    int i = 0;
    size_t n;

    for (;;) {
        const char *end = strchr(s, ',');
        const char *a = s;
        const char *b = end != NULL ? end : s + strlen(s);
        while (a < b && (*a == ' ' || *a == '\t')) {
            a++;
        }
        while (b > a && (b[-1] == ' ' || b[-1] == '\t')) {
            b--;
        }
        if (i == field) {
            n = (size_t)(b - a);
            if (n + 1 > cap) {
                return 0;
            }
            memcpy(out, a, n);
            out[n] = '\0';
            return 1;
        }
        if (end == NULL) {
            return 0;
        }
        s = end + 1;
        i++;
    }
}

/* The line's section name where it is a header "[name]": 1 with it in
 * out. */
static int inf_header(const char *line, char *out, size_t cap)
{
    const char *a = line;
    const char *b;
    size_t n;

    while (*a == ' ' || *a == '\t') {
        a++;
    }
    if (*a != '[') {
        return 0;
    }
    b = strchr(a, ']');
    if (b == NULL) {
        return 0;
    }
    n = (size_t)(b - a - 1);
    if (n + 1 > cap) {
        n = cap - 1;
    }
    memcpy(out, a + 1, n);
    out[n] = '\0';
    return 1;
}

/* Where section name starts its lines (the line after its header), or
 * NULL where the INF has no such section. */
static const char *inf_section(const char *inf, const char *name)
{
    char line[512];
    char head[128];
    const char *p = inf;
    const char *next;
    int cut = 0;

    while ((next = inf_line(p, line, sizeof(line), &cut)) != NULL) {
        if (inf_header(line, head, sizeof(head)) && eq_nocase(head, name)) {
            return next;
        }
        p = next;
    }
    return NULL;
}

/* 1 a line of models section models names one of ids for section; 0 none;
 * -1 the section is not there or a line of it was too long to read. With
 * first, only a line's first id, its hardware id (the node's
 * lpszHardwareID, design record 0257), is compared. */
static int inf_models_name(const char *inf, const char *models,
                           const char *section, const char *ids,
                           size_t idsBytes, int first)
{
    char line[512];
    char head[128];
    char field[256];
    const char *p = inf_section(inf, models);
    const char *eq;
    int cut = 0;
    int i;

    if (p == NULL) {
        return -1;
    }
    while ((p = inf_line(p, line, sizeof(line), &cut)) != NULL) {
        if (inf_header(line, head, sizeof(head))) {
            break;
        }
        eq = strchr(line, '=');
        if (eq == NULL || !inf_field(eq + 1, 0, field, sizeof(field)) ||
            !eq_nocase(field, section)) {
            continue;
        }
        for (i = 1; inf_field(eq + 1, i, field, sizeof(field)); i++) {
            if (field[0] != '\0' && inst_msz_has(ids, idsBytes, field)) {
                return 1;
            }
            if (first) {
                break;
            }
        }
    }
    return cut ? -1 : 0;
}

static int inf_names(const char *inf, const char *section, const char *ids,
                     size_t idsBytes, int first)
{
    char line[512];
    char head[128];
    char models[128];
    const char *p;
    const char *eq;
    int cut = 0;
    int any = 0;
    int r;

    if (inf == NULL || section == NULL) {
        return -1;
    }
    p = inf_section(inf, "Manufacturer");
    if (p == NULL) {
        return -1;
    }
    while ((p = inf_line(p, line, sizeof(line), &cut)) != NULL) {
        if (inf_header(line, head, sizeof(head))) {
            break;
        }
        eq = strchr(line, '=');
        if (eq == NULL) {
            continue;
        }
        /* Windows 95 reads the first field, the models section's name. */
        if (!inf_field(eq + 1, 0, models, sizeof(models)) ||
            models[0] == '\0') {
            return -1;
        }
        any = 1;
        r = inf_models_name(inf, models, section, ids, idsBytes, first);
        if (r != 0) {
            return r;
        }
    }
    return (cut || !any) ? -1 : 0;
}

int inst_w95_inf_names(const char *inf, const char *section,
                       const char *ids, size_t idsBytes)
{
    return inf_names(inf, section, ids, idsBytes, 0);
}

int inst_w95_model(const char *inf, int type, int classOnly,
                   const char *ids, size_t idsBytes)
{
    char one[32];
    const char *section = inst_w95_inf_section(type);
    const char *cls = inst_w95_class_id(type);
    int r;

    r = inst_w95_inf_names(inf, section, ids, idsBytes);
    if (r != 0 || !classOnly || cls == NULL) {
        return r;
    }
    /* Design record 0257: the class-code model, which Windows 95's own
     * matching cannot reach by the ids its PCI enumerator gives. */
    memset(one, 0, sizeof(one));
    strcpy(one, cls);
    /* As the model's hardware id, its line's first id: the helper selects
     * the class list's node by its lpszHardwareID. */
    r = inf_names(inf, section, one, strlen(one) + 2, 1);
    return r == 1 ? 2 : r;
}

void inst_w95_classify(W95_CTL *c)
{
    STK_ENV env;
    const char *mine = inst_w95_ours(c->Facts.Type);

    memset(&env, 0, sizeof(env));
    c->Facts.Service = c->Service;
    /* The common classifier's state rules apply to the NHI as well.
     * Its type and ownership are restored after using the xHCI slot. */
    if (c->Facts.Type == W95_T_CM) {
        STK_FACTS f = c->Facts;
        f.Type = STK_T_XHCI;
        inst_stk_classify(&f, &env, &c->Ctrl);
        c->Ctrl.Type = W95_T_CM;
        if (c->Ctrl.Owner != STK_O_NONE) {
            c->Ctrl.Owner = STK_O_OTHER;
        }
    } else {
        inst_stk_classify(&c->Facts, &env, &c->Ctrl);
    }
    /* The 98 rule names no service of this project's for UHCI and OHCI
     * (rdcuehci.inf serves EHCI alone there); on these systems
     * rdcuehcw.inf serves all three, so its service is ours for each.
     * An unbound controller keeps its state. */
    if (c->Ctrl.State != STK_S_ABSENT && c->Ctrl.State != STK_S_UNSERVED &&
        mine != NULL && eq_nocase(c->Service, mine)) {
        c->Ctrl.Owner = STK_O_OURS;
    }
}

/* Question 69 on these systems: a controller the user disabled is left,
 * this project's own driver on it apart. */
static int disabled_left(const W95_CTL *c)
{
    const char *mine = inst_w95_ours(c->Ctrl.Type);

    if (c->Ctrl.State != STK_S_DISABLED &&
        c->Ctrl.Problem != STK_PROB_DISABLED) {
        return 0;
    }
    return !(mine != NULL && eq_nocase(c->Service, mine));
}

int inst_w95_plan(W95_CTL *c, int n, const int tick[STK_TYPES],
                  const int untick[STK_TYPES], STK_BOX box[STK_TYPES],
                  int first[STK_TYPES], const char **refusal)
{
    static char why[200];
    STK_CTRL ctrl[W95_MAX_CTLS];
    int count = 0;
    int f3[3];
    int asked[STK_TYPES];
    int one = 0;
    int tickAny = 0;
    int untickAny = 0;
    int t;
    int i;

    *refusal = NULL;
    if (n > W95_MAX_CTLS) {
        n = W95_MAX_CTLS;
    }
    for (i = 0; i < n; i++) {
        ctrl[i] = c[i].Ctrl;
    }
    for (t = 0; t < STK_TYPES; t++) {
        inst_stk_box(ctrl, n, t, &box[t]);
    }
    /* Question 1435 (design record 0061, section 4.3): the UHCI, OHCI and
     * EHCI boxes act as one, rdcuehci.sys serving the three with one core
     * instance; a type with no controller present takes no part. */
    for (t = 0; t < 3; t++) {
        f3[t] = box[t].State == STK_B_NONE ? 1 :
                inst_stk_first(&box[t], 0, 0, STK_SW_NONE);
        tickAny |= tick[t] ? 1 : 0;
        untickAny |= untick[t] ? 1 : 0;
    }
    if (!inst_stk_boxes_one(f3, tick, untick, &one, why, sizeof(why))) {
        *refusal = why;
    }
    for (t = 0; t < STK_TYPES; t++) {
        int tk = t < 3 ? tickAny : tick[t];
        int ut = t < 3 ? untickAny : untick[t];
        int sw = tk ? STK_SW_TICK : ut ? STK_SW_UNTICK : STK_SW_NONE;

        asked[t] = ut != 0;
        if (*refusal == NULL) {
            *refusal = inst_stk_switch(t, tk, ut,
                                       inst_w95_inf(t) != NULL ? 1 : 0,
                                       &box[t]);
        }
        first[t] = box[t].State == STK_B_NONE ? 0 :
                   t < 3 ? one : inst_stk_first(&box[t], 0, 0, sw);
    }
    for (i = 0; i < n; i++) {
        c[i].Install = 0;
        t = c[i].Ctrl.Type;
        /* A controller this project's driver runs is updated under a box
         * that another one's driver leaves unticked: the file is one for
         * all of them, and an older one would stay in use. An untick that
         * was asked for gives it back instead (inst_w95_gb). */
        if (t < 0 || t >= STK_TYPES ||
            (!first[t] && (asked[t] || c[i].Ctrl.Owner != STK_O_OURS)) ||
            c[i].Ctrl.State == STK_S_ABSENT ||
            c[i].Ctrl.State == STK_S_UNREAD || disabled_left(&c[i]) ||
            (c[i].Model != 1 && c[i].Model != 2)) {
            continue;
        }
        c[i].Install = 1;
        count++;
    }
    return count;
}

int inst_w95_slot(int type)
{
    return type == W95_T_CM ? 2 : type == STK_T_XHCI ? 0 : 1;
}

int inst_w95_cm_plan(W95_CTL *c, int n, int include, STK_BOX *box)
{
    STK_CTRL ctrl[W95_MAX_CTLS];
    int count = 0;
    int i;

    if (n > W95_MAX_CTLS) {
        n = W95_MAX_CTLS;
    }
    for (i = 0; i < n; i++) {
        ctrl[i] = c[i].Ctrl;
    }
    inst_stk_box(ctrl, n, W95_T_CM, box);
    for (i = 0; i < n; i++) {
        if (c[i].Ctrl.Type != W95_T_CM) {
            continue;
        }
        c[i].Install = include && c[i].Model == 1 &&
            c[i].Ctrl.State != STK_S_ABSENT &&
            c[i].Ctrl.State != STK_S_UNREAD && !disabled_left(&c[i]);
        count += c[i].Install;
    }
    return count;
}

int inst_w95_nocm(const W95_CTL *c)
{
    return (c->DevLoader[0] != '\0' || c->Service[0] != '\0') ?
        INST_DI_NOCM : 0;
}

int inst_w95_nocopy(int type, const int done[W95_INFS])
{
    return inst_di_nocopy(1, done[inst_w95_slot(type)], 0);
}

void inst_w95_done(int type, int installed, int done[W95_INFS])
{
    if (installed) {
        done[inst_w95_slot(type)] = 1;
    }
}

const char *inst_w95_row(const W95_CTL *c, const int first[STK_TYPES])
{
    int t = c->Ctrl.Type;

    if (c->Ctrl.State == STK_S_ABSENT) {
        return "Skip (not present)";
    }
    if (c->Ctrl.State == STK_S_UNREAD) {
        return "Skip (could not be read)";
    }
    if (c->Install) {
        return c->Ctrl.Owner == STK_O_OURS ? "Update" : "Install";
    }
    if (disabled_left(c)) {
        return STK_DISABLED_ROW;
    }
    if (t >= 0 && t < STK_TYPES && !first[t]) {
        /* This project's own driver under an unticked box stays as it is
         * unless the user asks for it back (question 1467). */
        return c->Ctrl.State == STK_S_UNSERVED ? "Skip (box not ticked)" :
               c->Ctrl.Owner == STK_O_OURS ? "Leave (the RDC driver stays)" :
               "Leave (another driver runs it)";
    }
    if (c->Model != 1 && c->Model != 2) {
        /* Question 1333: Windows 95 installs it from its INF only by an
         * id a model names, or, typed by pciread, by its class-code model
         * (design record 0257). */
        return "Skip (its INF names none of its ids)";
    }
    return "Skip";
}

/* ---- the give-back at an update (design record 0061, section 6.1) ----------- */

void inst_w95_gb_asked(const int untick[STK_TYPES], int asked[STK_TYPES])
{
    int one = untick[STK_T_UHCI] || untick[STK_T_OHCI] ||
              untick[STK_T_EHCI];
    int t;

    for (t = 0; t < STK_TYPES; t++) {
        asked[t] = t == STK_T_XHCI ? (untick[t] ? 1 : 0) : one;
    }
}

int inst_w95_gb(const W95_CTL *c, const int asked[STK_TYPES])
{
    int t = c->Ctrl.Type;

    if (t < 0 || t >= STK_TYPES || !asked[t] ||
        c->Ctrl.State == STK_S_ABSENT) {
        return W95_GB_NONE;
    }
    if (c->Ctrl.State == STK_S_UNREAD) {
        return W95_GB_STOP;     /* it may be this project's (question 1469) */
    }
    return c->Ctrl.Owner == STK_O_OURS ? W95_GB_REMOVE : W95_GB_NONE;
}

static int w95_same_inf(int a, int b)
{
    return (a == STK_T_XHCI) == (b == STK_T_XHCI);
}

int inst_w95_gb_inf_resume(const W95_CTL *c, int n, int type)
{
    int i;

    for (i = 0; i < n; i++) {
        int t = c[i].Ctrl.Type;
        if (t < 0 || t >= STK_TYPES || !w95_same_inf(t, type) ||
            c[i].Ctrl.State == STK_S_ABSENT) {
            continue;
        }
        if (c[i].Install || c[i].Ctrl.Owner == STK_O_OURS ||
            c[i].Ctrl.State == STK_S_UNREAD) {
            return 0;
        }
    }
    return 1;
}

int inst_w95_gb_inf_goes(const W95_CTL *c, int n, const int *act, int type)
{
    int given = 0;
    int i;

    for (i = 0; i < n; i++) {
        if (act[i] == W95_GB_STOP) {
            return 0;
        }
    }
    for (i = 0; i < n; i++) {
        int t = c[i].Ctrl.Type;
        if (t < 0 || t >= STK_TYPES || !w95_same_inf(t, type) ||
            c[i].Ctrl.State == STK_S_ABSENT) {
            continue;
        }
        if (act[i] == W95_GB_REMOVE) {
            given = 1;
        } else if (c[i].Ctrl.Owner == STK_O_OURS) {
            return 0;           /* still served by this INF's driver */
        }
    }
    return given;
}

/* ---- usbd.sys ------------------------------------------------------------------ */

static int ver_older(const INST_U32 a[4], const INST_U32 b[4])
{
    int i;

    for (i = 0; i < 4; i++) {
        if (a[i] != b[i]) {
            return a[i] < b[i];
        }
    }
    return 0;
}

int inst_w95_usbd(const W95_USBD_SEEN seen[2], const INST_U32 pkg[4],
                  int *where)
{
    int i;
    int older = -1;
    int any = 0;

    *where = 0;
    /* Any file of that name that is not this project's, or not read, is
     * left and nothing is copied (design record 0024, section 8). */
    for (i = 0; i < 2; i++) {
        if (seen[i].State == 0) {
            continue;
        }
        any = 1;
        if (seen[i].State < 0 || !seen[i].Ours) {
            *where = i;
            return W95_USBD_OTHER;
        }
    }
    if (!any) {
        return W95_USBD_COPY;
    }
    for (i = 0; i < 2; i++) {
        if (seen[i].State > 0 &&
            (!seen[i].VersionRead || ver_older(seen[i].Version, pkg))) {
            /* Ours with no version read cannot be told newer: it is
             * replaced by this build of it. */
            if (older < 0) {
                older = i;
            }
        }
    }
    if (older >= 0) {
        *where = older;
        return W95_USBD_REPLACE;
    }
    for (i = 0; i < 2; i++) {
        if (seen[i].State > 0) {
            *where = i;
            break;
        }
    }
    return W95_USBD_KEEP;
}

static int hex64(const char *h)
{
    int i;

    for (i = 0; i < 64; i++) {
        char ch = h[i];
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
              (ch >= 'A' && ch <= 'F'))) {
            return 0;
        }
    }
    return h[64] == '\0';
}

int inst_w95_usbd_goes(int recorded, const char *recHash,
                       const char *nowHash, int nowOurs)
{
    if (recorded) {
        return recHash != NULL && nowHash != NULL && hex64(recHash) &&
               hex64(nowHash) && eq_nocase(recHash, nowHash);
    }
    return nowOurs ? 1 : 0;
}

int inst_w95_usbd_names(const char *company, const char *internal,
                        const char *original)
{
    return company != NULL && internal != NULL && original != NULL &&
           eq_nocase(company, "Retro Driver Consortium") &&
           eq_nocase(internal, "rdcuusbd") && eq_nocase(original, "usbd.sys");
}

int inst_w95_own_name(const char *name)
{
    return eq_nocase(name, W95_INF_CM) || eq_nocase(name, "rdcucm.sys") ||
           eq_nocase(name, W95_INF_XHCI) || eq_nocase(name, W95_INF_EHCI) ||
           eq_nocase(name, "rdcuxhci.sys") || eq_nocase(name, "rdcuehci.sys") ||
           eq_nocase(name, "rdcuhdu.inf") || eq_nocase(name, "rdcuserw.inf") ||
           eq_nocase(name, "rdcuhdu.sys") ||
           eq_nocase(name, "rdcuser.sys") ||
           eq_nocase(name, "rdcuprnw.inf") ||
           eq_nocase(name, "rdcuprn.sys") || eq_nocase(name, "rdcuprmn.dll") ||
           eq_nocase(name, "rdcunetw.inf") || eq_nocase(name, "rdcunet.sys") ||
           eq_nocase(name, "rdcun95.inf") || eq_nocase(name, "rdcun95.sys") ||
           eq_nocase(name, "rdcumscw.inf") || eq_nocase(name, "rdcumsiw.inf") ||
           eq_nocase(name, "rdcumsio.inf") ||
           eq_nocase(name, "rdcumsc.sys") || eq_nocase(name, "rdcumsio.pdr");
}

/* ---- the class drivers' carry (design record 0071) ----------------------------- */

int inst_w95_class_pair(int inf, int img)
{
    if (inf == 1 && img == 1) {
        return W95_CLS_CARRY;
    }
    if (inf == 0 && img == 0) {
        return W95_CLS_NONE;
    }
    return W95_CLS_PARTIAL;
}

/* Keep the printer and serial sets whole even when a member is unreadable. */
int inst_w95_class_triplet(int inf, int img, int extra)
{
    if (inf == 1 && img == 1 && extra == 1) return W95_CLS_CARRY;
    if (inf == 0 && img == 0 && extra == 0) return W95_CLS_NONE;
    return W95_CLS_PARTIAL;
}

/* A monitor registration may only be touched beside our installed DLL.
 * An absent key can always be left absent during uninstall. */
int inst_w95_refused(int driver, int hasClass, const char *cls)
{
    return driver == 0 &&
           (hasClass == 0 || (hasClass == 1 && eq_nocase(cls, "Unknown")));
}

int inst_w95_prn_owned(int key, int driver, int file, int owned, int intent)
{
    if (key == 0) return file == 0 || (file == 1 && owned);
    return key == 1 && (driver == 1 || (driver == 2 && intent)) &&
           file == 1 && owned;
}

int inst_w95_hid_extra(int pair, int extra)
{
    if (pair != W95_CLS_CARRY) {
        return 1;               /* no minidriver: no stand-in is needed */
    }
    return extra == 1;
}

int inst_w95_msc_set(int wInf, int ioInf, int img, int pdr)
{
    if (wInf == 1 && ioInf == 1 && img == 1 && pdr == 1) {
        return W95_CLS_CARRY;
    }
    if (wInf == 0 && ioInf == 0 && img == 0 && pdr == 0) {
        return W95_CLS_NONE;
    }
    return W95_CLS_PARTIAL;
}

/* ---- the record ------------------------------------------------------------------ */

static int put(char *out, size_t cap, size_t *at, const char *a,
               const char *b, const char *c, const char *d)
{
    const char *part[4];
    int i;

    part[0] = a;
    part[1] = b;
    part[2] = c;
    part[3] = d;
    for (i = 0; i < 4 && part[i] != NULL; i++) {
        size_t n = strlen(part[i]);
        if (i > 0) {
            if (*at + 1 >= cap) {
                return 0;
            }
            out[(*at)++] = ' ';
        }
        if (*at + n >= cap) {
            return 0;
        }
        memcpy(out + *at, part[i], n);
        *at += n;
    }
    if (*at + 2 >= cap) {
        return 0;
    }
    out[(*at)++] = '\r';
    out[(*at)++] = '\n';
    out[*at] = '\0';
    return 1;
}

/* A field the record can hold: printable ASCII, no space (an id or a
 * path of these systems has none the installer writes; a path with one
 * is refused at the install), not empty. */
static int field_ok(const char *s)
{
    if (*s == '\0') {
        return 0;
    }
    for (; *s != '\0'; s++) {
        if (*s <= ' ' || *s > '~') {
            return 0;
        }
    }
    return 1;
}

/* A HID or HIDN row ends with the path, which may contain spaces. */
static int hid_path_ok(const char *path)
{
    const char *base = strrchr(path, '\\');
    const unsigned char *p = (const unsigned char *)path;

    if (!base || base < path + 2 || path[1] != ':' || path[2] != '\\' ||
        !eq_nocase(base + 1, "hidclass.sys")) {
        return 0;
    }
    for (; *p != '\0'; p++) {
        if (*p < ' ' || *p > '~') return 0;
    }
    return 1;
}

int inst_w95_rec_text(const W95_REC *r, char *out, size_t cap)
{
    size_t at = 0;
    char num[16];
    int i;

    if (cap == 0) {
        return 0;
    }
    out[0] = '\0';
    if (!put(out, cap, &at, "RDCUW95 1", NULL, NULL, NULL)) {
        return 0;
    }
    for (i = 0; i < r->CtlCount; i++) {
        if (!field_ok(r->CtlId[i]) ||
            !put(out, cap, &at, "CTL", r->CtlId[i], NULL, NULL)) {
            return 0;
        }
    }
    for (i = 0; i < r->InfCount; i++) {
        if (!field_ok(r->InfPath[i]) ||
            !put(out, cap, &at, "INF", r->InfPath[i], NULL, NULL)) {
            return 0;
        }
    }
    for (i = 0; i < r->SumCount; i++) {
        if (!field_ok(r->SumName[i]) || !hex64(r->SumHash[i]) ||
            !put(out, cap, &at, "SUM", r->SumName[i], r->SumHash[i], NULL)) {
            return 0;
        }
    }
    if (r->Printer && !put(out, cap, &at, "PRN", "1", NULL, NULL)) return 0;
    if (r->NetSet &&
        !put(out, cap, &at, "NET", r->Net ? "1" : "0", NULL, NULL)) {
        return 0;
    }
    if (r->HidPath[0] &&
        (!hid_path_ok(r->HidPath) || !hex64(r->HidHash) ||
         !put(out, cap, &at, "HID", r->HidHash, r->HidPath, NULL))) {
        return 0;
    }
    if (r->HidNextPath[0] &&
        (!hid_path_ok(r->HidNextPath) || !hex64(r->HidNextHash) ||
         !put(out, cap, &at, "HIDN", r->HidNextHash, r->HidNextPath, NULL))) {
        return 0;
    }
    if (r->Usbd) {
        sprintf(num, "%lu", r->UsbdSize);
        if (!field_ok(r->UsbdPath) || !hex64(r->UsbdHash) ||
            !put(out, cap, &at, "USBD", num, r->UsbdHash, r->UsbdPath)) {
            return 0;
        }
    }
    for (i = 0; i < 2; i++) {
        if (r->Pending[i] &&
            !put(out, cap, &at, "PEND", i == 0 ? W95_INF_XHCI : W95_INF_EHCI,
                 NULL, NULL)) {
            return 0;
        }
    }
    for (i = 0; i < r->SetCount; i++) {
        if (!field_ok(r->SetName[i]) ||
            !put(out, cap, &at, "SET", r->SetName[i], NULL, NULL)) {
            return 0;
        }
    }
    return put(out, cap, &at, "END", NULL, NULL, NULL);
}

/* The next word of a line: up to a space or the line's end, at most cap
 * - 1 characters; 0 when longer or empty. */
static int word(const char **p, char *out, size_t cap)
{
    size_t n = 0;

    while (**p == ' ') {
        (*p)++;
    }
    while (**p != '\0' && **p != ' ' && **p != '\r' && **p != '\n') {
        if (n + 1 >= cap) {
            return 0;
        }
        out[n++] = **p;
        (*p)++;
    }
    out[n] = '\0';
    return n > 0;
}

static int line_end(const char **p)
{
    while (**p == ' ') {
        (*p)++;
    }
    if (**p == '\r') {
        (*p)++;
    }
    if (**p != '\n') {
        return 0;
    }
    (*p)++;
    return 1;
}

int inst_w95_rec_parse(const char *text, W95_REC *r)
{
    const char *p = text;
    char kind[16];
    char num[16];
    int first = 1;

    memset(r, 0, sizeof(*r));
    if (text == NULL) {
        return 0;
    }
    while (*p != '\0') {
        if (!word(&p, kind, sizeof(kind))) {
            return 0;
        }
        if (first) {
            if (strcmp(kind, "RDCUW95") != 0 || !word(&p, num, sizeof(num)) ||
                strcmp(num, "1") != 0 || !line_end(&p)) {
                return 0;
            }
            first = 0;
            continue;
        }
        if (strcmp(kind, "END") == 0) {
            if (!line_end(&p)) {
                return 0;
            }
            while (*p == '\r' || *p == '\n') {
                p++;
            }
            if (*p != '\0') {
                return 0;
            }
            r->Whole = 1;
            return 1;
        }
        if (strcmp(kind, "CTL") == 0) {
            if (r->CtlCount >= W95_REC_MAX ||
                !word(&p, r->CtlId[r->CtlCount], INST_ID_CHARS)) {
                return 0;
            }
            r->CtlCount++;
        } else if (strcmp(kind, "INF") == 0) {
            if (r->InfCount >= W95_INF_MAX ||
                !word(&p, r->InfPath[r->InfCount], sizeof(r->InfPath[0]))) {
                return 0;
            }
            r->InfCount++;
        } else if (strcmp(kind, "SUM") == 0) {
            if (r->SumCount >= W95_SUM_MAX ||
                !word(&p, r->SumName[r->SumCount], sizeof(r->SumName[0])) ||
                !word(&p, r->SumHash[r->SumCount], sizeof(r->SumHash[0])) ||
                !hex64(r->SumHash[r->SumCount])) {
                return 0;
            }
            r->SumCount++;
        } else if (strcmp(kind, "PRN") == 0) {
            if (r->Printer || !word(&p, num, sizeof(num)) ||
                strcmp(num, "1") != 0) return 0;
            r->Printer = 1;
        } else if (strcmp(kind, "NET") == 0) {
            if (r->NetSet || !word(&p, num, sizeof(num)) ||
                (strcmp(num, "0") != 0 && strcmp(num, "1") != 0)) {
                return 0;
            }
            r->NetSet = 1;
            r->Net = num[0] == '1';
        } else if (strcmp(kind, "HID") == 0 || strcmp(kind, "HIDN") == 0) {
            char *path = kind[3] ? r->HidNextPath : r->HidPath;
            char *hash = kind[3] ? r->HidNextHash : r->HidHash;
            size_t n;

            if (path[0] || !word(&p, hash, sizeof(r->HidHash)) ||
                !hex64(hash) || *p != ' ') {
                return 0;
            }
            p++;
            n = strcspn(p, "\r\n");
            if (n >= sizeof(r->HidPath)) return 0;
            memcpy(path, p, n);
            path[n] = '\0';
            if (!hid_path_ok(path)) return 0;
            p += n;
        } else if (strcmp(kind, "USBD") == 0) {
            unsigned long v = 0;
            const char *q;
            if (r->Usbd || !word(&p, num, sizeof(num))) {
                return 0;
            }
            for (q = num; *q != '\0'; q++) {
                if (*q < '0' || *q > '9' || v > 400000000UL) {
                    return 0;
                }
                v = v * 10UL + (unsigned long)(*q - '0');
            }
            if (!word(&p, r->UsbdHash, sizeof(r->UsbdHash)) ||
                !hex64(r->UsbdHash) ||
                !word(&p, r->UsbdPath, sizeof(r->UsbdPath))) {
                return 0;
            }
            r->UsbdSize = v;
            r->Usbd = 1;
        } else if (strcmp(kind, "PEND") == 0) {
            if (!word(&p, num, sizeof(num))) {
                return 0;
            }
            if (eq_nocase(num, W95_INF_XHCI)) {
                r->Pending[0] = 1;
            } else if (eq_nocase(num, W95_INF_EHCI)) {
                r->Pending[1] = 1;
            } else {
                return 0;
            }
        } else if (strcmp(kind, "SET") == 0) {
            char sname[INST_NAME_CHARS];
            if (!word(&p, sname, sizeof(sname)) ||
                !inst_w95_rec_set(r, sname)) {
                return 0;
            }
        } else {
            return 0;
        }
        if (!line_end(&p)) {
            return 0;
        }
    }
    return 0;
}

int inst_w95_rec_ours(const W95_REC *r, const char *hash)
{
    int i;

    if (hash == NULL || !hex64(hash)) {
        return 0;
    }
    for (i = 0; i < r->SumCount; i++) {
        if (eq_nocase(r->SumHash[i], hash)) {
            return 1;
        }
    }
    return 0;
}

int inst_w95_rec_ours_as(const W95_REC *r, const char *name,
                         const char *hash)
{
    int i;

    if (name == NULL || hash == NULL || !hex64(hash)) {
        return 0;
    }
    for (i = 0; i < r->SumCount; i++) {
        if (eq_nocase(r->SumName[i], name) && eq_nocase(r->SumHash[i], hash)) {
            return 1;
        }
    }
    return 0;
}

int inst_w95_rec_unctl(W95_REC *r, const char *id)
{
    int i;

    for (i = 0; i < r->CtlCount; i++) {
        if (eq_nocase(r->CtlId[i], id)) {
            for (; i + 1 < r->CtlCount; i++) {
                copy(r->CtlId[i], INST_ID_CHARS, r->CtlId[i + 1]);
            }
            r->CtlCount--;
            return 1;
        }
    }
    return 0;
}

int inst_w95_rec_ctl(W95_REC *r, const char *id)
{
    int i;

    for (i = 0; i < r->CtlCount; i++) {
        if (eq_nocase(r->CtlId[i], id)) {
            return 1;
        }
    }
    if (r->CtlCount >= W95_REC_MAX || strlen(id) >= INST_ID_CHARS ||
        !field_ok(id)) {
        return 0;
    }
    copy(r->CtlId[r->CtlCount++], INST_ID_CHARS, id);
    return 1;
}

int inst_w95_rec_sum(W95_REC *r, const char *name, const char *hash)
{
    int i;

    if (!field_ok(name) || strlen(name) >= sizeof(r->SumName[0]) ||
        !hex64(hash)) {
        return 0;
    }
    /* Several SUM lines per file name: an older generation's hash is kept
     * until its file is replaced or removed, so the uninstall and the
     * give-back still find the older copies; inst_w95_rec_sum_prune drops
     * them once no installed file holds their bytes (design record 0071,
     * section 8). A name and hash already recorded add nothing, so an update
     * retried with the same package does not grow the record toward its
     * capacity. */
    for (i = 0; i < r->SumCount; i++) {
        if (eq_nocase(r->SumName[i], name) &&
            eq_nocase(r->SumHash[i], hash)) {
            return 1;
        }
    }
    if (r->SumCount >= W95_SUM_MAX) {
        return 0;
    }
    copy(r->SumName[r->SumCount], sizeof(r->SumName[0]), name);
    copy(r->SumHash[r->SumCount++], sizeof(r->SumHash[0]), hash);
    return 1;
}

int inst_w95_rec_sum_prune(W95_REC *r, const char *name,
                           const char *const keep[], int keepCount)
{
    int changed = 0;
    int i;
    int j;
    int k;

    if (name == NULL || (keepCount > 0 && keep == NULL)) {
        return 0;
    }
    for (k = 0; k < keepCount; k++) {
        if (keep[k] == NULL || !hex64(keep[k])) {
            return 0;
        }
    }
    for (i = 0; i < r->SumCount; ) {
        int drop = 1;

        if (!eq_nocase(r->SumName[i], name)) {
            i++;
            continue;
        }
        for (k = 0; k < keepCount; k++) {
            if (eq_nocase(r->SumHash[i], keep[k])) {
                drop = 0;
                break;
            }
        }
        if (!drop) {
            i++;
            continue;
        }
        /* Drop entry i, the rest moved down; i stays to read what moved
         * into its place. */
        for (j = i + 1; j < r->SumCount; j++) {
            copy(r->SumName[j - 1], sizeof(r->SumName[0]), r->SumName[j]);
            copy(r->SumHash[j - 1], sizeof(r->SumHash[0]), r->SumHash[j]);
        }
        r->SumCount--;
        changed = 1;
    }
    return changed;
}

int inst_w95_rec_sum_remove(const W95_REC *r, const char *name,
                            const char *cur, int ok, const char *hash)
{
    if (r == NULL || name == NULL || cur == NULL || hash == NULL ||
        !hex64(cur) || !hex64(hash)) {
        return 0;
    }
    if (!ok) {
        return 0;               /* the replacement failed: every older copy
                                   and its hash stay */
    }
    if (eq_nocase(cur, hash)) {
        return 0;               /* the current package's own copy */
    }
    return inst_w95_rec_ours_as(r, name, hash);
}

int inst_w95_rec_sum_keep(W95_REC *r, const char *name, int read,
                          const char *atPlace, int listed,
                          const char *const copy[], int copyCount,
                          const char *staged)
{
    const char *keep[W95_SUM_MAX];
    int keepCount = 0;
    int i;
    int j;

    if (r == NULL || name == NULL || (copyCount > 0 && copy == NULL)) {
        return 0;
    }
    for (i = 0; i < copyCount; i++) {
        if (copy[i] == NULL || !hex64(copy[i])) {
            return 0;
        }
    }
    /* A read or a listing that did not finish is not evidence of absence:
     * every hash of the name stays, so a sharing violation or a directory
     * read error never retires the hash of a copy still installed. */
    if (read < 0 || !listed) {
        return 0;
    }
    if (read == 1 && atPlace != NULL && hex64(atPlace) &&
        inst_w95_rec_ours_as(r, name, atPlace)) {
        keep[keepCount++] = atPlace;
    }
    /* SETUPX's temporary name alone is no evidence of ownership. */
    if (staged != NULL && hex64(staged) &&
        (keepCount == 0 || !eq_nocase(atPlace, staged)) &&
        inst_w95_rec_ours_as(r, name, staged)) {
        keep[keepCount++] = staged;
    }
    for (i = 0; i < copyCount && keepCount < W95_SUM_MAX; i++) {
        if (!inst_w95_rec_ours_as(r, name, copy[i])) {
            continue;
        }
        for (j = 0; j < keepCount; j++) {
            if (eq_nocase(keep[j], copy[i])) {
                break;
            }
        }
        if (j == keepCount) {
            keep[keepCount++] = copy[i];
        }
    }
    return inst_w95_rec_sum_prune(r, name, keep, keepCount);
}

int inst_w95_rec_set(W95_REC *r, const char *name)
{
    int i;

    if (r == NULL || name == NULL || !field_ok(name) ||
        strlen(name) >= sizeof(r->SetName[0])) {
        return 0;
    }
    for (i = 0; i < r->SetCount; i++) {
        if (strcmp(r->SetName[i], name) == 0) {
            return 1;       /* already recorded */
        }
    }
    if (r->SetCount >= W95_SET_MAX) {
        return 0;
    }
    strcpy(r->SetName[r->SetCount++], name);
    return 1;
}

int inst_w95_rec_has_set(const W95_REC *r, const char *name)
{
    int i;

    if (r == NULL || name == NULL) {
        return 0;
    }
    for (i = 0; i < r->SetCount; i++) {
        if (strcmp(r->SetName[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}

int inst_w95_rec_unset(W95_REC *r, const char *name)
{
    int i;
    int j;

    if (r == NULL || name == NULL) {
        return 0;
    }
    for (i = 0; i < r->SetCount; i++) {
        if (strcmp(r->SetName[i], name) == 0) {
            for (j = i + 1; j < r->SetCount; j++) {
                strcpy(r->SetName[j - 1], r->SetName[j]);
            }
            r->SetCount--;
            return 1;
        }
    }
    return 0;
}

int inst_w95_rec_defaults(W95_REC *r,
                          int (*del)(void *ctx, const char *name), void *ctx)
{
    int i = 0;
    int ok = 1;

    if (r == NULL || del == NULL) {
        return 0;
    }
    while (i < r->SetCount) {
        if (del(ctx, r->SetName[i])) {
            inst_w95_rec_unset(r, r->SetName[i]);
            /* i stays: the next name moved into its place */
        } else {
            ok = 0;
            i++;
        }
    }
    return ok;
}

int inst_w95_un_takes(int state, const char *service)
{
    if (state < 0) {
        return W95_UN_UNREAD;
    }
    if (state == 0) {
        return W95_UN_GONE;
    }
    if (service != NULL && (eq_nocase(service, "rdcuxhci") ||
                            eq_nocase(service, "rdcuehci") ||
                            eq_nocase(service, "rdcucm"))) {
        return W95_UN_REMOVE;
    }
    return W95_UN_OTHER;
}

int inst_w95_un_files_go(int failed, int steps)
{
    return failed <= 0 && steps <= 0;
}

/* ---- question 1333: the helper's pciread job ------------------------------------- */

int inst_w95_pci_jobfile(char *out, size_t cap, const char *result,
                         unsigned long hwnd, const char *devId)
{
    char t[INST_DI_JOB_BYTES + 64];
    const char *p;

    if (cap > 0) {
        out[0] = '\0';
    }
    if (result == NULL || strlen(result) > 255 || !inst_di_path(result) ||
        hwnd > 65535UL || devId == NULL || devId[0] == '\0' ||
        strlen(devId) > 200) {
        return 0;
    }
    for (p = devId; *p != '\0'; p++) {
        if ((unsigned char)*p <= ' ' || (unsigned char)*p >= 0x7F) {
            return 0;
        }
    }
    sprintf(t, "RDCUDI-JOB 1\r\nJOB pciread\r\nRESULT %s\r\nHWND %lu\r\n"
            "DEVICE %s\r\nEND\r\n", result, hwnd, devId);
    if (strlen(t) > INST_DI_JOB_BYTES || strlen(t) + 1 > cap) {
        return 0;
    }
    memcpy(out, t, strlen(t) + 1);
    return 1;
}

int inst_w95_class_jobfile(char *out, size_t cap, const char *result,
                           unsigned long hwnd, const char *devId,
                           const char *inf, const char *classId, int force,
                           int quiet, int nocopy)
{
    char t[INST_DI_JOB_BYTES + 128];
    char line[96];
    const char *at;
    const char *p;
    size_t head;

    if (cap > 0) {
        out[0] = '\0';
    }
    if (classId == NULL || classId[0] == '\0' || strlen(classId) > 63) {
        return 0;
    }
    for (p = classId; *p != '\0'; p++) {
        if ((unsigned char)*p <= ' ' || (unsigned char)*p >= 0x7F) {
            return 0;
        }
    }
    if (!inst_di_jobfile_section(t, sizeof(t), INST_DI_INSTALL, result, hwnd,
                                 devId, inf, NULL, force, quiet, nocopy)) {
        return 0;
    }
    /* After the INF line: the engine's install job has DEVICE, then INF,
     * each a line of its own, and SECTION is not written here. */
    at = strstr(t, "\r\nINF ");
    if (at == NULL) {
        return 0;
    }
    at = strstr(at + 2, "\r\n");
    if (at == NULL) {
        return 0;
    }
    head = (size_t)(at + 2 - t);
    sprintf(line, "CLASSID %s\r\n", classId);
    if (strlen(t) + strlen(line) > INST_DI_JOB_BYTES ||
        strlen(t) + strlen(line) + 1 > cap) {
        return 0;
    }
    memcpy(out, t, head);
    memcpy(out + head, line, strlen(line));
    strcpy(out + head + strlen(line), t + head);
    return 1;
}

/* The next line of text into line (CR and LF left out, at most cap - 1
 * characters kept, *cut set where more were there); NULL at the end. */
static const char *pci_line(const char *p, char *line, size_t cap, int *cut)
{
    size_t n = 0;

    if (p == NULL || *p == '\0') {
        return NULL;
    }
    while (*p != '\0' && *p != '\n') {
        if (*p != '\r') {
            if (n + 1 < cap) {
                line[n++] = *p;
            } else {
                *cut = 1;
            }
        }
        p++;
    }
    line[n] = '\0';
    return *p == '\n' ? p + 1 : p;
}

/* The index-th space-separated word of a line into out (cut at cap - 1);
 * 0 where the line has fewer. */
static int pci_word(const char *line, int index, char *out, size_t cap)
{
    const char *p = line;
    size_t n;
    int i;

    for (i = 0;; i++) {
        while (*p == ' ') {
            p++;
        }
        if (*p == '\0') {
            if (cap > 0) {
                out[0] = '\0';
            }
            return 0;
        }
        n = strcspn(p, " ");
        if (i == index) {
            if (n + 1 > cap) {
                n = cap - 1;
            }
            memcpy(out, p, n);
            out[n] = '\0';
            return 1;
        }
        p += n;
    }
}

/* What follows the index-th word, its spaces skipped. */
static const char *pci_rest(const char *line, int index)
{
    const char *p = line;
    int i;

    for (i = 0; i <= index; i++) {
        while (*p == ' ') {
            p++;
        }
        p += strcspn(p, " ");
    }
    while (*p == ' ') {
        p++;
    }
    return p;
}

/* 1 when w is eight hex digits, with its value in *v. */
static int pci_hex8(const char *w, INST_U32 *v)
{
    int i;

    *v = 0;
    for (i = 0; i < 8; i++) {
        int c = w[i];
        INST_U32 d;
        if (c >= '0' && c <= '9') {
            d = (INST_U32)(c - '0');
        } else if (c >= 'A' && c <= 'F') {
            d = (INST_U32)(c - 'A' + 10);
        } else if (c >= 'a' && c <= 'f') {
            d = (INST_U32)(c - 'a' + 10);
        } else {
            return 0;
        }
        *v = (*v << 4) | d;
    }
    return w[8] == '\0';
}

/* A decimal number of at most nine digits. */
static int pci_dec(const char *w, INST_U32 *v)
{
    int n = 0;

    *v = 0;
    if (*w == '\0') {
        return 0;
    }
    for (; *w != '\0'; w++) {
        if (*w < '0' || *w > '9' || ++n > 9) {
            return 0;
        }
        *v = *v * 10UL + (INST_U32)(*w - '0');
    }
    return 1;
}

int inst_w95_pci_parse(const char *text, const char *version,
                       const char *devId, INST_DI_RESULT *r,
                       INST_U32 *config)
{
    char line[512];
    char w[256];
    char word[64];
    const char *p = text;
    int lines = 0;
    int versionOk = 0;
    int jobOk = 0;
    int results = 0;
    int configs = 0;
    int configOk = 0;
    int ended = 0;
    int after = 0;
    int cut = 0;
    INST_U32 count = 0xFFFFFFFFUL;
    INST_U32 value = 0;
    int verdict = INST_DI_V_NONE;

    memset(r, 0, sizeof(*r));
    *config = 0;
    word[0] = '\0';
    if (text == NULL || version == NULL || devId == NULL) {
        return INST_DI_V_NONE;
    }
    while ((p = pci_line(p, line, sizeof(line), &cut)) != NULL) {
        if (ended) {
            if (line[0] != '\0') {
                after = 1;
            }
            continue;
        }
        if (!pci_word(line, 0, w, sizeof(w))) {
            lines++;
            continue;
        }
        if (strcmp(w, "END") == 0) {
            ended = 1;
            if (!pci_word(line, 1, w, sizeof(w)) || !pci_dec(w, &count) ||
                pci_word(line, 2, w, sizeof(w))) {
                count = 0xFFFFFFFFUL;
            }
            continue;
        }
        lines++;
        if (lines == 1 && strcmp(w, "RDCUDI") == 0) {
            versionOk = pci_word(line, 1, w, sizeof(w)) &&
                        strcmp(w, version) == 0;
        } else if (strcmp(w, "JOB") == 0) {
            jobOk = pci_word(line, 1, w, sizeof(w)) &&
                    eq_nocase(w, "pciread") &&
                    pci_word(line, 2, w, sizeof(w)) && eq_nocase(w, devId);
        } else if (strcmp(w, "RESULT") == 0) {
            results++;
            pci_word(line, 1, word, sizeof(word));
            if (eq_nocase(word, "failed")) {
                pci_word(line, 2, r->Error, sizeof(r->Error));
                if (pci_word(line, 3, w, sizeof(w))) {
                    pci_dec(w, &r->Number);
                }
                copy(r->Detail, sizeof(r->Detail), pci_rest(line, 1));
            } else if (eq_nocase(word, "refused")) {
                copy(r->Detail, sizeof(r->Detail), pci_rest(line, 1));
            }
        } else if (strcmp(w, "CONFIG") == 0) {
            /* "CONFIG 00000008 <value>", once; any other form is none. */
            configs++;
            configOk = pci_word(line, 1, w, sizeof(w)) &&
                       strcmp(w, "00000008") == 0 &&
                       pci_word(line, 2, w, sizeof(w)) && pci_hex8(w, &value) &&
                       !pci_word(line, 3, w, sizeof(w));
        }
    }
    r->Ended = ended;
    r->Lines = lines;
    /* A line longer than the buffer is not read in part (a word past its
     * end would go unseen): no verdict, a refusal's included. */
    if (cut) {
        return INST_DI_V_NONE;
    }
    if (results == 1 && eq_nocase(word, "refused")) {
        /* The helper refused before any call, whatever its version line. */
        r->Verdict = INST_DI_V_REFUSED;
        return r->Verdict;
    }
    if (!ended || after || count != (INST_U32)lines || !versionOk ||
        !jobOk || results != 1) {
        return INST_DI_V_NONE;
    }
    if (eq_nocase(word, "read")) {
        verdict = configs == 1 && configOk ? W95_DI_V_READ : INST_DI_V_NONE;
    } else if (configs == 0 && eq_nocase(word, "not-present")) {
        verdict = INST_DI_V_NOT_PRESENT;
    } else if (configs == 0 && eq_nocase(word, "failed")) {
        verdict = INST_DI_V_FAILED;
    }
    if (verdict == W95_DI_V_READ) {
        *config = value;
    }
    r->Verdict = verdict;
    return verdict;
}

/* ---- the helper's verdicts ------------------------------------------------------- */

void inst_w95_count(int outcome, int *failed, int *restart, int *steps)
{
    switch (outcome) {
    case INST_DI_OUT_OK:
        break;
    case INST_DI_OUT_RESTART:
        (*restart)++;
        break;
    case INST_DI_OUT_STEPS:
        (*steps)++;
        break;
    default:
        (*failed)++;
        break;
    }
}
