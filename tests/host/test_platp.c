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

/* test_platctl holds the platform-first expressions at their call sites.
 * Cross each platform answer with native and supplemented level answers. */
static void test_raised_levels(int nt)
{
    static const unsigned int answered[][3] = {
        { 0, 0, 0 }, /* 98/Me */
        { 1, 0, 0 }, /* 2000 */
        { 1, 1, 0 }, /* XP */
        { 1, 1, 1 }  /* Vista and later */
    };
    unsigned int i;
    int joinObject;
    int oldJoinObject;
    int oldFunctionBusInfo;
    unsigned long oldUsbdi;

    check(RdcuPlatIsNt() == nt, "platform identifies the NT side");
    for (i = 0; i < sizeof(answered) / sizeof(answered[0]); i++) {
        oldJoinObject = answered[i][0] != 0;
        oldFunctionBusInfo = answered[i][1] != 0;
        oldUsbdi = answered[i][2] ? 0x600UL : 0x500UL;
        joinObject = RdcuPlatIsNt() && answered[i][0];

        check(joinObject == (nt ? oldJoinObject : 0),
              "NDIS 5 thread-object join");
        check(!(RdcuPlatIsNt() && answered[i][0]) == (nt ? !oldJoinObject : 1),
              "NDIS 5 chained worker end");
        check(((RdcuPlatIsNt() && answered[i][0]) ? 0UL : 1UL) ==
                  (nt && oldJoinObject ? 0UL : 1UL),
              "NDIS 5 deferred upcalls");
        check((RdcuPlatIsNt() && answered[i][1]) == (nt ? oldFunctionBusInfo : 0),
              "xHCI function PDO bus information");
        check(((RdcuPlatIsNt() && answered[i][2]) ? 0x600UL : 0x500UL) ==
                  (nt ? oldUsbdi : 0x500UL),
              "xHCI USBDI version");
    }
}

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
    test_raised_levels(1);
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
    test_raised_levels(0);
    entry(put(P_2K), 0x28U);
    check(!RdcuPlatIsVmm() && !RdcuPlatIsNt(), "NT-shaped path, VMM selector: neither");
    test_raised_levels(0);
    entry(put(P_98), 0x28U);
    check(RdcuPlatIsVmm() && !RdcuPlatIsNt(), "NTKERN's path: VMM");
    check(RdcuPlatFacts() == 0x00280101UL, "NTKERN's path: the facts");
    test_raised_levels(0);
    entry(put(P_2K), 0x08U);
    check(RdcuPlatIsNt() && !RdcuPlatIsVmm(), "NT's path: NT");
    check(RdcuPlatFacts() == 0x00080202UL, "NT's path: the facts");
    test_raised_levels(1);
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
