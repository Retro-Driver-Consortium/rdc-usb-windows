/*
 * rdcu_rt31i.c - the runtime unit of the x86 installer programs for Windows
 * NT 3.1 (design record 0057, sections 5 and 13), the half that calls
 * Windows: the two names the installer's own code reaches that NT 3.1's
 * KERNEL32.DLL does not export (GetShortPathNameA, missing on NT 3.1
 * alone; GetSystemTimeAsFileTime, missing on NT 3.1 and 3.5).
 *
 * The object the build writes (scripts/build-programs.psm1,
 * New-Rt31InstallerObject) defines the import name each is called through
 * (__imp__GetShortPathNameA@12 and __imp__GetSystemTimeAsFileTime@4), set
 * to the routine here, so the linker takes neither from KERNEL32.LIB and
 * every call of them in the image comes here. Each looks the system's own
 * up in KERNEL32.DLL at each call and calls it where it is there; where it
 * is not, rdcu_rt31.c's answer, or GetSystemTime with SystemTimeToFileTime.
 *
 * Linked into the console, the script installer and the window alone, not
 * into the Tree (whose import list has neither name) nor SETUP.EXE or
 * RDCUFIN.EXE. This file never calls one of the two by its name, which
 * would come back here; it calls GetModuleHandleA, GetProcAddress,
 * GetSystemTime, SystemTimeToFileTime and SetLastError, which every system
 * it serves exports. x86 only.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <windows.h>
#include <string.h>
#include "rdcu_rt31.h"

typedef DWORD (WINAPI *PFN_RT31_SHORT)(LPCSTR, LPSTR, DWORD);
typedef void (WINAPI *PFN_RT31_FILETIME)(LPFILETIME);

/* The system's own routine, or NULL where KERNEL32.DLL does not export it.
 * Looked up at each call, as rdcu_rt31w.c's half is, so nothing is kept
 * between calls and no lock is needed. */
static FARPROC rt31i_k32(const char *name)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");

    return k != NULL ? GetProcAddress(k, name) : NULL;
}

static void rt31i_fail(unsigned long err)
{
    if (err != 0) {
        SetLastError((DWORD)err);
    }
}

DWORD WINAPI RdcuRt31GetShortPathNameA(LPCSTR longPath, LPSTR shortPath,
                                       DWORD cap)
{
    PFN_RT31_SHORT f = (PFN_RT31_SHORT)rt31i_k32("GetShortPathNameA");
    unsigned long err;
    int r;

    if (f != NULL) {
        return f(longPath, shortPath, cap);
    }
    r = rt31_shortname(longPath, shortPath, cap, &err);
    rt31i_fail(err);
    return (DWORD)r;
}

void WINAPI RdcuRt31GetSystemTimeAsFileTime(LPFILETIME out)
{
    PFN_RT31_FILETIME f =
        (PFN_RT31_FILETIME)rt31i_k32("GetSystemTimeAsFileTime");
    SYSTEMTIME st;

    if (f != NULL) {
        f(out);
        return;
    }
    /* GetSystemTime with SystemTimeToFileTime (design record 0057, section
     * 5): both are exported by NT 3.1. */
    GetSystemTime(&st);
    SystemTimeToFileTime(&st, out);
}
