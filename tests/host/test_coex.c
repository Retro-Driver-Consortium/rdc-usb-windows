/*
 * test_coex.c - the host test of rdcu_coex.c: whether a controller's start
 * may take it beside WINUSB's NT driver (design record 0061, section 7 and
 * step 5; roadmap questions 1437 and 1457 to 1460): the system's major
 * version from the text of CurrentVersion, whether the opens are made,
 * each open's answer, the verdict of the two names and its log words.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>
#include "../wdm/rdcu_coex.h"
#include "test_harness.h"

#define ABSENT  0xC0000034UL    /* STATUS_OBJECT_NAME_NOT_FOUND */
#define OK      0x00000000UL    /* STATUS_SUCCESS */
#define DENIED  0xC0000022UL    /* STATUS_ACCESS_DENIED */
#define PATHNF  0xC000003AUL    /* STATUS_OBJECT_PATH_NOT_FOUND */
#define INVAL   0xC000000DUL    /* STATUS_INVALID_PARAMETER */
#define PENDING 0x00000103UL    /* STATUS_PENDING, a success code */
#define BUSY    0x80000011UL    /* STATUS_DEVICE_BUSY, a warning */

static unsigned short wide[128];

/* `s` as UTF-16 in wide[]; the byte count with (`zero` 1) or without its
 * terminating zero. */
static unsigned long widen(const char *s, int zero)
{
    unsigned long n = 0;

    while (s[n] != 0 && n < 127) {
        wide[n] = (unsigned short)(unsigned char)s[n];
        n++;
    }
    wide[n] = 0;
    return (n + (zero ? 1UL : 0UL)) * 2UL;
}

static unsigned long majorOf(const char *s, int zero, unsigned int *ok)
{
    unsigned long major = 77;
    unsigned long bytes = widen(s, zero);

    *ok = RdcuCoexMajor(wide, bytes, &major);
    return major;
}

/* The major version, as the systems write CurrentVersion. */
static void test_major(void)
{
    unsigned int ok;
    unsigned long major;
    unsigned short odd[3];

    major = majorOf("3.1", 1, &ok);
    CHECK(ok == 1 && major == 3, "NT 3.1: 3");
    major = majorOf("3.5", 1, &ok);
    CHECK(ok == 1 && major == 3, "NT 3.5: 3");
    major = majorOf("3.51", 1, &ok);
    CHECK(ok == 1 && major == 3, "NT 3.51: 3");
    major = majorOf("4.0", 1, &ok);
    CHECK(ok == 1 && major == 4, "NT 4.0: 4");
    major = majorOf("5.0", 1, &ok);
    CHECK(ok == 1 && major == 5, "2000: 5");
    major = majorOf("5.1", 0, &ok);
    CHECK(ok == 1 && major == 5, "XP, no terminating zero counted: 5");
    major = majorOf("6.3", 1, &ok);
    CHECK(ok == 1 && major == 6, "8.1: 6");
    major = majorOf("10", 1, &ok);
    CHECK(ok == 1 && major == 10, "a major alone, no period: 10");
    major = majorOf("10", 0, &ok);
    CHECK(ok == 1 && major == 10, "a major alone, the text's end: 10");
    major = majorOf("123.4", 1, &ok);
    CHECK(ok == 1 && major == 123, "three digits: read");

    major = majorOf("1234.0", 1, &ok);
    CHECK(ok == 0 && major == 0, "four digits: no version");
    major = majorOf("", 1, &ok);
    CHECK(ok == 0 && major == 0, "an empty text: no version");
    major = majorOf("", 0, &ok);
    CHECK(ok == 0 && major == 0, "no characters: no version");
    major = majorOf(".4", 1, &ok);
    CHECK(ok == 0 && major == 0, "no digit before the period");
    major = majorOf("v4.0", 1, &ok);
    CHECK(ok == 0 && major == 0, "a letter first");
    major = majorOf("4 .0", 1, &ok);
    CHECK(ok == 0 && major == 0, "a space after the digits");
    major = majorOf("4,0", 1, &ok);
    CHECK(ok == 0 && major == 0, "a comma after the digits");
    major = majorOf("4x", 1, &ok);
    CHECK(ok == 0 && major == 0, "a letter after the digits");

    /* Bytes cut the text: the end of the bytes is the end of the text. */
    (void)widen("4.0", 1);
    major = 77;
    ok = RdcuCoexMajor(wide, 2, &major);
    CHECK(ok == 1 && major == 4, "two bytes: the digit alone");
    major = 77;
    ok = RdcuCoexMajor(wide, 1, &major);
    CHECK(ok == 0 && major == 0, "one byte: no character");
    major = 77;
    ok = RdcuCoexMajor(wide, 3, &major);
    CHECK(ok == 1 && major == 4, "an odd byte count: its whole characters");
    major = 77;
    ok = RdcuCoexMajor(0, 8, &major);
    CHECK(ok == 0 && major == 0, "no text: no version");

    /* A character above 0xFF whose low byte is a digit is not a digit. */
    odd[0] = 0x0134;
    odd[1] = '.';
    odd[2] = 0;
    major = 77;
    ok = RdcuCoexMajor(odd, sizeof(odd), &major);
    CHECK(ok == 0 && major == 0, "U+0134: not a digit");
    odd[0] = '4';
    odd[1] = 0x012E;
    major = 77;
    ok = RdcuCoexMajor(odd, sizeof(odd), &major);
    CHECK(ok == 0 && major == 0, "U+012E after the digit: not a period");
}

