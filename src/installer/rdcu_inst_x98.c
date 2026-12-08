/* rdcu_inst_x98.c - the guard on an installed xHCI98 (design record 0002,
 * section 6): its table of xHCI98 3.6.0.0's footprint and the one
 * predicate. rdcu_inst_x98.h says what it is for.
 *
 * The table is read from xHCI98's own install code in the 3.6.0.0 snapshot (xhciinst/inst_eng.c:
 * instServices, cddbOwn, instFiles, instFiles2, instInfFile, the mark
 * service's INST_MK_SERVICE and mk_exe; xhciinst/inst_core.h: INST_DIR_KEY,
 * INST_DIR_VALUE, INST_ARP_KEY, INST_TRAY_RUN_KEY and _VALUE, the PCI-port
 * filter's INST_PFW* names) and from the old side of the arrival maps'
 * rows (scripts/arrival-installer/check-guard.py checks the expected
 * guard-name inventory).
 *
 * The predicate (section 6.2). Installed: a service of the table whose key
 * is present, not marked for deletion, and whose image (either of its
 * names) exists; a device node whose service, filter or (98 SE and ME)
 * NTMPDriver names one of the table's, its service live or its image
 * present; XHCIPFW.VXD's static-VxD key with the file present; the
 * uninstall entry with its program present; xHCI98's Tree at login with
 * its file present (this project's Tree under that value's name is
 * neither evidence nor a leftover). A recorded folder with one of
 * xHCI98's tools adds the tools part if other installed evidence exists.
 * The folder alone, and everything else found, is a leftover: logged,
 * not changed, and not a stop; a staged INF among them (maintainers: "Log
 * it and continue"). A read that is neither present nor absent stops the run,
 * saying what it was, unless what it could find can only be a leftover
 * (a staged INF, a folder): that is logged.
 *
 * Not evidence, never read: Windows' own files xHCI98 also copies
 * (usbd.sys, usbui.dll), NUSB's, Services\USB\SilentClasses, Stor98's
 * service, files and INF, and this project's own rdcu* names. */

#include <stddef.h>
#include <string.h>

#include "rdcu_inst_x98.h"
#include "rdcu_inst_core.h"

#define X98_PATH    600
#define X98_TEXT    2048
#define X98_INF_MAX 262144UL

typedef struct X98_SVC {
    const char *Name;       /* the service                              */
    const char *ImageA;     /* its image                                */
    const char *ImageB;     /* the image an update alternates with      */
    const char *Part;
    unsigned long Bit;      /* X98_P_*                                  */
} X98_SVC;

/* instServices and cddbOwn (xHCI98's Stor98 left out: a project of its
 * own), with instFiles and instFiles2; the PCI-port filter's two services
 * and their alternating images; the mark service and its two images. */
static const X98_SVC x98Svc[] = {
    { "xhci98",   "xhci98.sys",   NULL,           "USB driver", X98_P_USB },
    { "xhciuas",  "xhciuas.sys",  NULL,           "UAS driver", X98_P_UAS },
    { "xhcihlpr", "xhcihlpr.sys", NULL,           "USB helper", X98_P_HLPR },
    { "xhcimsi",  "xhcimsi.sys",  NULL,           "USB helper of 2.3.x",
      X98_P_MSI },
    { "xhcicm",   "xhcicm.sys",   NULL,           "connection manager",
      X98_P_CM },
    { "xhcinet",  "xhcinet.sys",  "xhcinet6.sys", "USB4 networking",
      X98_P_NET },
    { "xhcipfw",  "xhcipfw.sys",  "xhcipf2.sys",  "PCI-port filter",
      X98_P_PFW },
    { "xhcipff",  "xhcipff.sys",  "xhcipff2.sys", "PCI-port filter",
      X98_P_PFW },
    { "xhcimark", "XHCIMARK.EXE", "XHCIMK64.EXE", "mark service", X98_P_MARK }
};
#define X98_SVC_COUNT (sizeof(x98Svc) / sizeof(x98Svc[0]))

/* The device ids xHCI98's bus driver and connection manager give: the
 * bus's children from 2.4.0.0 (USB\XHCI98_ROOT_HUB, _HUB, _HUB30,
 * _COMPOSITE, _NOXPORT), the tunnel bridge from 3.4.0.0 (PCI\XHCI98_TUNNEL),
 * the children's enumerator of 2.0.0.0 to 2.3.1.0 (XHCI98\ROOT_HUB, \HUB,
 * \HUB30, \COMPOSITE: the RootHub, Hub and Comp models of those releases'
 * xhci98.inf under releases/ in the snapshot, which 3.6.0.0's uninstall
 * still names, xHCI98's record 23 section 9.2), and the network adapter the
 * connection manager gives from 3.4.0.0 (XHCICM\TBNET: src/net/xhcinet.inf's
 * and xhcinet-amd64.inf's NetModels, src/cm/cm_net.c cmNetId). The
 * footprint notes (docs/design/notes-xhci98-footprint.md), sections 3
 * and 9. */
static const char *const x98Ids[] = {
    "USB\\XHCI98_", "PCI\\XHCI98_", "XHCI98\\", "XHCICM\\TBNET"
};
static const unsigned long x98IdBits[] = {
    X98_P_USB, X98_P_CM, X98_P_USB, X98_P_NET
};
#define X98_ID_COUNT (sizeof(x98Ids) / sizeof(x98Ids[0]))

/* What a folder of xHCI98's holds: its tools and its list. */
static const char *const x98Tools[] = {
    "XHCITR.EXE", "XHCITR64.EXE", "XHCIINST.EXE", "XHCIIN64.EXE",
    "XHCIWIZ.EXE", "XHCIWZ64.EXE", "XHCIDI.EXE", "XHCIPF64.EXE",
    "XHCIMARK.EXE", "XHCIMK64.EXE", "XHCIINST.LST"
};
#define X98_TOOL_COUNT (sizeof(x98Tools) / sizeof(x98Tools[0]))

