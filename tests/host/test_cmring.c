/* test_cmring.c - the value 2 of RdcUsbCmRingInterrupt in the installer's
 * and the USB Tree's rows (design record 0017, follow-up F4, section 12
 * step 9; design record 0009, Q6): Setup's /set takes 0 to 2 on 2000 and
 * later and 0 and 1 on 98 SE and ME, where a stored 2 is shown as the
 * drivers read it there (polled); the Tree accepts, shows and offers 2 on
 * 2000 and later as it does 0 and 1, and reads a stored 2 as polled on 98
 * SE and ME alone. This project's own suite, not one of xHCI98's: xHCI98's
 * test_inst and test_trset, which hold these rows there, have not arrived
 * (src/installer/README.md, src/tree/README.md). */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../tree/rdcu_tr_set.h"

static int has(const char *s, const char *what)
{
    return strstr(s, what) != NULL;
}

static void env_set(INST_ENV *e, int nt, INST_U32 major, INST_U32 minor)
{
    memset(e, 0, sizeof(*e));
    e->Nt = nt;
    e->Major = major;
    e->Minor = minor;
    e->Arch = INST_ARCH_X86;
    e->AnyXhci = 1;
    e->CmNhi = 1;
}

static void tenv_set(TRS_ENV *e, int nt, INST_U32 major, INST_U32 minor)
{
    memset(e, 0, sizeof(*e));
    env_set(&e->Inst, nt, major, minor);
    e->Pfw = nt ? 0 : 1;
}

/* The values of trs_choices as a mask. */
static INST_U32 choice_mask(const TRS_ROW *r, const TRS_ENV *e, int adv)
{
    INST_U32 vals[32];
    INST_U32 m = 0;
    int n;
    int k;

    n = trs_choices(r, e, adv, vals, 32);
    for (k = 0; k < n; k++) {
        if (vals[k] < 32UL) {
            m |= 1UL << vals[k];
        }
    }
    return m;
}

typedef struct SYS { int Nt; INST_U32 Major; INST_U32 Minor; const char *Name; } SYS;

static const SYS ntSystems[] = {
    { 1, 5, 0, "2000" },
    { 1, 5, 1, "XP" },
    { 1, 5, 2, "XP x64" },
    { 1, 6, 0, "Vista" },
    { 1, 6, 1, "7" },
    { 1, 10, 0, "10" }
};

static const SYS nineSystems[] = {
    { 0, 4, 10, "98 SE" },
    { 0, 4, 90, "ME" }
};