/* Whether the opens are made. */
static void test_ask(void)
{
    unsigned long m;

    CHECK_EQ(RdcuCoexAsk(0, 0, 0), 0, "VMM or unsure: not asked");
    CHECK_EQ(RdcuCoexAsk(0, 1, 4), 0, "VMM with a version 4: not asked");
    CHECK_EQ(RdcuCoexAsk(1, 1, 3), 1, "NT 3.x: asked");
    CHECK_EQ(RdcuCoexAsk(1, 1, 4), 1, "NT 4.0: asked");
    CHECK_EQ(RdcuCoexAsk(1, 1, 5), 0, "2000 and XP: not asked");
    CHECK_EQ(RdcuCoexAsk(1, 1, 6), 0, "Vista to 8.1: not asked");
    CHECK_EQ(RdcuCoexAsk(1, 1, 10), 0, "10: not asked");
    CHECK_EQ(RdcuCoexAsk(1, 0, 0), 1, "NT, the version not read: asked");
    CHECK_EQ(RdcuCoexAsk(1, 0, 6), 1,
             "NT, not read, whatever the major says: asked");
    CHECK_EQ(RdcuCoexAsk(2, 1, 4), 1, "any non-zero is NT");
    CHECK_EQ(RdcuCoexAsk(1, 2, 5), 0, "any non-zero is read");
    CHECK_EQ(RdcuCoexAsk(1, 1, 0), 1, "a major of 0: asked");
    for (m = 0; m < 16; m++) {
        CHECK_EQ(RdcuCoexAsk(1, 1, m), (m < 5) ? 1U : 0U,
                 "every major below 16 against 2000's");
    }
    CHECK(RDCU_COEX_MAJOR_NOT_ASKED == 5, "the floor is 2000's major");
}

