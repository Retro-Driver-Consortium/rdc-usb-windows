/*
 * test_mwkey.c - the machine-wide key of this project's settings, held by
 * every reader and writer of it to one name (roadmap question 16: the
 * services key RdcUsb, HKLM\System\CurrentControlSet\Services\RdcUsb).
 *
 * The bus driver, the EHCI driver, the connection manager, the installer, the
 * USB Tree and the silent-install script each name the key; the connection
 * manager's copy was left as the system's own Services\USB, so a value set
 * machine-wide for it was never read. Each file is read as it stands in the
 * tree (the suite's stage; tests\run-host-tests.ps1) and held to:
 *
 *   - the three drivers' key constants are L"RdcUsb", relative to
 *     RTL_REGISTRY_SERVICES, and every connection-manager query of the
 *     machine-wide key names its constant;
 *   - the installer's and the Tree's key strings are the one full path, and
 *     the installer's reading of RdcUsbCmNet's machine-wide value
 *     (net_in_force), which mirrors the connection manager's lookup, opens
 *     that key and its comment says so;
 *   - the silent-install script writes its switch under that key and leaves
 *     its list under the system's Services\USB\SilentClasses;
 *   - no source of the drivers, the installer or the Tree mentions
 *     Services\USB for this project's own values: the only mention allowed is
 *     the system's SilentClasses list.
 *
 * Run from the suite's stage folder, where the files are found by their
 * relative names. C89, the host build's dialect.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_harness.h"

/* A file's bytes, NUL-ended; NULL when it cannot be read. */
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

/* Whether the line of the first "#define name" has this value (what follows
 * the name, spaces skipped, up to the end of the line or a space). */
static int define_is(const char *text, const char *name, const char *value)
{
    char key[64];
    const char *p;
    size_t vl = strlen(value);

    sprintf(key, "#define %s", name);
    p = strstr(text, key);
    if (p == NULL) {
        return 0;
    }
    p += strlen(key);
    if (*p != ' ' && *p != '\t') {
        return 0;
    }
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    return strncmp(p, value, vl) == 0 &&
           (p[vl] == '\r' || p[vl] == '\n' || p[vl] == ' ' || p[vl] == '\0');
}

static int count_of(const char *text, const char *what)
{
    int n = 0;
    const char *p = text;

    while ((p = strstr(p, what)) != NULL) {
        n++;
        p += strlen(what);
    }
    return n;
}

/* Mentions of the system's Services\USB, as a C string spells it (two
 * backslashes) or plain, not followed by \SilentClasses. The plain form is
 * not counted where it is the tail of the doubled one. */
static int line_starts_with(const char *text, const char *at, const char *w)
{
    const char *ls = at;

    while (ls > text && ls[-1] != '\n') {
        ls--;
    }
    return strncmp(ls, w, strlen(w)) == 0;
}

static int stray_usb_mentions(const char *text)
{
    static const char *const forms[2] = { "Services\\\\USB", "Services\\USB" };
    static const char *const list[2] = { "\\\\SilentClasses", "\\SilentClasses" };
    int n = 0;
    int f;

    for (f = 0; f < 2; f++) {
        const char *p = text;
        size_t fl = strlen(forms[f]);

        while ((p = strstr(p, forms[f])) != NULL) {
            const char *at = p;

            p += fl;
            if (f == 1 && at > text && at[-1] == '\\') {
                continue;
            }
            /* The one named exception: xHCI98's legacy machine key, read
             * during an xHCI98 upgrade (INST_X98_MW_KEY, eng.c). */
            if (line_starts_with(text, at, "#define INST_X98_MW_KEY")) {
                continue;
            }
            if (strncmp(p, list[f], strlen(list[f])) != 0) {
                n++;
            }
        }
    }
    return n;
}

/* Text from `from` to the next line that starts with a closing brace (a
 * function's end) or, when there is none, to the end; NULL when `from` is
 * absent. The caller frees. */
