/*
 * test_rt31.c - the runtime unit's pure half (src/installer/rdcu_rt31.c;
 * design record 0057, section 13): GetVersion's value read as
 * GetVersionExA gives it on NT and outside it, a buffer too small; the
 * ASCII case map with each count form, a short buffer and the flags
 * refused; the C1 types of the ASCII range and of a byte above it; the
 * ordinal compare with and without case, each length form, a prefix, and
 * the flags refused.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <stdio.h>
#include <string.h>
#include "../installer/rdcu_rt31.h"
#include "test_harness.h"

static void test_version(void)
{
    RT31_VER v;
    unsigned long err = 99;

    /* NT 3.1 build 528: GetVersion gives 0x0A03 in the low word (minor 10
     * in the high byte, major 3 in the low byte) and the build, 0x0210, in
     * the high word. */
    CHECK_EQ(rt31_version(0x0210UL << 16 | 0x0A03UL, RT31_OSVI_BYTES, &v,
                          &err), 1, "NT version read");
    CHECK_EQ(err, 0, "NT version, no error");
    CHECK_EQ(v.Major, 3, "NT major");
    CHECK_EQ(v.Minor, 10, "NT minor");
    CHECK_EQ(v.Build, 528, "NT build");
    CHECK_EQ(v.Platform, RT31_PLATFORM_NT, "NT platform");

    CHECK_EQ(rt31_version(0xC0000004UL, RT31_OSVIEX_BYTES, &v, &err), 1,
             "Windows 95 version read");
    CHECK_EQ(v.Major, 4, "95 major");
    CHECK_EQ(v.Minor, 0, "95 minor");
    CHECK_EQ(v.Build, 0, "95: the high word is not a build");
    CHECK_EQ(v.Platform, RT31_PLATFORM_WINDOWS, "95 platform");

    CHECK_EQ(rt31_version(0x80000A03UL, RT31_OSVI_BYTES, &v, &err), 1,
             "Win32s version read");
    CHECK_EQ(v.Platform, RT31_PLATFORM_WIN32S, "Win32s platform");

    CHECK_EQ(rt31_version(0x0A03UL, RT31_OSVI_BYTES - 1, &v, &err), 0,
             "a short structure refused");
    CHECK_EQ(err, RT31_ERR_INSUFFICIENT_BUFFER, "short structure's error");
}

static void test_lcmap(void)
{
    char out[16];
    unsigned long err = 99;

    memset(out, 'x', sizeof out);
    CHECK_EQ(rt31_lcmap(RT31_LCMAP_UPPERCASE, "azZ9\x80{", 6, out, 16, &err),
             6, "upper case, a counted string");
    CHECK(memcmp(out, "AZZ9\x80{", 6) == 0,
          "upper case of the ASCII range only");
    CHECK_EQ(out[6], 'x', "nothing past the count written");
    CHECK_EQ(err, 0, "upper case, no error");

    CHECK_EQ(rt31_lcmap(RT31_LCMAP_LOWERCASE, "AbC@[", -1, out, 16, &err), 6,
             "lower case, a NUL-ended string, its NUL counted");
    CHECK(memcmp(out, "abc@[\0", 6) == 0, "lower case and the NUL");

    CHECK_EQ(rt31_lcmap(RT31_LCMAP_UPPERCASE, "abc", -1, 0, 0, &err), 4,
             "cap 0 asks the length");
    CHECK_EQ(err, 0, "the length asked, no error");

    CHECK_EQ(rt31_lcmap(RT31_LCMAP_UPPERCASE, "abcd", 4, out, 3, &err), 0,
             "a short buffer refused");
    CHECK_EQ(err, RT31_ERR_INSUFFICIENT_BUFFER, "short buffer's error");

    CHECK_EQ(rt31_lcmap(RT31_LCMAP_UPPERCASE | RT31_LCMAP_LOWERCASE, "a", 1,
                        out, 16, &err), 0, "both cases refused");
    CHECK_EQ(err, RT31_ERR_INVALID_FLAGS, "both cases' error");
    CHECK_EQ(rt31_lcmap(0x400UL, "a", 1, out, 16, &err), 0,
             "a sort key refused");
    CHECK_EQ(err, RT31_ERR_INVALID_FLAGS, "sort key's error");
    CHECK_EQ(rt31_lcmap(0, "a", 1, out, 16, &err), 0, "no flag refused");
    CHECK_EQ(rt31_lcmap(RT31_LCMAP_UPPERCASE, "a", 0, out, 16, &err), 0,
             "an empty count refused");
    CHECK_EQ(err, RT31_ERR_INVALID_PARAMETER, "empty count's error");
}

