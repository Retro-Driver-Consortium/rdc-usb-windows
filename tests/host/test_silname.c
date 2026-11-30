/*
 * test_silname.c - the silent-install script's test of a controller's name,
 * held to every name the INFs give a controller.
 *
 * rdcusil.vbs finds this project's controllers in the registry by their
 * DriverDesc (IsXhciDesc). The INFs write that name from the [Strings] entry
 * of each hardware-id line of their controller sections, and for a listed
 * model it is "USB 3 Controller (<model>) (RDC)", the suffix last. The
 * script's test once expected the model after the suffix, so rdcuson.bat
 * found no controller on a machine whose controller the INF lists by model
 * (a Red Hat QEMU xHCI, for one) and changed nothing.
 *
 * VBScript cannot run on this host, so the function is read, not run. The
 * test:
 *   - reads IsXhciDesc's text from the script and holds it, line by line, to
 *     the text the C model below was written from (a change to the script's
 *     function fails this check until the model follows it);
 *   - takes XHCI_DESC and XHCI_DESC_OLD from the script;
 *   - takes every controller name from the INFs (x86 and amd64): each
 *     %Name% on a line of an Xhci.Dev* section, looked up in [Strings];
 *   - holds the model to accept every one of them, to accept the old name,
 *     and to refuse names that are not a controller's DriverDesc (the
 *     service's description, the hubs', the composite device's, a name
 *     without the suffix or with the model after it).
 *
 * Run from the suite's stage folder (..\wdm, ..\installer). C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "test_harness.h"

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

/* The quoted value of `Const <name> = "..."` in the script, into out. */
static int const_of(const char *vbs, const char *name, char *out, size_t cap)
{
    char key[96];
    const char *p;
    const char *e;

    sprintf(key, "Const %s = \"", name);
    p = strstr(vbs, key);
    if (p == NULL) {
        return 0;
    }
    p += strlen(key);
    e = strchr(p, '"');
    if (e == NULL || (size_t)(e - p) >= cap) {
        return 0;
    }
    memcpy(out, p, (size_t)(e - p));
    out[e - p] = '\0';
    return 1;
}

static void lower(char *s)
{
    for (; *s != '\0'; s++) {
        *s = (char)tolower((unsigned char)*s);
    }
}

static char XHCI_DESC[96];
static char XHCI_DESC_OLD[96];

/* The model of IsXhciDesc, as the script's text is held to below. */
static int is_xhci_desc(const char *desc)
{
    char d[256];
    char p[96];
    char pre[96];
    char old[96];
    const char *suf = ") (rdc)";
    size_t ld;
    size_t lp;
    size_t lpre;
    size_t lsuf = strlen(suf);

    if (strlen(desc) >= sizeof(d)) {
        return 0;
    }
    strcpy(d, desc);
    lower(d);
    strcpy(p, XHCI_DESC);
    lower(p);
    strcpy(old, XHCI_DESC_OLD);
    lower(old);
    lp = strlen(p);
    ld = strlen(d);
    memcpy(pre, p, lp - 6);
    pre[lp - 6] = '\0';
    strcat(pre, " (");
    lpre = strlen(pre);
    if (strcmp(d, p) == 0 || strcmp(d, old) == 0) {
        return 1;
    }
    if (ld >= lpre + lsuf + 1) {
        if (strncmp(d, pre, lpre) == 0 && strcmp(d + ld - lsuf, suf) == 0) {
            return 1;
        }
    }
    return 0;
}

/* The body of the script's IsXhciDesc, with CRs dropped and each line
 * trimmed of leading blanks, must be this. */
