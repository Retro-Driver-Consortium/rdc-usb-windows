/*
 * test_platxhci.c - rdcuxhci.sys's uses of the kernel outside
 * rdcu_hcd_ctl.c (test_platctl's), as design record 0025, section 9.4,
 * converts them: each site read from the source as it stands (the suite's
 * stage, ..\wdm; tests\run-host-tests.ps1) and held to the question it now
 * asks, RdcuPlatIsNt or RdcuPlatIsVmm, so that the side an unsure answer
 * would take is the one the record names; no use of WDM 1.10 left in those
 * files; each thread's end and join paired as question 1334 pairs the
 * controller thread's (the chained end wherever no reference of the
 * thread's object was taken, and the join on the object only when it was);
 * and DriverEntry's refusal of an unsure answer (question 1707), right
 * after the facts are read and before anything is held.
 *
 * The text is read with comments, spaces, tabs, CRs and LFs taken out, so
 * a check does not depend on how a line is broken or commented. C89, the
 * host build's dialect.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_harness.h"

/* The file's bytes with block and line comments, spaces, tabs, CRs and LFs
   taken out, NUL-ended, a string literal's bytes kept as they are; NULL
   when it cannot be read. */
static char *slurp_code(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *raw;
    char *b;
    long n;
    size_t got;
    size_t i;
    size_t o = 0;
    int in_str = 0;

    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0L, SEEK_END);
    n = ftell(f);
    fseek(f, 0L, SEEK_SET);
    raw = (char *)malloc((size_t)n + 1);
    b = (char *)malloc((size_t)n + 1);
    if (raw == NULL || b == NULL) {
        free(raw);
        free(b);
        fclose(f);
        return NULL;
    }
    got = fread(raw, 1, (size_t)n, f);
    raw[got] = '\0';
    fclose(f);
    for (i = 0; i < got; i++) {
        char c = raw[i];

        if (in_str) {
            b[o++] = c;
            if (c == '\\' && i + 1 < got) {
                b[o++] = raw[++i];
            } else if (c == '"') {
                in_str = 0;
            }
            continue;
        }
        if (c == '"') {
            in_str = 1;
            b[o++] = c;
            continue;
        }
        if (c == '/' && i + 1 < got && raw[i + 1] == '*') {
            i += 2;
            while (i + 1 < got && !(raw[i] == '*' && raw[i + 1] == '/')) {
                i++;
            }
            i++;
            continue;
        }
        if (c == '/' && i + 1 < got && raw[i + 1] == '/') {
            while (i < got && raw[i] != '\n') {
                i++;
            }
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        b[o++] = c;
    }
    b[o] = '\0';
    free(raw);
    return b;
}

static int count_of(const char *text, const char *what)
{
    int n = 0;
    const char *p = text;
    size_t l = strlen(what);

    while ((p = strstr(p, what)) != NULL) {
        n++;
        p += l;
    }
    return n;
}

/* One site: its text found exactly once. */
static void site(const char *code, const char *text, const char *what)
{
    check_eq_impl((check_eq_t)count_of(code, text), (check_eq_t)1, what, __FILE__, __LINE__);
}

/* A file read, or a failure that names it. */
static char *load(const char *name)
{
    char path[64];
    char *code;

    sprintf(path, "../wdm/%s", name);
    code = slurp_code(path);
    check_impl(code != NULL, name, __FILE__, __LINE__);
    return code;
}

/* No use of WDM 1.10 left in a converted file. */
static void none_left(const char *code, const char *what)
{
    check_eq_impl((check_eq_t)count_of(code, "IoIsWdmVersionAvailable(1,0x10)"),
                  (check_eq_t)0, what, __FILE__, __LINE__);
}

static void test_door(void)
{
    char *code = load("rdcu_hcd_door.c");

    if (code == NULL) {
        return;
    }
    none_left(code, "door: no (1, 0x10)");
    site(code, "hcdNameNt=RdcuPlatIsVmm()?0UL:1UL;",
         "door: the 9x name HCD<n> under VMM alone");
    site(code, "hcdDoorConnInfo(hc,node,buf,inLen,outLen,1,RdcuPlatIsVmm()?1UL:0UL,&info);",
         "door: the 9x form of the extended answer under VMM alone");
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable(6,0)"), 2,
             "door: the alias and WMI still on (6, 0)");
    site(code, "hcdWmiOn=RdcuCoexNt6(RdcuPlatIsNt()?1U:0U,IoIsWdmVersionAvailable(6,0)?1U:0U,HcdPoolLegacyNt()?1U:0U)?1UL:0UL;",
         "door: WMI on the NT kernel alone, not NT 3.1 to 4.0 (issue 0088)");
    free(code);
}

