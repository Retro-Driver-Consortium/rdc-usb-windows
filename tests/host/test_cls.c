/* test_cls.c - the class drivers the package carries as INF-only packages,
 * and the way each goes (src/installer/rdcu_inst_cls.c; design record 0012,
 * sections 11.5 and 11.11; roadmap task 11.30), and the INF reading by
 * device ids it rests on (inst_stk_inf_ids). This project's own suite, not
 * one of xHCI98's. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_nusb.h"
#include "../installer/rdcu_inst_stk.h"
#include "../installer/rdcu_inst_cls.h"

static const INST_CLS *row(const char *inf)
{
    int i;

    for (i = 0; i < INST_CLS_COUNT; i++) {
        if (inst_eq(instCls[i].Inf, inf)) {
            return &instCls[i];
        }
    }
    return NULL;
}

static INST_ENV sys(int nt, int major, int minor, int arch)
{
    INST_ENV e;

    memset(&e, 0, sizeof(e));
    e.Nt = nt;
    e.Major = (INST_U32)major;
    e.Minor = (INST_U32)minor;
    e.Build = !nt && major == 4 && minor == 10 ? 2222 : 0;
    e.Arch = arch;
    return e;
}

/* The rows for a system, their INFs one after the other. */
static void rows_for(INST_ENV e, char *out)
{
    int i;

    out[0] = '\0';
    for (i = 0; i < INST_CLS_COUNT; i++) {
        if (inst_cls_for(&instCls[i], &e)) {
            strcat(out, instCls[i].Inf);
            strcat(out, " ");
        }
    }
}

static int ids_of(const INST_CLS *c)
{
    int n = 0;

    while (c->Ids[n] != NULL) {
        n++;
    }
    return n;
}

