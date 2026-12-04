/* rdcu_inst_una.c - the pure half of the window's unattended mode, the
 * script installer and the run's guard on 98 SE and ME. See
 * rdcu_inst_una.h. Pure C, no Windows header. */

#include <stddef.h>
#include <string.h>

#include "rdcu_inst_una.h"

/* s appended to out as far as it fits. */
static void una_cat(char *out, size_t cap, const char *s)
{
    size_t n = strlen(out);

    while (*s != '\0' && n + 1 < cap) {
        out[n++] = *s++;
    }
    out[n] = '\0';
}

int inst_una_is_switch(const char *arg, const char *name)
{
    if (arg == NULL || name == NULL || (arg[0] != '/' && arg[0] != '-')) {
        return 0;
    }
    return inst_eq(arg + 1, name);
}

int inst_una_values(int argc, char **argv, int i)
{
    const char *a = argv[i];
    const char *v;

    if (i + 1 >= argc) {
        return 0;
    }
    v = argv[i + 1];
    if (inst_una_is_switch(a, "log") || inst_una_is_switch(a, "to") ||
        inst_una_is_switch(a, "dir") || inst_una_is_switch(a, "from")) {
        return 1;
    }
    if (inst_una_is_switch(a, "set")) {
        if (inst_una_is_switch(v, "show")) {
            return (i + 2 < argc && argv[i + 2][0] != '/' &&
                    argv[i + 2][0] != '-') ? 2 : 1;
        }
        if (strchr(v, '=') == NULL && strchr(v, ':') == NULL) {
            return i + 2 < argc ? 2 : 1;
        }
        return 1;
    }
    if (inst_una_is_switch(a, "eject")) {
        if (v[0] == '/' || v[0] == '-') {
            return 0;
        }
        return (inst_eq(v, "id") && i + 2 < argc) ? 2 : 1;
    }
    return 0;
}

int inst_una_strip(int *argc, char **argv)
{
    int i;
    int k;
    int n = 1;
    int taken = 0;

    if (*argc < 1) {
        return 0;
    }
    for (i = 1; i < *argc; i++) {
        if (inst_una_is_switch(argv[i], INST_UNA_SWITCH)) {
            taken++;
            continue;
        }
        k = inst_una_values(*argc, argv, i);
        argv[n++] = argv[i];
        while (k-- > 0) {
            argv[n++] = argv[++i];
        }
    }
    argv[n] = NULL;
    *argc = n;
    return taken;
}

int inst_una_cmd_on(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (inst_una_is_switch(argv[i], INST_UNA_SWITCH) ||
            inst_una_is_switch(argv[i], "yes")) {
            return 1;
        }
        i += inst_una_values(argc, argv, i);
    }
    return 0;
}

int inst_una_window_on(int stripped, const INST_OPTS *opts)
{
    return stripped > 0 || opts->Yes;
}

const char *inst_una_window_refusal(int on, const INST_OPTS *opts, int argc,
                                    char **argv)
{
    int i;

    if (!on && opts->Boot.Operation < INST_BOOT_CONVERT) {
        return inst_window_refusal(opts, argc, argv);
    }
    for (i = 1; i < argc; i++) {
        if (inst_una_is_switch(argv[i], "console")) {
            return "/console is for INSTALL.BAT: run INSTALL /console ... "
                   "to use the console installer.";
        }
        i += inst_una_values(argc, argv, i);
    }
    if (opts->Boot.Operation >= INST_BOOT_CONVERT) {
        return opts->Dir[0] ? "/dir is for the console installer." :
                              inst_boot_inputs(&opts->Boot);
    }
    if (opts->List || opts->SetShow) {
        return "/list and /set /show are for the script installer "
               "(RDCUSCR.EXE): the unattended Setup window changes things.";
    }
    if (opts->Devices || opts->Eject) {
        return "/devices and /eject are not part of an unattended install: "
               "use the console installer (INSTALL /console).";
    }
    if (opts->Dir[0] != '\0') {
        return "/dir is for the console installer run directly: the Setup "
               "window finds its package itself.";
    }
    return NULL;
}

const char *inst_una_script_refusal(const INST_OPTS *opts)
{
    if (opts->Devices || opts->Eject) {
        /* Design record 0036: the list and the eject are the USB Tree's
         * (task 11.14); the console keeps its own until question 922. */
        return "/devices and /eject are not the script installer's: use "
               "the USB Tree (RDCUTR32 /devices, then RDCUTR32 /eject "
               "\"id=<instance id>\"), or the console installer "
               "(INSTALL /console).";
    }
    if (opts->Console) {
        return "/console is for INSTALL.BAT, not for the script installer.";
    }
    return NULL;
}

