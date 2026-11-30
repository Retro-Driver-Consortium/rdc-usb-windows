# Retry burst bridge, core record 0078 step 3

Host-only readings; no guest or physical-controller reading.

rdcu_hcd_retry.c deletes seconds rounding, the input calculation,
HcdRetryThreadStep, HcdRetryCommitLocked and HcdRetryRecoverEndLocked.
The core owns those bodies and calls them from its work/recovery sequence.
HcdRetryResumeLatched temporarily calls XhciRetryInputsLocked with hc->Core;
step 4 retires that seam. Windows retains the resume's delivery operation,
system-time query and status calculation until that step. The three old
work/recovery declarations leave rdcu_hcd.h. No setting or INF changes.

The source-range comparison follows the core's pinned source intervals.
Permitted regions inside the moved intervals leave the Windows comparison;
the remaining resume call and removed declarations have narrow pinned
regions. Field-move counts for this file fall from 7 to 3 (group 1),
2 to 0 (group 3), and 21 to 4 (group 4). The two changed manifest rows
are refreshed in the lane fragment. Contract minor 26 is retained.

The images below were built with core.commit naming e20a2a54 and the
step 3 core working-tree changes present. These are builds of the changed
sources, not of e20a2a54's unchanged sources. The lane's pair commits the
core half first, then updates core.commit before committing this half.

| Check | Result |
|---|---|
| arrival.py check | 160 files, 584307 tokens, 1410 regions in 79 files, 143 line rules; 0 differences |
| Core range moves read by arrival | 15 sources, 3 whole files, 233 moved ranges |
| Field moves | 12 entries, 239 fields, 1392 sites in 21 files |
| build-wdm.ps1 | All four images link; exit 0 |
| Import checks, release and QEMU | 12 binaries per flavour within their lists; xHCI x86 76/77, amd64 66/67 imports |
| Settings | 194 settings documented and supplied; 2 not-arrived names, 31 data-name sites |
| IRQL and locks | 34 files, 1192 functions, 0 missing tags or lock statements, 0 gaps |
| Fragments | 25 fragments of 10 lists gather |
| Text | 1576 files, ASCII and CRLF |

| rdcuxhci.sys | Bytes | Warning lines |
|---|---:|---:|
| x86 release | 568621 | 270 |
| x86 QEMU | 666301 | 272 |
| amd64 release | 625152 | 0 |
| amd64 QEMU | 1214464 | 12 |

Warning counts match step 2. The core record reports the selected host
suites and altered copies. No host logic moved into the core carries an
operating-system header or type. The ordinary state scan stops in its
self-test with access denied creating a subfolder under the requested
scratch TEMP, so its self-test is not reported as passed. Final list
regeneration and the resume/status cutover belong to step 4, followed by
the required emulator readings.

Surface evidence was also read by calling check-surface.py's run_check
on the actual x86 objects, separated by their core source ownership:
52 driver and 69 core objects in each flavour, 377 names taken in release
and 468 in QEMU, 0 unlisted against the contract and part. This direct
scan does not run the blocked self-test. The amd64 objects use /GL and
have no readable native symbol table; their surface is not claimed as
checked. The normal surface self-test fails at the same scratch-subfolder
creation as the state scanner. Step 4's final scans still owe their
self-tests and native amd64 objects.

A supplemental direct state inventory was stopped before it produced a
result; no successful state inventory is claimed for this step.