static const char oursInf[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\nProvider=%Provider%\r\n"
    "[Manufacturer]\r\n%Provider%=Models\r\n"
    "[Models]\r\n%G%=ACM,USB\\Class_02&SubClass_02\r\n"
    "[ACM.NT]\r\n[ACM.NT.Services]\r\nAddService=usbser,2,Svc\r\n"
    "[Strings]\r\nProvider=\"Retro Driver Consortium\"\r\n";

static const char msInf[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\nProvider=%Ms%\r\n"
    "[Manufacturer]\r\n%Ms%=Models\r\n"
    "[Models]\r\n%G%=ACM,USB\\Class_02&SubClass_02&Prot_01\r\n"
    "%E%=EHCI,PCI\\CC_0C0320\r\n"
    "[ACM.NT]\r\n[ACM.NT.Services]\r\nAddService=usbser,2,Svc\r\n"
    "[EHCI.NT]\r\n[EHCI.NT.Services]\r\nAddService=usbehci,2,Svc\r\n"
    "[Strings]\r\nMs=\"Microsoft\"\r\n";

static const char splitId[] =
    "[Version]\r\nProvider=\"Other\"\r\n"
    "[Manufacturer]\r\n%M%=Models\r\n"
    "[Models]\r\n%D%=ACM,USB\\Class_02&%S%Class_02\r\n"
    "[ACM.NT]\r\n[ACM.NT.Services]\r\nAddService=usbser,2,Svc\r\n"
    "[Strings]\r\nM=\"Other\"\r\nS=\"Sub\"\r\n";

static const char ehciOnly[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\nProvider=\"Microsoft\"\r\n"
    "[Manufacturer]\r\n%Ms%=Models\r\n"
    "[Models]\r\n%E%=EHCI,PCI\\CC_0C0320\r\n"
    "[EHCI.NT]\r\n[EHCI.NT.Services]\r\nAddService=usbehci,2,Svc\r\n"
    "[Strings]\r\nMs=\"Microsoft\"\r\n";

static const char nameOnly[] =
    "[Version]\r\nProvider=\"Other\"\r\n"
    "[Manufacturer]\r\n%M%=Models\r\n"
    "[Models]\r\n%E%=N,USB\\Class_02&SubClass_02\r\n[N.NT]\r\n"
    "[Strings]\r\nM=\"Other\"\r\n";

static const char bulk9x[] =
    "[Version]\r\nSignature=\"$CHICAGO$\"\r\nProvider=\"Microsoft\"\r\n"
    "[Manufacturer]\r\n%P%=M\r\n"
    "[M]\r\n"
    "%D%=Bulk,USB\\Class_08&SubClass_02&Prot_50\r\n"
    "%D%=Bulk,USB\\Class_08&SubClass_05&Prot_50\r\n"
    "%D%=Bulk,USB\\Class_08&SubClass_06&Prot_50\r\n"
    "[Bulk]\r\nAddReg=Bulk.Reg\r\n"
    "[Bulk.Reg]\r\nHKR,,NTMPDriver,,USBSTOR.SYS\r\n"
    "[Strings]\r\nP=\"Microsoft\"\r\n";

static const char child9x[] =
    "[Version]\r\nSignature=\"$CHICAGO$\"\r\nProvider=%P%\r\n"
    "[Manufacturer]\r\n%P%=M\r\n"
    "[M]\r\n%D%=Dev,USBSTOR\\GenDisk\r\n%F%=Dev,USBSTOR\\GenSfloppy\r\n"
    "[Dev]\r\nAddReg=Dev.Reg\r\n[Dev.Reg]\r\nHKR,,PortDriver,,USBMPHLP.PDR\r\n"
    "[Strings]\r\nP=\"Microsoft\"\r\n";

/* A source file whole, NULL where it cannot be read. */
static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *b;

    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    b = (char *)malloc((size_t)n + 1);
    if (b == NULL || fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        fclose(f);
        return NULL;
    }
    b[n] = '\0';
    fclose(f);
    return b;
}

/* The uninstall's reading of the records (rdcu_inst_eng.c,
 * cls_unstage_all): the probe past the last record it holds reads into a
 * name of its own, never into a record already read, and its answer is
 * judged by inst_cls_enum_more. */
static void engine_probe(void)
{
    char *b = slurp("../installer/rdcu_inst_eng.c");
    char *s;
    char *e;
    char *p;

    CHECK(b != NULL, "rdcu_inst_eng.c read");
    if (b == NULL) {
        return;
    }
    s = strstr(b, "static int cls_unstage_all(void)");
    e = s != NULL ? strstr(s, "\n}") : NULL;
    CHECK(s != NULL && e != NULL, "cls_unstage_all found");
    if (s != NULL && e != NULL) {
        *e = '\0';
        p = strstr(s, "if (count == CLS_STAGED_MAX) {");
        CHECK(p != NULL && strstr(p, "RegEnumValueA(k, idx, probe, &n,") !=
              NULL, "the probe reads into a name of its own");
        CHECK(strstr(s, "RegEnumValueA(k, idx, infs[0]") == NULL,
              "no record's name is read over");
        CHECK(p != NULL &&
              strstr(p, "more = inst_cls_enum_more((unsigned long)r);") !=
              NULL && strstr(p, "more == INST_CLS_ENUM_ERROR") != NULL,
              "the probe's answer is kept and judged, an error said");
    }
    free(b);
}

/* A staged copy on Windows 2000 (no SetupUninstallOEMInf) goes the manual
 * way, read from rdcu_inst_eng.c as it stands: cls_unstage checks that no
 * devnode names the copy, then takes it out through other_store_remove
 * (the .pnf, then the .inf), and says it where one is still named. */
static void engine_unstage_2000(void)
{
    char *b = slurp("../installer/rdcu_inst_eng.c");
    char *s;
    char *e;

    CHECK(b != NULL, "rdcu_inst_eng.c read (cls_unstage)");
    if (b == NULL) {
        return;
    }
    /* The first is the prototype; the second is the definition. */
    s = strstr(b, "static int cls_unstage(const char *inf");
    s = s != NULL ? strstr(s + 1, "static int cls_unstage(const char *inf") : NULL;
    e = s != NULL ? strstr(s, "\n}") : NULL;
    CHECK(s != NULL && e != NULL, "cls_unstage found");
    if (s != NULL && e != NULL) {
        char *n;
        char *u;

        *e = '\0';
        n = strstr(s, "if (api.UninstallOem == NULL) {");
        u = strstr(s, "logonly(\"SetupUninstallOEMInf(");
        CHECK(n != NULL && u != NULL && n < u,
              "the 2000 branch comes before the SetupAPI call");
        CHECK(n != NULL && u != NULL &&
              strstr(n, "other_inf_named(name, 0)") != NULL &&
              strstr(n, "other_inf_named(name, 0)") < u &&
              strstr(n, "other_store_remove(name)") != NULL &&
              strstr(n, "other_store_remove(name)") < u,
              "2000: no devnode names the copy, then the manual removal");
        CHECK(n != NULL && u != NULL &&
              strstr(n, "devTruncated || !lastScanOk") != NULL &&
              strstr(n, "cls_store_copy_is_ours(name)") != NULL &&
              strstr(n, "cls_store_copy_is_ours(name)") < strstr(n, "other_store_remove(name)"),
              "2000: a whole scan and an INF of this project's are read before the removal");
        CHECK(n != NULL && u != NULL &&
              strstr(n, "this Windows has no SetupUninstallOEMInf") == NULL,
              "2000: the copy is no longer left unconditionally");
    }
    free(b);
}

/* The storage front end's decisions and the engine's wiring to them
 * (design record 0072, section 3): the package's carrying the driver, the
 * gate with the box, the bridge and /nostorage, the copy's answer, and the
 * uninstall's order and stop, read from src/installer/rdcu_inst_eng.c as it
 * stands. */
static void test_stor_front(void)
{
    char *b;

    /* The pure decisions (rdcu_inst_cls.c). */
    CHECK(inst_cls_stor_carried(1, 1), "carried: both files");
    CHECK(!inst_cls_stor_carried(1, 0) && !inst_cls_stor_carried(0, 1) &&
          !inst_cls_stor_carried(0, 0), "carried: both or neither");
    CHECK(inst_cls_stor_stage(1, 1, NUSB_CLEAN, 1, 0), "staged where clean");
    CHECK(!inst_cls_stor_stage(0, 1, NUSB_CLEAN, 1, 0),
          "not without the driver");
    CHECK(!inst_cls_stor_stage(1, 0, NUSB_CLEAN, 1, 0),
          "not without the bridge");
    CHECK(!inst_cls_stor_stage(1, 1, NUSB_COHERENT, 1, 0) &&
          !inst_cls_stor_stage(1, 1, NUSB_LEFT, 1, 0),
          "not over NUSB's storage");
    CHECK(!inst_cls_stor_stage(1, 1, NUSB_CLEAN, 0, 0), "not unticked");
    CHECK(!inst_cls_stor_stage(1, 1, NUSB_CLEAN, 1, 1),
          "not with /nostorage");
    CHECK(inst_cls_stor_put_done(1), "the copy in place");
    CHECK(!inst_cls_stor_put_done(0) && !inst_cls_stor_put_done(2) &&
          !inst_cls_stor_put_done(-1), "an in-use copy is not done");
    CHECK(inst_cls_stor_pending(1, NUSB_CLEAN, 1, 0), "pending where clean");
    CHECK(!inst_cls_stor_pending(0, NUSB_CLEAN, 1, 0),
          "not pending without the driver");
    CHECK(!inst_cls_stor_pending(1, NUSB_COHERENT, 1, 0) &&
          !inst_cls_stor_pending(1, NUSB_LEFT, 1, 0) &&
          !inst_cls_stor_pending(1, NUSB_UNKNOWN, 1, 0),
          "not pending over NUSB's storage");
    CHECK(!inst_cls_stor_pending(1, NUSB_CLEAN, 0, 0),
          "not pending unticked");
    CHECK(!inst_cls_stor_pending(1, NUSB_CLEAN, 1, 1),
          "not pending with /nostorage");

    b = slurp("../installer/rdcu_inst_eng.c");
    CHECK(b != NULL, "rdcu_inst_eng.c read");
    if (b == NULL) {
        return;
    }
    /* The package's carrying the driver, read before any change. */
    {
        char *s = strstr(b, "nusbHaveDriver = inst_cls_stor_carried(");

        CHECK(s != NULL, "the carry read through the pure decision");
        if (s != NULL) {
            CHECK(strstr(s, "pkg_path(\"rdcumsc.inf\"") != NULL &&
                  strstr(s, "pkg_path(\"rdcumsc.sys\"") != NULL,
                  "both files of the package read");
        }
    }
    /* The box's choice saved, the gate taking it with /nostorage and the
     * bridge. */
    CHECK(strstr(b, "inst_eng_fn_tick(INST_FN_STORAGE, include);") != NULL,
          "the box's choice saved");
    {
        /* The forward declarations come first; the bodies are the
         * second. */
        char *s = strstr(b, "static void stor_front_install(void)");
        char *e;

        if (s != NULL) {
            s = strstr(s + 1, "static void stor_front_install(void)");
        }
        e = s != NULL ? strstr(s, "static int stor_front_inf(int list)") : NULL;

        CHECK(s != NULL && e != NULL, "stor_front_install found");
        if (s != NULL && e != NULL) {
            *e = '\0';
            CHECK(strstr(s, "inst_cls_stor_stage(") != NULL &&
                  strstr(s, "storChosen") != NULL &&
                  strstr(s, "opts.NoStorage") != NULL &&
                  strstr(s, "storBridgeOk") != NULL,
                  "the gate takes the choice, /nostorage and the bridge");
            CHECK(strstr(s, "replaced at the next") == NULL,
                  "no restart replacement promised");
            CHECK(strstr(s, "inst_cls_stor_put_done(") != NULL &&
                  strstr(s, "is not published") != NULL,
                  "an in-use image stops the INF");
            CHECK(strstr(s, "pkgDir, \"rdcumsc.sys\"") != NULL &&
                  strstr(s, "pkgDir, \"rdcumsc.inf\"") != NULL &&
                  strstr(s, "stor_copy_withdraw") == NULL,
                  "the pair copied from the package, nothing to withdraw");
        }
    }
    /* The package copy never takes the pair: its INF must not be on
     * DevicePath before the bridge is in place. */
    {
        char *p = strstr(b, "inst_eq(base, \"rdcumsc.inf\") || "
                           "inst_eq(base, \"rdcumsc.sys\")");
        char *q = p != NULL ? strstr(p, "continue;") : NULL;
        char *d = p != NULL ? strstr(p, "inst_cls_stor_pending") : NULL;

        CHECK(p != NULL && q != NULL && (d == NULL || d > q),
              "the copy skips the pair outright, no decision");
    }
    /* The run stages the front end after the bridges. */
    {
        char *p = strstr(b, "pdr_install();");
        char *s = p != NULL ? strstr(p, "stor_front_install();") : NULL;

        CHECK(p != NULL && s != NULL && p < s,
              "the front end staged after the bridges");
    }
    /* The storage bridge's place recorded. */
    {
        char *s = strstr(b, "static void pdr_install(void)");

        if (s != NULL) {
            s = strstr(s + 1, "static void pdr_install(void)");
        }
        CHECK(s != NULL && strstr(s, "storBridgeOk = ok;") != NULL &&
              strstr(s, "INST_PDR_STOR") != NULL,
              "the storage bridge's place recorded");
    }
    /* The uninstall withdraws the INF before the bridges and keeps the
     * image when it is still in use; a still-in-use INF gates only the
     * storage bridge and the image, the UAS bridge still removed. */
    {
        char *inf = strstr(b, "if (stor_front_inf(0)) {");
        char *pdr = inf != NULL ? strstr(inf, "pdr_remove(0);") : NULL;
        char *sys = pdr != NULL ? strstr(pdr, "stor_front_sys(0);") : NULL;
        char *uas = inf != NULL ?
                    strstr(inf, "pdr_remove_row(&instPdr[INST_PDR_UAS], 0);") :
                    NULL;

        CHECK(inf != NULL && pdr != NULL && sys != NULL &&
              inf < pdr && pdr < sys,
              "the INF first, then the bridges, then the image");
        CHECK(uas != NULL && sys < uas,
              "a still-in-use INF still removes the UAS bridge alone");
    }
    /* The plan's decision and the Steps-page advice take the whole run
     * (design record 0072, section 3.4). */
    {
        char *w = strstr(b, "static int stor_will_install(void)");
        char *u = w != NULL ? strstr(w, "usbInclude &&") : NULL;
        char *p = w != NULL ? strstr(w, "inst_cls_stor_pending(") : NULL;

        CHECK(u != NULL && p != NULL && u < p,
              "the plan's decision takes the USB drivers");
    }
    /* The advice's gate: the front end actually put in place (its
     * definition, after the comment that heads it). */
    {
        char *a = strstr(b, "Steps page's storage advice");
        char *e = a != NULL ? strstr(a, "\n}") : NULL;
        char *g = a != NULL ? strstr(a, "!storFrontDone;") : NULL;
        char *f = strstr(b, "static void stor_front_install(void)");
        char *z = f != NULL ? strstr(f, "storFrontDone = 0;") : NULL;
        char *i1 = f != NULL ? strstr(f, "Copied rdcumsc.sys to") : NULL;
        char *one = f != NULL ? strstr(f, "storFrontDone = 1;") : NULL;
        char *i2 = f != NULL ? strstr(f, "Copied rdcumsc.inf to") : NULL;

        CHECK(g != NULL && e != NULL && g < e,
              "the advice's gate takes the front end actually put in place");
        CHECK(z != NULL && i1 != NULL && one != NULL && i2 != NULL &&
              z < i1 && i1 < one && one < i2,
              "the front end counts as put in place only after both copies");
        CHECK(a != NULL && strstr(a, "one from elsewhere") != NULL,
              "the advice says the driver was not installed");
    }
    /* The window makes the note again when the boxes change. */
    {
        char *w = slurp("../installer/rdcuwiz.c");
        char *c = w != NULL ? strstr(w, "storShown = inst_eng_stor_state(&storOffered, &storChoice, storNote,")
                            : NULL;
        char *n = c != NULL ? strstr(c, "sizeof(storNote));") : NULL;
        char *s = n != NULL ? strstr(n, "inst_eng_stor_comp_note(storShort") : NULL;
        char *p = c != NULL ? strstr(c, "planCode = inst_eng_plan();") : NULL;

        CHECK(w != NULL && c != NULL && n != NULL && c < n,
              "the window's note refreshed on a changed choice");
        CHECK(s != NULL && p != NULL && s < p,
              "the window's short line refreshed with it, before the plan");
        free(w);
    }
    free(b);
}

/* Question 1827: the manufacturer set the package carries, named on the
 * class drivers' page and neither copied by default (no row of instCls)
 * nor copied to the install folder (no row of instPkgFiles). */
static void test_mfr(void)
{
    char line[200];
    int i;
    int j;

    for (i = 0; i < INST_MFR_COUNT; i++) {
        CHECK(strlen(instMfr[i].Inf) <= 12 &&
              strncmp(instMfr[i].Inf, "rdcu", 4) == 0 &&
              strcmp(instMfr[i].Inf + strlen(instMfr[i].Inf) - 4,
                     ".inf") == 0, "mfr: an 8.3 INF name of this project's");
        CHECK(inst_family_dir(instMfr[i].Fam) != NULL, "mfr: a family");
        for (j = 0; j < INST_CLS_COUNT; j++) {
            CHECK(!inst_eq(instMfr[i].Inf, instCls[j].Inf),
                  "mfr: not a class row, so not copied by default");
        }
        for (j = 0; j < INST_FAM_COUNT; j++) {
            const char *rel = inst_pkg_rel(j, instMfr[i].Inf);
            CHECK(j == instMfr[i].Fam ? rel != NULL && inst_starts(rel, "USBDRV\\") :
                  rel == NULL, "manufacturer offers resolve only in their family");
        }
        for (j = 0; j < i; j++) {
            CHECK(!inst_eq(instMfr[i].Inf, instMfr[j].Inf),
                  "mfr: no name twice");
        }
    }

    /* rdcucdcm.inf: Windows 2000, x86, from nt-x86\ alone (rdc-usb-class-
     * drivers' src/manufacturer/inf/README.md). */
    CHECK(INST_MFR_COUNT == 2 && instMfr[1].Declared && inst_eq(instMfr[0].Inf, "rdcucdcm.inf") &&
          instMfr[0].Fam == INST_FAM_NT86, "mfr: rdcucdcm.inf in nt-x86");
    {
        INST_ENV w2k = sys(1, 5, 0, INST_ARCH_X86);
        INST_ENV xp = sys(1, 5, 1, INST_ARCH_X86);
        INST_ENV w2k64 = sys(1, 5, 0, INST_ARCH_AMD64);
        INST_ENV me = sys(0, 4, 90, INST_ARCH_X86);
        INST_ENV se = sys(0, 4, 10, INST_ARCH_X86);
        INST_ENV w10 = sys(1, 10, 0, INST_ARCH_X86);

        CHECK(inst_mfr_for(&instMfr[0], &w2k), "mfr: 2000 x86");
        CHECK(!inst_mfr_for(&instMfr[0], &xp), "mfr: not XP");
        CHECK(!inst_mfr_for(&instMfr[0], &w10), "mfr: not 10");
        CHECK(!inst_mfr_for(&instMfr[0], &w2k64), "mfr: not x64");
        CHECK(!inst_mfr_for(&instMfr[0], &me), "mfr: not ME");
        CHECK(!inst_mfr_for(&instMfr[0], &se), "mfr: not 98 SE");
        CHECK(inst_fn_for(INST_FN_REALTEK, &se) &&
              inst_fn_for(INST_FN_REALTEK, &me), "Realtek: 98 SE and ME");
        CHECK(!inst_fn_for(INST_FN_REALTEK, &w2k) &&
              !inst_fn_for(INST_FN_REALTEK, &w2k64), "Realtek: excluded on NT");

        inst_mfr_line(&instMfr[0], &w2k, line, sizeof(line));
        CHECK(strcmp(line, "rdcucdcm.inf: in the package, not copied") == 0,
              "mfr: the 2000 line");
        strcpy(line, "x");
        inst_mfr_line(&instMfr[0], &xp, line, sizeof(line));
        CHECK(line[0] == '\0', "mfr: no line on XP");
        strcpy(line, "x");
        inst_mfr_line(&instMfr[0], &se, line, sizeof(line));
        CHECK(line[0] == '\0', "mfr: no line on 98 SE");
        inst_mfr_line(&instMfr[0], &w2k, line, 10);
        CHECK(strlen(line) < 10, "mfr: the line within its buffer");
    }
}


/* Selection facts are supplied by the caller, independently for each row. */
static void test_selection(void)
{
    INST_ENV systems[] = {
        {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}
    };
    INST_FN_STATE state, kept;
    INST_OPTS opts;
    int served[INST_FN_COUNT], installed[INST_FN_COUNT];
    int k, i, fact, want;
    char line[256];
    char *args[] = { "setup", "/noclass", "/uas", "/defaults",
                     "/nodrv:RDCUAS", "/class", "/nouas", "/uas" };
    char *bad[] = { "setup", "/nodrv:rdcuuac1" };
    char *storage[] = { "setup", "/storage", "/nostorage", "/basic",
                        "/nodrv:rdcumsc", "/storage" };
    systems[0] = sys(0, 4, 0, 0);
    systems[1] = sys(0, 4, 10, 0);
    systems[2] = sys(0, 4, 90, 0);
    systems[3] = sys(1, 3, 10, 0);
    systems[4] = sys(1, 4, 0, 0);
    systems[5] = sys(1, 5, 0, 0);
    systems[6] = sys(1, 5, 1, 0);
    systems[7] = sys(1, 5, 2, 1);
    systems[8] = sys(1, 6, 0, 1);
    systems[9] = sys(1, 6, 1, 0);
    systems[10] = sys(1, 6, 2, 1);
    systems[11] = sys(1, 10, 0, 0);
    for (k = 0; k < 12; k++) {
        for (fact = -1; fact <= 1; fact++) {
            for (i = 0; i < INST_FN_COUNT; i++) {
                served[i] = fact;
                installed[i] = (i % 2) == 0;
            }
            inst_fn_first(&state, &systems[k], served, NULL);
            for (i = 0; i < INST_FN_COUNT; i++) {
                want = inst_fn_for(i, &systems[k]) &&
                       ((instFn[i].Tier == INST_TIER_BASIC && fact == 0) ||
                        instFn[i].Tier == INST_TIER_CLASS);
                if (i == INST_FN_MIDI) want = inst_fn_for(INST_FN_AUDIO, &systems[k]);
                CHECK_EQ(state.Tick[i], want, "per-system tier default and evidence");
                CHECK_EQ(inst_fn_way(&state, &systems[k], i, fact, INST_CLS_STAGE),
                         want && inst_fn_for(i, &systems[k]) ?
                         fact < 0 ? INST_CLS_UNREAD : fact > 0 ?
                         INST_CLS_SERVED : INST_CLS_STAGE : INST_CLS_OUT,
                         "stage plan honors the choice and installed evidence");
            }
            inst_fn_group(&state, &systems[k], INST_TIER_BASIC, 1);
            for (i = 0; i < INST_FN_COUNT; i++) {
                if (instFn[i].Tier != INST_TIER_BASIC ||
                    !inst_fn_for(i, &systems[k])) {
                    continue;
                }
                CHECK_EQ(inst_fn_way(&state, &systems[k], i, fact, INST_CLS_STAGE),
                         fact < 0 ? INST_CLS_UNREAD : fact > 0 ?
                         INST_CLS_SERVED : INST_CLS_STAGE,
                         "explicit basic choice preserves copy-only evidence");
                CHECK_EQ(inst_fn_way(&state, &systems[k], i, fact, INST_CLS_NOPACK),
                         INST_CLS_NOPACK, "no choice bypasses missing prerequisites");
            }
            inst_fn_group(&state, &systems[k], INST_TIER_BASIC, 0);
            CHECK_EQ(inst_fn_group_state(&state, &systems[k], INST_TIER_BASIC),
                     0, "basic group clears children");
            inst_fn_first(&state, &systems[k], served, NULL);
            CHECK_EQ(state.Tick[INST_FN_UAS], fact == 0 && inst_fn_for(INST_FN_UAS, &systems[k]),
                     "Basic UAS default follows system support");
            inst_fn_first(&state, &systems[k], served, installed);
            for (i = 0; i < INST_FN_COUNT; i++) {
                want = i == INST_FN_AUDIO || i == INST_FN_MIDI ?
                       inst_fn_for(INST_FN_AUDIO, &systems[k]) :
                       i != INST_FN_UAC1 && inst_fn_for(i, &systems[k]) && installed[i];
                CHECK_EQ(state.Tick[i], want, "earlier selections and paired Class default");
            }
        }
    }
    CHECK_EQ(instTst[0].Tier, INST_TIER_TEST, "test set separate tier");
    CHECK(strcmp(instTst[0].Id, "rdcuuac1") == 0, "test stable id");
    memset(served, 0, sizeof(served));
    inst_fn_first(&state, &systems[5], served, NULL);
    CHECK_EQ(inst_fn_group_state(&state, &systems[5], INST_TIER_CLASS), 1,
             "Class rows start selected");
    inst_fn_group(&state, &systems[5], INST_TIER_CLASS, 1);
    CHECK_EQ(inst_fn_group_state(&state, &systems[5], INST_TIER_CLASS), 1,
             "all Class eligible children");
    inst_fn_tick(&state, &systems[5], INST_FN_MIDI, 0);
    kept = state;
    CHECK_EQ(inst_fn_group_state(&state, &systems[5], INST_TIER_CLASS), 2,
             "individual clear reflected by group");
    CHECK(memcmp(&kept, &state, sizeof(state)) == 0,
          "reading group state retains the individual choice");
    bad[1] = "/nouas";
    inst_fn_first(&state, &systems[5], served, NULL);
    CHECK_EQ(inst_parse_args(2, bad, &opts, line, sizeof(line)), 0, "parse /nouas");
    inst_fn_apply(&state, &systems[5], &opts, NULL);
    CHECK_EQ(state.Tick[INST_FN_UAS], 0, "/nouas overrides the xHCI default");
    bad[1] = "/uas";
    inst_fn_first(&state, &systems[5], served, NULL);
    CHECK_EQ(inst_parse_args(2, bad, &opts, line, sizeof(line)), 0, "parse /uas");
    inst_fn_apply(&state, &systems[5], &opts, NULL);
    CHECK_EQ(state.Tick[INST_FN_UAS], 1, "/uas overrides the default with xHCI off");
    bad[1] = "/nodrv:rdcuuac1";
    CHECK_EQ(inst_parse_args(8, args, &opts, line, sizeof(line)), 0,
             "ordered group and UAS aliases parse");
    CHECK_EQ(opts.ChoiceCount, 6, "defaults does not erase choices");
    CHECK(inst_fn_validate(&opts, &systems[5], NULL, line, sizeof(line)),
          "all applicable ids validate");
    CHECK(strcmp(opts.Choice[2].Id, "rdcuas") == 0, "id normalized");
    inst_fn_apply(&state, &systems[5], &opts, NULL);
    CHECK_EQ(state.Tick[INST_FN_UAS], 1, "last UAS wins after noclass and nouas");
    args[7] = "/noclass";
    CHECK_EQ(inst_parse_args(8, args, &opts, line, sizeof(line)), 0, "reverse order");
    inst_fn_apply(&state, &systems[5], &opts, NULL);
    CHECK_EQ(state.Tick[INST_FN_UAS], 0, "last noclass wins over alias");
    CHECK_EQ(inst_parse_args(6, storage, &opts, line, sizeof(line)), 0, "storage aliases");
    CHECK(inst_fn_validate(&opts, &systems[1], NULL, line, sizeof(line)), "storage id valid");
    inst_fn_apply(&state, &systems[1], &opts, NULL);
    CHECK_EQ(state.Tick[INST_FN_STORAGE], 1, "storage aliases share ordered row");
    CHECK_EQ(inst_fn_bridge(&state, &systems[1], INST_PDR_STOR), INST_PDR_STAGE,
             "storage bridge follows storage");
    inst_fn_tick(&state, &systems[1], INST_FN_UAS, 1);
    inst_fn_tick(&state, &systems[1], INST_FN_STORAGE, 0);
    CHECK_EQ(inst_fn_bridge(&state, &systems[1], INST_PDR_STOR), INST_PDR_OUT,
             "clearing storage clears only its bridge");
    CHECK_EQ(inst_fn_bridge(&state, &systems[1], INST_PDR_UAS), INST_PDR_STAGE,
             "UAS bridge independent");
    CHECK_EQ(inst_parse_args(2, bad, &opts, line, sizeof(line)), 0, "parse before system known");
    CHECK(!inst_fn_validate(&opts, &systems[1], NULL, line, sizeof(line)) &&
          strstr(line, "test-only"), "the test set cannot be selected or cleared");
    bad[1] = "/drv:rdcuuac1";
    CHECK_EQ(inst_parse_args(2, bad, &opts, line, sizeof(line)), 0, "parse test id");
    CHECK(!inst_fn_validate(&opts, &systems[1], NULL, line, sizeof(line)) &&
          strstr(line, "test-only"), "98 SE still refuses an explicit test set choice");
    inst_fn_apply(&state, &systems[1], &opts, NULL);
    inst_fn_tick(&state, &systems[1], INST_FN_UAC1, 1);
    inst_fn_group(&state, &systems[1], INST_TIER_TEST, 1);
    inst_fn_group(&state, &systems[1], INST_TIER_CLASS, 1);
    inst_fn_all(&state, &systems[1], NULL, 1);
    CHECK(instFn[INST_FN_UAC1].Tier == INST_TIER_TEST &&
          !state.Tick[INST_FN_UAC1] && !state.BeforeAll[INST_FN_UAC1],
          "explicit, group and Select all choices cannot tick the test set");
    bad[1] = "/drv:unknown";
    inst_parse_args(2, bad, &opts, line, sizeof(line));
    CHECK(!inst_fn_validate(&opts, &systems[1], NULL, line, sizeof(line)), "unknown refused");
    bad[1] = "/nodrv:rdcucdcm";
    inst_parse_args(2, bad, &opts, line, sizeof(line));
    CHECK(!inst_fn_validate(&opts, &systems[1], NULL, line, sizeof(line)), "other system refused");
    bad[1] = "/uas";
    inst_parse_args(2, bad, &opts, line, sizeof(line));
    for (k = 2; k <= 3; k++) {
        INST_ENV e = sys(1, 6, k, 0);
        CHECK(!inst_fn_validate(&opts, &e, NULL, line, sizeof(line)), "8 and 8.1 exclude UAS");
        inst_fn_first(&state, &e, served, NULL);
        inst_fn_apply(&state, &e, &opts, NULL);
        CHECK(!state.Tick[INST_FN_UAS], "8 and 8.1 never select UAS");
    }
    CHECK(!inst_fn_validate(&opts, &systems[11], NULL, line, sizeof(line)), "10 excludes UAS");
    inst_fn_first(&state, &systems[11], served, NULL);
    inst_fn_apply(&state, &systems[11], &opts, NULL);
    CHECK(!state.Tick[INST_FN_UAS], "10 never selects UAS");
    bad[1] = "/drv:";
    CHECK_EQ(inst_parse_args(2, bad, &opts, line, sizeof(line)), 1, "empty id refused");
    for (i = 0; i < INST_CLS_COUNT; i++) {
        CHECK(inst_eq(instCls[i].Id, instFn[i].Id) &&
              instCls[i].Tier == instFn[i].Tier, "INF table and selection identities agree");
    }
}

static void test_audio_choices(void)
{
    INST_ENV env = sys(0, 4, 10, INST_ARCH_X86);
    INST_FN_STATE state;
    INST_OPTS opts;
    int served[INST_FN_COUNT] = { 0 };
    int installed[INST_FN_COUNT] = { 0 };
    int blocked[INST_FN_COUNT] = { 0 };
    char line[160];
    char *choices[] = { "setup", "/drv:rdcuaud", "/drv:rdcumidi",
                       "/nodrv:rdcuaud", "/drv:-rdcumidi" };
    char *args[2];
    int earlier, choice;

    args[0] = choices[0];
    blocked[INST_FN_MIDI] = 1;
    for (earlier = 0; earlier < 4; earlier++) {
        installed[INST_FN_AUDIO] = earlier & 1;
        installed[INST_FN_MIDI] = earlier & 2;
        installed[INST_FN_UAC1] = 1;
        for (choice = 1; choice < 5; choice++) {
            int selected = choice <= 2;

            args[1] = choices[choice];
            inst_fn_first(&state, &env, served, installed);
            CHECK(state.Tick[INST_FN_AUDIO] == (earlier != 0) &&
                  state.Tick[INST_FN_MIDI] == (earlier != 0) &&
                  !state.Tick[INST_FN_UAC1],
                  "either earlier half starts the pair ticked; neither keeps it clear");
            CHECK(inst_parse_args(2, args, &opts, line, sizeof(line)) == 0 &&
                  inst_fn_validate(&opts, &env, blocked, line, sizeof(line)),
                  "both CLI names control Audio even without MIDI media");
            inst_fn_apply(&state, &env, &opts, blocked);
            CHECK(state.Tick[INST_FN_AUDIO] == selected && state.Tick[INST_FN_MIDI] == selected,
                  "both CLI names select and clear the pair");
            inst_fn_all(&state, &env, blocked, 1);
            CHECK(state.Tick[INST_FN_AUDIO] && state.Tick[INST_FN_MIDI] &&
                  state.BeforeAll[INST_FN_AUDIO] == state.BeforeAll[INST_FN_MIDI],
                  "Select all snapshots and sets the combined choice");
            inst_fn_all(&state, &env, blocked, 0);
            CHECK(state.Tick[INST_FN_AUDIO] == selected && state.Tick[INST_FN_MIDI] == selected &&
                  !state.BeforeAll[INST_FN_AUDIO] && !state.BeforeAll[INST_FN_MIDI],
                  "clearing Select all restores the paired choice");
        }
    }
}

static void test_selection_regressions(void)
{
    INST_ENV env;
    INST_OPTS opts;
    INST_FN_STATE choices;
    int installed[INST_FN_COUNT] = { 0 };
    int served[INST_FN_COUNT] = { 0 };
    char line[200];
    char *negative[] = { "setup", "/nostorage", "/nouas" };
    char *id[] = { "setup", "/nodrv:rdcumsc" };
    char *b = slurp("../installer/rdcu_inst_eng.c");

    memset(&env, 0, sizeof(env));
    env.Arch = INST_ARCH_X86;
    env.Major = 4;
    env.Minor = 10;
    installed[INST_FN_STORAGE] = 1;
    inst_fn_first(&choices, &env, served, installed);
    CHECK(choices.Tick[INST_FN_STORAGE] && !choices.Tick[INST_FN_UAS],
          "an update preserves stored storage and UAS choices");
    installed[INST_FN_UAS] = 1;
    inst_fn_first(&choices, &env, served, installed);
    CHECK(choices.Tick[INST_FN_UAS], "recorded UAS stays selected with xHCI off");
    CHECK_EQ(inst_fn_storage_served(1, NUSB_LEFT, NUSB_PS_ABSENT), 1,
             "incomplete NUSB cannot override proof of Windows service");
    CHECK_EQ(inst_fn_storage_served(0, NUSB_LEFT, NUSB_PS_WHOLE), -1,
             "NUSB leftovers with a complete part do not prove service");
    CHECK_EQ(inst_fn_storage_served(-1, NUSB_COHERENT, NUSB_PS_WHOLE), 1,
             "coherent NUSB can prove storage service independently");
    CHECK_EQ(inst_fn_storage_served(0, NUSB_CLEAN, NUSB_PS_ABSENT), 0,
             "clean absence permits the storage path");
    env.Nt = 1;
    env.Major = 6;
    env.Minor = 3;
    CHECK(inst_parse_args(3, negative, &opts, line, sizeof(line)) == 0 &&
          inst_fn_validate(&opts, &env, NULL, line, sizeof(line)),
          "legacy negative aliases are harmless on systems without the rows");
    CHECK(inst_parse_args(2, id, &opts, line, sizeof(line)) == 0 &&
          !inst_fn_validate(&opts, &env, NULL, line, sizeof(line)),
          "explicit other-system ids remain refused");
    CHECK(b != NULL, "engine source is staged for integration checks");
    if (b != NULL) {
        const char *stage = strstr(b, "static int fn_stage_io(void *ctx)");
        const char *cleanup = strstr(b, "!fn_remove_all(");
        const char *end = cleanup != NULL ? strchr(cleanup, '}') : NULL;
        const char *retained = cleanup != NULL ? strstr(cleanup, "ok = 0;") : NULL;
        CHECK(strstr(b, "fn_install_row(INST_FN_STORAGE);") != NULL &&
              strstr(b, "fn_install_row(INST_FN_UAS);") != NULL,
              "storage and UAS reach the engine journal");
        CHECK(stage != NULL && strstr(stage, "if (c->Mode == 'S')") != NULL &&
              strstr(stage, "return storFrontDone &&") != NULL &&
              strstr(b, "fn_image(c->Row, c->From, source") != NULL,
              "storage copies the pair and keeps copy-only out of publication");
        CHECK(strstr(b, "&& !cls_unstage_all())") != NULL &&
              end != NULL && retained != NULL && retained < end &&
              strstr(cleanup, "for (u = 0; u < CLS_UNITS; u++)") != NULL,
              "a retained row does not stop independent class cleanup");
        CHECK(strstr(b, "if (!fn_read())") != NULL &&
              strstr(b, "driver choice requires the USB drivers in this run; ") != NULL,
              "refusals precede recovery and say no changes were made");
        CHECK(strstr(b, "opts.Uninstall && (row < INST_CLS_COUNT || row == INST_FN_AUDIO)") != NULL &&
              strstr(b, "if (finalClass && e > 0 && !opts.List") != NULL,
              "modern class staging shares the final-uninstall exception");
        CHECK(strstr(b, "return inf_only_clear_9x(c->Row) && fn_prune_row(c->Row) ? installed : 0;") != NULL &&
              strstr(b, "flagFailed |= !remove;") != NULL,
              "empty journals are pruned and retained removals are steps");
        CHECK(strstr(b, "fn_mfr_index(c->Row) >= 0 && api.Reenum != NULL") != NULL &&
              strstr(b, "INST_CR_NO_SUCH_VALUE) {") != NULL &&
              strstr(b, "io.Notify = fn_notify_io;") != NULL,
              "manufacturer re-enumeration remains an unserved-device notification");
    }
    free(b);
}

static int driver_include(void *ctx, const char *name, const char **text)
{
    (void)ctx;
    if (!inst_eq(name, "drivers.inf")) {
        return 0;
    }
    *text = "[Included.Reg]\r\nHKR,,PortDriver,,%Port%\r\n"
            "[Strings]\r\nPort=USBMPHLP.PDR\r\n";
    return 1;
}

static void test_9x_addreg(void)
{
    static const char model[] = "[Manufacturer]\r\nM=M\r\n[M]\r\n"
        "D=Bulk,USB\\Class_08&SubClass_06&Prot_50\r\n[Bulk]\r\n";
    char inf[512], svc[STK_NAME_CHARS];
    int ours;
    INST_ENV env;

    memset(&env, 0, sizeof(env));
    env.Major = 4;
    env.Minor = 10;
    sprintf(inf, "%sAddReg=Included.Reg\r\nInclude=drivers.inf\r\n", model);
    CHECK_EQ(inst_stk_inf_ids(inf, &env, instStorBulkIds, INST_STOR_BULK_IDS,
                             driver_include, NULL, svc, sizeof(svc), &ours),
             STK_INF_DRIVER, "9x AddReg follows an include declared later");
    CHECK(inst_eq(svc, "USBMPHLP.PDR"), "the included INF expands its own strings");
    sprintf(inf, "%sAddReg=Reg\r\n[Reg]\r\nHKR,Settings,NTMPDriver,,wrong.sys\r\n",
            model);
    CHECK_EQ(inst_stk_inf_ids(inf, &env, instStorBulkIds, INST_STOR_BULK_IDS,
                             NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_NAMES, "a subkey value is not the device's driver");
    strcat(inf, "HKR,,DevLoader,,*configmg\r\nHKR,,DeviceVxDs,,USB.VXD\r\n");
    CHECK_EQ(inst_stk_inf_ids(inf, &env, instStorBulkIds, INST_STOR_BULK_IDS,
                             NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_DRIVER, "a native VxD is service evidence");
    CHECK(inst_eq(svc, "USB.VXD"), "the driver's image is used instead of its loader");
}

static void check_description(const char *text, int lines)
{
    const unsigned char *p = (const unsigned char *)text;
    CHECK(text != NULL && *text && strlen(text) <= 200,
          "the description is present and bounded");
    if (p == NULL) { return; }
    while (*p >= 32 && *p <= 126) { p++; }
    CHECK(*p == 0, "the description is plain ASCII");
    CHECK(inst_text_lines(text, inst_page_cols(284)) <= (INST_U32)lines,
          "the description leaves room for the blank line and status");
}

/* Task 8.16: the 64-bit serial set has four members, the catalog last,
 * each at its USBDRV\serial\nt-x64 path; no other row gains a fourth. */
static void test_serial_x64_members(void)
{
    static const char *const want[] = {
        "rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf", "rdcuser.cat"
    };
    static const int x64[][2] = { { 5, 2 }, { 6, 0 }, { 6, 1 } };
    static const int none[][3] = {
        { 6, 2, INST_ARCH_AMD64 }, { 6, 3, INST_ARCH_AMD64 },
        { 10, 0, INST_ARCH_AMD64 }, { 5, 0, INST_ARCH_AMD64 },
        { 6, 1, INST_ARCH_AMD64 + 1 }
    };
    char expected[80];
    int i, k;

    for (i = 0; i < (int)(sizeof(x64) / sizeof(x64[0])); i++) {
        INST_ENV e = sys(1, x64[i][0], x64[i][1], INST_ARCH_AMD64);
        for (k = 0; k < 4; k++) {
            const char *file = inst_fn_release_file(INST_FN_SERIAL, &e, k);
            const char *rel = file != NULL ? inst_pkg_rel(INST_FAM_NT64, file) : NULL;
            sprintf(expected, "USBDRV\\serial\\nt-x64\\%s", want[k]);
            CHECK(file != NULL && inst_eq(file, want[k]), "64-bit serial member in order");
            CHECK(rel != NULL && inst_eq(rel, expected), "64-bit serial member at its package path");
        }
        CHECK(inst_fn_release_file(INST_FN_SERIAL, &e, 4) == NULL, "64-bit serial set has four members");
        CHECK(inst_fn_release_file(INST_FN_GAMEPAD, &e, 3) == NULL &&
              inst_fn_release_file(INST_FN_MIDI, &e, 3) == NULL,
              "the 64-bit gamepad and MIDI sets keep three members");
    }
    for (i = 0; i < (int)(sizeof(none) / sizeof(none[0])); i++) {
        INST_ENV e = sys(1, none[i][0], none[i][1], none[i][2]);
        CHECK(inst_fn_release_file(INST_FN_SERIAL, &e, 0) == NULL &&
              !inst_fn_for(INST_FN_SERIAL, &e),
              "no serial offer outside XP x64 and 64-bit Vista and 7");
    }
    {
        INST_ENV xp = sys(1, 5, 1, INST_ARCH_X86);
        INST_ENV me = sys(0, 4, 90, INST_ARCH_X86);
        INST_ENV se = sys(0, 4, 10, INST_ARCH_X86);
        CHECK(inst_fn_release_file(INST_FN_SERIAL, &xp, 2) != NULL &&
              inst_fn_release_file(INST_FN_SERIAL, &xp, 3) == NULL &&
              inst_fn_release_file(INST_FN_SERIAL, &me, 3) == NULL,
              "the 32-bit serial sets keep three members");
        CHECK(inst_fn_release_file(INST_FN_PRINTER, &se, 2) != NULL &&
              inst_fn_release_file(INST_FN_PRINTER, &se, 3) == NULL,
              "the printer set keeps three members");
        CHECK(inst_pkg_rel(INST_FAM_NT86, "rdcuser.cat") == NULL &&
              inst_pkg_rel(INST_FAM_9X, "rdcuser.cat") == NULL,
              "the serial catalog is in the 64-bit folder alone");
    }
}

static void test_descriptions(void)
{
    enum { SE = 1, ME = 2, W95 = 4, NT_OLD = 24, NT2K = 32,
           XP86 = 64, XP64 = 128, VISTA = 768, W7 = 3072,
           VISTA64 = 512, W7_64 = 2048,
           XP_TO_7 = XP86 | XP64 | VISTA | W7,
           XP_UP = XP_TO_7 | (63 << 12) };
    static const int systems[][4] = {
        { 0, 4, 10, INST_ARCH_X86 }, { 0, 4, 90, INST_ARCH_X86 },
        { 0, 4, 0, INST_ARCH_X86 }, { 1, 3, 10, INST_ARCH_X86 },
        { 1, 4, 0, INST_ARCH_X86 }, { 1, 5, 0, INST_ARCH_X86 },
        { 1, 5, 1, INST_ARCH_X86 }, { 1, 5, 2, INST_ARCH_AMD64 },
        { 1, 6, 0, INST_ARCH_X86 }, { 1, 6, 0, INST_ARCH_AMD64 },
        { 1, 6, 1, INST_ARCH_X86 }, { 1, 6, 1, INST_ARCH_AMD64 },
        { 1, 6, 2, INST_ARCH_X86 }, { 1, 6, 2, INST_ARCH_AMD64 },
        { 1, 6, 3, INST_ARCH_X86 }, { 1, 6, 3, INST_ARCH_AMD64 },
        { 1, 10, 0, INST_ARCH_X86 }, { 1, 10, 0, INST_ARCH_AMD64 },
        { 1, 10, 0, INST_ARCH_AMD64 + 1 }
    };
    static const struct {
        const char *Versions;
        unsigned long Systems;
    } row[] = {
        { "For Windows 98 SE.", SE },
        { "For Windows ME.", ME },
        { "For Windows ME.", ME },
        { "For Windows ME.", ME },
        { "For Windows 2000 through 10.", NT2K | XP_UP },
        { "For Windows 2000 through 10.", NT2K | XP_UP },
        { "For Windows XP through 7.", XP_TO_7 },
        { "For Windows 98 SE and ME.", SE | ME },
        { "For Windows 98 SE, ME and 2000 through 7.", SE | ME | NT2K | XP_TO_7 },
        { "For Windows 2000 x86.", NT2K },
        { "For Windows 95 and NT 3.1 through 4.0.", W95 | NT_OLD },
        { "For Windows 98 SE and ME.", SE | ME },
        { "For Windows 98 SE, ME, 2000 and XP x86.", SE | ME | NT2K | XP86 },
        { "For Windows 98 SE.", SE },
        { "For Windows 98 SE, ME and 2000 through Vista.", SE | ME | NT2K | XP86 | XP64 | VISTA },
        { "For Windows 98 SE, ME and 2000 through 10.", SE | ME | NT2K | XP_UP },
        { "For Windows 98 SE.", SE },
        { "For Windows 98 SE, ME, 2000 and XP, and 64-bit Vista and 7.",
          SE | ME | NT2K | XP86 | XP64 | VISTA64 | W7_64 },
        { "", SE | ME | NT2K | XP_UP },
    };
    int i;
    int j;
    CHECK_EQ(sizeof(row) / sizeof(row[0]), INST_FN_COUNT,
             "every function row has a version check");
    for (i = 0; i < (int)(sizeof(row) / sizeof(row[0])) && i < INST_FN_COUNT; i++) {
        const char *text = inst_fn_description(i);
        if (i == INST_FN_UAC1 || i == INST_FN_MIDI) {
            CHECK(text[0] == '\0', "internal rows have no description");
        } else {
            check_description(text, 2);
            CHECK(text != NULL && strstr(text, row[i].Versions) != NULL,
                  "the description names the checked versions");
        }
        for (j = 0; j < (int)(sizeof(systems) / sizeof(systems[0])); j++) {
            const int *v = systems[j];
            INST_ENV env = sys(v[0], v[1], v[2], v[3]);
            CHECK_EQ(inst_fn_for(i, &env), (row[i].Systems & (1UL << j)) != 0,
                     instFn[i].Id);
        }
    }
    CHECK(inst_eq(inst_fn_description(INST_FN_AUDIO),
          "USB audio playback and recording, and USB MIDI, for headsets, "
          "sound adapters, keyboards and controllers."),
          "the combined choice has the approved description");
    CHECK(!inst_fn_group_description(INST_TIER_TEST)[0], "test sets have no group description");
    check_description(instFnAllDescription, 2);
    for (i = INST_TIER_BASIC; i <= INST_TIER_MFR; i++) {
        check_description(inst_fn_group_description(i), 2);
    }
}

static int mw_value_covered(const char *name)
{
    int i;

    for (i = 0; i < instValueCount; i++) {
        if (instValues[i].Loc == INST_LOC_MW && inst_eq(instValues[i].Name, name)) {
            return 1;
        }
    }
    for (i = 0; i < instClassMwValueCount; i++) {
        if (inst_eq(instClassMwValues[i], name)) {
            return 1;
        }
    }
    return 0;
}

static void test_class_mw_values(void)
{
    static const struct {
        const char *Name;
        const char *Source;
    } rows[] = {
#include "class_mw_values.h"
        { NULL, NULL }
    };
    int i;

    CHECK(rows[0].Name != NULL, "the fixture supplies machine-wide AddReg rows");
    for (i = 0; rows[i].Name != NULL; i++) {
        int covered = mw_value_covered(rows[i].Name);
        CHECK(covered, "class INF machine-wide value must be removed on uninstall");
        if (!covered) {
            printf("  %s: %s\n", rows[i].Source, rows[i].Name);
        }
    }
}

/* Design record 0288: an older command line's game pad choice stops nothing,
 * on a system the row served or not. */
static void test_retired_pad_choice(void)
{
    char *args[] = { "setup", "/drv:rdcupad", "/nodrv:rdcupad", "/drv:rdcuas" };
    INST_ENV env;
    INST_OPTS opts;
    int blocked[INST_FN_COUNT];
    char line[200];
    int i;

    memset(&env, 0, sizeof(env));
    env.Nt = 1;
    env.Major = 5;
    env.Minor = 1;
    env.Arch = INST_ARCH_X86;
    for (i = 0; i < INST_FN_COUNT; i++) {
        blocked[i] = 1;
    }
    CHECK_EQ(inst_parse_args(3, args, &opts, line, sizeof(line)), 0, "parse the pad choices");
    CHECK_EQ(opts.ChoiceCount, 2, "both spellings are recorded");
    CHECK(inst_fn_validate(&opts, &env, blocked, line, sizeof(line)),
          "a game pad choice is taken where the package carries none");
    CHECK_EQ(opts.ChoiceCount, 0, "nothing after the check reads the choice");
    CHECK_EQ(inst_parse_args(3, args, &opts, line, sizeof(line)), 0, "parse again");
    env.Major = 6;
    env.Minor = 1;
    CHECK(inst_fn_validate(&opts, &env, blocked, line, sizeof(line)),
          "a game pad choice is taken where the row serves no system");
    blocked[INST_FN_UAS] = 0;
    CHECK_EQ(inst_parse_args(4, args, &opts, line, sizeof(line)), 0, "parse with a neighbour");
    env.Major = 5;
    CHECK(inst_fn_validate(&opts, &env, blocked, line, sizeof(line)) && opts.ChoiceCount == 1 &&
          strcmp(opts.Choice[0].Id, "rdcuas") == 0, "the choice beside them stays");
}

int main(void)
{
    RdcuHostNoDialogs();
    test_9x_addreg();
    test_selection_regressions();
    test_class_mw_values();
    test_retired_pad_choice();
    test_descriptions();
    test_serial_x64_members();
    CHECK(inst_text_lines(inst_page_text(INST_PT_CLASS), inst_page_cols(284)) <= 3,
          "the Function drivers heading fits three rows");
    {
    char got[200];
    char line[200];
    char svc[STK_NAME_CHARS];
    int ours;
    int i;
    int j;
    INST_ENV xp = sys(1, 5, 1, INST_ARCH_X86);
    INST_ENV se = sys(0, 4, 10, INST_ARCH_X86);
    INST_ENV me = sys(0, 4, 90, INST_ARCH_X86);
    const INST_CLS *cdc = row("rdcucdc.inf");
    const INST_CLS *flp9 = row("rdcuflp9.inf");
    const INST_CLS *ptpm = row("rdcuptpm.inf");
    const char *child[1];

    /* The table: 8.3 names, this project's prefix, ids, no name twice. */
    for (i = 0; i < INST_CLS_COUNT; i++) {
        CHECK(strlen(instCls[i].Inf) <= 12 &&
              strncmp(instCls[i].Inf, "rdcu", 4) == 0 &&
              strcmp(instCls[i].Inf + strlen(instCls[i].Inf) - 4,
                     ".inf") == 0, "an 8.3 INF name of this project's");
        CHECK(ids_of(&instCls[i]) >= 1 && ids_of(&instCls[i]) <= INST_CLS_IDS,
              "its ids");
        CHECK(inst_cls_carried(&instCls[i], instCls[i].Nt) &&
              !inst_cls_carried(&instCls[i], !instCls[i].Nt),
              "in its own family's folder alone");
        for (j = 0; j < i; j++) {
            CHECK(!inst_eq(instCls[i].Inf, instCls[j].Inf), "no name twice");
        }
    }

    /* The systems (design record 0012, section 11.3). */
    rows_for(se, got);
    CHECK(strcmp(got, "rdcuflp9.inf ") == 0, "98 SE");
    rows_for(sys(0, 4, 10, INST_ARCH_AMD64), got);
    CHECK(got[0] == '\0', "98 SE class rows exclude amd64");
    rows_for(sys(1, 5, 1, INST_ARCH_AMD64 + 1), got);
    CHECK(got[0] == '\0', "NT class rows exclude unsupported architectures");
    rows_for(me, got);
    CHECK(strcmp(got, "rdcuflpm.inf rdcuprnm.inf rdcuptpm.inf ") == 0, "ME");
    rows_for(sys(1, 5, 0, INST_ARCH_X86), got);
    CHECK(strcmp(got, "rdcuflpn.inf rdcucdc.inf ") == 0,
          "2000: no RNDIS INF");
    rows_for(xp, got);
    CHECK(strcmp(got, "rdcuflpn.inf rdcucdc.inf rdcurnds.inf ") == 0, "XP");
    rows_for(sys(1, 5, 2, INST_ARCH_AMD64), got);
    CHECK(strcmp(got, "rdcuflpn.inf rdcucdc.inf rdcurnds.inf ") == 0,
          "XP x64");
    rows_for(sys(1, 6, 1, INST_ARCH_AMD64), got);
    CHECK(strcmp(got, "rdcuflpn.inf rdcucdc.inf rdcurnds.inf ") == 0,
          "7 x64");
    rows_for(sys(1, 6, 2, INST_ARCH_X86), got);
    CHECK(strcmp(got, "rdcuflpn.inf rdcucdc.inf ") == 0, "8");
    rows_for(sys(1, 10, 0, INST_ARCH_X86), got);
    CHECK(strcmp(got, "rdcuflpn.inf rdcucdc.inf ") == 0, "10");

    /* The PTP camera INF (rdc-usb-function-drivers record 0045, section 4): ME
     * alone, in the 98-me family, copied to CLASS, no reading (nothing of
     * ME's binds the class id). */
    CHECK(ptpm != NULL, "rdcuptpm.inf in the table");
    CHECK(inst_cls_for(ptpm, &me) && !inst_cls_for(ptpm, &se) &&
          !inst_cls_for(ptpm, &xp), "rdcuptpm.inf: ME alone");
    CHECK(inst_cls_carried(ptpm, 0) && !inst_cls_carried(ptpm, 1),
          "rdcuptpm.inf: in the 98-me folder alone");
    CHECK_EQ(inst_cls_way(ptpm, &me, 1, 1, 0), INST_CLS_NOREADING,
             "rdcuptpm.inf: copied on ME, no reading");
    CHECK_EQ(inst_cls_way(ptpm, &se, 1, 1, 0), INST_CLS_OUT,
             "rdcuptpm.inf: not for 98 SE");
    CHECK_EQ(inst_cls_way(ptpm, &xp, 0, 0, 0), INST_CLS_OUT,
             "rdcuptpm.inf: not for XP");
    {
        INST_ENV w2k = sys(1, 5, 0, INST_ARCH_X86);

        CHECK_EQ(inst_cls_way(ptpm, &w2k, 0, 0, 0), INST_CLS_OUT,
                 "rdcuptpm.inf: not for 2000");
    }

    /* The way. */
    CHECK_EQ(inst_cls_way(flp9, &xp, 1, 1, 0), INST_CLS_OUT,
             "not for this system");
    CHECK_EQ(inst_cls_way(flp9, &se, 0, 1, 0), INST_CLS_NOPACK, "no files");
    CHECK_EQ(inst_cls_way(flp9, &se, 1, 0, 0), INST_CLS_NOPACK, "no child");
    CHECK_EQ(inst_cls_way(flp9, &se, 0, -1, -1), INST_CLS_NOPACK,
             "absent is the answer whatever could not be read");
    CHECK_EQ(inst_cls_way(flp9, &se, -1, 1, 0), INST_CLS_UNREAD,
             "files not read");
    CHECK_EQ(inst_cls_way(flp9, &se, 1, -1, 0), INST_CLS_UNREAD,
             "child not read");
    CHECK_EQ(inst_cls_way(flp9, &se, 1, 1, 0), INST_CLS_NOREADING, "pack");
    CHECK_EQ(inst_cls_way(flp9, &se, 1, 1, 1), INST_CLS_SERVED,
             "pack, and a driver");
    CHECK_EQ(inst_cls_way(cdc, &xp, 0, 0, 1), INST_CLS_SERVED, "served");
    CHECK_EQ(inst_cls_way(cdc, &xp, 0, 0, -1), INST_CLS_UNREAD, "unread");
    CHECK_EQ(inst_cls_way(cdc, &xp, 0, 0, 0), INST_CLS_NOREADING,
             "nothing serves the kind and no reading: copied only");
    CHECK(!inst_cls_copied(INST_CLS_OUT) && !inst_cls_copied(INST_CLS_NOPACK),
          "left out");
    CHECK(inst_cls_copied(INST_CLS_SERVED) &&
          inst_cls_copied(INST_CLS_UNREAD) &&
          inst_cls_copied(INST_CLS_NOREADING) &&
          inst_cls_copied(INST_CLS_STAGE), "copied");

    /* The third way (design record 0012, section 11.12; questions 1272 to
     * 1275): no row names a passing reading yet, so none goes it. */
    for (i = 0; i < INST_CLS_COUNT; i++) {
        CHECK(instCls[i].ReadMin == 0 && instCls[i].ReadMax == 0,
              "no reading named");
        CHECK(!inst_cls_read(&instCls[i], &xp) &&
              !inst_cls_read(&instCls[i], &se) &&
              !inst_cls_read(&instCls[i], &me), "so none read");
        CHECK(inst_cls_way(&instCls[i], instCls[i].Nt ? &xp : &me, 1, 1, 0) !=
              INST_CLS_STAGE, "and none staged");
    }
    {
        INST_CLS r = *cdc;
        INST_CLS m = *row("rdcuflpm.inf");
        INST_ENV w2k = sys(1, 5, 0, INST_ARCH_X86);
        INST_ENV w7 = sys(1, 6, 1, INST_ARCH_AMD64);

        r.ReadMin = 5 * 256 + 1;
        r.ReadMax = 5 * 256 + 2;
        CHECK(inst_cls_read(&r, &xp), "read on XP");
        CHECK(!inst_cls_read(&r, &w2k) && !inst_cls_read(&r, &w7),
              "not on 2000 or 7");
        CHECK_EQ(inst_cls_way(&r, &xp, 0, 0, 0), INST_CLS_STAGE,
                 "nothing serves the kind and a reading: the third way");
        CHECK_EQ(inst_cls_way(&r, &xp, 0, 0, 1), INST_CLS_SERVED,
                 "a driver serves it: copied only");
        CHECK_EQ(inst_cls_way(&r, &xp, 0, 0, -1), INST_CLS_UNREAD,
                 "not read whole: copied only");
        CHECK_EQ(inst_cls_way(&r, &w2k, 0, 0, 0), INST_CLS_NOREADING,
                 "no reading on this system: copied only");
        CHECK_EQ(inst_cls_way(&r, &se, 0, 0, 0), INST_CLS_OUT,
                 "another family's: left out");
        m.ReadMin = 4 * 256 + 90;
        m.ReadMax = 4 * 256 + 90;
        CHECK(inst_cls_read(&m, &me), "a 98 row read on ME");
        CHECK_EQ(inst_cls_way(&m, &me, 0, 0, 0), INST_CLS_NOREADING,
                 "98 SE and ME never go the third way (question 1274)");
        inst_cls_line(&r, INST_CLS_STAGE, "", line, sizeof(line));
        CHECK(strcmp(line, "rdcucdc.inf: copied, staged and installed (no "
                     "driver here serves it)") == 0, "its line");
    }
    CHECK(inst_cls_keep_staged(INST_CLS_STAGE) &&
          !inst_cls_keep_staged(INST_CLS_NOREADING) &&
          !inst_cls_keep_staged(INST_CLS_SERVED) &&
          !inst_cls_keep_staged(INST_CLS_UNREAD) &&
          !inst_cls_keep_staged(INST_CLS_OUT) &&
          !inst_cls_keep_staged(-1),
          "a staged copy stays only where the row goes the third way again");
    CHECK(inst_cls_oem_name("C:\\WINDOWS\\INF\\oem12.inf", got, sizeof(got)) &&
          strcmp(got, "oem12.inf") == 0, "the staged name, from its path");
    CHECK(inst_cls_oem_name("OEM7.INF", got, sizeof(got)) &&
          strcmp(got, "OEM7.INF") == 0, "any case");
    CHECK(!inst_cls_oem_name("C:\\WINDOWS\\INF\\oem.inf", got, sizeof(got)) &&
          got[0] == '\0', "no number");
    CHECK(!inst_cls_oem_name("oem1x.inf", got, sizeof(got)) &&
          !inst_cls_oem_name("rdcucdc.inf", got, sizeof(got)) &&
          !inst_cls_oem_name("oem12.pnf", got, sizeof(got)) &&
          !inst_cls_oem_name("xyz12.inf", got, sizeof(got)) &&
          !inst_cls_oem_name("", got, sizeof(got)) &&
          !inst_cls_oem_name(NULL, got, sizeof(got)), "no oemNN.inf");
    CHECK(!inst_cls_oem_name("oem12.inf", got, 9) &&
          inst_cls_oem_name("oem12.inf", got, 10), "within cap");

    /* The lines listed for the class drivers (roadmap question 30). */
    inst_cls_line(cdc, INST_CLS_OUT, "", line, sizeof(line));
    CHECK(line[0] == '\0', "no line for another system's");
    inst_cls_line(flp9, INST_CLS_NOPACK, "", line, sizeof(line));
    CHECK(strcmp(line, "rdcuflp9.inf: left out, no USB storage driver for it "
                 "here") == 0, "left out");
    inst_cls_line(cdc, INST_CLS_SERVED, "mdmcpq.inf", line, sizeof(line));
    CHECK(strcmp(line, "rdcucdc.inf: copied, not installed (mdmcpq.inf has a "
                 "driver)") == 0, "served");
    inst_cls_line(cdc, INST_CLS_NOREADING, "", line, sizeof(line));
    CHECK(strcmp(line, "rdcucdc.inf: copied only: no passing reading for this system") == 0,
          "copy-only plan explains the reading gate");

    /* This project's own INF is no driver already there. */
    CHECK(inst_cls_ours(oursInf), "ours, by a %token%");
    CHECK(!inst_cls_ours(msInf), "another's");
    CHECK(!inst_cls_ours("[Strings]\r\nProvider=\"Retro Driver "
                         "Consortium\"\r\n"), "no [Version]");

    /* Which INFs are read at all. */
    CHECK(inst_cls_may(msInf) && inst_cls_may(child9x) &&
          inst_cls_may("x=y,usb\\CLASS_08&SUBCLASS_04&PROT_00"),
          "may name an id, any case");
    CHECK(inst_cls_may("[M]\r\n%D%=I,USB\\X,%Id%\r\n[Strings]\r\n"
                       "Id=\"USB\\Class_08&\"\r\n") == 0,
          "a token whose string is no id of these");
    CHECK(inst_cls_may("[M]\r\n%D%=I,C:%12%\\x,%A%%B%\r\n[Strings]\r\n"
                       "A=\"USBSTOR\\GenS\"\r\nB=\"floppy\"\r\n"),
          "an id built from two tokens, after a folder's number");
    CHECK(inst_cls_may("[M]\r\n%D%=I,USBSTOR\\GenS%12345%\r\n[Strings]\r\n"
                       "12345=\"floppy\"\r\n"),
          "a number [Strings] defines is a string");
    CHECK(!inst_cls_may("[M]\r\n%D%=I,USBSTOR\\GenS%12345%\r\n[Strings]\r\n"
                        "12346=\"floppy\"\r\n"),
          "one it does not is a folder's");
    CHECK(!inst_cls_may("%D%=%I%\r\na,%b%\r\nServiceBinary=x,%12%\\x\r\n"),
          "a token that can be no id");
    CHECK_EQ(inst_stk_inf_ids(splitId, &xp, cdc->Ids, ids_of(cdc), NULL,
                              NULL, svc, sizeof(svc), &ours), STK_INF_DRIVER,
             "and the reading expands it");
    CHECK(inst_cls_may(splitId), "so it is read");

    /* The folder. */
    CHECK_EQ(inst_cls_dir(0x10, 0), INST_CLS_D_FOLDER, "a folder");
    CHECK_EQ(inst_cls_dir(0x11, 0), INST_CLS_D_FOLDER, "read-only");
    CHECK_EQ(inst_cls_dir(0x410, 0), INST_CLS_D_FOREIGN, "a reparse point");
    CHECK_EQ(inst_cls_dir(0x20, 0), INST_CLS_D_FOREIGN, "a file");
    CHECK_EQ(inst_cls_dir(0xFFFFFFFFUL, 2), INST_CLS_D_ABSENT, "absent");
    CHECK_EQ(inst_cls_dir(0xFFFFFFFFUL, 3), INST_CLS_D_ABSENT, "no path");
    CHECK_EQ(inst_cls_dir(0xFFFFFFFFUL, 5), INST_CLS_D_UNREAD,
             "access denied is not absence");
    CHECK(!inst_cls_may(ehciOnly) && !inst_cls_may("") &&
          !inst_cls_may("subclass GenSflopp"), "names none");
    for (i = 0; i < INST_CLS_COUNT; i++) {
        for (j = 0; instCls[i].Ids[j] != NULL; j++) {
            CHECK(inst_cls_may(instCls[i].Ids[j]), "every id of the table");
        }
    }
    CHECK(inst_cls_may(INST_CLS_CHILD), "the child's");
    CHECK(inst_cls_may("x=y,USB\\Class_08&%Parts%&Prot_50"),
          "BOT protocol survives a split class id");
    for (i = 0; i < INST_STOR_BULK_IDS; i++) {
        CHECK(inst_cls_may(instStorBulkIds[i]), "every BOT model reaches the reader");
    }

    /* A bare driver path and a name-only model establish no service. */
    CHECK_EQ(inst_stk_inf_ids("[SourceDisksFiles]\r\nusbstor.sys=1\r\n",
                              &me, instStorBulkIds, INST_STOR_BULK_IDS,
                              NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_NONE, "binary name without INF models does not serve BOT");
    CHECK_EQ(inst_stk_inf_ids("[Manufacturer]\r\nM=M\r\n[M]\r\n"
                              "D=Bulk,USB\\Class_08&SubClass_06&Prot_50\r\n"
                              "[Bulk]\r\n",
                              &me, instStorBulkIds, INST_STOR_BULK_IDS,
                              NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_NAMES, "9x model without effective install is name-only");

    /* The INF reading by ids. */
    CHECK(inst_cls_may(bulk9x), "ME storage INF reaches the reader");
    CHECK_EQ(inst_stk_inf_ids(bulk9x, &me, instStorBulkIds, INST_STOR_BULK_IDS,
                              NULL, NULL, svc, sizeof(svc), &ours),
             STK_INF_DRIVER, "ME storage INF serves BOT");
    CHECK_EQ(inst_stk_inf_ids(msInf, &xp, cdc->Ids, ids_of(cdc), NULL, NULL,
                              svc, sizeof(svc), &ours), STK_INF_DRIVER,
             "an INF that names a kind's id with a service");
    CHECK(strcmp(svc, "usbser") == 0, "its service, not another model's");
    CHECK_EQ(inst_stk_inf_ids(ehciOnly, &xp, cdc->Ids, ids_of(cdc), NULL,
                              NULL, svc, sizeof(svc), &ours), STK_INF_NONE,
             "an EHCI controller's INF is no class driver's");
    CHECK_EQ(inst_stk_inf_ids(nameOnly, &xp, cdc->Ids, ids_of(cdc), NULL,
                              NULL, svc, sizeof(svc), &ours), STK_INF_NAMES,
             "a name alone");
    CHECK_EQ(inst_stk_ehci_inf(ehciOnly, &xp, cdc->Ids, ids_of(cdc), NULL,
                               NULL, svc, sizeof(svc), &ours),
             STK_INF_DRIVER, "the EHCI reading still takes the class id");
    child[0] = INST_CLS_CHILD;
    CHECK_EQ(inst_stk_inf_ids(child9x, &se, child, 1, NULL, NULL, svc,
                              sizeof(svc), &ours), STK_INF_DRIVER,
             "the floppy child's binding");
    CHECK_EQ(inst_stk_inf_ids(child9x, &se, flp9->Ids, ids_of(flp9), NULL,
                              NULL, svc, sizeof(svc), &ours), STK_INF_NONE,
             "and no UFI floppy's");

    /* A folder left as it is, said once. */
    line[0] = '\0';
    CHECK(inst_cls_once(line, sizeof(line), "C:\\RDCUSB\\CLASS"), "said");
    CHECK(!inst_cls_once(line, sizeof(line), "C:\\RDCUSB\\CLASS") &&
          !inst_cls_once(line, sizeof(line), "c:\\rdcusb\\class"),
          "not again, in any case");
    CHECK(inst_cls_once(line, sizeof(line), "C:\\RDC2\\CLASS") &&
          inst_cls_once(line, sizeof(line), "C:\\RDCUSB\\CLASS"),
          "another folder's is");

    /* The test set (section 11.10). */
    CHECK(inst_tst_for(&instTst[0], &se) && !inst_tst_for(&instTst[0], &me) &&
          !inst_tst_for(&instTst[0], &xp), "uac1: 98 SE alone");
    CHECK(inst_tst_carried(&instTst[0], 0) && !inst_tst_carried(&instTst[0], 1),
          "in the 98 SE and ME package");
    CHECK(strncmp(instTst[0].Rel, INST_TST_DIR "\\", 5) == 0 &&
          strcmp(instTst[0].Rel + 5, instTst[0].Dir) == 0 &&
          strcmp(instTst[0].Pkg, "USBDRV\\test\\uac1\\98-me") == 0,
          "apart from the family folders");
    for (i = 0; i < INST_TST_FILES; i++) {
        CHECK(strlen(instTst[0].File[i]) <= 12, "8.3");
    }

    /* The bridges (design record 0063, sections 2 and 7; questions 1473 to
     * 1475 and 1631 to 1633): each staged on 98 first edition, 98 SE and
     * ME and not for 2000 and later; on 95 the storage bridge not served,
     * the UAS bridge not for it. */
    {
        INST_ENV fe = sys(0, 4, 10, INST_ARCH_X86);
        INST_ENV w95 = sys(0, 4, 0, INST_ARCH_X86);
        INST_ENV w2k = sys(1, 5, 0, INST_ARCH_X86);
        INST_ENV w81 = sys(1, 6, 3, INST_ARCH_AMD64);
        const INST_PDR *ms = &instPdr[0];
        const INST_PDR *ua = &instPdr[1];
        int k;
        int j;

        CHECK(INST_PDR_COUNT == 2 && INST_PDR_FILES == 2,
              "two bridges, two files each");
        CHECK(strcmp(ms->Inf, "rdcumsio.inf") == 0 &&
              strcmp(ms->Pdr, "rdcumsio.pdr") == 0 &&
              strcmp(ms->What, "storage bridge") == 0 && ms->On95 == 1,
              "the storage bridge first, as it was");
        CHECK(strcmp(ua->Inf, "rdcuasio.inf") == 0 &&
              strcmp(ua->Pdr, "rdcuasio.pdr") == 0 &&
              strcmp(ua->What, "UAS bridge") == 0 && ua->On95 == 0,
              "the UAS bridge: record 0047's names, not for 95");
        for (k = 0; k < INST_PDR_COUNT; k++) {
            const INST_PDR *p = &instPdr[k];
            size_t ni = strlen(p->Inf);
            size_t np = strlen(p->Pdr);

            CHECK(ni <= 12 && np <= 12 && ni > 4 && np > 4 &&
                  strncmp(p->Inf, "rdcu", 4) == 0 &&
                  strncmp(p->Pdr, "rdcu", 4) == 0,
                  "8.3 names of this project's");
            CHECK(strcmp(p->Inf + ni - 4, ".inf") == 0 &&
                  strcmp(p->Pdr + np - 4, ".pdr") == 0 && ni == np &&
                  strncmp(p->Inf, p->Pdr, ni - 4) == 0,
                  "an INF and a port driver of one name, so the engine's "
                  ".OLD, .NEW and marker names are the row's own");
            CHECK_EQ(inst_pdr_way(p, &se), INST_PDR_STAGE, "98 SE staged");
            CHECK_EQ(inst_pdr_way(p, &fe), INST_PDR_STAGE,
                     "98 first edition staged");
            CHECK_EQ(inst_pdr_way(p, &me), INST_PDR_STAGE, "ME staged");
            CHECK_EQ(inst_pdr_way(p, &w2k), INST_PDR_OUT, "2000 not");
            CHECK_EQ(inst_pdr_way(p, &xp), INST_PDR_OUT, "XP not");
            CHECK_EQ(inst_pdr_way(p, &w81), INST_PDR_OUT, "8.1 x64 not");
            inst_pdr_line(p, INST_PDR_OUT, line, sizeof(line));
            CHECK(line[0] == '\0', "no line for another system's");
            for (j = 0; j < k; j++) {
                CHECK(strncmp(p->Pdr, instPdr[j].Pdr, np - 4) != 0 ||
                      strlen(instPdr[j].Pdr) != np,
                      "no two bridges of one name: their transactions apart");
            }
        }
        CHECK_EQ(inst_pdr_way(ms, &w95), INST_PDR_95,
                 "storage bridge: 95 not served (class task 5.3)");
        CHECK_EQ(inst_pdr_way(ua, &w95), INST_PDR_OUT,
                 "UAS bridge: not for 95, its image's INF is for 98 and later");
        inst_pdr_line(ms, INST_PDR_STAGE, line, sizeof(line));
        CHECK(strcmp(line, "rdcumsio.pdr copied to SYSTEM\\IOSUBSYS, "
                     "rdcumsio.inf to the INF folder") == 0, "its line");
        CHECK(2 + strlen(line) <= INST_COLUMNS,
              "its line within the console's width with its indent");
        inst_pdr_line(ms, INST_PDR_95, line, sizeof(line));
        CHECK(strcmp(line, "rdcumsio.inf and rdcumsio.pdr: not served (95's "
                     "upper side is class task 5.3)") == 0, "95's line");
        CHECK(2 + strlen(line) <= INST_COLUMNS,
              "95's line within the console's width with its indent");
        inst_pdr_line(ua, INST_PDR_STAGE, line, sizeof(line));
        CHECK(strcmp(line, "rdcuasio.pdr copied to SYSTEM\\IOSUBSYS, "
                     "rdcuasio.inf to the INF folder") == 0,
              "the UAS bridge's line");
        CHECK(2 + strlen(line) <= INST_COLUMNS,
              "the UAS bridge's line within the console's width with its indent");
        inst_pdr_line(ua, inst_pdr_way(ua, &w95), line, sizeof(line));
        CHECK(line[0] == '\0', "no UAS bridge line on 95");
    }

    /* The records past those the uninstall holds (design record 0012,
     * section 11.12). */
    CHECK_EQ(inst_cls_enum_more(0UL), INST_CLS_ENUM_MORE,
             "ERROR_SUCCESS: another record");
    CHECK_EQ(inst_cls_enum_more(234UL), INST_CLS_ENUM_MORE,
             "ERROR_MORE_DATA: another record, too long to read");
    CHECK_EQ(inst_cls_enum_more(259UL), INST_CLS_ENUM_END,
             "ERROR_NO_MORE_ITEMS: none");
    CHECK_EQ(inst_cls_enum_more(5UL), INST_CLS_ENUM_ERROR,
             "access denied is an error, not another record");
    CHECK_EQ(inst_cls_enum_more(2UL), INST_CLS_ENUM_ERROR,
             "nor is any other answer");
    test_selection();
    test_audio_choices();
    engine_probe();
    engine_unstage_2000();
    test_stor_front();
    test_mfr();

    {
        static const char *const retired[] = {
            "/wdmfree", "/wdmfree:copy", "/wdmfree:stage=audio/midi",
            "/wdmfree:trust", "/wdmnonfree", "/wdmnonfree:copy",
            "/free", "/nonfree", "/WDMNONFREE:stage=serial/chip",
            "/ext", "/noext", "-ext", "-noext"
        };
        static const char *const external[] = {
            "/drv:serial/chip", "/nodrv:serial/chip",
            "-drv:serial/chip", "-nodrv:serial/chip"
        };
        INST_OPTS o;
        char err[300];
        char *args[2];
        int k;
        args[0] = "installer";
        for (k = 0; k < (int)(sizeof(retired) / sizeof(retired[0])); k++) {
            args[1] = (char *)retired[k];
            CHECK(inst_parse_args(2, args, &o, err, sizeof(err)) != 0,
                  "retired set switch is refused");
            CHECK(strstr(err, "Old driver-set switches are retired") != NULL,
                  "retired switch gets the driver-set refusal");
        }
        for (k = 0; k < (int)(sizeof(external) / sizeof(external[0])); k++) {
            args[1] = (char *)external[k];
            CHECK(inst_parse_args(2, args, &o, err, sizeof(err)) != 0 &&
                  strstr(err, "invalid driver choice: ") == err &&
                  strstr(err, external[k]) != NULL && o.ChoiceCount == 0,
                  "external driver ID is rejected before any choice is recorded");
        }
    }

    printf("test_cls: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