/* The INFs as xHCI98 names them (instInfFile, and the amd64 ones); read by
 * their contents wherever they are, these names only where Windows keeps
 * a copy under its own name. */
static const char *const x98Infs[] = {
    "xhci98.inf", "xhci98-amd64.inf", "xhciuas.inf", "xhciuas-amd64.inf",
    "xhcicm.inf", "xhcicm-amd64.inf", "xhcicmf.inf", "xhcicmf-amd64.inf",
    "xhcinet.inf", "xhcinet-amd64.inf"
};
#define X98_INF_COUNT (sizeof(x98Infs) / sizeof(x98Infs[0]))

#define X98_SVC_ROOT    "SYSTEM\\CurrentControlSet\\Services\\"
#define X98_ENUM_NT     "SYSTEM\\CurrentControlSet\\Enum"
#define X98_ENUM_9X     "Enum"
#define X98_CLASS_NT    "SYSTEM\\CurrentControlSet\\Control\\Class"
#define X98_CLASS_9X    "System\\CurrentControlSet\\Services\\Class\\"
#define X98_VXD_KEY     "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW"
#define X98_VXD_FILE    "XHCIPFW.VXD"
#define X98_DIR_KEY     "Software\\xhci98"
#define X98_ARP_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\xhci98"
#define X98_RUN_KEY     "Software\\Microsoft\\Windows\\CurrentVersion\\Run"
/* rdcu_inst_upg.h's UPG_TREE_OFF_NT, UPG_TREE_APPROVED, UPG_TREE_OFF_9X. */
#define X98_TREE_OFF_NT \
    "SOFTWARE\\Microsoft\\Shared Tools\\MSConfig\\startupreg\\xHCI98 USB Tree"
#define X98_TREE_APPROVED \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved" \
    "\\Run"
#define X98_TREE_OFF_9X "Software\\Microsoft\\Windows\\CurrentVersion\\Run-"
#define X98_FOLDER      "XHCI98"

/* Enough for any system's device tree; a tree larger stops as unread. */
#define X98_KEYS_MAX    200000UL

typedef struct X98_RUN {
    const X98_IO *Io;
    X98_RESULT *R;
    int Live[X98_SVC_COUNT];    /* 1 key present, not marked for deletion */
    int Installed;
    int Unread;
    unsigned long Keys;
    char Text[X98_TEXT];
} X98_RUN;