static char *function_text(const char *text, const char *from)
{
    const char *s = strstr(text, from);
    const char *e;
    char *r;

    if (s == NULL) {
        return NULL;
    }
    e = strstr(s, "\n}");
    if (e == NULL) {
        e = s + strlen(s);
    }
    r = (char *)malloc((size_t)(e - s) + 1);
    if (r != NULL) {
        memcpy(r, s, (size_t)(e - s));
        r[e - s] = '\0';
    }
    return r;
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    static const struct {
        const char *path;
        const char *what;
    } sources[] = {
        { "../wdm/rdcu_hcd_ctl.c", "the bus driver (rdcu_hcd_ctl.c)" },
        { "../wdm/rdcu_ehci_os.c", "the EHCI driver (rdcu_ehci_os.c)" },
        { "../include/cm/rdcu_cm_reg.c", "the connection manager (rdcu_cm_reg.c)" },
        { "../installer/rdcu_inst_eng.c", "the installer's engine" },
        { "../installer/rdcu_inst_core.c", "the installer's core" },
        { "../installer/rdcu_inst_core.h", "the installer's core header" },
        { "../tree/rdcutree.c", "the Tree" },
        { "../tree/rdcu_tr_core.c", "the Tree's core" },
        { "../tree/rdcu_tr_core.h", "the Tree's core header" },
        { "../tree/rdcu_tr_set.h", "the Tree's settings header" },
        { "../installer/rdcusil.vbs", "the silent-install script" }
    };
    static const char *const docs[] = {
        "../installer/rdcuson.bat", "../installer/rdcusoff.bat",
        "../installer/README.TXT", "../tree/README.TXT"
    };
    char *hcd = slurp("../wdm/rdcu_hcd_ctl.c");
    char *ehci = slurp("../wdm/rdcu_ehci_os.c");
    char *cm = slurp("../include/cm/rdcu_cm_reg.c");
    char *eng = slurp("../installer/rdcu_inst_eng.c");
    char *icore = slurp("../installer/rdcu_inst_core.h");
    char *tcore = slurp("../tree/rdcu_tr_core.h");
    char *vbs = slurp("../installer/rdcusil.vbs");
    char *fn;
    char *pre;
    size_t i;
    int calls;

    CHECK(hcd != NULL && ehci != NULL && cm != NULL && eng != NULL &&
          icore != NULL && tcore != NULL && vbs != NULL,
          "every file named is read from the stage");
    if (hcd == NULL || ehci == NULL || cm == NULL || eng == NULL ||
        icore == NULL || tcore == NULL || vbs == NULL) {
        printf("test_mwkey: %d checks, %d failures\n", checks, failures);
        return 1;
    }

    /* The three drivers' constants. */
    CHECK(define_is(hcd, "HCD_MACHINE_KEY", "L\"RdcUsb\""),
          "the bus driver's machine-wide key is L\"RdcUsb\"");
    CHECK(define_is(ehci, "EHCI_MACHINE_KEY", "L\"RdcUsb\""),
          "the EHCI driver's machine-wide key is L\"RdcUsb\"");
    CHECK(define_is(cm, "CM_MACHINE_KEY", "L\"RdcUsb\""),
          "the connection manager's machine-wide key is L\"RdcUsb\"");

    /* Every machine-wide query of the connection manager names the constant,
     * none a literal key. */
    calls = count_of(cm, "cmQueryAt(RTL_REGISTRY_SERVICES, (PWSTR)CM_MACHINE_KEY");
    CHECK(calls == 3, "the connection manager's three machine-wide queries name CM_MACHINE_KEY");
    CHECK(count_of(cm, "cmQueryAt(RTL_REGISTRY_SERVICES") == calls,
          "no connection-manager query of the services key names another key");

    /* The installer's and the Tree's full-path strings. */
    CHECK(define_is(icore, "INST_MW_KEY",
                    "\"System\\\\CurrentControlSet\\\\Services\\\\RdcUsb\""),
          "the installer's machine-wide key is Services\\RdcUsb");
    CHECK(define_is(tcore, "TR_LV_MACHINE_KEY",
                    "\"System\\\\CurrentControlSet\\\\Services\\\\RdcUsb\""),
          "the Tree's machine-wide key is Services\\RdcUsb");

    /* The installer's mirror of the connection manager's lookup. */
    fn = function_text(eng, "static int net_in_force(int *mwHas)");
    CHECK(fn != NULL, "net_in_force is found");
    if (fn != NULL) {
        CHECK(strstr(fn, "RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY") != NULL,
              "net_in_force opens the installer's machine-wide key first");
        CHECK(strstr(fn, "\"RdcUsbCmNet\"") != NULL,
              "net_in_force reads the connection manager's RdcUsbCmNet");
        free(fn);
    }
    pre = function_text(eng, "/* XhciCmNet in force, as the connection manager reads it");
    CHECK(pre != NULL, "net_in_force's comment is found");
    if (pre != NULL) {
        CHECK(strstr(pre, "Services\\RdcUsb first, then the NHIs") != NULL,
              "net_in_force's comment names Services\\RdcUsb first");
        CHECK(strstr(pre, "Services\\USB") == NULL,
              "net_in_force's comment does not name the system's Services\\USB");
        free(pre);
    }

    /* The silent-install script: the switch under the project's key, the list
     * under the system's. */
    CHECK(strstr(vbs, "Const MACHINE_KEY = \"HKLM\\System\\CurrentControlSet\\Services\\RdcUsb\\\"") != NULL,
          "the script's switch is under Services\\RdcUsb");
    CHECK(strstr(vbs, "Const LIST_KEY = \"HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\USB\\SilentClasses\"") != NULL,
          "the script's list stays under the system's Services\\USB\\SilentClasses");

    /* No stray mention of Services\USB in a source. */
    for (i = 0; i < sizeof(sources) / sizeof(sources[0]); i++) {
        char *t = slurp(sources[i].path);

        CHECK(t != NULL, "a source is read");
        if (t != NULL) {
            int n = stray_usb_mentions(t);

            if (n != 0) {
                printf("  %s: %d mention(s) of Services\\USB other than SilentClasses\n",
                       sources[i].what, n);
            }
            CHECK(n == 0, "a source names Services\\USB only for the SilentClasses list");
            free(t);
        }
    }
    /* The exception is read-only: INST_X98_MW_KEY is used once, in
     * upg_psw_ready_read, and that function never writes. */
    CHECK(count_of(eng, "INST_X98_MW_KEY") == 2,
          "INST_X98_MW_KEY is defined once and used once");
    fn = function_text(eng, "static int upg_psw_ready_read(");
    CHECK(fn != NULL && strstr(fn, "INST_X98_MW_KEY") != NULL &&
          strstr(fn, "RegSetValue") == NULL && strstr(fn, "RegCreateKey") == NULL &&
          strstr(fn, "RegDeleteValue") == NULL,
          "xHCI98's legacy machine key is only read, in upg_psw_ready_read");
    free(fn);
    /* The scripts' and the readmes' sentences name the key a value is set in. */
    for (i = 0; i < sizeof(docs) / sizeof(docs[0]); i++) {
        char *t = slurp(docs[i]);

        CHECK(t != NULL, "a script or readme is read");
        if (t != NULL) {
            CHECK(strstr(t, "Services\\RdcUsb") != NULL,
                  "a script or readme names Services\\RdcUsb as the machine-wide key");
            free(t);
        }
    }
    free(hcd);
    free(ehci);
    free(cm);
    free(eng);
    free(icore);
    free(tcore);
    free(vbs);
    printf("test_mwkey: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
