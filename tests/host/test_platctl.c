/*
 * test_platctl.c - rdcu_hcd_ctl.c's uses of the kernel, as design record
 * 0025, section 9.3, converts them: each site read from the source as it
 * stands (the suite's stage, ..\wdm\rdcu_hcd_ctl.c; tests\run-host-tests.ps1)
 * and held to the question it now asks, RdcuPlatIsNt or RdcuPlatIsVmm, so
 * that the side an unsure answer takes is the one the record names; the
 * one use of WDM 1.10 left, the log's note of the levels (section 6); and
 * the controller thread's end and join paired (question 1334): the chained
 * end wherever the start took no reference of the thread's object, so the
 * stop's wait on the event alone always has it behind it. Also holds the
 * NDIS 5 and xHCI selectors fixed for a raised level on 9x (issue 0023).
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

/* The full sequence keeps both calls inside the raise, with no exit
   between either call and its matching lower. */
static void test_door_irql(void)
{
    char *code = slurp_code("../wdm/rdcu_hcd_door.c");

    CHECK(code != NULL, "rdcu_hcd_door.c read");
    if (code == NULL) {
        return;
    }
    CHECK_EQ(count_of(code, "RdcuXferSubmit("), 1, "one door submit site");
    site(code, "KeRaiseIrql(DISPATCH_LEVEL,&oldIrql);"
               "st=RdcuXferSubmit(x->Pipe,x);KeLowerIrql(oldIrql);",
         "door submit runs between raise to DISPATCH_LEVEL and matching lower");
    CHECK_EQ(count_of(code, "RdcuXferCancelOne("), 1, "one door cancel site");
    site(code, "KeRaiseIrql(DISPATCH_LEVEL,&oldIrql);"
               "(VOID)RdcuXferCancelOne(x->Pipe,x);KeLowerIrql(oldIrql);",
         "door cancel runs between raise to DISPATCH_LEVEL and matching lower");
    free(code);
}