/* NT 3.1 to 4.0 by CurrentVersion (RdcuCoexOldNt). */
static void test_oldnt(void)
{
    unsigned long m;

    CHECK_EQ(RdcuCoexOldNt(1, 1, 3), 1, "NT 3.x: old");
    CHECK_EQ(RdcuCoexOldNt(1, 1, 4), 1, "NT 4.0: old");
    CHECK_EQ(RdcuCoexOldNt(1, 1, 5), 0, "2000 and XP: not old");
    CHECK_EQ(RdcuCoexOldNt(1, 1, 6), 0, "Vista to 10 (6.3 on 10): not old");
    CHECK_EQ(RdcuCoexOldNt(1, 0, 0), 0,
             "NT, the version not read (a boot driver): not old");
    CHECK_EQ(RdcuCoexOldNt(1, 0, 4), 0, "not read, whatever the major says");
    CHECK_EQ(RdcuCoexOldNt(0, 1, 4), 0, "VMM: not old NT");
    CHECK_EQ(RdcuCoexOldNt(2, 2, 3), 1, "any non-zero is NT and read");
    for (m = 0; m < 16; m++) {
        CHECK_EQ(RdcuCoexOldNt(1, 1, m), (m == 3 || m == 4) ? 1U : 0U,
                 "every major below 16: 3 and 4 alone");
    }
}

/* The host's path form (RdcuCoexHostedPath). */
static unsigned int hosted(const char *s)
{
    unsigned long bytes = widen(s, 0);

    return RdcuCoexHostedPath(wide, bytes);
}

static void test_hosted(void)
{
    unsigned long bytes;

    CHECK_EQ(hosted("\\REGISTRY\\MACHINE\\SYSTEM\\CurrentControlSet"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 1,
             "WDMHOST's hosted driver");
    CHECK_EQ(hosted("\\registry\\machine\\system\\currentcontrolset"
                    "\\services\\wdmhost\\drivers\\rdcucm"), 1,
             "any case");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\ControlSet001"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 1,
             "a numbered control set");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\controlset012"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 1,
             "a numbered control set, any case");
    CHECK_EQ(hosted("\\REGISTRY\\MACHINE\\SYSTEM\\CurrentControlSet"
                    "\\Services\\rdcuxhci"), 0,
             "the system's own loader (2000 and later, boot start too)");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\ControlSet001"
                    "\\Services\\rdcuxhci"), 0,
             "the system's own loader, a numbered set");
    /* Outside the host's form. */
    CHECK_EQ(hosted("\\Other\\Services\\Unrelated\\Drivers\\rdcuxhci"
                    "\\Extra"), 0, "another root and a part after");
    CHECK_EQ(hosted("\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 0,
             "no registry root");
    CHECK_EQ(hosted("\\Registry\\Machine\\Software\\CurrentControlSet"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 0,
             "another hive");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\ControlSet01"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 0,
             "two digits");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\ControlSet0001"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 0,
             "four digits");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\ControlSetA01"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 0,
             "a letter for a digit");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\Select"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci"), 0,
             "another key for the set");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci\\Extra"), 0,
             "a part after the service");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\WDMHOST\\Drivers\\rdcuxhci\\"), 0,
             "a backslash after the service");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\WDMHOST\\Drivers\\"), 0,
             "no service after Drivers");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\\\Drivers\\x"), 0, "no host name");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\WDMHOST\\Drivers\\\\x"), 0,
             "an empty service name after Drivers");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\WDMHOST\\Params\\x"), 0,
             "another key under the host");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\A\\B\\Drivers\\x"), 0,
             "two parts for the host");
    CHECK_EQ(hosted("\\Registry\\Machine\\System\\CurrentControlSet"
                    "\\Services\\WDMHOST"), 0, "the host's own key");
    CHECK_EQ(hosted("System\\CurrentControlSet\\Services\\Class\\USB\\0000"),
             0, "98's and WINWDM.386's driver key: no Drivers");
    CHECK_EQ(hosted(""), 0, "empty");
    CHECK_EQ(RdcuCoexHostedPath(0, 20), 0, "no path");
    /* The length bounds the text, in whole characters. */
    bytes = widen("\\Registry\\Machine\\System\\CurrentControlSet"
                  "\\Services\\WDMHOST\\Drivers\\rdcuxhci", 0);
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes), 1, "whole");
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes - 16UL), 0,
             "cut before the service's name");
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes - 14UL), 1,
             "cut inside the service's name: a shorter name");
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes + 1UL), 0,
             "an odd length, one byte over");
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes - 1UL), 0,
             "an odd length, one byte short");
    CHECK_EQ(RdcuCoexHostedPath(wide, 0), 0, "no length");
    /* A NUL inside the counted text ends no part: not the form. */
    wide[bytes / 2UL - 3UL] = 0;
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes), 0, "a NUL in the service");
    bytes = widen("\\Registry\\Machine\\System\\CurrentControlSet"
                  "\\Services\\WDMHOST\\Drivers\\rdcuxhci", 0);
    wide[55] = 0;
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes), 0, "a NUL in the host");
    bytes = widen("\\Registry\\Machine\\System\\ControlSet001"
                  "\\Services\\WDMHOST\\Drivers\\rdcuxhci", 0);
    wide[37] = 0;
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes), 0, "a NUL in the set's digits");
    /* The counted text alone is read: a terminating zero counted is a
     * NUL in the service. */
    bytes = widen("\\Registry\\Machine\\System\\CurrentControlSet"
                  "\\Services\\WDMHOST\\Drivers\\rdcuxhci", 1);
    CHECK_EQ(RdcuCoexHostedPath(wide, bytes), 0,
             "the terminating zero counted");
}

