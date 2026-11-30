/*
 * rdcu_rt31w.c - the runtime unit of the x86 programs for Windows NT 3.1
 * (design record 0057, sections 5 and 13; question 1733), the half that
 * calls Windows.
 *
 * The object the build writes (scripts/build-programs.psm1, New-Rt31Object)
 * defines the import name each of the seven below is called through by the
 * C runtime of MSVC 6.0 (__imp__GetVersionExA@4 and the rest), set to the
 * routine here, so that the linker takes none of them from
 * KERNEL32.LIB and every call of them in the image comes here. Each
 * routine looks the system's own up in KERNEL32.DLL at each call and
 * calls it where it is there, so that a system that exports it gets the
 * same call as before; where it is not, which by docs/gap-analysis/
 * user-exports.csv is NT 3.1 alone, rdcu_rt31.c's answer.
 *
 * This file never calls one of the seven by its name: the call would come
 * back here. It calls GetModuleHandleA, GetProcAddress, GetVersion and
 * SetLastError, which every system exports. x86 only.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <windows.h>
#include <string.h>
#include "rdcu_rt31.h"

typedef BOOL (WINAPI *PFN_RT31_VEREX)(LPOSVERSIONINFOA);
typedef LPWCH (WINAPI *PFN_RT31_ENVW)(void);
typedef BOOL (WINAPI *PFN_RT31_FREEA)(LPSTR);
typedef BOOL (WINAPI *PFN_RT31_FREEW)(LPWSTR);
typedef int (WINAPI *PFN_RT31_LCMAP)(LCID, DWORD, LPCSTR, int, LPSTR, int);
typedef BOOL (WINAPI *PFN_RT31_TYPE)(LCID, DWORD, LPCSTR, int, LPWORD);
typedef int (WINAPI *PFN_RT31_CMP)(LCID, DWORD, LPCSTR, int, LPCSTR, int);

/* The system's own routine, or NULL where KERNEL32.DLL does not export it.
 * Looked up at each call: nothing is kept between calls, so the unit needs
 * no lock in the window's threads. */
static FARPROC rt31_k32(const char *name)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");

    return k != NULL ? GetProcAddress(k, name) : NULL;
}

static void rt31_fail(unsigned long err)
{
    if (err != 0) {
        SetLastError((DWORD)err);
    }
}

BOOL WINAPI RdcuRt31GetVersionExA(LPOSVERSIONINFOA info)
{
    PFN_RT31_VEREX f = (PFN_RT31_VEREX)rt31_k32("GetVersionExA");
    RT31_VER v;
    unsigned long err;
    DWORD size;

    if (f != NULL) {
        return f(info);
    }
    size = info->dwOSVersionInfoSize;
    if (!rt31_version(GetVersion(), size, &v, &err)) {
        rt31_fail(err);
        return FALSE;
    }
    /* OSVERSIONINFOA's fields, and OSVERSIONINFOEXA's past them, zero: no
     * service pack. Nothing past the larger of the two is written. */
    memset(info, 0, size < RT31_OSVIEX_BYTES ? size : RT31_OSVIEX_BYTES);
    info->dwOSVersionInfoSize = size;
    info->dwMajorVersion = v.Major;
    info->dwMinorVersion = v.Minor;
    info->dwBuildNumber = v.Build;
    info->dwPlatformId = v.Platform;
    return TRUE;
}

/* No wide block: the runtime then takes GetEnvironmentStrings's, as its
 * ___crtGetEnvironmentStringsA does where this answers NULL. */
LPWCH WINAPI RdcuRt31GetEnvironmentStringsW(void)
{
    PFN_RT31_ENVW f = (PFN_RT31_ENVW)rt31_k32("GetEnvironmentStringsW");

    if (f != NULL) {
        return f();
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/* Where the system has no routine to free the block, the block is left:
 * the runtime frees it once, at its start. */
BOOL WINAPI RdcuRt31FreeEnvironmentStringsA(LPSTR block)
{
    PFN_RT31_FREEA f = (PFN_RT31_FREEA)rt31_k32("FreeEnvironmentStringsA");

    return f != NULL ? f(block) : TRUE;
}

/* Only a block RdcuRt31GetEnvironmentStringsW gave reaches it, and with no
 * routine of the system's there is none. */
BOOL WINAPI RdcuRt31FreeEnvironmentStringsW(LPWSTR block)
{
    PFN_RT31_FREEW f = (PFN_RT31_FREEW)rt31_k32("FreeEnvironmentStringsW");

    return f != NULL ? f(block) : TRUE;
}

int WINAPI RdcuRt31LCMapStringA(LCID lcid, DWORD flags, LPCSTR src, int n,
                                LPSTR dst, int cap)
{
    PFN_RT31_LCMAP f = (PFN_RT31_LCMAP)rt31_k32("LCMapStringA");
    unsigned long err;
    int r;

    if (f != NULL) {
        return f(lcid, flags, src, n, dst, cap);
    }
    r = rt31_lcmap(flags, src, n, dst, cap, &err);
    rt31_fail(err);
    return r;
}

BOOL WINAPI RdcuRt31GetStringTypeA(LCID lcid, DWORD info, LPCSTR src, int n,
                                   LPWORD out)
{
    PFN_RT31_TYPE f = (PFN_RT31_TYPE)rt31_k32("GetStringTypeA");
    unsigned long err;
    int r;

    if (f != NULL) {
        return f(lcid, info, src, n, out);
    }
    r = rt31_strtype(info, src, n, (unsigned short *)out, &err);
    rt31_fail(err);
    return r ? TRUE : FALSE;
}

int WINAPI RdcuRt31CompareStringA(LCID lcid, DWORD flags, LPCSTR a, int na,
                                  LPCSTR b, int nb)
{
    PFN_RT31_CMP f = (PFN_RT31_CMP)rt31_k32("CompareStringA");
    unsigned long err;
    int r;

    if (f != NULL) {
        return f(lcid, flags, a, na, b, nb);
    }
    r = rt31_compare(flags, a, na, b, nb, &err);
    rt31_fail(err);
    return r;
}