static void test_raised_level(void)
{
    static const struct {
        const char *file;
        const char *expression;
        const char *description;
    } cases[] = {
        { "../wdm/rdcu_n5_main.c",
          "RDCU_PLAT_INIT_PATH(path);if(netFlavourMarker[0]==0||",
          "NDIS 5 reads the loader's path before registration" },
        { "../wdm/rdcu_n5_main.c",
          "if(!(RdcuPlatIsNt()&&IoIsWdmVersionAvailable(1,0x10))){netWorkerEnd9x(a);}",
          "NDIS 5 chains the worker end on the event-join path" },
        { "../wdm/rdcu_n5_main.c",
          "if(RdcuPlatIsNt()&&IoIsWdmVersionAvailable(1,0x10)){failed=netRefThread(",
          "NDIS 5 references the worker object only on the NT join path" },
        { "../wdm/rdcu_n5_main.c",
          "vmmVersion=RdcuN5VmmVersion();RdcuRead9xVersion(&version,vmmVersion);"
          "serial=RdcuPlatIs98Fe(version.Major,version.Minor,version.Build,vmmVersion);",
          "NDIS 5 feeds the VMM version to the FE selector" },
        { "../wdm/rdcu_n5_main.c",
          "attributes=RdcuN5Attributes(serial,attributes);#endif"
          "#ifdefined(NDIS51_MINIPORT)attributes|=NDIS_ATTRIBUTE_SURPRISE_REMOVE_OK;"
          "#endif#ifNET_DEFERa->Serialized=!(attributes&NDIS_ATTRIBUTE_DESERIALIZE);#endif"
          "NdisMSetAttributesEx(handle,a,0,attributes,NdisInterfaceInternal);"
          "netEarlyTrace(\"net.init.attrs\",attributes);"
          "#ifNET_DEFERif(NetUpInit(a)!=NDIS_STATUS_SUCCESS){",
          "NDIS 5 passes the selected attributes and keeps deferred upcall setup" },
        { "../wdm/rdcu_n5_main.c",
          "#ifdefined(_M_IX86)&&defined(XHCI_FLAVOUR_QEMU)"
          "staticVOIDnetEarlyTraceValues(constchar*label,constULONG*values,UINTcount){",
          "NDIS 5 uses the port trace only in QEMU x86" },
        { "../wdm/rdcu_n5_main.c",
          "VOIDnetEarlyTrace(constchar*label,ULONGvalue){netEarlyTraceValues(label,&value,1);}"
          "#else#definenetEarlyTrace(label,value)((VOID)0)#endif",
          "NDIS 5 uses a no-op trace in other builds" },
        { "../wdm/rdcu_n5_main.c",
          "netEarlyTrace(\"net.entry\",0);RDCU_PLAT_INIT_PATH(path);",
          "NDIS 5 traces entry before classifying the platform" },
        { "../wdm/rdcu_n5_main.c",
          "netEarlyTrace(\"net.reg.ver\",(chars.MajorNdisVersion<<8)|chars.MinorNdisVersion);"
          "netEarlyTrace(\"net.reg.size\",sizeof(chars));"
          "status=NdisMRegisterMiniport(netWrapper,&chars,sizeof(chars));"
          "netEarlyTrace(\"net.reg.status\",(ULONG)status);",
          "NDIS 5 traces the characteristics and raw registration result" },
        { "../wdm/rdcu_n5_main.c",
          "netEarlyTrace(\"net.init.enter\",mediaCount);*openError=NDIS_STATUS_SUCCESS;",
          "NDIS 5 traces Initialize entry before processing media" },
        { "../wdm/rdcu_n5_main.c",
          "NdisMGetDeviceProperty(handle,&pdo,&fdo,&lower,NULL,NULL);"
          "netEarlyTrace(\"net.dev.pdo\",(ULONG)pdo);netEarlyTrace(\"net.dev.fdo\",(ULONG)fdo);"
          "netEarlyTrace(\"net.dev.lower\",(ULONG)lower);if(lower==NULL){",
          "NDIS 5 traces all three device pointers before checking the lower device" },
        { "../wdm/rdcu_n5_main.c",
          "if(!NetCmIfMacWait(&a->Cm,&info)){netEarlyTrace(\"net.mac.timeout\",NET_CMIF_MAC_WAIT_MS);",
          "NDIS 5 traces MAC timeout on the port before using the CM log" },
        { "../wdm/rdcu_n5_main.c",
          "a->Filter=v;NET_TRACE_EVENT(\"net.dp.filter.set\",v);",
          "NDIS 5 logs the programmed packet filter in QEMU x86" },
        { "../wdm/rdcu_n5_cm.c",
          "status=a->Cm.Open(a->Cm.Header.Context,&cb,a,&cfg);"
          "NET_TRACE_EVENT(\"net.cm.open.status\",status);",
          "NDIS 5 traces the raw CM Open result in QEMU x86" },
        { "../wdm/rdcu_n5_data.c",
          "a->Defer=(!a->Serialized&&RdcuPlatIsNt()&&IoIsWdmVersionAvailable(1,0x10))?0UL:1UL;",
          "NDIS 5 defers upcalls on 9x and when unsure" },
        { "../wdm/rdcu_hcd_pdo.c",
          "if(function&&!(RdcuPlatIsNt()&&IoIsWdmVersionAvailable(1,0x20))){"
          "returnHcdCompleteIrp(irp,irp->IoStatus.Status,irp->IoStatus.Information);}",
          "xHCI leaves the function PDO bus information IRP as received on 9x" },
        { "../wdm/rdcu_hcd_urb.c",
          "hcdUsbdiVersion=(RdcuPlatIsNt()&&IoIsWdmVersionAvailable(6,0))?0x600UL:0x500UL;",
          "xHCI reports USBDI 0x500 on 9x" }
    };
    unsigned int i;
    char *code;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        code = slurp_code(cases[i].file);
        CHECK(code != NULL, cases[i].file);
        if (code != NULL) {
            site(code, cases[i].expression, cases[i].description);
            free(code);
        }
    }
}