/* NT 3.1 to 4.0 by either fact (RdcuCoexLegacyNt), and the NT 6 answer
 * the three gates of rdcuxhci.sys take from it (RdcuCoexNt6). */
static const char hostedPath[] =
    "\\Registry\\Machine\\System\\ControlSet001"
    "\\Services\\WDMHOST\\Drivers\\rdcuxhci";
static const char nativePath[] =
    "\\Registry\\Machine\\System\\ControlSet001\\Services\\rdcuxhci";

static unsigned int legacy(unsigned int nt, unsigned int have,
                           unsigned long major, const char *path)
{
    unsigned long bytes = widen(path, 0);

    return RdcuCoexLegacyNt(nt, have, major, wide, bytes);
}

static void test_legacy(void)
{
    unsigned int wdm60;
    unsigned int old;

    CHECK_EQ(legacy(1, 0, 0, hostedPath), 1,
             "hosted boot, CurrentVersion unreadable: legacy by the path");
    CHECK_EQ(legacy(1, 1, 4, nativePath), 1, "NT 4.0 by CurrentVersion");
    CHECK_EQ(legacy(1, 1, 3, hostedPath), 1, "NT 3.x hosted, both facts");
    CHECK_EQ(legacy(1, 0, 0, nativePath), 0,
             "native boot of 2000 and later, CurrentVersion unreadable");
    CHECK_EQ(legacy(1, 1, 5, nativePath), 0, "2000 and XP");
    CHECK_EQ(legacy(1, 1, 6, nativePath), 0, "Vista and later");
    CHECK_EQ(legacy(0, 1, 4, hostedPath), 0, "VMM: never legacy NT");
    CHECK_EQ(RdcuCoexLegacyNt(1, 0, 0, 0, 0), 0, "no path, no version");
    /* The three gates: MSI (hcdMsiNt6), the mode-4 class
     * (HcdMsg4SystemClass) and the Vista WMI block (hcdWmiOn). */
    for (wdm60 = 0; wdm60 < 2; wdm60++) {
        for (old = 0; old < 2; old++) {
            CHECK_EQ(RdcuCoexNt6(0, wdm60, old), 0,
                     "VMM: never NT 6, at any level");
            CHECK_EQ(RdcuCoexNt6(1, wdm60, old), (wdm60 && !old) ? 1U : 0U,
                     "NT: NT 6 on 6.0 answered and not legacy");
        }
    }
    CHECK_EQ(RdcuCoexNt6(1, 1, legacy(1, 0, 0, hostedPath)), 0,
             "hosted NT under the 6.00 option: the legacy path");
    CHECK_EQ(RdcuCoexNt6(1, 1, legacy(1, 1, 4, nativePath)), 0,
             "NT 4.0 by CurrentVersion under the 6.00 option: legacy");
    CHECK_EQ(RdcuCoexNt6(1, 1, legacy(1, 0, 0, nativePath)), 1,
             "native Vista and later at boot: NT 6, as before");
    CHECK_EQ(RdcuCoexNt6(1, 1, legacy(1, 1, 6, nativePath)), 1,
             "native Vista and later: NT 6, as before");
    CHECK_EQ(RdcuCoexNt6(1, 0, legacy(1, 1, 5, nativePath)), 0,
             "native 2000 and XP: not NT 6, as before");
}