static void test_hubfdo(void)
{
    char *code = load("rdcu_hcd_hubfdo.c");

    if (code == NULL) {
        return;
    }
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable"), 0,
             "hub FDO: no WDM version asked (its completion may run at DISPATCH_LEVEL)");
    site(code, "(ULONG)fdo->Common.DevicePower,RdcuPlatIsNt()?1UL:0UL);",
         "hub FDO: the parent's state asked for NT alone");
    free(code);
}

static void test_inj(void)
{
    char *code = load("rdcu_hcd_inj.c");

    if (code == NULL) {
        return;
    }
    none_left(code, "inj: no (1, 0x10)");
    site(code, "XHCI_INJ_STREAM_UNTRUSTED)&&RdcuPlatIsNt()){value=0;found=NT_SUCCESS(HcdCtlQemuReadMachineDword(",
         "inj: fault 21's machine-wide key on NT alone");
    site(code, "XHCI_INJ_PSW_STEP)&&RdcuPlatIsNt()){value=0;found=NT_SUCCESS(HcdCtlQemuReadMachineDword(",
         "inj: fault 2C's machine-wide key on NT alone");
    site(code, "value=0;if(RdcuPlatIsNt()){found=NT_SUCCESS(HcdCtlQemuReadMachineDword(",
         "inj: the reader's machine-wide key on NT alone");
    /* The reader's end and join, paired. */
    site(code, "if(RdcuPlatIsNt()){failed=HcdThreadReference(hc,handle,&hc->InjPollObject,",
         "inj: the reader's object referenced on NT alone");
    site(code, "#ifdefined(_M_IX86)if(!RdcuPlatIsNt()){HcdThreadEnd9x(HCD_END9X_READER,&hc->InjPollExited,NULL);}#endif",
         "inj: the reader's chained end wherever no reference was taken");
    site(code, "if(hc->InjPollObject!=NULL){(VOID)KeWaitForSingleObject(hc->InjPollObject,",
         "inj: the reader joined on its object only when referenced");
    free(code);
}

static void test_io(void)
{
    char *code = load("rdcu_hcd_io.c");

    if (code == NULL) {
        return;
    }
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable"), 0, "io: no WDM version asked");
    site(code, "pdo->IsoReleaseOn=RdcuPlatIsVmm()?1UL:0UL;",
         "io: the 9x isochronous release under VMM alone");
    free(code);
}

static void test_msi86(void)
{
    char *code = load("rdcu_hcd_msi86.c");

    if (code == NULL) {
        return;
    }
    none_left(code, "msi86: no (1, 0x10)");
    site(code, "staticULONGhcdMsiNt(VOID){returnRdcuPlatIsNt()?1UL:0UL;}",
         "msi86: the NT 5 filter and the helper on NT alone");
    site(code, "staticULONGhcdMsiNt6(VOID){returnRdcuCoexNt6(RdcuPlatIsNt()?1U:0U,IoIsWdmVersionAvailable(6,0)?1U:0U,HcdPoolLegacyNt()?1U:0U)?1UL:0UL;}",
         "msi86: Vista and later on (6, 0), on the NT kernel alone, not NT 3.1 to 4.0 (issue 0088)");
    free(code);
}

static void test_legacy(void)
{
    char *code = load("rdcu_hcd_msg4.c");
    const char *fact;
    const char *level;

    if (code != NULL) {
        site(code, "returnRdcuM4SystemClass(RdcuPlatIsNt()?1UL:0UL,RdcuCoexNt6(RdcuPlatIsNt()?1U:0U,IoIsWdmVersionAvailable(6,0)?1U:0U,HcdPoolLegacyNt()?1U:0U)?1UL:0UL);",
             "msg4: NT 3.1 to 4.0 stay NT 5 under a 6.0 answer (issue 0088)");
        free(code);
    }
    code = load("rdcu_hcd_pool.c");
    if (code == NULL) {
        return;
    }
    /* The fact is cached before, and apart from, the level and the page. */
    fact = strstr(code, "hcdPoolLegacyNt=(ULONG)RdcuCoexLegacyNt(");
    level = strstr(code, "if(!IoIsWdmVersionAvailable(6,0)){return;}");
    CHECK(fact != NULL && level != NULL && fact < level,
          "pool: the legacy fact cached before the level is asked");
    site(code, "nt,(unsignedint)hcdPoolLegacyNt,",
         "pool: the page read under the cached fact");
    free(code);
}