void inst_una_opts(INST_OPTS *opts)
{
    /* /list and /set /show ask nothing and change nothing as they are:
     * /yes is left out of them, so that they read exactly as the
     * console's. */
    if (opts->Boot.Operation < INST_BOOT_CONVERT && !opts->List && !opts->SetShow) {
        opts->Yes = 1;
    }
    opts->NoPause = 1;
}

int inst_una_guard_how9x(int made, int existed)
{
    if (!made) {
        return INST_GUARD_ERROR;
    }
    return existed ? INST_GUARD_BUSY : INST_GUARD_TAKEN;
}

int inst_una_source_ok(int usbd, int usbui, int cabs)
{
    return (usbd > 0 && usbui > 0) || cabs > 0;
}

void inst_una_source_text(char *out, size_t cap, int usbd, int usbui,
                          const char *src)
{
    char t[INST_LINE_CHARS * 2];

    if (cap == 0) {
        return;
    }
    t[0] = '\0';
    una_cat(t, sizeof(t), "Cannot continue unattended: Windows' own ");
    una_cat(t, sizeof(t), usbd > 0 ? "usbui.dll is" :
                           usbui > 0 ? "usbd.sys is" :
                           "usbd.sys and usbui.dll are");
    una_cat(t, sizeof(t), " not installed, and Windows' setup files were "
                           "not found at ");
    una_cat(t, sizeof(t), src != NULL && src[0] != '\0' ? src :
                           "a recorded source path");
    una_cat(t, sizeof(t), ", so Windows would ask for the Windows CD, which "
                           "no one can answer here. Nothing has been changed. "
                           "Run Setup with its pages, or copy Windows' setup "
                           "files there first.");
    inst_copy(out, t, cap);
}

void inst_una_source_late_text(char *out, size_t cap, const char *src,
                               int firstEdition)
{
    char t[INST_LINE_CHARS * 2];

    if (cap == 0) {
        return;
    }
    t[0] = '\0';
    una_cat(t, sizeof(t), "Cannot continue unattended: Windows' own usbd.sys");
    if (!firstEdition) {
        una_cat(t, sizeof(t), " or usbui.dll");
    }
    una_cat(t, sizeof(t), " is not installed, and Windows' source path ");
    una_cat(t, sizeof(t), src != NULL ? src : "");
    una_cat(t, sizeof(t), " did not answer within 30 seconds, so Windows could "
                          "ask for the Windows CD, which no one can answer "
                          "here. Nothing has been changed. Run Setup with its "
                          "pages, or make that path reachable first.");
    inst_copy(out, t, cap);
}

void inst_una_timeout_text(char *out, size_t cap, const char *dev)
{
    char t[INST_LINE_CHARS * 2];

    if (cap == 0) {
        return;
    }
    t[0] = '\0';
    una_cat(t, sizeof(t), dev != NULL ? dev : "");
    una_cat(t, sizeof(t), ": Windows' device installer did not end in the "
                          "time an unattended run waits and is left running, "
                          "so this device's state "
                          "is not known. Answer or close the Windows dialog "
                          "that is waiting (it may ask for the Windows CD), "
                          "let it end, restart Windows, then run Setup again: "
                          "it checks this device and finishes it. Until the "
                          "installer has ended, Setup will not start another "
                          "run.");
    inst_copy(out, t, cap);
}

static void una_ulong(char *out, unsigned long v)
{
    char r[12];
    int n = 0;
    int k = 0;

    do {
        r[n++] = (char)('0' + (int)(v % 10UL));
        v /= 10UL;
    } while (v != 0 && n < 11);
    while (n > 0) {
        out[k++] = r[--n];
    }
    out[k] = '\0';
}

static unsigned long una_fnv(const char *s, size_t n)
{
    unsigned long h = 2166136261UL;
    size_t i;

    for (i = 0; i < n; i++) {
        h ^= (unsigned long)(unsigned char)s[i];
        h = (h * 16777619UL) & 0xFFFFFFFFUL;
    }
    return h;
}

static void una_hex8(char *out, unsigned long v)
{
    static const char hx[] = "0123456789ABCDEF";
    int i;

    for (i = 7; i >= 0; i--) {
        out[i] = hx[v & 0xFUL];
        v >>= 4;
    }
    out[8] = '\0';
}