/* An address no Windows process has mapped (the first 64 KB are never
 * given): a read of it faults, so a call that must not read the page and
 * does ends the test. */
#define TRAP ((const volatile unsigned long *)0x100)

static unsigned long pageMajor;
static unsigned long pageMinor;

/* The kernel's shared data page's version (RdcuCoexPageVersion): read on
 * the NT kernel by fact alone, never where the page is not, whatever WDM
 * level a host answers (rdc-winwdm's 6.00 option on Windows 95: the read
 * of 0xFFDF026C faulted, bug check 0x1E). */
static void test_page(void)
{
    unsigned long major;
    unsigned long minor;
    unsigned int got;

    /* Windows 95 under WINWDM.386, 98 and ME, or facts that disagree:
     * not read, at any level. */
    major = 77;
    minor = 77;
    got = RdcuCoexPageVersion(0, 0, TRAP, TRAP, &major, &minor);
    CHECK_EQ(got, 0, "VMM: not read");
    CHECK(major == 0 && minor == 0, "VMM: 0.0");
    got = RdcuCoexPageVersion(0, 1, TRAP, TRAP, &major, &minor);
    CHECK_EQ(got, 0, "VMM, old: not read");
    /* NT 3.1 to 4.0 under WDMHOST.SYS: not read. */
    pageMajor = 4;
    pageMinor = 0;
    major = 77;
    minor = 77;
    got = RdcuCoexPageVersion(1, RdcuCoexOldNt(1, 1, 4), TRAP, TRAP,
                              &major, &minor);
    CHECK_EQ(got, 0, "NT 4.0 hosted: not read");
    CHECK(major == 0 && minor == 0, "NT 4.0 hosted: 0.0");
    got = RdcuCoexPageVersion(1, RdcuCoexOldNt(1, 1, 3), TRAP, TRAP,
                              &major, &minor);
    CHECK_EQ(got, 0, "NT 3.x hosted: not read");
    /* 2000 and later: read, both words. */
    pageMajor = 5;
    pageMinor = 1;
    got = RdcuCoexPageVersion(1, RdcuCoexOldNt(1, 1, 5), &pageMajor,
                              &pageMinor, &major, &minor);
    CHECK_EQ(got, 1, "XP: read");
    CHECK(major == 5 && minor == 1, "XP: 5.1");
    pageMajor = 10;
    pageMinor = 0;
    got = RdcuCoexPageVersion(1, RdcuCoexOldNt(1, 1, 6), &pageMajor,
                              &pageMinor, &major, &minor);
    CHECK_EQ(got, 1, "10 (CurrentVersion 6.3): read");
    CHECK(major == 10 && minor == 0, "10: the page's 10.0");
    pageMajor = 6;
    pageMinor = 2;
    got = RdcuCoexPageVersion(1, RdcuCoexOldNt(1, 0, 0), &pageMajor,
                              &pageMinor, &major, &minor);
    CHECK_EQ(got, 1, "a boot driver, no CurrentVersion yet: read");
    CHECK(major == 6 && minor == 2, "8: 6.2");
    /* A boot start through the production classification, CurrentVersion
     * unreadable: under the host (a numbered control set) the page is not
     * touched; the system's own loader's path reads it. */
    major = 77;
    minor = 77;
    got = RdcuCoexPageVersion(1, legacy(1, 0, 0, hostedPath), TRAP, TRAP,
                              &major, &minor);
    CHECK(got == 0 && major == 0 && minor == 0,
          "NT 3.1 to 4.0 hosted at boot: not read");
    pageMajor = 6;
    pageMinor = 3;
    got = RdcuCoexPageVersion(1, legacy(1, 0, 0, nativePath), &pageMajor,
                              &pageMinor, &major, &minor);
    CHECK(got == 1 && major == 6 && minor == 3,
          "native boot, the same set: read");
    /* No address: not read. */
    got = RdcuCoexPageVersion(1, 0, 0, &pageMinor, &major, &minor);
    CHECK(got == 0 && major == 0 && minor == 0, "no major field: 0");
    got = RdcuCoexPageVersion(1, 0, &pageMajor, 0, &major, &minor);
    CHECK(got == 0 && major == 0 && minor == 0, "no minor field: 0");
}