static const char *const WANT_BODY =
    "Dim d, p, pre, suf\n"
    "d = LCase(desc)\n"
    "p = LCase(XHCI_DESC)\n"
    "suf = \") (rdc)\"\n"
    "pre = Left(p, Len(p) - 6) & \" (\"\n"
    "IsXhciDesc = False\n"
    "If d = p Or d = LCase(XHCI_DESC_OLD) Then\n"
    "IsXhciDesc = True\n"
    "ElseIf Len(d) >= Len(pre) + Len(suf) + 1 Then\n"
    "If Left(d, Len(pre)) = pre And Right(d, Len(suf)) = suf Then IsXhciDesc = True\n"
    "End If\n";

static int body_is_held(const char *vbs)
{
    const char *s = strstr(vbs, "Function IsXhciDesc(desc)");
    const char *e;
    char body[1024];
    size_t n = 0;

    if (s == NULL) {
        return 0;
    }
    s = strchr(s, '\n');
    if (s == NULL) {
        return 0;
    }
    e = strstr(s, "End Function");
    if (e == NULL) {
        return 0;
    }
    s++;
    while (s < e && n < sizeof(body) - 2) {
        int start = 1;

        while (s < e && *s != '\n') {
            if (*s == '\r') {
                s++;
                continue;
            }
            if (start && (*s == ' ' || *s == '\t')) {
                s++;
                continue;
            }
            start = 0;
            if (n < sizeof(body) - 2) {
                body[n++] = *s;
            }
            s++;
        }
        body[n++] = '\n';
        if (s < e) {
            s++;
        }
    }
    body[n] = '\0';
    return strcmp(body, WANT_BODY) == 0;
}

/* The value of NAME in the first [Strings] section of an INF, into out. */
static int string_of(const char *inf, const char *name, char *out, size_t cap)
{
    const char *p = strstr(inf, "\n[Strings]");
    size_t nl = strlen(name);

    if (p == NULL) {
        return 0;
    }
    while ((p = strchr(p + 1, '\n')) != NULL) {
        p++;
        if (*p == '[') {
            return 0;
        }
        if (strncmp(p, name, nl) == 0 && p[nl] == '=' && p[nl + 1] == '"') {
            const char *v = p + nl + 2;
            const char *e = strchr(v, '"');

            if (e == NULL || (size_t)(e - v) >= cap) {
                return 0;
            }
            memcpy(out, v, (size_t)(e - v));
            out[e - v] = '\0';
            return 1;
        }
    }
    return 0;
}

/* Every %Name% of a line "%Name%=Xhci.Dev..." in the INF is looked up and
 * held to the model; returns how many hardware-id lines were read and sets
 * *distinct to how many different names. */
