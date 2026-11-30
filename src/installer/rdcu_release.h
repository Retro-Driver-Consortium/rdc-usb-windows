/* Setup eligibility for the release package scopes.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_RELEASE_H
#define RDCU_RELEASE_H

static const char *rdcu_release_refusal(int nt, unsigned long major,
                                       unsigned long minor, unsigned long build)
{
    build &= 0xFFFFUL;
#ifdef RDCU_SCOPE_98UP
    if ((nt && major < 5) ||
        (!nt && major == 4 && (minor == 0 || (minor == 10 && build < 2222))))
        return "This system is supported from release 2";
#else
    if (!nt && major == 4 && minor == 10 && build == 1998)
        return "Windows 98 First Edition (4.10.1998) is planned for release 2.";
#endif
    return 0;
}

#endif
