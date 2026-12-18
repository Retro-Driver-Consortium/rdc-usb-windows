# 0269 - Refresh owned 9x INFs and retry finisher node cleanup

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

## Issue 0100

When Setup verifies the bindings of a shared function-driver image on
Windows 98 or Me, refresh the owned INF once the image is current or its
replacement is queued. Use the existing 9x install helper with the
verified package INF's short path. SETUPX manages the INF index
(DRVIDX.BIN and DRVDATA.BIN) and the device's InfPath, which can name an
8.3 alias in INF/OTHER. Renaming a new directory entry over the old one
could assign an alias from a gap in the short-name sequence and leave
the binding pointing at the wrong name.

Keep the image binding and ownership checks, including the RDC
provider, install section, CopyFiles and AddReg entries, image name,
and the gamepad's DriverVer check. Recheck ownership immediately
before each helper job. The helper can act on present devices. A
disconnected binding still participates in the image ownership check.
The row journal records each pending device as InfRefresh:<id> before
a job can change the shared INF. When a recorded device still reports
the saved binding but SETUPX has moved the alias, use the long OTHER
name and repeat the row ownership check. Log the device ID when a
recorded target cannot be verified. If the live binding resolves to
the current owned INF at the next scan, clear the receipt without
another helper job or restart request. When pruning an unchanged
InfPath receipt, clear it if a readable NTMPDriver or InfSection
proves the device has left the row. Log the discarded receipt. Keep
the receipt when the mismatch cannot be proved and ownership cannot
be verified. When a complete scan finds no eligible device, still run
receipt cleanup and keep the existing proof for the shared SYS image.
An incomplete scan keeps the receipts and leaves the image apply result
at -1 for a retry. The host fixture checks a receipt for a removed
device with an incomplete scan and with a complete scan. A failed
refresh names the INF and leaves a step owed. The image apply still
determines the image result and whether its replacement needs a
restart. Storage keeps its existing update rules.

The helper route creates no .TMP or .BAK file for an owned INF.
0.1.9.0 is unreleased and the swap existed only in unreleased candidate
kits, so no such files ever shipped. There is no shipped swap state to
recover or sweep on uninstall.

## Issue 0101

Two conditions could leave the finishing service's legacy device
node behind on Windows 2000.

First, the finishing service waited only a minute for Windows' own
installs before its first change. At the restart after an uninstall,
Found New Hardware windows are still open on a slow machine, so the
wait ended with the removal postponed to the next start; the service,
its journal key and the node it makes at every start were then still
there, which the release gate reads as residue. In the service the
wait is now as long as the barrier's, ten minutes. Only the finisher
running as the service uses that limit. A hand-started finisher and
Setup each wait one minute. The guidance asks the user to answer
any Found New Hardware windows and wait for the removal to finish.
A restart during the wait uses one of the three attempts. The journal
saves the attempt before entering the removal engine
(`src/installer/rdcu_inst_unj.c:441` and
`src/installer/rdcu_inst_unj.c:453`, with
`UNJ_ATTEMPTS` in `src/installer/rdcu_inst_unj.h:13`).

Second, when a finishing run still gives up and will retry, it makes
an immediate removal pass after the service stops. The next start
can create the node again, and the retry makes its own removal pass.

Windows 98 SE has no uninstall finisher, so the rig reads the give-up
path on Windows 2000 only.
Commit `7e093487f` cites record 0271 in error. This record and
`tests/guests/upgrade/x98/README.md` describe the give-up leg.
The Windows XP x86 installer has the same uninstall journal and
finisher. The rig would need XP-specific wizard handling to capture
and answer the prompt for an `xp-giveup` leg.

When the service removes its node as it retires, Windows 2000 can make
the instance after the service starts. After SCM accepts retirement,
the uninstall service opens a fresh all-device set for each probe,
sleeping up to twenty times at half-second intervals while the
instance is absent. It removes only the exact instance, then checks a
fresh set for its absence. After the dispatcher returns, the same
process makes one immediate removal pass if it used the waiting path
or gave up. Setup and manually started finishers use the immediate
removal path. Cleanup outcomes go to the log and do not change
uninstall completion or restart rules.

`inst_unj_remove_fin_node` needs no separate `inst_upg_lock`.
Setup registers `rdcufin` for automatic start and never starts it
(`src/installer/rdcu_inst_jrnw.c:762` and
`src/installer/rdcu_inst_jrnw.c:776`). The finisher takes the lock
itself in `fin_run` before touching the journal
(`src/installer/rdcufin.c:125`). The post-dispatcher pass runs after
the service has stopped (`src/installer/rdcufin.c:201` and
`src/installer/rdcufin.c:236`). Setup's immediate pass runs once
the service is absent or SCM has accepted its retirement
(`src/installer/rdcu_inst_jrnw.c:827` and
`src/installer/rdcu_inst_jrnw.c:1298`). Setup replays a finished
uninstall only if the finisher service is no longer running
(`src/installer/rdcu_inst_eng.c:52312`).