static void test_pdo(void)
{
    char *code = load("rdcu_hcd_pdo.c");

    if (code == NULL) {
        return;
    }
    none_left(code, "pdo: no (1, 0x10)");
    site(code, "textFlags=RdcuPlatIsVmm()?XHCI_TEXT_FOLD_ASCII:0;",
         "pdo: the ANSI devnode's fold under VMM alone");
    site(code, "carry=(hc->Core->ContainDropping&&RdcuPlatIsVmm())",
         "pdo: the containment's carry under VMM alone");
    site(code, "hcdRetireDefers=RdcuPlatIsVmm()?1UL:0UL;",
         "pdo: the late delete under VMM alone");
    site(code, "nt=RdcuPlatIsVmm()?0UL:1UL;KeAcquireSpinLock(&hc->PdoListLock,&oldIrql);ghost=XhciFuncGhostStart(nt,",
         "pdo: the 9x ghost start under VMM alone");
    site(code, "if(function&&!IoIsWdmVersionAvailable(1,0x20)){",
         "pdo: the bus information still on (1, 0x20)");
    free(code);
}

static void test_stage(void)
{
    char *code = load("rdcu_hcd_stage.c");

    if (code == NULL) {
        return;
    }
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable"), 0, "stage: no WDM version asked");
    site(code, "hc->StageNt=RdcuPlatIsNt()?1UL:0UL;",
         "stage: staging's NT rules on NT alone");
    free(code);
}

static void test_susp(void)
{
    char *code = load("rdcu_hcd_susp.c");

    if (code == NULL) {
        return;
    }
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable"), 0, "susp: no WDM version asked");
    /* The completion workers' end and join, paired. */
    site(code, "if(RdcuPlatIsNt()){if(NT_SUCCESS(ObReferenceObjectByHandle(handle,THREAD_ALL_ACCESS,",
         "susp: a worker's object referenced on NT alone");
    site(code, "#ifdefined(_M_IX86)if(!RdcuPlatIsNt()){HcdThreadEnd9x(HCD_END9X_WORKER,NULL,(PLONG)&w->Exited);}#endif",
         "susp: a worker's chained end wherever no reference was taken");
    site(code, "if(w->ThreadObject!=NULL){(VOID)KeWaitForSingleObject(w->ThreadObject,",
         "susp: a worker joined on its object only when referenced");
    /* The callback thread's end and join, paired. */
    site(code, "if(RdcuPlatIsNt()){failed=HcdThreadReference(hc,handle,&cb->ThreadObject,",
         "susp: the callback thread's object referenced on NT alone");
    site(code, "#ifdefined(_M_IX86)if(!RdcuPlatIsNt()){HcdThreadEnd9x(HCD_END9X_CALLBACK,NULL,(PLONG)&cb->ExitFlag);}#endif",
         "susp: the callback thread's chained end wherever no reference was taken");
    site(code, "if(cb->ThreadObject!=NULL){while(KeWaitForSingleObject(cb->ThreadObject,",
         "susp: the callback thread joined on its object only when referenced");
    free(code);
}

static void test_tmr(void)
{
    char *code = load("rdcu_hcd_tmr.c");

    if (code == NULL) {
        return;
    }
    none_left(code, "tmr: no (1, 0x10)");
    site(code, "if(!RdcuPlatIsNt()||!tick.Enabled){return;}",
         "tmr: the timer's routine looked for on NT alone");
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable(6,0)"), 1,
             "tmr: the helper's Vista test still on (6, 0)");
    free(code);
}

static void test_entry(void)
{
    char *code = load("rdcu_hcd_entry.c");
    const char *refuse;
    const char *held;

    if (code == NULL) {
        return;
    }
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable"), 0, "entry: no WDM version asked");
    /* The facts read, then at once the refusal of an unsure answer. */
    site(code, "RDCU_PLAT_INIT_PATH(RegistryPath);if(!RdcuPlatIsVmm()&&!RdcuPlatIsNt()){returnSTATUS_UNSUCCESSFUL;}",
         "entry: an unsure answer refused right after the facts");
    refuse = strstr(code, "if(!RdcuPlatIsVmm()&&!RdcuPlatIsNt()){returnSTATUS_UNSUCCESSFUL;}");
    held = strstr(code, "HcdDriverObject=DriverObject;");
    CHECK(refuse != NULL && held != NULL && refuse < held,
          "entry: the refusal before the driver object is kept");
    held = strstr(code, "HcdPoolInit(RegistryPath);");
    CHECK(refuse != NULL && held != NULL && refuse < held,
          "entry: the refusal before the pool is set up");
    /* hcdWmiOn reads the NT 3.1 to 4.0 fact HcdPoolInit caches. */
    refuse = strstr(code, "HcdDoorInit();");
    CHECK(held != NULL && refuse != NULL && held < refuse,
          "entry: the pool's legacy fact before the door's WMI choice");
    free(code);
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_door();
    test_hubfdo();
    test_inj();
    test_io();
    test_msi86();
    test_legacy();
    test_pdo();
    test_stage();
    test_susp();
    test_tmr();
    test_entry();
    printf("test_platxhci: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