int main(void)
{
    RdcuHostNoDialogs();
    {
    INST_ENV env;
    TRS_ENV tenv;
    const INST_VALUE *v;
    const TRS_ROW *r;
    int idx;
    int how;
    int ok;
    unsigned s;
    INST_U32 e;
    char text[512];
    char what[160];
    const char *why;

    /* Setup's row. */
    idx = inst_value_find("RdcUsbCmRingInterrupt");
    CHECK(idx >= 0, "installer: the row is there");
    if (idx < 0) {
        printf("test_cmring: %d checks, %d failures\n", checks, failures);
        return 1;
    }
    v = &instValues[idx];
    CHECK_EQ(v->Settable, 0x7UL, "installer: /set takes 0, 1 and 2");
    CHECK_EQ(v->Asked, 0UL, "installer: never asked");
    CHECK(v->Choice[2] != NULL && strcmp(v->Choice[2], "yes, by message") == 0,
          "installer: the words of 2");
    CHECK(v->Choice[3] == NULL, "installer: no fourth choice");
    CHECK(v->Caution != NULL && has(v->Caution, "2 (2000 and later) does the "
                                    "same by a message"),
          "installer: the caution names 2");
    CHECK_EQ(v->CautionMask, 0x6UL, "installer: the caution is about 1 and 2");

    for (s = 0; s < sizeof(ntSystems) / sizeof(ntSystems[0]); s++) {
        env_set(&env, ntSystems[s].Nt, ntSystems[s].Major, ntSystems[s].Minor);
        sprintf(what, "installer, %s: /set takes 0 to 2", ntSystems[s].Name);
        CHECK_EQ(inst_value_set_mask(idx, &env), 0x7UL, what);
        sprintf(what, "installer, %s: 2 allowed", ntSystems[s].Name);
        CHECK(inst_value_allowed(idx, &env, 2UL), what);
        sprintf(what, "installer, %s: 3 refused", ntSystems[s].Name);
        CHECK(!inst_value_allowed(idx, &env, 3UL), what);
        sprintf(what, "installer, %s: nothing left out", ntSystems[s].Name);
        CHECK_EQ(inst_value_nine_unoffered(v, &env), 0UL, what);
        text[0] = '\0';
        sprintf(what, "installer, %s: a stored 2 shown as itself", ntSystems[s].Name);
        CHECK(!inst_value_nine_text(v, &env, 2UL, text, sizeof(text)) &&
              text[0] == '\0', what);
        sprintf(what, "installer, %s: never asked", ntSystems[s].Name);
        CHECK_EQ(inst_value_asked_mask(idx, &env), 0UL, what);
    }
    for (s = 0; s < sizeof(nineSystems) / sizeof(nineSystems[0]); s++) {
        env_set(&env, nineSystems[s].Nt, nineSystems[s].Major, nineSystems[s].Minor);
        sprintf(what, "installer, %s: /set takes 0 and 1", nineSystems[s].Name);
        CHECK_EQ(inst_value_set_mask(idx, &env), 0x3UL, what);
        sprintf(what, "installer, %s: 2 refused", nineSystems[s].Name);
        CHECK(!inst_value_allowed(idx, &env, 2UL), what);
        sprintf(what, "installer, %s: 1 allowed", nineSystems[s].Name);
        CHECK(inst_value_allowed(idx, &env, 1UL), what);
        sprintf(what, "installer, %s: 2 is the one left out", nineSystems[s].Name);
        CHECK_EQ(inst_value_nine_unoffered(v, &env), 0x4UL, what);
        text[0] = '\0';
        sprintf(what, "installer, %s: a stored 2 shown as polled", nineSystems[s].Name);
        CHECK(inst_value_nine_text(v, &env, 2UL, text, sizeof(text)) &&
              has(text, "2 (the driver uses its default, 0 - "), what);
        text[0] = '\0';
        sprintf(what, "installer, %s: a stored 1 shown as itself", nineSystems[s].Name);
        CHECK(!inst_value_nine_text(v, &env, 1UL, text, sizeof(text)), what);
    }
    /* Without a system, the table's own. */
    CHECK_EQ(inst_value_nine_unoffered(v, NULL), 0UL, "installer: no system, nothing left out");

    /* The Tree's row. */
    r = trs_row_find("RdcUsbCmRingInterrupt");
    CHECK(r != NULL, "Tree: the row is there");
    if (r == NULL) {
        printf("test_cmring: %d checks, %d failures\n", checks, failures);
        return failures != 0;
    }
    CHECK(trs_value(r) == v, "Tree: the row is Setup's");
    CHECK_EQ(r->Accept, 0x7UL, "Tree: the driver takes 0, 1 and 2");
    CHECK_EQ(r->AbsentDef, 0UL, "Tree: 0 when none is set");
    CHECK_EQ(r->InstallDef, 0UL, "Tree: the INFs write 0");

    trs_value_text(r, 2UL, text, sizeof(text));
    CHECK(strcmp(text, "2 - yes, by message") == 0, "Tree: the text of 2");
    trs_value_text(r, 1UL, text, sizeof(text));
    CHECK(strcmp(text, "1 - yes") == 0, "Tree: the text of 1");

    /* 2000 and later: a stored 2 is run as 2. */
    trs_set_nine(0);
    e = trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how);
    CHECK_EQ(e, 2UL, "Tree, NT: a stored 2 runs as 2");
    CHECK_EQ(how, TRS_HOW_AS_SET, "Tree, NT: a stored 2 as set");
    e = trs_effective(r, 1, 1UL, TRS_NO_HOLD, &how);
    CHECK(e == 1UL && how == TRS_HOW_AS_SET, "Tree, NT: a stored 1 as set");
    e = trs_effective(r, 1, 3UL, TRS_NO_HOLD, &how);
    CHECK(e == 0UL && how == TRS_HOW_DEFAULT, "Tree, NT: a stored 3 is the default");
    e = trs_effective(r, 0, 0UL, TRS_NO_HOLD, &how);
    CHECK(e == 0UL && how == TRS_HOW_DEFAULT, "Tree, NT: none set is the default");

    for (s = 0; s < sizeof(ntSystems) / sizeof(ntSystems[0]); s++) {
        tenv_set(&tenv, ntSystems[s].Nt, ntSystems[s].Major, ntSystems[s].Minor);
        trs_set_system(&tenv.Inst);
        sprintf(what, "Tree, %s: the row is shown", ntSystems[s].Name);
        CHECK_EQ(trs_state(r, &tenv), TRS_SHOW, what);
        sprintf(what, "Tree, %s: offers 0, 1 and 2", ntSystems[s].Name);
        CHECK_EQ(choice_mask(r, &tenv, 0), 0x7UL, what);
        sprintf(what, "Tree, %s: offers 0, 1 and 2 with advanced", ntSystems[s].Name);
        CHECK_EQ(choice_mask(r, &tenv, 1), 0x7UL, what);
        why = NULL;
        ok = trs_parse(r, &tenv, "2", text, sizeof(text), &why);
        sprintf(what, "Tree, %s: /set takes 2", ntSystems[s].Name);
        CHECK(ok && strcmp(text, "2") == 0, what);
        ok = trs_parse(r, &tenv, "3", text, sizeof(text), &why);
        sprintf(what, "Tree, %s: /set refuses 3", ntSystems[s].Name);
        CHECK(!ok, what);
    }

    /* 98 SE and ME: a stored 2 polls, as the drivers read it there; the Tree
     * neither offers nor takes it. */
    trs_set_nine(1);
    e = trs_effective(r, 1, 2UL, TRS_NO_HOLD, &how);
    CHECK(e == 0UL && how == TRS_HOW_DEFAULT, "Tree, 98 SE and ME: a stored 2 polls");
    e = trs_effective(r, 1, 1UL, TRS_NO_HOLD, &how);
    CHECK(e == 1UL && how == TRS_HOW_AS_SET, "Tree, 98 SE and ME: a stored 1 as set");
    for (s = 0; s < sizeof(nineSystems) / sizeof(nineSystems[0]); s++) {
        tenv_set(&tenv, nineSystems[s].Nt, nineSystems[s].Major, nineSystems[s].Minor);
        trs_set_system(&tenv.Inst);
        sprintf(what, "Tree, %s: offers 0 and 1", nineSystems[s].Name);
        CHECK_EQ(choice_mask(r, &tenv, 1), 0x3UL, what);
        why = NULL;
        ok = trs_parse(r, &tenv, "2", text, sizeof(text), &why);
        sprintf(what, "Tree, %s: /set refuses 2", nineSystems[s].Name);
        CHECK(!ok, what);
        ok = trs_parse(r, &tenv, "1", text, sizeof(text), &why);
        sprintf(what, "Tree, %s: /set takes 1", nineSystems[s].Name);
        CHECK(ok, what);
    }
    trs_set_nine(0);

    /* The reading the Settings window shows for a stored 2. */
    {
        TRS_RAW raw;
        memset(&raw, 0, sizeof(raw));
        raw.State = TRS_RAW_DWORD;
        raw.Value = 2UL;
        trs_raw_text(r, &raw, text, sizeof(text));
        CHECK(has(text, "2") && has(text, "by message"),
              "Tree, NT: a stored 2 read as 2, by message");
        trs_set_nine(1);
        trs_raw_text(r, &raw, text, sizeof(text));
        CHECK(!has(text, "by message"), "Tree, 98 SE and ME: a stored 2 not read as by message");
        trs_set_nine(0);
    }

    printf("test_cmring: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