/* A C name equal to an x86 register name is read by MSVC's inline assembler as
   the register: a local called ch made the QEMU trace write CH, zero, to port
   0xE9, so every trace line came out as NUL bytes on 98 SE and ME. In sources
   with inline assembly, register names belong in assembly or its declarations.
   A C declaration, parameter or use could be mistaken for a register. */
static int register_word(const char *w, size_t n)
{
    static const char *const names[] = {
        "al", "ah", "bl", "bh", "cl", "ch", "dl", "dh", "ax", "bx", "cx", "dx",
        "si", "di", "bp", "sp", "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp",
        "esp", "cs", "ds", "es", "fs", "gs", "ss", NULL
    };
    int i;

    for (i = 0; names[i] != NULL; i++) {
        if (strlen(names[i]) == n && strncmp(names[i], w, n) == 0) {
            return 1;
        }
    }
    return 0;
}

static int word_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

/* Register-named words outside inline assembly, skipping comments and
   literals. Returns -1 when the file cannot be read. */
static int stray_register_words(const char *path)
{
    FILE *fp = fopen(path, "rb");
    char *t;
    long n;
    long i;
    int depth = 0;
    int line_asm = 0;
    int found = 0;

    if (fp == NULL) {
        return -1;
    }
    fseek(fp, 0L, SEEK_END);
    n = ftell(fp);
    fseek(fp, 0L, SEEK_SET);
    t = (char *)malloc((size_t)n + 1);
    if (t == NULL) {
        fclose(fp);
        return -1;
    }
    n = (long)fread(t, 1, (size_t)n, fp);
    t[n] = '\0';
    fclose(fp);
    for (i = 0; i < n;) {
        if (t[i] == '/' && i + 1 < n && t[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(t[i] == '*' && t[i + 1] == '/')) {
                i++;
            }
            i += 2;
        } else if (t[i] == '/' && i + 1 < n && t[i + 1] == '/') {
            while (i < n && t[i] != '\n') {
                i++;
            }
        } else if (t[i] == '#' && n - i >= 12 &&
                   strncmp(t + i, "#pragma aux ", 12) == 0) {
            /* Watcom names registers in the calling convention pragma. */
            i += 12;
            while (i < n) {
                if (t[i] == '\\' && i + 1 < n && t[i + 1] == '\n') {
                    i += 2;
                } else if (t[i] == '\\' && i + 2 < n &&
                           t[i + 1] == '\r' && t[i + 2] == '\n') {
                    i += 3;
                } else if (t[i] == '\n') {
                    break;
                } else {
                    i++;
                }
            }
        } else if (t[i] == '"' || t[i] == '\'') {
            char quote = t[i++];

            while (i < n && t[i] != quote) {
                if (t[i] == '\\') {
                    i++;
                }
                i++;
            }
            i++;
        } else if (t[i] == '\n') {
            line_asm = 0;
            i++;
        } else if (word_char(t[i])) {
            long w0 = i;

            while (i < n && word_char(t[i])) {
                i++;
            }
            if (i - w0 == 5 && strncmp(t + w0, "__asm", 5) == 0) {
                long k = i;

                while (k < n && (t[k] == ' ' || t[k] == '\t' || t[k] == '\r' || t[k] == '\n')) {
                    k++;
                }
                if (k < n && t[k] == '{') {
                    depth++;
                    i = k + 1;
                } else {
                    line_asm = 1;
                }
            } else if (depth == 0 && !line_asm && register_word(t + w0, (size_t)(i - w0))) {
                found++;
            }
        } else {
            if (t[i] == '}' && depth > 0) {
                depth--;
            }
            i++;
        }
    }
    free(t);
    return found;
}

