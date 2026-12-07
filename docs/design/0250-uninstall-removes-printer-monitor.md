# 0250 - Uninstall removes the owned RDC printer monitor

**State.** Proposed for the correction in
[issue 0087](../issues/0087-w98me-uninstall-leaves-printer-monitor.md)
(roadmap task 11.62). It answers the design points the issue left open.
Extends records 0040 (section 4.2) and 0082 (section 1).

## 1. What changes

The Windows 98 first edition, SE and Me uninstall removes the
`USB Printer Port (RDC)` key under
`HKLM\System\CurrentControlSet\Control\Print\Monitors` and
`rdcuprmn.dll` in the Windows SYSTEM folder when both are proved this
package's, and leaves them when they are not. The Windows 95 uninstall
keeps its own proof (the install record) and takes the same plan. One pure
function, `inst_prnmon_plan` in `rdcu_inst_core.c`, decides for both
systems from six readings: the key, its `Driver` value, its subkeys, the
DLL, the receipt and whether the DLL's bytes match the receipt.

## 2. Ownership evidence

On 98 and Me the monitor DLL is copied and registered by Windows' device
installer from `rdcuprn.inf`, not by Setup, so there is no copy for Setup
to record at the moment of placement. The trust boundary is the installer
image itself.

- The inventory. `rdcu_inst_core.c` carries the SHA-256 of every Windows
  98 and Me `rdcuprmn.dll` a release shipped (each release's
  `SHA256.TXT`) and of the pinned function-driver release
  (`scripts/class-release-files.sha256`). The host staging fails when one
  of those rows is missing from the table, so moving the pin updates it.
  Resident bytes equal to an inventory entry, at this package's DLL name,
  are this package's, whoever copied them; a pre-existing monitor from an
  earlier release (the Me case) is proved the same way.
- The receipt. The SHA-256 Setup verified or queued at SYSTEM, kept as the
  value `rdcuprmn.dll` under Setup's `Placed9x` key, flushed and read back.
  The refresh writes it only for inventory bytes, beside a registration
  naming `rdcuprmn.dll`. The uninstall accepts a receipt only when its hash
  is in the inventory too, since an earlier build of this change could
  write one for any bytes. It proves a registration whose DLL is gone, and
  is kept while the DLL waits for the restart.

Nothing in the installed folder or the package Setup runs from is proof:
`RDCUINST.LST` records names, not digests, so a staged copy can carry any
bytes. Bytes in neither the inventory nor a receipt are left, with their
registration. A build whose monitor is not a shipped one (a development
build) leaves its monitor in place.

On Windows 95 Setup itself copies the DLL and registers the monitor. Its
install record holds the DLL hash and the PRN intent line (record 0082),
and these are the receipt, but only when the record was read: the
record-lost fallback, which reads hashes from the package Setup runs from,
proves nothing about the monitor, and an unreadable record is an
unreadable reading. The rename-aside a stopped replacement leaves
(`rdcuprmn.RD~`) is read as the DLL when the DLL is missing, and is
restored for removal only when it is the file the plan proved, its bytes
read again against the record just before. While planning, the record is
read where a stopped write left it; exactly that file is taken up under
its own name, by one rename, only after the confirmation and the
monitor's readings, and only if it still holds, byte for byte, the record
planning read. The record parsed while planning is the one used; a
rename that fails stops the uninstall unchanged and never falls back to
another name, and the earlier names go with the final record cleanup.

## 3. The plan

- The plan is read before the uninstall changes anything: on 98 and Me
  before the queued replacements are withdrawn and the devices removed, on
  95 right after the confirmation, before the controllers. Any unreadable
  reading (key, `Driver`, subkey count, DLL, receipt, malformed receipt,
  receipt key, on 95 the install record beside a key or DLL) stops the
  uninstall there, with nothing changed. The readings are taken again just
  before the key is deleted, and the DLL's bytes just before it is deleted.
- A key whose `Driver` names another DLL, or has none, is someone else's:
  the key and any DLL are left and the uninstall still finishes; a DLL the
  receipt proves keeps its receipt (on 95, its record) for a later
  uninstall. A `Driver` too long for the read is another value. On 95 a
  missing `Driver` with the PRN intent is still ours (record 0082).
- A key with subkeys is kept with the DLL and the receipt, since Windows
  9x's `RegDeleteKeyA` deletes descendants (xHCI98's uninstall checks for
  the same reason before deleting its own key). The uninstall leaves a
  step; once the subkeys are gone, a later uninstall proves the monitor
  again from the inventory or the receipt.
- An owned key and DLL go: the key first, then the DLL, then the receipt.
- A missing DLL takes the key only when the receipt proves the
  registration; otherwise the key is left.
- A DLL beside no key goes when its bytes are proved.

## 4. The spooler

Windows 98 and Me offer no supported way to make a running spooler drop a
port monitor short of a restart. The route is restart-based: the key goes
first, so the next spooler start does not load the monitor. If the
spooler still holds the DLL, its deletion fails; the uninstall says to
restart Windows and run it again (the wording `file_remove_9x` uses), and
keeps the receipt. The run after the restart finds no key, the DLL and the
receipt, and removes the DLL. The Windows 95 path behaves the same way:
its record is kept while the DLL is left, and the next uninstall removes
it by the recorded bytes.

xHCI98: has no printer monitor. Its uninstall removes its own files by
name, leaves a file still in use with a step and the restart for the next
uninstall, and deletes its registry keys only when nothing else is in them,
for the same `RegDeleteKey` reason.

## 5. Tests and readings

Host cases drive the uninstall entry points, the whole 98 SE and Me
uninstall (`run_uninstall_9x_locked` over recorders for its other steps)
and `inst_w95_uninstall`, and reach their assertions on the revision
before this change as well; and the functions themselves:
`prnmon_prepare_9x`, `prnmon_remove_9x` and the refresh in `test_ext_eng`,
`prn_unregister` in `test_ext_w95w`, the plan and the inventory in
`test_w95`. They cover owned and loaded, foreign registration, foreign
bytes (also with a matching staged copy), a DLL replaced after its
receipt, each unreadable reading changing nothing, subkeys and the retry
after they go, the DLL held by the spooler and the run after the restart,
a failed key deletion, a missing DLL with and without proof, the 95 record
kept beside a kept receipt and the second uninstall, the 95 record lost or
unreadable, and the receipt a refresh saves only for shipped bytes.

Guest readings owed: Windows 98 first edition and SE with the RDC monitor
installed and loaded, and Me with a pre-existing RDC monitor; each
uninstalls, restarts where asked, and shows the key and DLL gone; one leg
with a foreign monitor and one with foreign bytes at `SYSTEM\rdcuprmn.dll`
show both kept byte for byte. The legs use a package whose 98 and Me
monitor is a shipped one (the inventory).