/* The production connection-manager wrapper, with the page supplied by
 * the fixture rather than the kernel. */
typedef unsigned long ULONG;
typedef ULONG *PULONG;

static ULONG CmOldNt;
static ULONG CmHostedNt;
static int cmIsNt;

#define SharedUserData ((CM_TEST_PAGE *)TRAP)
typedef struct {
    ULONG NtMajorVersion;
    ULONG NtMinorVersion;
} CM_TEST_PAGE;

static int RdcuPlatIsNt(void)
{
    return cmIsNt;
}

#include "test_coex_cm_page.inc"

static void test_cm_page(void)
{
    ULONG major = 77, minor = 77;

    cmIsNt = 1;
    CmOldNt = 0;
    CmHostedNt = 1;
    CHECK_EQ(CmPageVersion(&major, &minor), 0,
             "CM: hosted boot with no CurrentVersion leaves the page unread");
    CHECK(major == 0 && minor == 0, "CM: hosted boot returns 0.0");
}

/* One open's answer. */
static void test_open(void)
{
    CHECK_EQ(RdcuCoexOpen(ABSENT), RDCU_COEX_OPEN_ABSENT,
             "the name not found: absent");
    CHECK_EQ(RdcuCoexOpen(OK), RDCU_COEX_OPEN_FOUND, "opened: found");
    CHECK_EQ(RdcuCoexOpen(PENDING), RDCU_COEX_OPEN_FOUND,
             "a success code other than 0: found");
    CHECK_EQ(RdcuCoexOpen(DENIED), RDCU_COEX_OPEN_UNSURE,
             "access denied (an exclusive device open): present");
    CHECK_EQ(RdcuCoexOpen(PATHNF), RDCU_COEX_OPEN_UNSURE,
             "the path not found is not the name not found: present");
    CHECK_EQ(RdcuCoexOpen(INVAL), RDCU_COEX_OPEN_UNSURE,
             "any other error: present");
    CHECK_EQ(RdcuCoexOpen(BUSY), RDCU_COEX_OPEN_UNSURE,
             "a warning code fails the open: present");
    CHECK_EQ(RdcuCoexOpen(ABSENT + 1), RDCU_COEX_OPEN_UNSURE,
             "the status after the name not found: present");
    CHECK_EQ(RdcuCoexOpen(ABSENT - 1), RDCU_COEX_OPEN_UNSURE,
             "the status before it: present");
    CHECK(RDCU_COEX_STATUS_NAME_NOT_FOUND == 0xC0000034UL,
          "STATUS_OBJECT_NAME_NOT_FOUND's value");
}

static unsigned long verdict(unsigned int ask, unsigned long newer,
                             unsigned long older)
{
    return RdcuCoexVerdict(ask, newer, older);
}

#define V(kind, name) ((unsigned long)(kind) | ((unsigned long)(name) << 8))