## Issue 0102

The maintainers classify the XP upgrade result as a defect fixed in
0.1.9.0. On Windows 2000 and XP, refresh a changed, earlier owned
function-driver INF before retiring its OEM copy. This covers MIDI,
gamepad, serial, audio and video where each is offered. CDC already
has an owned-INF route. The RDC printer INF serves 98 SE only. The
Vista and later image routes already install the verified driver-store
package, including its image and catalog.

Resolve the live OEM binding and require the RDC provider and evidence
for this row from the original INF name, known release bytes or an
owning staging transaction. Require readable DriverVer stamps for
the additional rows and keep a bound INF with a newer date or version.
Recheck the binding after staging. Use UpdateDriverForPlugAndPlayDevices
only for a present instance whose hardware ID names no peer in the
complete scan. Use the instance-specific INF install for shared IDs and
absent devices. Pass the verified package path, whose folder carries
the files Windows may need during the install. An unreadable image
binding is logged with the function driver's INF name. After
staging the video INF on NT 5, keep the ordinary ranked bind offer
even when a staging record already exists, so Windows can choose the
RDC package for a webcam using another driver.

A hand-bound model can lack any matching hardware or compatible ID
on the device. The XP MIDI INF exposes only such a model. When the
applicable models offer only a by-hand ID, Newdev returns
ERROR_NO_DRIVER_SELECTED, or the instance-specific compatible list
finds no driver, use the verified package to build a single-INF class
driver list for the same instance. The instance-specific fallback
also covers a shared or missing hardware ID. Include excluded drivers
and preserve separate model nodes on XP and later with
DI_FLAGSEX_NO_CLASSLIST_NODE_MERGE. Windows 2000 receives no such
flag. Read the by-hand ID from
the applicable INF models and select only a node whose primary
hardware ID matches it and whose provider is Retro Driver Consortium.
Recheck the previously owned binding before DIF_INSTALLDEVICE.
A missing model or SetupAPI failure leaves the refresh owed and is
logged. Readback must confirm the new binding even when the manual
install requests a restart.

Check the live binding again after the update before clearing its old
reference from the scan. The existing retirement path then removes the
old OEM copy if nothing names it. A failed update reports the INF and
leaves a step owed. A restart request remains in effect, and an OEM
copy still named by a device stays in use.
Audio recovery retries the committed binding before retirement because
the committed audio folder carries the complete package.

The host fixtures exercise the committed upgrade path with an older
owned MIDI INF, a foreign INF, an unverified RDC INF, a newer bound
INF and an update failure. They check the old OEM copy and the Setup
exit result. An ownership-check mutation must fail the fixture. Cover both
manual refresh entry points, a generic model ahead of the manual
model, a missing by-hand model, a foreign provider, a foreign old
binding, a failed install and failed readback. Removing the by-hand
ID check must fail a fixture. The follow-up host cases cover a shared
ID with a foreign peer, a missing hardware ID, the Windows 2000 and
XP flag settings, an unreadable binding log, and the ranked video offer
with an existing stage. The XP upgrade readings are in
`docs/testing/installer-inf-refresh-and-finisher-node.md`. The Windows
2000 guest reading of the by-hand route is UNREAD.

## Verification

Host fixtures exercise the helper route, a gap in the INF short names,
identical and foreign INFs, stale pending work, loss of ownership,
helper failure and unavailability, and the image queue and restart
state. They cover two devices sharing a moving alias, a foreign
replacement at the long path, receipt cleanup after restart,
a job-time NTMPDriver change, the next run's cleanup after a proven
NTMPDriver or InfSection mismatch, a retained receipt for an
unreadable section, and cleanup for an unticked row.
The 98 SE rig reads the Pico's status after its wizard wait with the
prebuilt startup probe. The recipe exports the Pico's Enum and Ports
keys, saves the owned INF by its long name under C:\WINDOWS\INF\OTHER,
and records the short and long names from DIR listings of INF and
INF\OTHER. The judge resolves the Ports key's InfPath using those
listings, with the main INF directory taking precedence for bare
names. The judge removes the media path that SETUPX adds to the
source-disk line (`1=%Disk%,,,"C:\RDCUSB\USBDRV\98-ME"`) in the
saved OTHER INF, then compares it with the candidate INF bytes. Any
other difference fails.
Host rig fixtures cover the late read, a different binding path, a
shadowing main-directory alias and previous INF bytes. The finisher fixtures check the first wait in each
launch context and the cleanup decisions without real delays. Read
the 98 SE upgrade and Windows 2000 uninstall legs again in guests.
