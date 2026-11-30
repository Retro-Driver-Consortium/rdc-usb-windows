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

static unsigned short wide[32];

/* `s` as UTF-16 in wide[]; the byte count with (`zero` 1) or without its
 * terminating zero. */
static unsigned long widen(const char *s, int zero)
{
    unsigned long n = 0;

    while (s[n] != 0 && n < 31) {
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

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_major();
    test_ask();
    test_open();
    test_verdict();
    test_takes();
    test_ascii();
    printf("test_coex: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
