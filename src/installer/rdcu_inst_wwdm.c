/* rdcu_inst_wwdm.c - whether rdc-winwdm is installed (design record 0054;
 * roadmap task 25.7, question 497). The rules alone; the reads are
 * rdcu_inst_wwdmw.c's. See rdcu_inst_wwdm.h. */

#include <string.h>

#include "rdcu_inst_wwdm.h"

#define WWDM_NT_KEY     "System\\CurrentControlSet\\Services\\WDMHOST"
#define WWDM_95_KEY     "System\\CurrentControlSet\\Services\\VxD\\WDMKIT"
#define WWDM_NT_DEFAULT "System32\\drivers\\WDMHOST.SYS"

int inst_wwdm_kind(int nt, unsigned long major, unsigned long minor)
{
    if (!nt) {
        /* 95 is 4.00 in every release (950, OSR2's 1111, 1212 to 1214);
         * 98 is 4.10 and ME 4.90. */
        return (major == 4UL && minor == 0UL) ? WWDM_SYS_95 : WWDM_SYS_NONE;
    }
    if (major == 3UL) {
        return WWDM_SYS_NT3;
    }
    if (major == 4UL) {
        return WWDM_SYS_NT4;
    }
    return WWDM_SYS_NONE;
}

const char *inst_wwdm_key(int kind)
{
    switch (kind) {
    case WWDM_SYS_95:
        return WWDM_95_KEY;
    case WWDM_SYS_NT3:
    case WWDM_SYS_NT4:
        return WWDM_NT_KEY;
    default:
        return NULL;
    }
}

/* One decimal part of a version, at most four digits, *p moved past it. */
static int version_part(const char **p, unsigned long *v)
{
    int n;

    *v = 0;
    for (n = 0; **p >= '0' && **p <= '9'; n++, (*p)++) {
        if (n == 4) {
            return 0;
        }
        *v = *v * 10UL + (unsigned long)(**p - '0');
    }
    return n != 0;
}

int inst_wwdm_version_from(const char *text, unsigned long major,
                           unsigned long minor)
{
    unsigned long a;
    unsigned long b;

    unsigned long more;

    if (!version_part(&text, &a) || *text++ != '.' || !version_part(&text, &b)) {
        return 0;
    }
    while (*text != '\0') {
        if (*text++ != '.' || !version_part(&text, &more)) {
            return 0;
        }
    }
    return a > major || (a == major && b >= minor);
}

/* 1 when c is a letter (a drive). */
static int is_drive(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

/* 1 when the first n bytes of a are b's, letters in either case. */
static int same_ci(const char *a, const char *b, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        char x = a[i];
        char y = b[i];

        if (x >= 'a' && x <= 'z') {
            x = (char)(x - 'a' + 'A');
        }
        if (y >= 'a' && y <= 'z') {
            y = (char)(y - 'a' + 'A');
        }
        if (x != y) {
            return 0;
        }
    }
    return 1;
}

/* 1 when p, the part of a path after its root, is one the rules take:
 * printable ASCII, no wild card, separator other than a backslash, or
 * empty, "." or ".." part, and not ending in a backslash. A part may not
 * end in a period or a space either: the Win32 calls the check makes drop
 * those, where the native name the loader opens keeps them, so the file
 * asked for would not be the one the loader would load. */
static int tail_ok(const char *p)
{
    const char *part = p;

    if (*p == '\0') {
        return 0;
    }
    for (;; p++) {
        unsigned char c = (unsigned char)*p;

        if (c == '\\' || c == '\0') {
            size_t n = (size_t)(p - part);

            if (n == 0 || part[n - 1] == '.' || part[n - 1] == ' ') {
                return 0;
            }
            if (c == '\0') {
                return 1;
            }
            part = p + 1;
            continue;
        }
        if (c < 0x20 || c > 0x7E || c == '*' || c == '?' || c == '/' ||
            c == ':' || c == '"' || c == '<' || c == '>' || c == '|') {
            return 0;
        }
    }
}

/* out = a followed by b, 1 when it fits. */
static int join2(char *out, size_t cap, const char *a, const char *b)
{
    size_t na = strlen(a);
    size_t nb = strlen(b);

    if (cap == 0 || na >= cap || nb >= cap - na) {
        return 0;
    }
    memcpy(out, a, na);
    memcpy(out + na, b, nb + 1);
    return 1;
}

