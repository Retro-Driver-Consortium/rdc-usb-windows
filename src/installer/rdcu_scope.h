/* The installer's release scopes, and the two properties of them the code
 * tests (design record 0115 and its amendment for 0.1.4.0).
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * RDCU_SCOPE_98UP     release 1: Windows 98 SE and later only, no USB boot.
 * RDCU_SCOPE_NOBOOT   0.1.4.0: Windows 95 and NT 3.1 to 4.0 under
 *                     rdc-winwdm as well, still no USB boot.
 * (neither)           full: everything, USB boot included.
 *
 * RDCU_NOBOOT         set in both scoped builds: USB boot is hidden and its
 *                     switches are refused.
 * RDCU_SCOPE_GATE     set in both scoped builds: the entry points read the
 *                     system before anything else and refuse a Win32 report
 *                     given by a compatibility layer on NT.
 */
#ifndef RDCU_SCOPE_H
#define RDCU_SCOPE_H

#if defined(RDCU_SCOPE_98UP) && defined(RDCU_SCOPE_NOBOOT)
#error "RDCU_SCOPE_98UP and RDCU_SCOPE_NOBOOT are two scopes, not both"
#endif
#if defined(RDCU_SCOPE_98UP) || defined(RDCU_SCOPE_NOBOOT)
#ifndef RDCU_NOBOOT
#define RDCU_NOBOOT
#endif
#ifndef RDCU_SCOPE_GATE
#define RDCU_SCOPE_GATE
#endif
#endif

#endif