/* ---- small text helpers ------------------------------------------------ */

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int eq_i(const char *a, const char *b)
{
    while (*a != '\0' && lower((unsigned char)*a) == lower((unsigned char)*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int starts_i(const char *s, const char *prefix)
{
    while (*prefix != '\0') {
        if (lower((unsigned char)*s) != lower((unsigned char)*prefix)) {
            return 0;
        }
        s++;
        prefix++;
    }
    return 1;
}

/* 1 when the parts fit, with a '\0'. */
static int cat(char *buf, size_t cap, const char *a, const char *b,
               const char *c)
{
    size_t na = strlen(a);
    size_t nb = b != NULL ? strlen(b) : 0;
    size_t nc = c != NULL ? strlen(c) : 0;

    if (na + nb + nc + 1 > cap) {
        if (cap > 0) {
            buf[0] = '\0';
        }
        return 0;
    }
    memmove(buf, a, na);
    if (nb != 0) {
        memcpy(buf + na, b, nb);
    }
    if (nc != 0) {
        memcpy(buf + na + nb, c, nc);
    }
    buf[na + nb + nc] = '\0';
    return 1;
}

/* Appends what to a ", " list, once; a list that is full ends with "...". */
static void list_add(char *list, size_t cap, const char *what)
{
    size_t n = strlen(list);
    size_t w = strlen(what);
    const char *p = list;

    while ((p = strstr(p, what)) != NULL) {
        if ((p == list || p[-1] == ' ') &&
            (p[w] == '\0' || p[w] == ',')) {
            return;
        }
        p++;
    }
    if (n >= 3 && strcmp(list + n - 3, "...") == 0) {
        return;
    }
    if (n + (n != 0 ? 2 : 0) + w + 1 > cap) {
        if (n + 4 <= cap) {
            strcpy(list + n, "...");
        }
        return;
    }
    if (n != 0) {
        strcpy(list + n, ", ");
        n += 2;
    }
    strcpy(list + n, what);
}

static void log_line(X98_RUN *x, const char *a, const char *b, const char *c)
{
    char line[X98_TEXT];

    if (x->Io->Log == NULL) {
        return;
    }
    if (!cat(line, sizeof(line), a, b, c)) {
        cat(line, sizeof(line), a, "(a name too long for the log)", NULL);
    }
    x->Io->Log(x->Io->Ctx, line);
}

static void found(X98_RUN *x, unsigned long part, const char *what,
                  const char *detail)
{
    x->Installed = 1;
    x->R->Parts |= part;
    list_add(x->R->Found, sizeof(x->R->Found), what);
    log_line(x, "xhci98: installed: ", what, detail);
}

static void unread(X98_RUN *x, const char *what)
{
    x->Unread = 1;
    list_add(x->R->Unread, sizeof(x->R->Unread), what);
    log_line(x, "xhci98: could not be read: ", what, NULL);
}

/* The wording from section 11: "Left by an earlier xHCI98 (not
 * changed): %s". */
static void leftover(X98_RUN *x, const char *what, const char *detail)
{
    x->R->Leftovers++;
    log_line(x, "Left by an earlier xHCI98 (not changed): ", what, detail);
}

static int svc_index(const char *name)
{
    size_t i;

    for (i = 0; i < X98_SVC_COUNT; i++) {
        if (eq_i(name, x98Svc[i].Name)) {
            return (int)i;
        }
    }
    return -1;
}

/* The service an image name belongs to, or -1. */
static int image_index(const char *name)
{
    size_t i;

    for (i = 0; i < X98_SVC_COUNT; i++) {
        if (eq_i(name, x98Svc[i].ImageA) ||
            (x98Svc[i].ImageB != NULL && eq_i(name, x98Svc[i].ImageB))) {
            return (int)i;
        }
    }
    return -1;
}

int inst_x98_is_service(const char *name)
{
    return name != NULL && svc_index(name) >= 0;
}

const char *inst_x98_service_at(unsigned index)
{
    return index < X98_SVC_COUNT ? x98Svc[index].Name : NULL;
}

static const char *base_name(const char *path);

/* 1 when name is image's name before its extension (any case) with the
 * extension ".tmp": an image's temporary name, as xHCI98's INFs copy it
 * (xhci98.sys,,xhci98.tmp). */
static int tmp_of(const char *image, const char *name)
{
    size_t n = 0;
    size_t i;

    while (image[n] != '\0' && image[n] != '.') {
        n++;
    }
    if (strlen(name) != n + 4 || !eq_i(name + n, ".tmp")) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (lower((unsigned char)name[i]) != lower((unsigned char)image[i])) {
            return 0;
        }
    }
    return 1;
}

int inst_x98_is_file(const char *path)
{
    const char *name;
    unsigned i;

    if (path == NULL) {
        return 0;
    }
    name = base_name(path);
    for (i = 0; i < X98_SVC_COUNT; i++) {
        if (eq_i(name, x98Svc[i].ImageA) || tmp_of(x98Svc[i].ImageA, name) ||
            (x98Svc[i].ImageB != NULL &&
             (eq_i(name, x98Svc[i].ImageB) ||
              tmp_of(x98Svc[i].ImageB, name)))) {
            return 1;
        }
    }
    for (i = 0; i < X98_TOOL_COUNT; i++) {
        if (eq_i(name, x98Tools[i])) {
            return 1;
        }
    }
    for (i = 0; i < X98_INF_COUNT; i++) {
        if (eq_i(name, x98Infs[i])) {
            return 1;
        }
    }
    return eq_i(name, X98_VXD_FILE);
}

/* The last component of a path. */
static const char *base_name(const char *path)
{
    const char *b = path;
    const char *p;

    for (p = path; *p != '\0'; p++) {
        if (*p == '\\' || *p == '/' || *p == ':') {
            b = p + 1;
        }
    }
    return b;
}

/* A path as Windows stores it in ImagePath, UninstallString, a Run value
 * or StaticVxD, made a full path: a quoted path is taken up to its closing
 * quote; an unquoted one ends at the first space after a component ending
 * ".exe", ".sys" or ".vxd" (a folder named X.EXE, or a name going on past
 * the extension, does not end it), else at the end of the line; the
 * arguments after it dropped; "\??\" dropped, "\SystemRoot\",
 * "%SystemRoot%" and "%windir%" made the Windows folder, and a relative
 * path (system32\drivers\x.sys) put under it. 0 when it is empty or too
 * long. */
static int full_path(const X98_IO *io, const char *in, char *out, size_t cap)
{
    char t[X98_PATH];
    const char *s = in;
    size_t n = 0;
    size_t i;

    while (*s == ' ') {
        s++;
    }
    if (*s == '"') {
        s++;
        while (s[n] != '\0' && s[n] != '"' && s[n] != '\n') {
            n++;
        }
    } else {
        while (s[n] != '\0' && s[n] != '\n') {
            n++;
        }
        for (i = 0; i + 4 <= n; i++) {
            if ((starts_i(s + i, ".exe") || starts_i(s + i, ".sys") ||
                 starts_i(s + i, ".vxd")) &&
                (i + 4 == n || s[i + 4] == ' ')) {
                n = i + 4;
                break;
            }
        }
    }
    while (n > 0 && s[n - 1] == ' ') {
        n--;
    }
    if (n == 0 || n >= sizeof(t)) {
        return 0;
    }
    memcpy(t, s, n);
    t[n] = '\0';
    s = t;
    if (starts_i(s, "\\??\\")) {
        s += 4;
    }
    if (starts_i(s, "\\SystemRoot\\")) {
        return cat(out, cap, io->Windir, s + 11, NULL);
    }
    if (starts_i(s, "%SystemRoot%")) {
        return cat(out, cap, io->Windir, s + 12, NULL);
    }
    if (starts_i(s, "%windir%")) {
        return cat(out, cap, io->Windir, s + 8, NULL);
    }
    if ((s[0] != '\0' && s[1] == ':') || (s[0] == '\\' && s[1] == '\\')) {
        return cat(out, cap, s, NULL, NULL);
    }
    if (s[0] == '\\') {
        return cat(out, cap, io->SysDrive, s, NULL);
    }
    return cat(out, cap, io->Windir, "\\", s);
}

/* The folder of a full path (without its last backslash). */
static void dir_of(const char *path, char *out, size_t cap)
{
    const char *b = base_name(path);
    size_t n = (size_t)(b - path);

    if (n > 0 && path[n - 1] == '\\') {
        n--;
    }
    if (n >= cap) {
        n = cap - 1;
    }
    memcpy(out, path, n);
    out[n] = '\0';
}

/* Each entry of a value's text: '\n', ',' and ' ' separate (98 SE's
 * NTMPDriver lists files with spaces). fn returns nonzero to stop. */
static int each_entry(const char *text, int (*fn)(X98_RUN *x, const char *e,
                                                   void *arg),
                      X98_RUN *x, void *arg)
{
    char e[X98_PATH];
    const char *p = text;

    while (*p != '\0') {
        size_t n = 0;

        while (*p == '\n' || *p == ',' || *p == ' ' || *p == '\t') {
            p++;
        }
        while (p[n] != '\0' && p[n] != '\n' && p[n] != ',' && p[n] != ' ' &&
               p[n] != '\t') {
            n++;
        }
        if (n == 0) {
            break;
        }
        if (n < sizeof(e)) {
            memcpy(e, p, n);
            e[n] = '\0';
            if (fn(x, e, arg)) {
                return 1;
            }
        }
        p += n;
    }
    return 0;
}

/* ---- the services -------------------------------------------------------- */

/* 1 when one of the service's images is in dir. */
static int image_in(X98_RUN *x, const char *dir, const X98_SVC *s,
                    const char *what)
{
    char p[X98_PATH];
    int r;
    int k;

    for (k = 0; k < 2; k++) {
        const char *img = k == 0 ? s->ImageA : s->ImageB;

        if (img == NULL) {
            continue;
        }
        if (!cat(p, sizeof(p), dir, "\\", img)) {
            unread(x, what);
            return 0;
        }
        r = x->Io->File(x->Io->Ctx, p);
        if (r == X98_PRESENT) {
            return 1;
        }
        if (r != X98_ABSENT) {
            unread(x, p);
        }
    }
    return 0;
}

static void check_service(X98_RUN *x, size_t i)
{
    const X98_SVC *s = &x98Svc[i];
    const X98_IO *io = x->Io;
    char key[X98_PATH];
    char what[X98_PATH];
    char path[X98_PATH];
    char dir[X98_PATH];
    int r;

    cat(key, sizeof(key), X98_SVC_ROOT, s->Name, NULL);
    cat(what, sizeof(what), "service ", s->Name, NULL);
    r = io->Key(io->Ctx, key);
    if (r == X98_ABSENT) {
        return;
    }
    if (r != X98_PRESENT) {
        unread(x, key);
        return;
    }
    r = io->Value(io->Ctx, key, X98_V_DELETEFLAG, x->Text, sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        unread(x, key);
        return;
    }
    if (r == X98_PRESENT && strcmp(x->Text, "0") != 0) {
        leftover(x, what, ", marked for deletion");
        return;
    }
    x->Live[i] = 1;
    r = io->Value(io->Ctx, key, X98_V_IMAGEPATH, x->Text, sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        unread(x, key);
        return;
    }
    if (r == X98_PRESENT) {
        if (!full_path(io, x->Text, path, sizeof(path))) {
            unread(x, key);
            return;
        }
        r = io->File(io->Ctx, path);
        if (r == X98_PRESENT) {
            found(x, s->Bit, what, NULL);
            return;
        }
        if (r != X98_ABSENT) {
            unread(x, path);
            return;
        }
        dir_of(path, dir, sizeof(dir));
    } else {
        cat(dir, sizeof(dir), io->Windir, "\\System32\\drivers", NULL);
    }
    if (image_in(x, dir, s, key)) {
        found(x, s->Bit, what, NULL);
        return;
    }
    leftover(x, what, ", its image gone");
}

/* ---- device nodes and filters --------------------------------------------- */

/* An entry of a Service, filter or NTMPDriver value: a service of the
 * table, or (98 SE and ME) one of its image names. */
typedef struct X98_NAMED {
    const char *Where;      /* the key, for the log                      */
    const char *How;        /* "device", "filter"                        */
} X98_NAMED;

static int named_one(X98_RUN *x, const char *e, void *arg)
{
    const X98_NAMED *n = (const X98_NAMED *)arg;
    char what[X98_PATH];
    char dir[X98_PATH];
    int i = svc_index(e);
    int byImage = 0;

    if (i < 0) {
        i = image_index(base_name(e));
        byImage = 1;
    }
    if (i < 0) {
        return 0;
    }
    cat(what, sizeof(what), n->How, " on ", x98Svc[i].Name);
    if (x->Live[i]) {
        found(x, x98Svc[i].Bit, what, NULL);
        return 1;
    }
    if (byImage && !x->Io->Nt) {
        /* 98 SE and ME bind by file: the image in SYSTEM32\DRIVERS. */
        cat(dir, sizeof(dir), x->Io->Windir, "\\SYSTEM32\\DRIVERS", NULL);
        if (image_in(x, dir, &x98Svc[i], n->Where)) {
            found(x, x98Svc[i].Bit, what, NULL);
            return 1;
        }
    }
    leftover(x, what, ", the service or its file gone");
    return 0;
}

/* A value of key naming the table's, read and matched; unreadable stops. */
static void named_value(X98_RUN *x, const char *key, int value,
                        const char *how)
{
    X98_NAMED n;
    int r;

    r = x->Io->Value(x->Io->Ctx, key, value, x->Text, sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        unread(x, key);
        return;
    }
    if (r != X98_PRESENT) {
        return;
    }
    n.Where = key;
    n.How = how;
    each_entry(x->Text, named_one, x, &n);
}

/* One device instance's key (path) under bus\device. */
static void check_instance(X98_RUN *x, const char *bus, const char *dev,
                           const char *path)
{
    char drv[X98_PATH];
    char id[X98_PATH];
    char what[X98_PATH];
    size_t k;
    int idMatch = 0;
    unsigned long idBit = 0;
    int r;

    if (cat(id, sizeof(id), bus, "\\", dev)) {
        for (k = 0; k < X98_ID_COUNT; k++) {
            if (starts_i(id, x98Ids[k])) {
                idMatch = 1;
                idBit = x98IdBits[k];
            }
        }
    }
    named_value(x, path, X98_V_UPPERFILTERS, "filter");
    named_value(x, path, X98_V_LOWERFILTERS, "filter");
    if (x->Io->Nt) {
        named_value(x, path, X98_V_SERVICE, "device");
        if (idMatch) {
            leftover(x, "device entry ", id);
        }
        return;
    }
    /* 98 SE and ME: the device's driver key, its NTMPDriver and filters. */
    r = x->Io->Value(x->Io->Ctx, path, X98_V_DRIVER, x->Text, sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        unread(x, path);
        return;
    }
    if (r != X98_PRESENT || x->Text[0] == '\0') {
        if (idMatch) {
            leftover(x, "device entry ", id);
        }
        return;
    }
    if (!cat(drv, sizeof(drv), X98_CLASS_9X, x->Text, NULL)) {
        unread(x, path);
        return;
    }
    r = x->Io->Key(x->Io->Ctx, drv);
    if (r == X98_UNREADABLE) {
        unread(x, drv);
        return;
    }
    if (r != X98_PRESENT) {
        if (idMatch) {
            leftover(x, "device entry ", id);
        }
        return;
    }
    if (idMatch) {
        /* Enum\USB\XHCI98_* (2.x's Enum\XHCI98\*, Enum\XHCICM\TBNET) with
         * a live driver key. */
        cat(what, sizeof(what), "device ", id, NULL);
        found(x, idBit, what, NULL);
    }
    named_value(x, drv, X98_V_NTMPDRIVER, "device");
    named_value(x, drv, X98_V_UPPERFILTERS, "filter");
    named_value(x, drv, X98_V_LOWERFILTERS, "filter");
}

/* The device tree: bus, device, instance. */
static void check_devices(X98_RUN *x)
{
    const X98_IO *io = x->Io;
    const char *root = io->Nt ? X98_ENUM_NT : X98_ENUM_9X;
    char bus[256];
    char dev[256];
    char inst[256];
    char p1[X98_PATH];
    char p2[X98_PATH];
    char p3[X98_PATH];
    unsigned long i;
    unsigned long j;
    unsigned long k;
    int r;

    for (i = 0;; i++) {
        r = io->Subkey(io->Ctx, root, i, bus, sizeof(bus));
        if (r == X98_ABSENT) {
            break;
        }
        if (r != X98_PRESENT || !cat(p1, sizeof(p1), root, "\\", bus)) {
            unread(x, root);
            return;
        }
        for (j = 0;; j++) {
            r = io->Subkey(io->Ctx, p1, j, dev, sizeof(dev));
            if (r == X98_ABSENT) {
                break;
            }
            if (r != X98_PRESENT || !cat(p2, sizeof(p2), p1, "\\", dev)) {
                unread(x, p1);
                break;
            }
            for (k = 0;; k++) {
                r = io->Subkey(io->Ctx, p2, k, inst, sizeof(inst));
                if (r == X98_ABSENT) {
                    break;
                }
                if (r != X98_PRESENT ||
                    !cat(p3, sizeof(p3), p2, "\\", inst)) {
                    unread(x, p2);
                    break;
                }
                if (++x->Keys > X98_KEYS_MAX) {
                    unread(x, root);
                    return;
                }
                check_instance(x, bus, dev, p3);
            }
        }
    }
}

/* The class filters (NT): Control\Class\{guid}'s UpperFilters and
 * LowerFilters. */
static void check_class_filters(X98_RUN *x)
{
    const X98_IO *io = x->Io;
    char guid[256];
    char p[X98_PATH];
    unsigned long i;
    int r;

    for (i = 0;; i++) {
        r = io->Subkey(io->Ctx, X98_CLASS_NT, i, guid, sizeof(guid));
        if (r == X98_ABSENT) {
            return;
        }
        if (r != X98_PRESENT || !cat(p, sizeof(p), X98_CLASS_NT, "\\", guid)) {
            unread(x, X98_CLASS_NT);
            return;
        }
        named_value(x, p, X98_V_UPPERFILTERS, "class filter");
        named_value(x, p, X98_V_LOWERFILTERS, "class filter");
    }
}

/* XHCIPFW.VXD (98 SE and ME): its static-VxD key and its file. */
static void check_vxd(X98_RUN *x)
{
    const X98_IO *io = x->Io;
    char path[X98_PATH];
    int r;

    r = io->Key(io->Ctx, X98_VXD_KEY);
    if (r == X98_ABSENT) {
        return;
    }
    if (r != X98_PRESENT) {
        unread(x, X98_VXD_KEY);
        return;
    }
    r = io->Value(io->Ctx, X98_VXD_KEY, X98_V_STATICVXD, x->Text,
                  sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        unread(x, X98_VXD_KEY);
        return;
    }
    if (r == X98_ABSENT) {
        leftover(x, "static-VxD key XHCIPFW", ", naming no file");
        return;
    }
    if (strchr(x->Text, '\\') == NULL) {
        if (!cat(path, sizeof(path), io->Windir, "\\SYSTEM\\", x->Text)) {
            unread(x, X98_VXD_KEY);
            return;
        }
    } else if (!full_path(io, x->Text, path, sizeof(path))) {
        unread(x, X98_VXD_KEY);
        return;
    }
    if (!eq_i(base_name(path), X98_VXD_FILE)) {
        return;     /* another file under the key's name: not xHCI98's */
    }
    r = io->File(io->Ctx, path);
    if (r == X98_PRESENT) {
        found(x, X98_P_PFW, X98_VXD_FILE, NULL);
    } else if (r == X98_ABSENT) {
        leftover(x, "static-VxD key XHCIPFW", ", its file gone");
    } else {
        unread(x, path);
    }
}

/* ---- the package's records ---------------------------------------------- */

/* A program a record names: 1 present (found), 0 not. */
static int record_program(X98_RUN *x, const char *key, int value,
                          const char *what)
{
    const X98_IO *io = x->Io;
    char path[X98_PATH];
    int r;

    r = io->Value(io->Ctx, key, value, x->Text, sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        unread(x, key);
        return 0;
    }
    if (r == X98_ABSENT) {
        return -1;
    }
    if (!full_path(io, x->Text, path, sizeof(path))) {
        leftover(x, what, ", naming no program");
        return 0;
    }
    r = io->File(io->Ctx, path);
    if (r == X98_PRESENT) {
        found(x, X98_P_TOOLS, what, NULL);
        return 1;
    }
    if (r != X98_ABSENT) {
        unread(x, path);
        return 0;
    }
    leftover(x, what, ", its program gone");
    return 0;
}

/* The turned-off copies of the Tree's start at login (design record 0002,
 * section 6.2): msconfig's copy of the Run value (2000 to 7: a key of its
 * store named after the value, the program in its command; 98 SE and ME:
 * the value moved to Run-), and on 8 and 10 the start-up approval Task
 * Manager keeps beside a Run value. None starts anything, so none is
 * evidence that xHCI98 is installed, whatever its program: each is a
 * leftover, logged, when it is xHCI98's (its program XHCITR.EXE or
 * XHCITR64.EXE; the approval when no Run value of that name is left), and
 * one that cannot be read is said and decides nothing. runThere: the Run
 * value is there, or was not read. */
static void check_tree_off(X98_RUN *x, int runThere)
{
    const X98_IO *io = x->Io;
    char path[X98_PATH];
    const char *key = io->Nt ? X98_TREE_OFF_NT : X98_TREE_OFF_9X;
    const char *b;
    int r;

    r = io->Value(io->Ctx, key, io->Nt ? X98_V_TRAYCMD : X98_V_TRAYRUN,
                  x->Text, sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        log_line(x, "xhci98: not read (a leftover at most): ", key, NULL);
    } else if (r == X98_PRESENT) {
        b = full_path(io, x->Text, path, sizeof(path)) ? base_name(path)
                                                       : "";
        if (eq_i(b, "XHCITR.EXE") || eq_i(b, "XHCITR64.EXE")) {
            leftover(x, "USB Tree at login, turned off", NULL);
        } else {
            log_line(x, "xhci98: not xHCI98's Tree, left: ", key, NULL);
        }
    }
    if (!io->Nt) {
        return;
    }
    r = io->Value(io->Ctx, X98_TREE_APPROVED, X98_V_TRAYAPPROVED, x->Text,
                  sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        log_line(x, "xhci98: not read (a leftover at most): ",
                 X98_TREE_APPROVED, NULL);
    } else if (r == X98_PRESENT && !runThere) {
        leftover(x, "USB Tree at login, its start-up approval", NULL);
    }
}

static void check_records(X98_RUN *x)
{
    const X98_IO *io = x->Io;
    char p[X98_PATH];
    char dir[X98_PATH];
    size_t i;
    int r;

    /* The uninstall entry (INST_ARP_KEY). */
    r = io->Key(io->Ctx, X98_ARP_KEY);
    if (r == X98_UNREADABLE) {
        unread(x, X98_ARP_KEY);
    } else if (r == X98_PRESENT &&
               record_program(x, X98_ARP_KEY, X98_V_UNINSTALLSTRING,
                              "uninstall entry") < 0) {
        leftover(x, "uninstall entry", ", naming no program");
    }

    /* Its Tree at login (INST_TRAY_RUN_KEY, INST_TRAY_RUN_VALUE). An
     * earlier build of this project wrote its own Tree's value under this
     * name: that one is neither evidence nor a leftover (section 6.2), and
     * the install removes it (inst_x98_old_run). */
    r = io->Key(io->Ctx, X98_RUN_KEY);
    if (r == X98_UNREADABLE) {
        unread(x, X98_RUN_KEY);
    } else if (r == X98_PRESENT) {
        r = io->Value(io->Ctx, X98_RUN_KEY, X98_V_TRAYRUN, x->Text,
                      sizeof(x->Text));
        if (r == X98_PRESENT && inst_x98_run_is_ours(x->Text)) {
            log_line(x, "xhci98: not evidence: USB Tree at login, ",
                     "this project's Tree under xHCI98's name", NULL);
        } else {
            record_program(x, X98_RUN_KEY, X98_V_TRAYRUN,
                           "USB Tree at login");
        }
    }
    /* r: the Run value's read, or its key's when that is not there. */
    check_tree_off(x, r != X98_ABSENT);

    /* The record of its folder (INST_DIR_KEY, INST_DIR_VALUE). */
    r = io->Key(io->Ctx, X98_DIR_KEY);
    if (r == X98_UNREADABLE) {
        unread(x, X98_DIR_KEY);
        return;
    }
    if (r != X98_PRESENT) {
        return;
    }
    r = io->Value(io->Ctx, X98_DIR_KEY, X98_V_INSTALLDIR, x->Text,
                  sizeof(x->Text));
    if (r == X98_UNREADABLE) {
        unread(x, X98_DIR_KEY);
        return;
    }
    if (r == X98_ABSENT || x->Text[0] == '\0' ||
        !cat(dir, sizeof(dir), x->Text, NULL, NULL)) {
        leftover(x, "record Software\\xhci98", ", naming no folder");
        return;
    }
    while (dir[0] != '\0' && dir[strlen(dir) - 1] == '\\') {
        dir[strlen(dir) - 1] = '\0';
    }
    for (i = 0; i < X98_TOOL_COUNT; i++) {
        if (!cat(p, sizeof(p), dir, "\\", x98Tools[i])) {
            unread(x, X98_DIR_KEY);
            return;
        }
        r = io->File(io->Ctx, p);
        if (r == X98_PRESENT) {
            if (x->Installed) {
                found(x, X98_P_TOOLS, "install folder", NULL);
            } else {
                leftover(x, "install folder ", dir);
            }
            return;
        }
        if (r != X98_ABSENT) {
            unread(x, p);
            return;
        }
    }
    leftover(x, "record Software\\xhci98", ", its folder empty or gone");
}

/* ---- leftovers alone: folders and staged INFs ------------------------------ */

static void check_folders(X98_RUN *x)
{
    const X98_IO *io = x->Io;
    char dir[X98_PATH];
    int k;
    int r;

    for (k = 0; k < 2; k++) {
        if (!cat(dir, sizeof(dir), k == 0 ? io->SysDrive : io->Windir, "\\",
                 X98_FOLDER)) {
            continue;
        }
        r = io->File(io->Ctx, dir);
        if (r == X98_PRESENT) {
            leftover(x, "folder ", dir);
        } else if (r != X98_ABSENT) {
            log_line(x, "xhci98: not read (a folder; a leftover at most): ",
                     dir, NULL);
        }
    }
}

static char x98Inf[X98_INF_MAX];

/* The text with blanks dropped and in lower case matched for
 * "addservice=<service>" ended by ',' or the line's end, and for the
 * device ids. */
int inst_x98_inf_is_xhci98(const char *text)
{
    const char *p;
    size_t i;

    if (inst_inf_provider_is_rdc(text)) {
        return 0;
    }
    for (p = text; *p != '\0'; p++) {
        if (starts_i(p, "addservice")) {
            const char *q = p + 10;
            char name[32];
            size_t n = 0;

            while (*q == ' ' || *q == '\t') {
                q++;
            }
            if (*q != '=') {
                continue;
            }
            q++;
            while (*q == ' ' || *q == '\t') {
                q++;
            }
            while (n + 1 < sizeof(name) && *q != '\0' && *q != ',' &&
                   *q != ' ' && *q != '\t' && *q != '\r' && *q != '\n' &&
                   *q != ';') {
                name[n++] = *q++;
            }
            name[n] = '\0';
            if (svc_index(name) >= 0) {
                return 1;
            }
            continue;
        }
        for (i = 0; i < X98_ID_COUNT; i++) {
            if (starts_i(p, x98Ids[i])) {
                return 1;
            }
        }
    }
    return 0;
}

typedef struct X98_INFS {
    X98_RUN *X;
    const char *Dir;
} X98_INFS;

static void inf_one(void *arg, const char *name)
{
    X98_INFS *s = (X98_INFS *)arg;
    X98_RUN *x = s->X;
    char path[X98_PATH];
    int r;

    if (!cat(path, sizeof(path), s->Dir, "\\", name)) {
        return;
    }
    r = x->Io->Text(x->Io->Ctx, path, x98Inf, sizeof(x98Inf));
    if (r == X98_PRESENT) {
        if (inst_inf_provider_is_rdc(x98Inf)) {
            log_line(x, "RDC staged INF: ", path, NULL);
        } else if (inst_x98_inf_is_xhci98(x98Inf)) {
            leftover(x, "staged INF ", path);
        }
    } else if (r != X98_ABSENT) {
        log_line(x, "xhci98: not read (an INF; a leftover at most): ", path,
                 NULL);
    }
}

static void check_infs(X98_RUN *x)
{
    const X98_IO *io = x->Io;
    char dir[X98_PATH];
    X98_INFS s;
    size_t i;
    int r;

    s.X = x;
    s.Dir = dir;
    if (cat(dir, sizeof(dir), io->Windir, "\\INF", NULL)) {
        r = io->Each(io->Ctx, dir, "oem*.inf", inf_one, &s);
        if (r == X98_UNREADABLE) {
            log_line(x, "xhci98: not read (INFs; leftovers at most): ", dir,
                     NULL);
        }
        for (i = 0; i < X98_INF_COUNT; i++) {
            inf_one(&s, x98Infs[i]);
        }
    }
    if (cat(dir, sizeof(dir), io->Windir, "\\INF\\OTHER", NULL)) {
        r = io->Each(io->Ctx, dir, "*.inf", inf_one, &s);
        if (r == X98_UNREADABLE) {
            log_line(x, "xhci98: not read (INFs; leftovers at most): ", dir,
                     NULL);
        }
    }
}

/* ---- the decision ---------------------------------------------------------- */

void inst_x98_check(const X98_IO *io, X98_RESULT *r)
{
    static X98_RUN x;
    size_t i;

    memset(r, 0, sizeof(*r));
    memset(&x, 0, sizeof(x));
    x.Io = io;
    x.R = r;
    for (i = 0; i < X98_SVC_COUNT; i++) {
        check_service(&x, i);
    }
    check_devices(&x);
    if (io->Nt) {
        check_class_filters(&x);
    } else {
        check_vxd(&x);
    }
    check_records(&x);
    check_folders(&x);
    check_infs(&x);
    r->Verdict = x.Installed ? X98_INSTALLED : x.Unread ? X98_UNREAD
                                                        : X98_NONE;
}

/* ---- the texts ---------------------------------------------------- */

void inst_x98_message(const X98_RESULT *r, char *buf, size_t cap)
{
    if (cap == 0) {
        return;
    }
    buf[0] = '\0';
    if (r->Verdict == X98_INSTALLED) {
        cat(buf, cap, "xHCI98 is installed on this computer (found: ",
            r->Found, "). Uninstall xHCI98 first from Add/Remove Programs, "
            "restart Windows, then run this Setup again. Nothing has been "
            "changed.");
    } else if (r->Verdict == X98_UNREAD) {
        cat(buf, cap, "Setup could not check whether xHCI98 is installed: ",
            r->Unread, " could not be read. Nothing has been changed.");
    }
}

void inst_x98_log_line(const X98_RESULT *r, char *buf, size_t cap)
{
    if (cap == 0) {
        return;
    }
    if (r->Verdict == X98_INSTALLED) {
        cat(buf, cap, "xhci98: installed (", r->Found,
            "); stopped before any change");
    } else if (r->Verdict == X98_UNREAD) {
        cat(buf, cap, "xhci98: not read (", r->Unread,
            "); stopped before any change");
    } else {
        cat(buf, cap, "xhci98: not installed", r->Leftovers != 0
            ? "; its leftovers above are left as they are" : NULL, NULL);
    }
}

/* ---- this project's Tree under xHCI98's Run value ----------------------- */

int inst_x98_run_is_ours(const char *text)
{
    X98_IO io;
    char path[X98_PATH];
    const char *b;

    memset(&io, 0, sizeof(io));
    io.Windir = "C:\\WINDOWS";
    io.SysDrive = "C:";
    if (text == NULL || !full_path(&io, text, path, sizeof(path))) {
        return 0;
    }
    b = base_name(path);
    return eq_i(b, "RDCUTR32.EXE") || eq_i(b, "RDCUTR64.EXE");
}

int inst_x98_run_is_theirs(const char *text)
{
    X98_IO io;
    char path[X98_PATH];
    const char *b;

    memset(&io, 0, sizeof(io));
    io.Windir = "C:\\WINDOWS";
    io.SysDrive = "C:";
    if (text == NULL || !full_path(&io, text, path, sizeof(path))) {
        return 0;
    }
    b = base_name(path);
    return eq_i(b, "XHCITR.EXE") || eq_i(b, "XHCITR64.EXE");
}

int inst_x98_old_run_clear(const X98_RUNIO *io, int listOnly, char *path,
                           size_t cap)
{
    X98_IO p;
    char text[X98_TEXT];
    char full[X98_PATH];
    int r = io->Value(io->Ctx, text, sizeof(text));

    if (path != NULL && cap != 0) {
        path[0] = '\0';
    }
    if (r == X98_ABSENT) {
        return X98_OLDRUN_NONE;
    }
    if (r != X98_PRESENT) {
        return X98_OLDRUN_FAILED;
    }
    memset(&p, 0, sizeof(p));
    p.Windir = io->Windir;
    p.SysDrive = io->SysDrive;
    if (!full_path(&p, text, full, sizeof(full))) {
        return X98_OLDRUN_THEIRS;
    }
    if (path != NULL && cap != 0) {
        cat(path, cap, full, NULL, NULL);
    }
    if (!inst_x98_run_is_ours(text)) {
        return X98_OLDRUN_THEIRS;
    }
    if (!io->Own(io->Ctx, full)) {
        return X98_OLDRUN_ELSEWHERE;
    }
    if (listOnly) {
        return X98_OLDRUN_OURS;
    }
    return io->Delete(io->Ctx) ? X98_OLDRUN_OURS : X98_OLDRUN_FAILED;
}

/* ---- the release, and what the run decides (section 6.3) ------------------ */

int inst_x98_is_id(const char *instanceId, unsigned long *part)
{
    size_t k;

    for (k = 0; instanceId != NULL && k < X98_ID_COUNT; k++) {
        if (starts_i(instanceId, x98Ids[k])) {
            if (part != NULL) {
                *part = x98IdBits[k];
            }
            return 1;
        }
    }
    return 0;
}

int inst_x98_version_cmp(const unsigned long a[4], const unsigned long b[4])
{
    int i;

    for (i = 0; i < 4; i++) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }
    return 0;
}

int inst_x98_version_text(const char *text, unsigned long v[4])
{
    const char *p = text;
    int i;

    for (i = 0; i < 4; i++) {
        unsigned long n = 0;
        int digits = 0;

        while (*p >= '0' && *p <= '9') {
            if (n > 6553UL) {
                return 0;
            }
            n = n * 10 + (unsigned long)(*p - '0');
            p++;
            digits++;
        }
        if (digits == 0 || n > 65535UL) {
            return 0;
        }
        v[i] = n;
        if (i < 3) {
            if (*p != '.') {
                return 0;
            }
            p++;
        }
    }
    return *p == '\0';
}

void inst_x98_release_add(X98_REL *r, int state, const unsigned long v[4])
{
    if (state != X98_PRESENT) {
        r->Unread = 1;
        return;
    }
    if (r->Read == 0) {
        memcpy(r->Top, v, sizeof(r->Top));
    } else {
        int c = inst_x98_version_cmp(v, r->Top);

        if (c != 0) {
            r->Mixed = 1;
        }
        if (c > 0) {
            memcpy(r->Top, v, sizeof(r->Top));
        }
    }
    r->Read++;
}

int inst_x98_decide(const X98_FACTS *f, unsigned long *missing)
{
    static const unsigned long top[4] = {
        X98_TOP_0, X98_TOP_1, X98_TOP_2, X98_TOP_3
    };
    unsigned long left;

    if (missing != NULL) {
        *missing = 0;
    }
    if (f->Found->Unread[0] != '\0' || f->Found->Verdict == X98_UNREAD) {
        return X98_D_UNREAD;
    }
    if (f->Found->Verdict != X98_INSTALLED) {
        return X98_D_INSTALL;
    }
    /* A restart reading that could not be made is evidence not read: the
     * first row, before any other. */
    if (f->RestartOwed < 0) {
        return X98_D_UNREAD;
    }
    if (f->Release->Unread ||
        (f->Release->Read != 0 &&
         inst_x98_version_cmp(f->Release->Top, top) > 0)) {
        return X98_D_NEWER;
    }
    if (f->RestartOwed != 0) {
        return X98_D_RESTART;
    }
    left = f->Found->Parts & ~(f->Replaces | X98_P_MSI);
    if (left != 0) {
        if (missing != NULL) {
            *missing = left;
        }
        return X98_D_PART;
    }
    if (f->Unattended && !f->UpgradeSwitch) {
        return X98_D_SWITCH;
    }
    if (f->Material != 1) {
        return X98_D_MATERIAL;
    }
    if (f->RolledBefore && f->Unattended && !f->Force) {
        return X98_D_ROLLED;
    }
    return X98_D_UPGRADE;
}