static int check_inf(const char *label, const char *inf, int *distinct)
{
    const char *p = inf;
    int lines = 0;
    static char seen[256][96];
    int nseen = 0;

    *distinct = 0;
    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t len = eol != NULL ? (size_t)(eol - p) : strlen(p);
        const char *eq = NULL;

        if (len > 8 && p[0] == '%') {
            eq = (const char *)memchr(p, '=', len);
        }
        if (eq != NULL && eq[-1] == '%' &&
            (size_t)(len - (size_t)(eq + 1 - p)) >= 8 &&
            strncmp(eq + 1, "Xhci.Dev", 8) == 0) {
            char name[96];
            char val[160];
            size_t nl = (size_t)(eq - 1 - (p + 1));
            int i;
            int known = 0;

            if (nl < sizeof(name)) {
                memcpy(name, p + 1, nl);
                name[nl] = '\0';
                lines++;
                for (i = 0; i < nseen; i++) {
                    if (strcmp(seen[i], name) == 0) {
                        known = 1;
                    }
                }
                if (!known) {
                    if (nseen < 256) {
                        strcpy(seen[nseen++], name);
                    }
                    if (!string_of(inf, name, val, sizeof(val))) {
                        printf("FAIL: %s: %%%s%% has no [Strings] entry\n", label, name);
                        checks++;
                        failures++;
                    } else if (!is_xhci_desc(val)) {
                        printf("FAIL: %s: %s=\"%s\" is not taken by IsXhciDesc\n",
                               label, name, val);
                        checks++;
                        failures++;
                    } else {
                        checks++;
                    }
                }
            }
        }
        if (eol == NULL) {
            break;
        }
        p = eol + 1;
    }
    *distinct = nseen;
    return lines;
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    char *vbs = slurp("../installer/rdcusil.vbs");
    char *x86 = slurp("../wdm/rdcuxhci.inf");
    char *a64 = slurp("../wdm/rdcuxhci-amd64.inf");
    char val[160];
    int n86;
    int d86;
    int n64;
    int d64;
    static const char *const notctl[] = {
        "USB 3 Controller Driver (RDC)", "USB 3 Root Hub (RDC)", "USB Hub (RDC)",
        "USB 3 Hub (RDC)", "USB Composite Device (RDC)", "USB 3 Controller ()",
        "USB 3 Controller (RDC) (Intel)", "USB 3 Controller (Intel) (RDC) x",
        "USB 3 Controller (Intel)", "Standard Enhanced PCI to USB Host Controller", ""
    };
    size_t i;

    CHECK(vbs != NULL && x86 != NULL && a64 != NULL,
          "the script and both INFs are read from the stage");
    if (vbs == NULL || x86 == NULL || a64 == NULL) {
        printf("test_silname: %d checks, %d failures\n", checks, failures);
        return 1;
    }
    CHECK(const_of(vbs, "XHCI_DESC", XHCI_DESC, sizeof(XHCI_DESC)) &&
          strcmp(XHCI_DESC, "USB 3 Controller (RDC)") == 0,
          "the script's plain name is USB 3 Controller (RDC), the INFs' XhciDesc");
    CHECK(const_of(vbs, "XHCI_DESC_OLD", XHCI_DESC_OLD, sizeof(XHCI_DESC_OLD)) &&
          strcmp(XHCI_DESC_OLD, "xHCI98 USB 3.x eXtensible Host Controller") == 0,
          "the script keeps xHCI98's old name for detection");
    CHECK(body_is_held(vbs),
          "IsXhciDesc's text is the text the model of this test was written from");
    CHECK(string_of(x86, "XhciDesc", val, sizeof(val)) && strcmp(val, XHCI_DESC) == 0,
          "the x86 INF's XhciDesc is the script's plain name");
    CHECK(string_of(a64, "XhciDesc", val, sizeof(val)) && strcmp(val, XHCI_DESC) == 0,
          "the amd64 INF's XhciDesc is the script's plain name");

    n86 = check_inf("rdcuxhci.inf", x86, &d86);
    n64 = check_inf("rdcuxhci-amd64.inf", a64, &d64);
    CHECK(n86 >= 300 && d86 >= 100,
          "the x86 INF's controller lines were read (300 or more lines, 100 or more names)");
    CHECK(n64 >= 2 && d64 >= 1, "the amd64 INF's controller lines were read");
    CHECK(string_of(x86, "XRedHatQEMUxHCIDesc", val, sizeof(val)) &&
          is_xhci_desc(val),
          "the Red Hat QEMU xHCI's name, which the emulator reading met, is taken");
    CHECK(is_xhci_desc("xHCI98 USB 3.x eXtensible Host Controller"),
          "xHCI98's own name is taken");
    CHECK(is_xhci_desc("usb 3 controller (intel 8 series) (rdc)"),
          "case does not matter");
    for (i = 0; i < sizeof(notctl) / sizeof(notctl[0]); i++) {
        if (is_xhci_desc(notctl[i])) {
            printf("FAIL: \"%s\" is taken but is not a controller's name\n", notctl[i]);
        }
        CHECK(!is_xhci_desc(notctl[i]), "a name that is not a controller's is refused");
    }
    printf("test_silname: %d checks, %d failures (x86 INF: %d lines, %d names; amd64: %d lines, %d names)\n",
           checks, failures, n86, d86, n64, d64);
    free(vbs);
    free(x86);
    free(a64);
    return failures != 0;
    }
}
