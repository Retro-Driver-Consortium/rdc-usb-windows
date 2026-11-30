/*
 * rdcu_rt31.c - the runtime unit of the x86 programs for Windows NT 3.1
 * (design record 0057, section 13), its pure half: rdcu_rt31.h.
 *
 * The C runtime reaches these only where the system lacks the routine, and
 * there only after its wide form failed: its ___crtLCMapStringA,
 * ___crtGetStringTypeA and ___crtCompareStringA call LCMapStringW,
 * GetStringTypeW and CompareStringW first (record 0057, section 13), which
 * NT 3.1 exports. So the ASCII range is enough for what is left.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rdcu_rt31.h"

static int rt31_len(const char *s)
{
    int n = 0;

    while (s[n] != '\0') {
        n++;
    }
    return n;
}

int rt31_version(unsigned long getVersion, unsigned long size, RT31_VER *out,
                 unsigned long *err)
{
    if (size < RT31_OSVI_BYTES) {
        *err = RT31_ERR_INSUFFICIENT_BUFFER;
        return 0;
    }
    out->Major = getVersion & 0xFFUL;
    out->Minor = (getVersion >> 8) & 0xFFUL;
    if ((getVersion & 0x80000000UL) == 0) {
        out->Platform = RT31_PLATFORM_NT;
        out->Build = (getVersion >> 16) & 0x7FFFUL;
    } else {
        /* The high word is not the build outside NT. */
        out->Platform = out->Major >= 4UL ? RT31_PLATFORM_WINDOWS :
                        RT31_PLATFORM_WIN32S;
        out->Build = 0;
    }
    *err = 0;
    return 1;
}

int rt31_lcmap(unsigned long flags, const char *src, int n, char *dst,
               int cap, unsigned long *err)
{
    int i;

    if (flags != RT31_LCMAP_UPPERCASE && flags != RT31_LCMAP_LOWERCASE) {
        *err = RT31_ERR_INVALID_FLAGS;
        return 0;
    }
    if (src == 0 || cap < 0 || (cap > 0 && dst == 0)) {
        *err = RT31_ERR_INVALID_PARAMETER;
        return 0;
    }
    if (n < 0) {
        n = rt31_len(src) + 1;
    }
    if (n == 0) {
        *err = RT31_ERR_INVALID_PARAMETER;
        return 0;
    }
    if (cap == 0) {
        *err = 0;
        return n;
    }
    if (n > cap) {
        *err = RT31_ERR_INSUFFICIENT_BUFFER;
        return 0;
    }
    for (i = 0; i < n; i++) {
        char c = src[i];

        if (flags == RT31_LCMAP_UPPERCASE && c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        } else if (flags == RT31_LCMAP_LOWERCASE && c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        dst[i] = c;
    }
    *err = 0;
    return n;
}

static unsigned short rt31_ctype1(unsigned char c)
{
    unsigned short t = 0;

    if (c >= 0x80) {
        return 0;
    }
    if (c >= 'A' && c <= 'Z') {
        t |= RT31_C1_UPPER | RT31_C1_ALPHA;
    }
    if (c >= 'a' && c <= 'z') {
        t |= RT31_C1_LOWER | RT31_C1_ALPHA;
    }
    if (c >= '0' && c <= '9') {
        t |= RT31_C1_DIGIT | RT31_C1_XDIGIT;
    }
    if ((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) {
        t |= RT31_C1_XDIGIT;
    }
    if (c == ' ' || (c >= 0x09 && c <= 0x0D)) {
        t |= RT31_C1_SPACE;
    }
    if (c == ' ' || c == 0x09) {
        t |= RT31_C1_BLANK;
    }
    if (c < 0x20 || c == 0x7F) {
        t |= RT31_C1_CNTRL;
    }
    if (c > 0x20 && c < 0x7F && (t & (RT31_C1_ALPHA | RT31_C1_DIGIT)) == 0) {
        t |= RT31_C1_PUNCT;
    }
    return t;
}

int rt31_strtype(unsigned long info, const char *src, int n,
                 unsigned short *out, unsigned long *err)
{
    int i;

    if (info != RT31_CT_CTYPE1) {
        *err = RT31_ERR_INVALID_FLAGS;
        return 0;
    }
    if (src == 0 || out == 0) {
        *err = RT31_ERR_INVALID_PARAMETER;
        return 0;
    }
    if (n < 0) {
        n = rt31_len(src) + 1;
    }
    for (i = 0; i < n; i++) {
        out[i] = rt31_ctype1((unsigned char)src[i]);
    }
    *err = 0;
    return 1;
}

int rt31_compare(unsigned long flags, const char *a, int na, const char *b,
                 int nb, unsigned long *err)
{
    int i;
    int fold;

    if ((flags & ~(RT31_NORM_IGNORECASE | RT31_SORT_STRINGSORT)) != 0) {
        *err = RT31_ERR_INVALID_FLAGS;
        return 0;
    }
    if (a == 0 || b == 0) {
        *err = RT31_ERR_INVALID_PARAMETER;
        return 0;
    }
    fold = (flags & RT31_NORM_IGNORECASE) != 0;
    if (na < 0) {
        na = rt31_len(a);
    }
    if (nb < 0) {
        nb = rt31_len(b);
    }
    *err = 0;
    for (i = 0; i < na && i < nb; i++) {
        unsigned char x = (unsigned char)a[i];
        unsigned char y = (unsigned char)b[i];

        if (fold) {
            if (x >= 'A' && x <= 'Z') {
                x = (unsigned char)(x - 'A' + 'a');
            }
            if (y >= 'A' && y <= 'Z') {
                y = (unsigned char)(y - 'A' + 'a');
            }
        }
        if (x != y) {
            return x < y ? 1 : 3;
        }
    }
    if (na == nb) {
        return 2;
    }
    return na < nb ? 1 : 3;
}

int rt31_shortname(const char *longPath, char *shortPath, unsigned long cap,
                   unsigned long *err)
{
    int n;
    int i;

    if (longPath == 0 || shortPath == 0) {
        *err = RT31_ERR_INVALID_PARAMETER;
        return 0;
    }
    n = rt31_len(longPath);
    if (cap == 0) {
        *err = 0;
        return n + 1;
    }
    if ((unsigned long)n + 1 > cap) {
        *err = RT31_ERR_INSUFFICIENT_BUFFER;
        return n + 1;
    }
    for (i = 0; i <= n; i++) {
        shortPath[i] = longPath[i];
    }
    *err = 0;
    return n;
}
