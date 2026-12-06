/* Installer version reading for the engine and the scoped Setup launcher.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_INST_OS_H
#define RDCU_INST_OS_H

#include <windows.h>
#include <string.h>
#include "rdcu_scope.h"
#ifdef RDCU_SCOPE_GATE
#include "rdcu_release.h"
#endif

typedef LONG (WINAPI *PFN_RTLGETVERSION)(OSVERSIONINFOW *);

/* GetVersionExA can cap the reported version at 6.2 (record 0023
 * section 4.3, revision 13). Use RtlGetVersion when available and keep
 * the ANSI CSD string for NT reports.
 * Return 0 if the read fails. The size stays nonzero if only the exact
 * version could not be read. */
static int rdcu_inst_os_read(OSVERSIONINFOA *v)
{
    PFN_RTLGETVERSION rtl;
    OSVERSIONINFOW w;
    HMODULE nt;

    memset(v, 0, sizeof(*v));
    v->dwOSVersionInfoSize = sizeof(*v);
    if (!GetVersionExA(v)) {
        v->dwOSVersionInfoSize = 0;
        return 0;
    }
    /* Keep the same platform as later platform reads in full scope.
     * The 98-up gate needs the original report to detect a mismatch. */
    if (v->dwPlatformId == VER_PLATFORM_WIN32_WINDOWS) {
        return 1;
    }

    nt = GetModuleHandleA("ntdll.dll");
    rtl = nt != NULL ? (PFN_RTLGETVERSION)GetProcAddress(nt, "RtlGetVersion")
                     : NULL;
    memset(&w, 0, sizeof(w));
    w.dwOSVersionInfoSize = sizeof(w);
    if (rtl != NULL && rtl(&w) == 0) {
        v->dwMajorVersion = w.dwMajorVersion;
        v->dwMinorVersion = w.dwMinorVersion;
        v->dwBuildNumber = w.dwBuildNumber;
        return 1;
    }
    if (v->dwPlatformId == VER_PLATFORM_WIN32_NT &&
        (v->dwMajorVersion > 6 ||
         (v->dwMajorVersion == 6 && v->dwMinorVersion >= 2))) {
        return 0;
    }
    return 1;
}

#ifdef RDCU_SCOPE_GATE
static const char *rdcu_inst_os_refusal(const OSVERSIONINFOA *v)
{
    if (v->dwPlatformId == VER_PLATFORM_WIN32_WINDOWS) {
        HMODULE nt = GetModuleHandleA("ntdll.dll");

        /* The export identifies NT without asking for its version. */
        if (nt != NULL && GetProcAddress(nt, "NtClose") != NULL) {
            return "Turn off compatibility mode for Setup and run it again.";
        }
    }
    return rdcu_release_refusal(v->dwPlatformId == VER_PLATFORM_WIN32_NT,
                               v->dwMajorVersion, v->dwMinorVersion,
                               v->dwBuildNumber);
}
#endif

#endif