static void test_asm_register_names(void)
{
    static const char *const files[] = {
        "../wdm/rdcu_n5_main.c", "../wdm/rdcu_n5_cm.c", "../wdm/rdcu_n5_data.c",
        "../wdm/net/ndisn/rdcu_95_vmm.c", "../wdm/cm/rdcu_cm_net.c",
        "../pfw/rdcu_pfw.c", NULL
    };
    int f;
    int stray;

    for (f = 0; files[f] != NULL; f++) {
        stray = stray_register_words(files[f]);
        if (stray > 0) {
            printf("%s: %d register-named words outside inline assembly\n", files[f], stray);
        }
        CHECK(stray == 0, files[f]);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    char *code = slurp_code("../wdm/rdcu_hcd_ctl.c");

    CHECK(code != NULL, "rdcu_hcd_ctl.c read");
    if (code == NULL) {
        printf("test_platctl: %d checks, %d failures\n", checks, failures);
        return 1;
    }

    /* WDM 1.10 asked once, for the log's note of the levels alone. */
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable(1,0x10)"), 1, "one use of (1, 0x10) left");
    site(code, "XhciLogNote(ext,\"plat.wdm\",(IoIsWdmVersionAvailable(1,0x10)?1UL:0UL)|",
         "it is the log's note of the levels");

    /* The defaults told NT from 98 SE and ME: NT only when sure. */
    site(code, "NT_SUCCESS(status)?1UL:0UL,value,RdcuPlatIsNt()?1UL:0UL);XhciLogNote(ext,\"urb.cancel.value\",",
         "the cancelled status: RdcuPlatIsNt");
    site(code, "NT_SUCCESS(status)?1UL:0UL,value,RdcuPlatIsNt()?1UL:0UL);XhciLogNote(ext,\"urb.gone.value\",",
         "the unplug policy: RdcuPlatIsNt");

    /* The 9x-only paths: taken only where VMM is sure. */
    site(code, "hc->SilentStatus=STATUS_SUCCESS;if(!RdcuPlatIsVmm()){return;}",
         "the silent install's gate read under VMM alone");
    site(code, "io->Steerable=RdcuPlatIsVmm()?1UL:0UL;",
         "an IRQ below 16 steered under VMM alone");
    site(code, "if(!RdcuPlatIsVmm()||!hc->HaveInterrupt){return;}",
         "the held line looked for under VMM alone");
    site(code, "io->System=RdcuPlatIsVmm()?XHCI_PSW_SYS_9X:IoIsWdmVersionAvailable(6,0)?XHCI_PSW_SYS_NT6:XHCI_PSW_SYS_NT5;",
         "the port switchover's 9x route under VMM alone, then (6, 0)");

    /* The NT-only paths: taken only where NT is sure. */
    site(code, ":0UL;if(RdcuPlatIsNt()){address=0;",
         "DevicePropertyAddress asked on NT alone");
    site(code, "if(!RdcuPlatIsNt()||hc->LowerDevice==NULL){return;}",
         "the filter's isochronous interface asked on NT alone");

    /* A line that cannot be connected: polled wherever VMM is not sure,
       below Vista, as on 2000 and XP. */
    site(code, "if(!NT_SUCCESS(status)&&!RdcuPlatIsVmm()&&!IoIsWdmVersionAvailable(6,0)&&",
         "a failed connect polled where the answer is not VMM, below Vista");

    /* The thread's end and join, paired (question 1334). */
    site(code, "if(RdcuPlatIsNt()){failed=HcdThreadReference(hc,handle,&hc->ThreadObject,",
         "the thread's object referenced on NT alone");
    site(code, "if(!RdcuPlatIsNt()){#ifdefined(XHCI_FLAVOUR_QEMU)if(hcdEndOld){hcdThreadEndOld(hc);}#endif"
               "HcdThreadEnd9x(HCD_END9X_CONTROLLER,&hc->ThreadExited,NULL);}",
         "the chained end wherever no reference was taken");
    site(code, "if(hc->ThreadObject!=NULL){(VOID)KeWaitForSingleObject(hc->ThreadObject,",
         "the stop waits on the object only when it was referenced");

    free(code);
    test_door_irql();
    test_raised_level();
    test_asm_register_names();
    printf("test_platctl: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