/* The verdict of the two names, the newer first. */
static void test_verdict(void)
{
    CHECK_EQ(verdict(0, OK, OK), V(RDCU_COEX_KIND_NOT_ASKED, 0),
             "not asked: nothing read, even names that would open");
    CHECK_EQ(verdict(0, DENIED, DENIED), V(RDCU_COEX_KIND_NOT_ASKED, 0),
             "not asked: failures not read");
    CHECK_EQ(verdict(1, ABSENT, ABSENT), V(RDCU_COEX_KIND_ABSENT, 0),
             "neither name: absent");
    CHECK_EQ(verdict(1, OK, ABSENT),
             V(RDCU_COEX_KIND_FOUND, RDCU_COEX_NAME_WINUSBDEV),
             "\\Device\\WinUsbDev opened: found by it");
    CHECK_EQ(verdict(1, OK, OK),
             V(RDCU_COEX_KIND_FOUND, RDCU_COEX_NAME_WINUSBDEV),
             "both open: the newer name decides");
    CHECK_EQ(verdict(1, OK, DENIED),
             V(RDCU_COEX_KIND_FOUND, RDCU_COEX_NAME_WINUSBDEV),
             "the newer opened: the older not read");
    CHECK_EQ(verdict(1, DENIED, ABSENT),
             V(RDCU_COEX_KIND_UNSURE, RDCU_COEX_NAME_WINUSBDEV),
             "the newer failed otherwise: present by it");
    CHECK_EQ(verdict(1, DENIED, OK),
             V(RDCU_COEX_KIND_UNSURE, RDCU_COEX_NAME_WINUSBDEV),
             "the newer failed otherwise: the older not read");
    CHECK_EQ(verdict(1, ABSENT, OK),
             V(RDCU_COEX_KIND_FOUND, RDCU_COEX_NAME_USBNTDEV),
             "\\Device\\UsbNtDev opened: found by the earlier name");
    CHECK_EQ(verdict(1, ABSENT, DENIED),
             V(RDCU_COEX_KIND_UNSURE, RDCU_COEX_NAME_USBNTDEV),
             "the older failed otherwise: present by it");
    CHECK_EQ(verdict(1, ABSENT, PATHNF),
             V(RDCU_COEX_KIND_UNSURE, RDCU_COEX_NAME_USBNTDEV),
             "the older's path not found: present");
    CHECK_EQ(verdict(1, PATHNF, ABSENT),
             V(RDCU_COEX_KIND_UNSURE, RDCU_COEX_NAME_WINUSBDEV),
             "the newer's path not found: present");
    CHECK_EQ(verdict(7, ABSENT, ABSENT), V(RDCU_COEX_KIND_ABSENT, 0),
             "any non-zero ask is asked");

    CHECK_EQ(RDCU_COEX_KIND(V(3, 2)), 3, "the kind's field");
    CHECK_EQ(RDCU_COEX_NAME(V(3, 2)), 2, "the name's field");
}