static int una_put_line(char *t, size_t cap, const char *key, const char *v)
{
    if (strlen(t) + strlen(key) + strlen(v) + 4 > cap ||
        strchr(v, '\r') != NULL || strchr(v, '\n') != NULL) {
        return 0;
    }
    strcat(t, key);
    strcat(t, " ");
    strcat(t, v);
    strcat(t, "\r\n");
    return 1;
}

int inst_una_ulong(const char *s, unsigned long *v)
{
    unsigned long n = 0;
    unsigned long d;

    if (s == NULL || *s == '\0') {
        return 0;
    }
    while (*s != '\0') {
        if (*s < '0' || *s > '9') {
            return 0;
        }
        d = (unsigned long)(*s - '0');
        if (n > 429496729UL || (n == 429496729UL && d > 5UL)) {
            return 0;
        }
        n = n * 10UL + d;
        s++;
    }
    *v = n;
    return 1;
}

int inst_una_pend_text(char *out, size_t cap, const INST_PEND *p)
{
    char t[INST_LINE_CHARS * 2];
    char n[12];

    if (cap > 0) {
        out[0] = '\0';
    }
    t[0] = '\0';
    una_ulong(n, p->Nonce);
    if (!una_put_line(t, sizeof(t), "nonce", n)) {
        return 0;
    }
    una_ulong(n, p->Pid);
    if (!una_put_line(t, sizeof(t), "pid", n) ||
        !una_put_line(t, sizeof(t), "device", p->Device) ||
        !una_put_line(t, sizeof(t), "job", p->Job) ||
        !una_put_line(t, sizeof(t), "result", p->Result)) {
        return 0;
    }
    una_hex8(n, una_fnv(t, strlen(t)));
    if (!una_put_line(t, sizeof(t), "sum", n) || strlen(t) + 1 > cap) {
        return 0;
    }
    inst_copy(out, t, cap);
    return 1;
}

/* Line k of text (0 first), into key and value; 1 found. Lines end with
 * CRLF; a line without its CRLF is no line. */
static int una_line_at(const char *text, int k, const char **start,
                       const char **end)
{
    const char *p = text;
    const char *e;

    for (;;) {
        e = strstr(p, "\r\n");
        if (e == NULL) {
            return 0;
        }
        if (k == 0) {
            *start = p;
            *end = e;
            return 1;
        }
        k--;
        p = e + 2;
    }
}

static int una_take(const char *text, int k, const char *key, char *out,
                    size_t cap)
{
    const char *s;
    const char *e;
    size_t kn = strlen(key);
    size_t n;

    if (!una_line_at(text, k, &s, &e) || (size_t)(e - s) < kn + 1 ||
        strncmp(s, key, kn) != 0 || s[kn] != ' ') {
        return 0;
    }
    n = (size_t)(e - s) - kn - 1;
    if (n + 1 > cap) {
        return 0;
    }
    memcpy(out, s + kn + 1, n);
    out[n] = '\0';
    return 1;
}

int inst_una_pend_parse(const char *text, INST_PEND *p)
{
    char n[16];
    char want[9];
    const char *s;
    const char *e;

    memset(p, 0, sizeof(*p));
    if (text == NULL ||
        !una_take(text, 0, "nonce", n, sizeof(n)) ||
        !inst_una_ulong(n, &p->Nonce) || p->Nonce == 0 ||
        !una_take(text, 1, "pid", n, sizeof(n)) ||
        !inst_una_ulong(n, &p->Pid) ||
        !una_take(text, 2, "device", p->Device, sizeof(p->Device)) ||
        p->Device[0] == '\0' ||
        !una_take(text, 3, "job", p->Job, sizeof(p->Job)) ||
        !una_take(text, 4, "result", p->Result, sizeof(p->Result)) ||
        !una_take(text, 5, "sum", n, sizeof(n)) ||
        !una_line_at(text, 5, &s, &e) || strcmp(e, "\r\n") != 0) {
        memset(p, 0, sizeof(*p));
        return 0;
    }
    una_hex8(want, una_fnv(text, (size_t)(s - text)));
    if (strcmp(n, want) != 0) {
        memset(p, 0, sizeof(*p));
        return 0;
    }
    return 1;
}

