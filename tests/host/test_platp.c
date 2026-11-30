/*
 * test_platp.c - the host test of rdcuplatp.h, RdcuPlatInit called with
 * the registry path DriverEntry was given or with none (design record 0025,
 * section 9.2). Built with RDCU_PLAT_HOST and rdcuplat.c; the 64-bit leg
 * holds the 64-bit answer.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_nodialog.h"

#include <stdio.h>
#include "rdcuplat.h"
#include "rdcuplatp.h"

static int checks;
static int failures;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

/* A UNICODE_STRING's members in its own order, with no system header. */
typedef struct {
    unsigned short Length;
    unsigned short MaximumLength;
    unsigned short *Buffer;
} HOST_USTR;

static unsigned short text[128];
static HOST_USTR path;

static HOST_USTR *put(const char *s)
{
    unsigned int n;

    for (n = 0; n < 128; n++) {
        text[n] = (unsigned short)'\\';
    }
    for (n = 0; s[n] != '\0'; n++) {
        text[n] = (unsigned short)(unsigned char)s[n];
    }
    path.Length = (unsigned short)(n * 2U);
    path.MaximumLength = (unsigned short)sizeof(text);
    path.Buffer = text;
    return &path;
}

/* As DriverEntry calls it: one plain name, the loader's argument. */
static void entry(HOST_USTR *registryPath, unsigned int cs)
{
    RdcuPlatHostSelector = cs;
    RDCU_PLAT_INIT_PATH(registryPath);
}

#define P_98 "System\\CurrentControlSet\\Services\\Class\\USB\\0000"
#define P_2K "\\REGISTRY\\MACHINE\\SYSTEM\\ControlSet001\\Services\\rdcuxhci"

int main(void)
{
    RdcuHostNoDialogs();
    {
    HOST_USTR *p;

    check(RdcuPlatFacts() == 0UL, "unread before the entry");

#if defined(_WIN64)
    entry((HOST_USTR *)0, 0x28U);
    check(RdcuPlatIsNt() && !RdcuPlatIsVmm(), "64-bit, no path: NT");
    check(RdcuPlatFacts() == 0x00000002UL, "64-bit, no path: the facts");
    entry(put(P_2K), 0x28U);
    check(RdcuPlatIsNt() && !RdcuPlatIsVmm(), "64-bit, NT's path: NT");
    check(RdcuPlatFacts() == 0x00000202UL, "64-bit, NT's path: the facts");
    entry((HOST_USTR *)0, 0x28U);
    check(RdcuPlatFacts() == 0x00000002UL, "64-bit: no path after a path reads again");
    p = put(P_2K);
    p->Buffer = (unsigned short *)0;
    entry(p, 0x28U);
    check(RdcuPlatIsNt() && RdcuPlatFacts() == 0x00000002UL, "64-bit, a length with no text: NT, no form");
#else
    entry((HOST_USTR *)0, 0x08U);
    check(!RdcuPlatIsVmm() && !RdcuPlatIsNt(), "no path, NT's selector: neither");
    check(RdcuPlatFacts() == 0x00080003UL, "no path: the selector kept, no form, unsure");
    entry((HOST_USTR *)0, 0x28U);
    check(!RdcuPlatIsVmm() && !RdcuPlatIsNt(), "no path, VMM's selector: neither");
    check(RdcuPlatFacts() == 0x00280003UL, "no path, VMM's selector: the facts");
    entry(put(P_98), 0x28U);
    check(RdcuPlatIsVmm() && !RdcuPlatIsNt(), "NTKERN's path: VMM");
    check(RdcuPlatFacts() == 0x00280101UL, "NTKERN's path: the facts");
    entry(put(P_2K), 0x08U);
    check(RdcuPlatIsNt() && !RdcuPlatIsVmm(), "NT's path: NT");
    check(RdcuPlatFacts() == 0x00080202UL, "NT's path: the facts");
    entry((HOST_USTR *)0, 0x08U);
    check(!RdcuPlatIsNt() && RdcuPlatFacts() == 0x00080003UL, "no path after a path reads again");
    p = put(P_2K);
    p->Length = 0;
    entry(p, 0x08U);
    check(!RdcuPlatIsNt() && RdcuPlatFacts() == 0x00080003UL, "an empty path: no form");
    p = put(P_2K);
    p->Buffer = (unsigned short *)0;
    entry(p, 0x08U);
    check(!RdcuPlatIsNt() && RdcuPlatFacts() == 0x00080003UL, "a length with no text: no form");
    p = put(P_2K);
    p->Length = 2;
    entry(p, 0x08U);
    check(!RdcuPlatIsNt() && RdcuPlatFacts() == 0x00080103UL, "the length is the path's, not the text's");
#endif

    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