/* Whether the start goes on, and its log words. */
static void test_takes(void)
{
    unsigned long v;

    CHECK_EQ(RdcuCoexTakes(verdict(0, OK, OK)), 1, "not asked: taken");
    CHECK_EQ(RdcuCoexTakes(verdict(1, ABSENT, ABSENT)), 1, "absent: taken");
    CHECK_EQ(RdcuCoexTakes(verdict(1, OK, ABSENT)), 0, "found: left");
    CHECK_EQ(RdcuCoexTakes(verdict(1, ABSENT, OK)), 0,
             "found by the earlier name: left");
    CHECK_EQ(RdcuCoexTakes(verdict(1, DENIED, ABSENT)), 0, "unsure: left");
    CHECK_EQ(RdcuCoexTakes(verdict(1, ABSENT, DENIED)), 0,
             "unsure by the earlier name: left");
    CHECK_EQ(RdcuCoexTakes(V(4, 0)), 0, "a kind not known: left");
    CHECK_EQ(RdcuCoexTakes(V(RDCU_COEX_KIND_ABSENT, 3)), 1,
             "the kind alone decides");

    v = verdict(1, OK, ABSENT);
    CHECK(strstr(RdcuCoexWhy(v), "\\Device\\WinUsbDev opened") != NULL,
          "found: the newer name in the words");
    CHECK(strstr(RdcuCoexWhy(v), "left to it") != NULL,
          "found: the controller left");
    v = verdict(1, ABSENT, OK);
    CHECK(strstr(RdcuCoexWhy(v), "\\Device\\UsbNtDev opened") != NULL,
          "found by the earlier name: that name in the words");
    CHECK(strstr(RdcuCoexWhy(v), "earlier") != NULL,
          "found by the earlier name: said to be the earlier driver");
    v = verdict(1, DENIED, ABSENT);
    CHECK(strstr(RdcuCoexWhy(v), "\\Device\\WinUsbDev could not be opened")
              != NULL,
          "unsure: the newer name and the failure in the words");
    CHECK(strstr(RdcuCoexWhy(v), "taken as loaded") != NULL,
          "unsure: said to be taken as loaded");
    v = verdict(1, ABSENT, DENIED);
    CHECK(strstr(RdcuCoexWhy(v), "\\Device\\UsbNtDev could not be opened")
              != NULL,
          "unsure by the earlier name: that name in the words");
    CHECK(strcmp(RdcuCoexWhy(verdict(1, ABSENT, ABSENT)),
                 "WINUSB's NT driver is not loaded") == 0,
          "absent: its words");
    CHECK(strcmp(RdcuCoexWhy(verdict(0, OK, OK)),
                 "WINUSB's NT driver not asked on this system") == 0,
          "not asked: its words");
    CHECK(RdcuCoexWhy(V(9, 9)) != NULL, "a verdict not known: words still");
}

/* The words are ASCII (the drivers' logs and this repository's rule). */
static void test_ascii(void)
{
    unsigned long kinds[4];
    unsigned long names[3];
    unsigned int k;
    unsigned int n;
    const char *w;
    int ascii;

    kinds[0] = RDCU_COEX_KIND_NOT_ASKED;
    kinds[1] = RDCU_COEX_KIND_ABSENT;
    kinds[2] = RDCU_COEX_KIND_FOUND;
    kinds[3] = RDCU_COEX_KIND_UNSURE;
    names[0] = RDCU_COEX_NAME_NONE;
    names[1] = RDCU_COEX_NAME_WINUSBDEV;
    names[2] = RDCU_COEX_NAME_USBNTDEV;
    for (k = 0; k < 4; k++) {
        for (n = 0; n < 3; n++) {
            w = RdcuCoexWhy(V(kinds[k], names[n]));
            ascii = 1;
            while (*w != 0) {
                if ((unsigned char)*w < 0x20 || (unsigned char)*w > 0x7E) {
                    ascii = 0;
                }
                w++;
            }
            CHECK(ascii, "every verdict's words: printable ASCII");
        }
    }
}

static void test_hub_opens(void)
{
    unsigned int m;
    unsigned int want;

    for (m = 0; m <= 0x1B; m++) {
        want = m == 0 || m == 2 || m == 0x12;
        CHECK(RdcuCoexHubOpens(1, 1, m) == want,
              "a hub's PDO on NT 3.1 to 4.0: an open, a close, a cleanup and nothing else");
        CHECK(RdcuCoexHubOpens(0, 1, m) == 0, "every other system: as before");
        CHECK(RdcuCoexHubOpens(1, 0, m) == 0, "a device that is no hub: as before");
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_major();
    test_ask();
    test_oldnt();
    test_hosted();
    test_legacy();
    test_page();
    test_cm_page();
    test_open();
    test_verdict();
    test_takes();
    test_ascii();
    test_hub_opens();
    printf("test_coex: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