/* A drive path X:\tail into out. */
static int drive_path(const char *v, char *out, size_t cap)
{
    if (!is_drive(v[0]) || v[1] != ':' || v[2] != '\\' || !tail_ok(v + 3)) {
        return 0;
    }
    return join2(out, cap, v, "");
}

int inst_wwdm_file_path(int kind, const WWDM_SEEN *s, const char *SysRoot,
                        char *out, size_t cap)
{
    const char *v = s->PathText;
    char root[WWDM_PATH];

    if (cap > 0) {
        out[0] = '\0';
    }
    if (kind == WWDM_SYS_95) {
        /* WINWDM's installer writes the folder it installed to followed by
         * WINWDM.386; VMM loads a static VxD by that name. */
        if (s->Path != WWDM_PRESENT || s->PathType != WWDM_REG_SZ) {
            return 0;
        }
        return drive_path(v, out, cap);
    }
    if (kind != WWDM_SYS_NT3 && kind != WWDM_SYS_NT4) {
        return 0;
    }
    if (SysRoot == NULL || SysRoot[0] == '\0' ||
        SysRoot[strlen(SysRoot) - 1] == '\\' ||
        !join2(root, sizeof(root), SysRoot, "\\")) {
        return 0;
    }
    if (s->Path == WWDM_ABSENT) {
        /* NT's loader takes System32\drivers\<service>.SYS for a kernel
         * driver whose key has no ImagePath. */
        return join2(out, cap, root, WWDM_NT_DEFAULT);
    }
    if (s->Path != WWDM_PRESENT ||
        (s->PathType != WWDM_REG_SZ && s->PathType != WWDM_REG_EXPAND_SZ)) {
        return 0;
    }
    /* NT's loader does not expand environment strings in ImagePath: a
     * leading %SystemRoot% is taken as a folder of that name under the
     * system root, where the file is then not found. */
    if (strlen(v) > 12 && same_ci(v, "\\SystemRoot\\", 12)) {
        return tail_ok(v + 12) && join2(out, cap, root, v + 12);
    }
    if (same_ci(v, "\\??\\", 4)) {
        return drive_path(v + 4, out, cap);
    }
    if (strlen(v) > 12 && same_ci(v, "\\DosDevices\\", 12)) {
        return drive_path(v + 12, out, cap);
    }
    if (v[0] == '\\') {
        /* another object name, which the check does not follow */
        return 0;
    }
    /* a path from the system root; a Win32 path (X:\...) is not followed,
     * refused by tail_ok for its colon */
    return tail_ok(v) && join2(out, cap, root, v);
}

/* where = a followed by b, cut short where it does not fit. */
static void name2(char *where, size_t cap, const char *a, const char *b)
{
    size_t n = 0;

    if (cap == 0) {
        return;
    }
    while (*a != '\0' && n + 1 < cap) {
        where[n++] = *a++;
    }
    while (*b != '\0' && n + 1 < cap) {
        where[n++] = *b++;
    }
    where[n] = '\0';
}

int inst_wwdm_judge(int kind, WWDM_SEEN *s, const char *SysRoot,
                    WWDM_FILE_FN FileState, void *Ctx, char *Where,
                    size_t WCap)
{
    int nt = (kind == WWDM_SYS_NT3 || kind == WWDM_SYS_NT4);
    const char *key = inst_wwdm_key(kind);
    char file[WWDM_PATH];

    if (WCap > 0) {
        Where[0] = '\0';
    }
    if (key == NULL) {
        return WWDM_FOUND;
    }
    name2(Where, WCap, key, "");
    if (s->Key == WWDM_UNREAD) {
        return WWDM_NOT_READ;
    }
    if (s->Key != WWDM_PRESENT) {
        /* rdc-winwdm 1.7 and earlier make no WDMHOST service on NT 3.1 to
         * 3.51: the user registers it. */
        return nt && s->Kit == WWDM_PRESENT ? WWDM_NO_HOST : WWDM_NO_KEY;
    }
    if (nt && s->Start == WWDM_UNREAD) {
        name2(Where, WCap, key, "\\Start");
        return WWDM_NOT_READ;
    }
    if (nt && (s->Start != WWDM_PRESENT || s->StartType != WWDM_REG_DWORD ||
               s->StartValue > 3UL)) {
        /* 0 to 3: boot, system, automatic, on demand (HOSTCTL install
         * writes 3, its boot forms 1 and 2); 4 is disabled, and NT starts
         * no service with no Start or another value */
        name2(Where, WCap, "WDMHOST", "");
        return WWDM_DISABLED;
    }
    if (s->Path == WWDM_UNREAD) {
        name2(Where, WCap, key, nt ? "\\ImagePath" : "\\StaticVxD");
        return WWDM_NOT_READ;
    }
    if (!nt && s->Path != WWDM_PRESENT) {
        return WWDM_NO_PATH;
    }
    if (!inst_wwdm_file_path(kind, s, SysRoot, file, sizeof(file))) {
        name2(Where, WCap, key, nt ? "\\ImagePath" : "\\StaticVxD");
        return WWDM_BAD_PATH;
    }
    s->File = FileState(Ctx, file);
    name2(Where, WCap, file, "");
    if (s->File == WWDM_UNREAD) {
        return WWDM_NOT_READ;
    }
    return s->File == WWDM_PRESENT ? WWDM_FOUND : WWDM_NO_FILE;
}

