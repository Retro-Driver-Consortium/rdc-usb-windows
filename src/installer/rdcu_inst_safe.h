/* rdcu_inst_safe.h - where the installer and the USB Tree start programs
 * and load libraries from, and the uninstall's private copy (design record
 * 0002, section 9.2: adopted for the work, open to the maintainers).
 *
 * A code review found three openings, each of which let a program of the
 * user's own, running without elevation, have code run elevated:
 *
 * - the uninstall run from the installed copy put its temporary copy in a
 *   folder of a fixed name under TEMP (a folder the user's own programs can
 *   write), overwrote whatever was there and started it, without checking
 *   the folder or holding the copy until it had started;
 * - libraries and programs were named bare (LoadLibraryA("version.dll"),
 *   "rundll32.exe", "control.exe"), so Windows looked for them first in
 *   the program's own folder, which for a package is wherever it was
 *   unpacked;
 * - and the run from the installed copy ended before its copy had done the
 *   uninstall, so a script got exit code 0 whatever the uninstall did.
 *
 * This file is the pure half: the private folder's name, the starter's
 * exit code, the Tree's command line for a device's properties. Pure C, no
 * Windows header; tests\host\test_safe.c. rdcu_inst_safew.c is the half
 * that asks Windows. Both are this project's own, outside the arrival
 * plan. */

#ifndef RDCU_INST_SAFE_H
#define RDCU_INST_SAFE_H

#include <stddef.h>

/* The uninstall's private folder under TEMP: "RDCU", four hex digits, a
 * dot, three hex digits, 8.3 (on 98 SE and ME the helper, a Win16
 * program, runs from it). A name already taken is never used: another
 * name is tried, up to INST_UNDIR_TRIES of them. */
#define INST_UNDIR_LEAF_CHARS   13
#define INST_UNDIR_TRIES        16

/* The leaf for a seed (any 32-bit value; only 28 bits are used). */
void inst_undir_leaf(char *out, size_t cap, unsigned long seed);
/* 1 when leaf has that form (either case). */
int inst_undir_leaf_ok(const char *leaf);
/* The seed for try n, from values of the moment (a tick count, the
 * process id, a counter's low part): mixed, so that two runs or two tries
 * do not give neighbouring names. */
unsigned long inst_undir_seed(unsigned long tick, unsigned long pid,
                              unsigned long counter, unsigned long n);

/* The exit code the run from the installed copy returns, from what its
 * copy ended with: the copy's own code where it is one of the installer's
 * (0 to 5), else 2 (failed); 2 too where the copy could not be waited for
 * or its code read (got 0). */
int inst_un_child_code(int got, unsigned long code);

/* The Tree's command line for a device's properties in Device Manager:
 * "<rundll>" <devmgr>,DeviceProperties_RunDLL /DeviceID <id>. 0 when it
 * does not fit, or when a path holds a quote, or the library's path a
 * space or a comma (rundll32 reads the library's name up to the comma and
 * takes no quotes there on every system). */
int inst_props_cmd(char *out, size_t cap, const char *rundll,
                   const char *devmgr, const char *id);

#endif
