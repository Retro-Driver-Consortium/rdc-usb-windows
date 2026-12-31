/*
 * rdcu_coex.h - whether a controller's start may take it beside WINUSB's
 * NT driver, the pure half (design record 0061, section 7 and step 5;
 * roadmap questions 1437 and 1457 to 1460).
 *
 * On NT 3.1 to 4.0, under rdc-winwdm's WDMHOST.SYS, nothing lists the
 * controllers another stack runs, so WINUSB 1.4's NT driver and this
 * project's drivers can both take one. rdcuxhci.sys and rdcuehci.sys
 * therefore ask, at each controller's start, whether WINUSB's NT driver is
 * loaded: by opening its device by name, \Device\WinUsbDev or, before
 * WINUSB 1.4's rename (question 1319), \Device\UsbNtDev. A name not found
 * is WINUSB absent; an open that succeeds, or fails in any other way, is
 * WINUSB present, and the start takes nothing.
 *
 * The kernel half (rdcu_coexk.c) reads the system's version and makes the
 * opens; this half decides from what they gave:
 *
 *   - RdcuCoexMajor: the major version in the text of the value
 *     CurrentVersion under Software\Microsoft\Windows NT\CurrentVersion
 *     ("3.51", "4.0", "5.0");
 *   - RdcuCoexAsk: whether the opens are made at all: on the NT kernel,
 *     unless the version read says 5 or more (2000 and later, where a
 *     controller's devnode has one function driver, section 7, and
 *     WINUSB's NT driver may run other controllers of the same machine);
 *     not on VMM (Windows 95 under WINWDM.386, 98, ME), whose half waits
 *     for rdc-winwdm's way to tell a loaded VxD (section 7);
 *   - RdcuCoexOpen and RdcuCoexVerdict: one open's answer, and the verdict
 *     of the two, the newer name first;
 *   - RdcuCoexTakes and RdcuCoexWhy: whether the start goes on, and the
 *     words of its log line;
 *   - RdcuCoexOldNt, RdcuCoexHostedPath and RdcuCoexPageVersion: the
 *     system's version for the callers that need it alone: whether
 *     CurrentVersion says NT 3.1 to
 *     4.0, whether DriverEntry's registry path is one the NT 3.1 to 4.0
 *     host gives, and the kernel's shared data page's version, read only
 *     on the NT kernel by fact and never on NT 3.1 to 4.0, not by the WDM
 *     level answered (design record 0025, section 5);
 *   - RdcuCoexLegacyNt and RdcuCoexNt6: the two facts as one, and whether
 *     the system's own NT 6 services may be used, never on NT 3.1 to 4.0
 *     whatever level their host answers.
 *
 * No header of any system is included and no type of one is used, so each
 * kit and the host tests build the same text. C89.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef RDCU_COEX_H
#define RDCU_COEX_H

#ifdef __cplusplus
extern "C" {
#endif

/* The status the I/O manager gives for a name that is not in the object
 * name space (STATUS_OBJECT_NAME_NOT_FOUND, ntstatus.h). */
#define RDCU_COEX_STATUS_NAME_NOT_FOUND 0xC0000034UL

/* The first major version of the systems that are not asked: 2000's. */
#define RDCU_COEX_MAJOR_NOT_ASKED       5UL

/* The most digits of a major version read; more is no version. */
#define RDCU_COEX_MAJOR_DIGITS          3U

/* One open's answer (RdcuCoexOpen). */
#define RDCU_COEX_OPEN_ABSENT           0U  /* the name is not there */
#define RDCU_COEX_OPEN_FOUND            1U  /* opened */
#define RDCU_COEX_OPEN_UNSURE           2U  /* failed otherwise: present */

/* The verdict (RdcuCoexVerdict): the kind in bits 0 to 7, the name that
 * decided it in bits 8 to 15. */
#define RDCU_COEX_KIND_NOT_ASKED        0UL /* nothing opened: taken */
#define RDCU_COEX_KIND_ABSENT           1UL /* neither name: taken */
#define RDCU_COEX_KIND_FOUND            2UL /* a name opened: left */
#define RDCU_COEX_KIND_UNSURE           3UL /* an open failed: left */

#define RDCU_COEX_NAME_NONE             0UL
#define RDCU_COEX_NAME_WINUSBDEV        1UL /* \Device\WinUsbDev */
#define RDCU_COEX_NAME_USBNTDEV         2UL /* \Device\UsbNtDev */

#define RDCU_COEX_KIND(v)               ((v) & 0xFFUL)
#define RDCU_COEX_NAME(v)               (((v) >> 8) & 0xFFUL)

/* The major version in the text of CurrentVersion: `text` its UTF-16
 * characters, `bytes` its length in bytes as the registry gave it (a
 * terminating zero included or not). 1 with *major set when the text
 * begins with one to RDCU_COEX_MAJOR_DIGITS decimal digits followed by a
 * period, a zero character or its end; else 0 and *major 0. Pure: it reads
 * its arguments alone. Any IRQL at which the text may be read; no lock
 * needed, any may be held. */
unsigned int RdcuCoexMajor(const unsigned short *text, unsigned long bytes,
                           unsigned long *major);

/* 1 when the opens are made: `nt` 1 when the kernel is surely NT's
 * (RdcuPlatIsNt), `have` 1 when RdcuCoexMajor read a major, `major` it.
 * Pure. Any IRQL; no lock needed, any may be held. */
unsigned int RdcuCoexAsk(unsigned int nt, unsigned int have,
                         unsigned long major);

/* 1 when the system is NT 3.1 to 4.0 by its CurrentVersion: `nt` 1 when
 * the kernel is surely NT's (RdcuPlatIsNt), `have` and `major` as
 * RdcuCoexMajor gave them; a version not read is not taken as old (a boot
 * driver of 2000 and later starts before the value is there). The rule of
 * rdcucm.sys's CmHpOldNt (design record 0066, section 5.1). Pure. Any
 * IRQL; no lock needed, any may be held. */