int inst_una_pend_paths_ok(const char *job, const char *res)
{
    char dir[INST_UNA_PEND_PATH];
    char want[INST_UNA_PEND_PATH];
    size_t n = res != NULL ? strlen(res) : 0;
    size_t rn = strlen(INST_DI_RESULT_NAME);

    if (job == NULL || n <= rn + 1 || n >= sizeof(dir) ||
        res[n - rn - 1] != '\\' || !inst_eq(res + n - rn, INST_DI_RESULT_NAME) ||
        !inst_di_path(res)) {
        return 0;
    }
    memcpy(dir, res, n - rn - 1);
    dir[n - rn - 1] = '\0';
    if (dir[1] == ':' && dir[2] == '\0') {
        /* The drive's root: "C:\RDCUDI.RES". */
        dir[2] = '\\';
        dir[3] = '\0';
    }
    if (!inst_di_jobpath(want, sizeof(want), dir)) {
        return 0;
    }
    return inst_eq(want, job);
}

int inst_una_pend_how(int marker, int paths, int nonce, int alive,
                      int pid0)
{
    if (marker == 0) {
        return INST_PEND_GO;
    }
    if (marker < 0) {
        /* Not read: only a restart proves the helper gone. */
        return nonce == 0 ? INST_PEND_CLEAR_MARKER : INST_PEND_UNKNOWN;
    }
    if (!paths) {
        return INST_PEND_FOREIGN;
    }
    if (alive > 0) {
        return INST_PEND_BUSY;
    }
    if (alive == 0) {
        return INST_PEND_CLEAR;
    }
    /* The process not known: a restart clears a marker no process was ever
     * named in; one that names a process is left. */
    return nonce == 0 && pid0 ? INST_PEND_CLEAR : INST_PEND_UNKNOWN;
}

int inst_una_pend_parse_bytes(const char *buf, size_t n, INST_PEND *p)
{
    memset(p, 0, sizeof(*p));
    if (buf == NULL || n == 0 || n > INST_UNA_PEND_BYTES ||
        memchr(buf, '\0', n) != NULL || buf[n] != '\0') {
        return 0;
    }
    return inst_una_pend_parse(buf, p);
}

void inst_una_pend_refuse_text(char *out, size_t cap, int how,
                               const char *dev, unsigned long pid,
                               const char *path)
{
    char t[INST_LINE_CHARS * 2];
    char n[12];

    if (cap == 0) {
        return;
    }
    t[0] = '\0';
    if (how == INST_PEND_BUSY) {
        una_ulong(n, pid);
        una_cat(t, sizeof(t), "Cannot continue: Windows' device installer that "
                              "an earlier Setup run left for ");
        una_cat(t, sizeof(t), dev != NULL && dev[0] != '\0' ? dev : "a device");
        una_cat(t, sizeof(t), " is still running (process ");
        una_cat(t, sizeof(t), n);
        una_cat(t, sizeof(t), "). Nothing has been changed. Answer or close "
                              "the Windows dialog it waits on, let it end or "
                              "restart Windows, then run Setup again.");
    } else if (how == INST_PEND_FOREIGN) {
        una_cat(t, sizeof(t), "Cannot continue: the marker ");
        una_cat(t, sizeof(t), path != NULL ? path : "");
        una_cat(t, sizeof(t), " names files that are not the device "
                              "installer's own, so Setup leaves it and them as "
                              "they are. Nothing has been changed. Delete the "
                              "marker yourself if you know where it came "
                              "from, then run Setup again.");
    } else {
        una_cat(t, sizeof(t), "Cannot continue: an earlier Setup run left "
                              "Windows' device installer running, and whether "
                              "it has ended could not be read (");
        una_cat(t, sizeof(t), path != NULL ? path : "");
        una_cat(t, sizeof(t), "). Nothing has been changed. Restart Windows, "
                              "then run Setup again.");
    }
    inst_copy(out, t, cap);
}

unsigned long inst_una_cap_ms(const char *env)
{
    unsigned long v;

    if (env == NULL || !inst_una_ulong(env, &v) || v == 0 || v > 900UL) {
        return INST_UNA_HELPER_MS;
    }
    return v * 1000UL;
}

unsigned long inst_una_nonce(unsigned long tick, unsigned long pid,
                             unsigned long t)
{
    unsigned long v = (tick * 2654435761UL) ^ (pid << 16) ^ (pid >> 16) ^
                      (t * 40503UL);

    v &= 0xFFFFFFFFUL;
    return v != 0 ? v : 1UL;
}

const char *inst_una_script_file(int arch)
{
    return arch == INST_ARCH_AMD64 ? INST_SCRIPT_X64 : INST_SCRIPT_X86;
}