static void test_strtype(void)
{
    unsigned short t[9];
    unsigned long err = 99;

    memset(t, 0xEE, sizeof t);
    CHECK_EQ(rt31_strtype(RT31_CT_CTYPE1, "Af0 \t!\x7F\xC4\x80", 9, t, &err),
             1, "types read");
    CHECK_EQ(err, 0, "types, no error");
    CHECK_EQ(t[0], RT31_C1_UPPER | RT31_C1_ALPHA | RT31_C1_XDIGIT, "A");
    CHECK_EQ(t[1], RT31_C1_LOWER | RT31_C1_ALPHA | RT31_C1_XDIGIT, "f");
    CHECK_EQ(t[2], RT31_C1_DIGIT | RT31_C1_XDIGIT, "0");
    CHECK_EQ(t[3], RT31_C1_SPACE | RT31_C1_BLANK, "space");
    CHECK_EQ(t[4], RT31_C1_SPACE | RT31_C1_BLANK | RT31_C1_CNTRL, "tab");
    CHECK_EQ(t[5], RT31_C1_PUNCT, "!");
    CHECK_EQ(t[6], RT31_C1_CNTRL, "DEL");
    CHECK_EQ(t[7], 0, "a byte above 7Fh has no type");
    CHECK_EQ(t[8], 0, "80h has no type");

    memset(t, 0xEE, sizeof t);
    CHECK_EQ(rt31_strtype(RT31_CT_CTYPE1, "g\n", -1, t, &err), 1,
             "a NUL-ended string");
    CHECK_EQ(t[0], RT31_C1_LOWER | RT31_C1_ALPHA, "g");
    CHECK_EQ(t[1], RT31_C1_SPACE | RT31_C1_CNTRL, "line feed");
    CHECK_EQ(t[2], RT31_C1_CNTRL, "the NUL typed too");
    CHECK_EQ(t[3], 0xEEEE, "nothing past the NUL written");

    CHECK_EQ(rt31_strtype(2UL, "a", 1, t, &err), 0, "CT_CTYPE2 refused");
    CHECK_EQ(err, RT31_ERR_INVALID_FLAGS, "CT_CTYPE2's error");
}

static void test_compare(void)
{
    unsigned long err = 99;

    CHECK_EQ(rt31_compare(0, "abc", -1, "abc", -1, &err), 2, "equal");
    CHECK_EQ(err, 0, "equal, no error");
    CHECK_EQ(rt31_compare(0, "abc", -1, "abd", -1, &err), 1, "less");
    CHECK_EQ(rt31_compare(0, "abd", -1, "abc", -1, &err), 3, "greater");
    CHECK_EQ(rt31_compare(0, "ab", -1, "abc", -1, &err), 1, "a prefix is less");
    CHECK_EQ(rt31_compare(0, "abc", 2, "abX", 2, &err), 2,
             "counted lengths compared alone");
    CHECK_EQ(rt31_compare(0, "B", -1, "a", -1, &err), 1,
             "ordinal: B before a");
    CHECK_EQ(rt31_compare(RT31_NORM_IGNORECASE, "ABC", -1, "abc", -1, &err),
             2, "case folded");
    CHECK_EQ(rt31_compare(RT31_NORM_IGNORECASE, "B", -1, "a", -1, &err), 3,
             "case folded: b after a");
    CHECK_EQ(rt31_compare(0, "\x80", 1, "\x7F", 1, &err), 3,
             "bytes compared unsigned");
    CHECK_EQ(rt31_compare(RT31_SORT_STRINGSORT, "a", 1, "b", 1, &err), 1,
             "SORT_STRINGSORT taken");
    CHECK_EQ(rt31_compare(0x4UL, "a", 1, "b", 1, &err), 0,
             "NORM_IGNORESYMBOLS refused");
    CHECK_EQ(err, RT31_ERR_INVALID_FLAGS, "refused flag's error");
}

static void test_shortname(void)
{
    char out[16];
    unsigned long err = 99;

    memset(out, 'x', sizeof out);
    CHECK_EQ(rt31_shortname("C:\\a b\\file", out, sizeof out, &err), 11,
             "the path copied as given");
    CHECK(strcmp(out, "C:\\a b\\file") == 0, "the same path");
    CHECK_EQ(out[12], 'x', "nothing past the NUL written");
    CHECK_EQ(err, 0, "copied, no error");

    CHECK_EQ(rt31_shortname("C:\\a b\\file", out, 0, &err), 12,
             "cap 0 asks the size needed");
    CHECK_EQ(err, 0, "the size asked, no error");

    CHECK_EQ(rt31_shortname("C:\\a b\\file", out, 11, &err), 12,
             "a short buffer gives the size needed");
    CHECK_EQ(err, RT31_ERR_INSUFFICIENT_BUFFER, "short buffer's error");

    CHECK_EQ(rt31_shortname(0, out, sizeof out, &err), 0,
             "no path refused");
    CHECK_EQ(err, RT31_ERR_INVALID_PARAMETER, "no path's error");
    CHECK_EQ(rt31_shortname("x", 0, sizeof out, &err), 0,
             "no buffer refused");
    CHECK_EQ(err, RT31_ERR_INVALID_PARAMETER, "no buffer's error");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_version();
    test_lcmap();
    test_strtype();
    test_compare();
    test_shortname();
    printf("test_rt31: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