/* Appends the strings of parts, NULL ending them, to buf (cap bytes),
 * cut short where they do not fit. */
static void cat(char *buf, size_t cap, const char *const *parts)
{
    size_t n = strlen(buf);

    for (; *parts != NULL; parts++) {
        const char *p = *parts;

        while (*p != '\0' && n + 1 < cap) {
            buf[n++] = *p++;
        }
    }
    buf[n] = '\0';
}

/* Where rdc-winwdm is found. Its release has one SETUP.EXE at the top that
 * starts the right Setup on every system, from 1.5 on. */
#define WWDM_FROM " (from the releases of " \
    "github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of " \
    "the unzipped folder), restart Windows, then run this Setup again. " \
    "Nothing has been changed."

void inst_wwdm_text(int kind, int verdict, const char *Where, char *out,
                    size_t cap)
{
    const char *w = Where != NULL ? Where : "";
    const char *parts[10];
    const char *why;
    const char *pre = "";

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    if (verdict == WWDM_FOUND) {
        parts[0] = "rdc-winwdm is installed (found: ";
        parts[1] = w;
        parts[2] = "), but this package does not install its drivers on "
                   "this Windows yet. Nothing has been changed.";
        parts[3] = NULL;
        cat(out, cap, parts);
        return;
    }
    if (verdict == WWDM_NOT_READ || verdict == WWDM_BAD_PATH) {
        /* a path in a form the check does not follow is not said to be one
           the system refuses: only that it was not checked */
        parts[0] = "Setup could not check whether rdc-winwdm is installed: ";
        parts[1] = w;
        parts[2] = verdict == WWDM_BAD_PATH
                   ? " names its file in a form Setup does not read. Nothing "
                     "has been changed."
                   : " could not be read. Nothing has been changed.";
        parts[3] = NULL;
        cat(out, cap, parts);
        return;
    }
    if (verdict == WWDM_NO_HOST) {
        parts[0] = "rdc-winwdm is installed, but its host service is not "
                   "registered: ";
        parts[1] = w;
        parts[2] = " is not in the registry. Run HOSTCTL host register from "
                   "the nt3-4\\host\\ folder of the rdc-winwdm kit, then "
                   "run this Setup again. Nothing has been changed.";
        parts[3] = NULL;
        cat(out, cap, parts);
        return;
    }
    switch (verdict) {
    case WWDM_NO_KEY:
        why = " is not in the registry";
        break;
    case WWDM_DISABLED:
        pre = "its service ";
        why = " is disabled";
        break;
    case WWDM_NO_PATH:
        why = " names no file";
        break;
    default:
        why = " is not there";
        break;
    }
    parts[0] = kind == WWDM_SYS_95
               ? "This Windows needs rdc-winwdm " WWDM_95_NEEDED " or later, "
                 "installed first, and it was not found: "
               : "This Windows needs rdc-winwdm, installed first, and it was "
                 "not found: ";
    parts[1] = pre;
    parts[2] = w;
    parts[3] = why;
    parts[4] = ". Install rdc-winwdm first" WWDM_FROM;
    parts[5] = NULL;
    cat(out, cap, parts);
}

