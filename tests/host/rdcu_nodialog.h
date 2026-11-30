/* Process-local crash policy for host tests and their altered copies.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_HOST_NODIALOG_H
#define RDCU_HOST_NODIALOG_H

#if defined(_WIN32) || defined(__NT__)
/* Do not include windows.h: some suites supply fake Windows interfaces. */
__declspec(dllimport) unsigned int __stdcall SetErrorMode(unsigned int);
#ifndef SEM_FAILCRITICALERRORS
#define SEM_FAILCRITICALERRORS 0x0001
#endif
#ifndef SEM_NOGPFAULTERRORBOX
#define SEM_NOGPFAULTERRORBOX 0x0002
#endif
#ifndef SEM_NOOPENFILEERRORBOX
#define SEM_NOOPENFILEERRORBOX 0x8000
#endif
#if defined(_MSC_VER) || defined(__MINGW32__)
#include <stdlib.h>
#endif
#if defined(_MSC_VER) || defined(__MINGW32__)
#include <crtdbg.h>
#endif
#endif

static void RdcuHostNoDialogs(void)
{
#if defined(_WIN32) || defined(__NT__)
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX |
                 SEM_NOOPENFILEERRORBOX);
/* VC6 and Open Watcom have no _set_abort_behavior. MinGW CRTs vary. */
#if (defined(_MSC_VER) && _MSC_VER >= 1400) || \
    (defined(__MINGW32__) && (defined(_UCRT) || __MSVCRT_VERSION__ >= 0x800))
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
#if defined(_MSC_VER) || defined(__MINGW32__)
    _CrtSetReportMode(_CRT_WARN, 0);
    _CrtSetReportMode(_CRT_ERROR, 0);
    _CrtSetReportMode(_CRT_ASSERT, 0);
#endif
#endif
}

#endif