unsigned int RdcuCoexOldNt(unsigned int nt, unsigned int have,
                           unsigned long major);

/* 1 when the registry path DriverEntry was given is the form rdc-winwdm's
 * NT host, WDMHOST.SYS, gives a driver it hosts on NT 3.1 to 4.0: the
 * host's own registry path with \Drivers\<service> after it (its
 * hostDriver), so the whole of
 * \Registry\Machine\System\<set>\Services\<host>\Drivers\<service>, <set>
 * CurrentControlSet or ControlSet and three digits, <host> and <service>
 * one component each (at least one character, no backslash, no NUL) and
 * nothing after <service>; any case. The system's own loader gives
 * ...\Services\<service>. A fact at DriverEntry whether or not
 * CurrentVersion can be read yet (a boot start under the host). `path` is
 * its UTF-16 text, `bytes` its length in bytes as a UNICODE_STRING holds
 * them; it need not be terminated; none, empty or an odd length is 0.
 * Pure. Any IRQL at which the text may be read; no lock needed, any may
 * be held. */
unsigned int RdcuCoexHostedPath(const unsigned short *path,
                                unsigned long bytes);

/* 1 when the system is NT 3.1 to 4.0 by either fact, the one
 * classification rdcuxhci.sys caches at DriverEntry: `nt` 1 when the
 * kernel is surely NT's (RdcuPlatIsNt), else 0 whatever the rest says;
 * then RdcuCoexOldNt(nt, have, major) or RdcuCoexHostedPath(path, bytes).
 * Pure. Any IRQL at which the text may be read; no lock needed, any may
 * be held. */
unsigned int RdcuCoexLegacyNt(unsigned int nt, unsigned int have,
                              unsigned long major,
                              const unsigned short *path,
                              unsigned long bytes);

/* 1 when the system's own NT 6 services may be used: the NT kernel by
 * fact (`nt`), WDM 6.0 answered (`wdm60`) and not NT 3.1 to 4.0
 * (`legacyNt`, RdcuCoexLegacyNt's answer). rdc-winwdm's 6.00 option
 * answers WDM 6.0 on Windows 95, 98, ME and on NT 3.1 to 4.0, whose host
 * gives line interrupts alone (its IoConnectInterruptEx connects a
 * message request through the fallback routine to the line) and no
 * Vista WMI reader, so none of them is NT 6 here (design record 0025,
 * section 5). On Windows 2000 and later `legacyNt` is 0 and the answer is
 * the level's. Pure. Any IRQL; no lock needed, any may be held. */
unsigned int RdcuCoexNt6(unsigned int nt, unsigned int wdm60,
                         unsigned int legacyNt);

/* The kernel's shared data page's version (KUSER_SHARED_DATA's
 * NtMajorVersion and NtMinorVersion), read only where the page is there
 * and known to hold them (design record 0025, section 5): `nt` 1 when the
 * kernel is surely NT's (RdcuPlatIsNt), `oldNt` 1 when the system is
 * NT 3.1 to 4.0 by either fact: RdcuCoexOldNt's or RdcuCoexHostedPath's.
 * Then `majorField` and `minorField`, the addresses of the two fields, are
 * read and 1 is returned with *major and *minor set. Else neither address
 * is read, *major and *minor are 0 and 0 is returned: Windows 95 under
 * WINWDM.386, 98 and ME have no such page (a read faults), whatever WDM
 * level their host answers, and what NT 3.1 to 4.0 hold there is not known
 * on every version (0.0 read on 3.51). Pure but for the two reads. Any
 * IRQL; no lock needed, any may be held. */
unsigned int RdcuCoexPageVersion(unsigned int nt, unsigned int oldNt,
                                 const volatile unsigned long *majorField,
                                 const volatile unsigned long *minorField,
                                 unsigned long *major, unsigned long *minor);

/* Whether the PDO of a hub completes the request of IRP code `major` with
 * success, as the hub's FDO does (issue 0123): an open, a close or a
 * cleanup, on NT 3.1 to 4.0 alone. There an open that asks for no access is
 * given to the device object that has the name and not to the top of its
 * stack, and the requests on the handle go to the top. `oldNt` as for
 * RdcuCoexPageVersion; `hub` 1 for the root hub's PDO and an external
 * hub's. Pure. Any IRQL; no lock needed, any may be held. */
unsigned int RdcuCoexHubOpens(unsigned int oldNt, unsigned int hub,
                              unsigned int major);

/* RDCU_COEX_OPEN_*: the answer of one open by name, from its NTSTATUS.
 * Pure. Any IRQL; no lock needed, any may be held. */
unsigned int RdcuCoexOpen(unsigned long status);

/* The verdict: `ask` RdcuCoexAsk's answer, `newer` the status of the open
 * of \Device\WinUsbDev, `older` that of \Device\UsbNtDev, read only when
 * `newer` is a name not found (the kernel half then makes that open; it
 * need not make it otherwise). Pure. Any IRQL; no lock needed, any may be
 * held. */
unsigned long RdcuCoexVerdict(unsigned int ask, unsigned long newer,
                              unsigned long older);

/* 1 when the controller may be taken (nothing asked, or neither name);
 * 0 when it is left to WINUSB. Pure. Any IRQL; no lock needed. */
unsigned int RdcuCoexTakes(unsigned long verdict);

/* The words of the log line for a verdict, ASCII, never NULL. Pure. Any
 * IRQL; no lock needed. */
const char *RdcuCoexWhy(unsigned long verdict);

#ifdef __cplusplus
}
#endif

#endif
