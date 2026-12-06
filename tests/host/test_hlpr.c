/*
 * test_hlpr.c - rdcuhlpr.sys's DriverEntry, as design record 0025, section
 * 9, stage 6, converts it: read from the source as it stands (the suite's
 * stage, ..\hlpr\rdcu_hlpr_entry.c; tests\run-host-tests.ps1) and held to
 * the kernel it now asks by fact. The facts read first, with the registry
 * path and with no path too; the load refused unless the kernel is surely
 * NT; no use of the WDM version left in the file; and the MSI pair asked
 * of the lookup with no version test before it.
 *
 * The text is read with comments, spaces, tabs, CRs and LFs taken out, so
 * a check does not depend on how a line is broken or commented. The path
 * may be given as the first argument, else the staged file. C89, the host
 * build's dialect.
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

int main(int argc, char **argv)
{
    RdcuHostNoDialogs();
    {
    const char *path = (argc > 1) ? argv[1] : "../hlpr/rdcu_hlpr_entry.c";
    char *code = slurp_code(path);
    const char *facts;
    const char *marker;

    CHECK(code != NULL, "rdcu_hlpr_entry.c read");
    if (code == NULL) {
        printf("test_hlpr: %d checks, %d failures\n", checks, failures);
        return 1;
    }

    /* The image asks the WDM version nothing. */
    CHECK_EQ(count_of(code, "IoIsWdmVersionAvailable"), 0, "no use of the WDM version left");

    /* DriverEntry reads the facts first, with its registry path, before the
       marker strings are read. */
    site(code, "RDCU_PLAT_INIT_PATH(RegistryPath);",
         "DriverEntry reads the facts first, with its registry path");
    facts = strstr(code, "RDCU_PLAT_INIT_PATH(RegistryPath);");
    marker = strstr(code, "if(XhcihlprFlavourMarker[0]==0||XhcihlprVersionString[0]==0){");
    CHECK(facts != NULL && marker != NULL && facts < marker,
          "the facts before the marker check");
    CHECK_EQ(count_of(code, "UNREFERENCED_PARAMETER(RegistryPath)"), 0,
             "RegistryPath is read, not marked unused");

    /* The NT kernel, or the load is refused. */
    site(code, "if(!RdcuPlatIsNt()){returnSTATUS_NOT_SUPPORTED;}",
         "the NT kernel, or the load is refused");

    /* The MSI pair and ZwSetSecurityObject (design record 0242) asked of the
       lookup, with no version test before them. */
    CHECK_EQ(facts != NULL ? count_of(facts, "MmGetSystemRoutineAddress(&name);") : 0, 3,
             "the pair and the security routine asked of the lookup, no version test before");
    site(code, "RtlInitUnicodeString(&name,L\"ZwSetSecurityObject\");setSecurity=(XHCIHLPR_SET_SECURITY)MmGetSystemRoutineAddress(&name);",
         "ZwSetSecurityObject looked for, not imported");
    CHECK_EQ(count_of(code, "RtlGetSaclSecurityDescriptor"), 0,
             "RtlGetSaclSecurityDescriptor neither imported nor used");
    /* The kernel-handle flag and the protected-DACL bit are Windows 2000
       ones: both passed only for a major of 5 or more (design record 0242). */
    site(code, "ObOpenObjectByPointer(device,major>=5?OBJ_KERNEL_HANDLE:0,",
         "the kernel-handle flag only for a major of 5 or more");
    site(code, "DACL_SECURITY_INFORMATION|(major>=5?PROTECTED_DACL_SECURITY_INFORMATION:0),",
         "the protected-DACL bit only for a major of 5 or more");
    CHECK_EQ(count_of(code, "PROTECTED_DACL_SECURITY_INFORMATION"), 1,
             "the protected-DACL bit passed at that one site");
    site(code, "RtlInitUnicodeString(&name,L\"IoConnectInterruptEx\");connect=MmGetSystemRoutineAddress(&name);",
         "IoConnectInterruptEx looked for");
    site(code, "RtlInitUnicodeString(&name,L\"IoDisconnectInterruptEx\");disconnect=MmGetSystemRoutineAddress(&name);",
         "IoDisconnectInterruptEx looked for");

    free(code);
    printf("test_hlpr: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
