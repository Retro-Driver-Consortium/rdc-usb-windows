/*
 * rdcu_rt31.h - the runtime unit of the x86 programs for Windows NT 3.1
 * (design record 0057, sections 5 and 13; question 1733), its pure half:
 * what the seven names the static C runtime of MSVC 6.0 imports, and NT
 * 3.1's KERNEL32.DLL does not export, do where the system lacks them.
 * rdcu_rt31w.c calls the system's own routine where it is there and these
 * where it is not; New-Rt31Object in scripts/build-programs.psm1 gives the
 * import names to the linker.
 *
 * No system header: the host suite (tests/host/test_rt31.c) builds it as
 * it stands. Each routine sets *err to 0, or to the Windows error the
 * system's routine would set, as its number.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef RDCU_RT31_H
#define RDCU_RT31_H

/* The Windows values the routines read and give, as winnt.h and winbase.h
 * define them. */
#define RT31_ERR_INSUFFICIENT_BUFFER 122UL
#define RT31_ERR_INVALID_FLAGS       1004UL
#define RT31_ERR_INVALID_PARAMETER   87UL
#define RT31_ERR_CALL_NOT_IMPLEMENTED 120UL

#define RT31_LCMAP_LOWERCASE 0x00000100UL
#define RT31_LCMAP_UPPERCASE 0x00000200UL

#define RT31_CT_CTYPE1 0x00000001UL
#define RT31_C1_UPPER  0x0001
#define RT31_C1_LOWER  0x0002
#define RT31_C1_DIGIT  0x0004
#define RT31_C1_SPACE  0x0008
#define RT31_C1_PUNCT  0x0010
#define RT31_C1_CNTRL  0x0020
#define RT31_C1_BLANK  0x0040
#define RT31_C1_XDIGIT 0x0080
#define RT31_C1_ALPHA  0x0100

#define RT31_NORM_IGNORECASE  0x00000001UL
#define RT31_SORT_STRINGSORT  0x00001000UL

#define RT31_PLATFORM_WIN32S  0UL
#define RT31_PLATFORM_WINDOWS 1UL
#define RT31_PLATFORM_NT      2UL

/* OSVERSIONINFOA's size, and OSVERSIONINFOEXA's. */
#define RT31_OSVI_BYTES   148UL
#define RT31_OSVIEX_BYTES 156UL

/* GetVersionExA's answer from GetVersion's: the major and minor version
 * and, on NT, the build; no service pack. */
typedef struct RT31_VER {
    unsigned long Major;
    unsigned long Minor;
    unsigned long Build;
    unsigned long Platform;
} RT31_VER;

/* GetVersion's value read as GetVersionExA gives it. size: the caller's
 * dwOSVersionInfoSize; one below OSVERSIONINFOA's is refused (0, error
 * ERROR_INSUFFICIENT_BUFFER). 1 with *out filled. */
int rt31_version(unsigned long getVersion, unsigned long size, RT31_VER *out,
                 unsigned long *err);

/* LCMapStringA in the ASCII range: LCMAP_UPPERCASE or LCMAP_LOWERCASE
 * alone, every byte outside A-Z and a-z as it is. n below 0: a NUL-ended
 * string, its NUL counted. cap 0: the length asked for. Any other flag, or
 * both, is refused (ERROR_INVALID_FLAGS); a cap too short too
 * (ERROR_INSUFFICIENT_BUFFER). Returns the bytes written, or 0. */
int rt31_lcmap(unsigned long flags, const char *src, int n, char *dst,
               int cap, unsigned long *err);

/* GetStringTypeA in the ASCII range: CT_CTYPE1 alone, the C1_ bits of
 * each byte as the C locale has them, 0 for a byte above 7Fh. n below 0: a
 * NUL-ended string, its NUL typed too. Any other type is refused
 * (ERROR_INVALID_FLAGS). Returns 1, or 0. */
int rt31_strtype(unsigned long info, const char *src, int n,
                 unsigned short *out, unsigned long *err);

/* CompareStringA as an ordinal compare of the bytes, NORM_IGNORECASE
 * folding A-Z to a-z; SORT_STRINGSORT taken as that order. Any other flag
 * is refused (ERROR_INVALID_FLAGS). n below 0: a NUL-ended string. Returns
 * 1, 2 or 3 (less, equal, greater), or 0. */
int rt31_compare(unsigned long flags, const char *a, int na, const char *b,
                 int nb, unsigned long *err);

/* GetShortPathNameA's answer where the system lacks it: the path as given,
 * copied. cap is the short buffer's size in characters; below the length
 * with its NUL, the size needed is returned (ERROR_INSUFFICIENT_BUFFER).
 * Returns the characters written without the NUL, the size with the NUL
 * needed, or 0 on a bad argument. */
int rt31_shortname(const char *longPath, char *shortPath, unsigned long cap,
                   unsigned long *err);

#endif