void inst_wwdm_old_text(const char *text, char *out, size_t cap)
{
    const char *parts[7];
    int read = inst_wwdm_version_from(text, 0UL, 0UL);

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    parts[0] = "This Windows needs rdc-winwdm " WWDM_95_NEEDED " or later, ";
    parts[1] = read ? "and version " : "and the version installed could not "
                                       "be read";
    parts[2] = read ? text : "";
    parts[3] = read ? " is installed" : "";
    parts[4] = ". Install the newer rdc-winwdm first" WWDM_FROM;
    parts[5] = NULL;
    cat(out, cap, parts);
}

void inst_wwdm_log_line(int kind, int verdict, const char *Where, char *out,
                        size_t cap)
{
    static const char *const names[] = {
        "found", "no key", "disabled", "no path", "bad path", "no file",
        "not read", "not registered"
    };
    const char *parts[8];

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    parts[0] = "winwdm: ";
    parts[1] = (verdict >= 0 && verdict <= WWDM_NO_HOST) ? names[verdict] : "?";
    parts[2] = kind == WWDM_SYS_95 ? " (95; " : kind == WWDM_SYS_NT3 ? " (NT 3.x; "
               : kind == WWDM_SYS_NT4 ? " (NT 4.0; " : " (none; ";
    parts[3] = Where != NULL ? Where : "";
    parts[4] = "); stopped before any change";
    parts[5] = NULL;
    cat(out, cap, parts);
}
/* ---- the system by release (design record 0227) ------------------------- */

int inst_wwdm_system(int nt, unsigned long major, unsigned long minor,
                     unsigned long build)
{
    int kind = inst_wwdm_kind(nt, major, minor);

    build &= 0xFFFFUL;
    switch (kind) {
    case WWDM_SYS_95:
        return build >= 1111UL ? WWDM_ID_95_OSR2 : WWDM_ID_95_RTM;
    case WWDM_SYS_NT3:
        if (minor == 10UL) {
            return WWDM_ID_NT31;
        }
        if (minor == 50UL) {
            return WWDM_ID_NT350;
        }
        return minor == 51UL ? WWDM_ID_NT351 : WWDM_ID_NONE;
    case WWDM_SYS_NT4:
        return minor == 0UL ? WWDM_ID_NT40 : WWDM_ID_NONE;
    default:
        return WWDM_ID_NONE;
    }
}

const char *inst_wwdm_system_name(int id)
{
    switch (id) {
    case WWDM_ID_95_RTM:   return "Windows 95";
    case WWDM_ID_95_OSR2:  return "Windows 95 OSR2 or later";
    case WWDM_ID_NT31:     return "Windows NT 3.1";
    case WWDM_ID_NT350:    return "Windows NT 3.5";
    case WWDM_ID_NT351:    return "Windows NT 3.51";
    case WWDM_ID_NT40:     return "Windows NT 4.0";
    default:               return "none";
    }
}

#define WWO_PIECES (WWO_XHCI | WWO_EHCI | WWO_CM | WWO_USBD | WWO_HID | \
                    WWO_MSC | WWO_SERIAL | WWO_PRINTER | WWO_AUDIO | \
                    WWO_CONSOLE)

unsigned long inst_wwdm_offer(int id)
{
    switch (id) {
    case WWDM_ID_95_RTM:
    case WWDM_ID_95_OSR2:
        /* the window does not install here (question 1327): the console */
        return WWO_PIECES;
    case WWDM_ID_NT31:
    case WWDM_ID_NT350:
        /* the Setup window is not made to load here (record 0057,
         * section 15): the console stands in for it */
        return WWO_PIECES | WWO_SETUPDISK;
    case WWDM_ID_NT351:
    case WWDM_ID_NT40:
        return WWO_PIECES | WWO_SETUPDISK | WWO_WINDOW;
    default:
        return 0UL;
    }
}

unsigned long inst_wwdm_limits(int id)
{
    switch (id) {
    case WWDM_ID_95_RTM:
        /* 950 and 950A have no USB support of their own at all */
        return WWL_NO_USB_OWN;
    case WWDM_ID_NT31:
    case WWDM_ID_NT350:
        return WWL_DISK_LATE;
    default:
        return 0UL;
    }
}

void inst_wwdm_system_line(int id, char *out, size_t cap)
{
    const char *parts[3];

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    parts[0] = "winwdm: system ";
    parts[1] = inst_wwdm_system_name(id);
    parts[2] = NULL;
    cat(out, cap, parts);
}
