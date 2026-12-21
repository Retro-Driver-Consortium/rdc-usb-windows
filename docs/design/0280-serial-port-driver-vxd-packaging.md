# 0280 - Serial port driver VxD in the Windows package

**State.** Agreed.

This record serves roadmap tasks 17.4 and 8.15. The function-driver
design record 0038, section 11, supplies the serial port driver and child
model.

## Decided

- Windows 98 first edition, Windows 98 Second Edition and ME use the
  native set: rdcuser9.inf, rdcuser.sys and rdcusrpd.vxd, together in
  USBDRV\serial\98-me. Setup identifies Windows 98 first edition by
  build 1998 and Second Edition by build 2222 or later. With an unreadable
  or other 4.10 build, Setup leaves any existing serial binding alone and
  omits the serial offer.
- Windows 95 first release and OSR2 under rdc-winwdm use rdcuserw.inf,
  rdcuser.sys and rdcusrpd.vxd, together in USBDRV\serial\95. Serial
  there needs rdc-winwdm 1.6 or later; the general dependency stays 1.5
  or later.
- NT 3.1 to 4.0 under rdc-winwdm keeps rdcuserw.inf and rdcuser.sys.

## Setup

The media members are staged together. On Windows 98 and ME, SETUPX uses
RDCUSER.Port.Copy when it binds the Ports child to the same INF and
copies the VxD to SYSTEM. An existing installation uses the image replacement and restart
path for the VxD, including the .IN$ side file, only when its installed
bytes establish ownership. On native 9x and hosted Windows 95, if
SYSTEM\rdcusrpd.vxd is unrecognized or unreadable, Setup skips staging
the serial set and skips the serial INF refresh. It prints
"rdcusrpd.vxd from another installation is present; the serial driver was not updated"
once and reports steps remaining. The INF refresh of record 0269
recognizes the previous serial INF from the 0.1.9.0 inventory.

Uninstall uses the existing Windows device removal path for the serial
children and their driver registrations, before their adapter. It
follows the existing device removal policy for names in device keys.
If the Ports class key is gone, ownership is determined from the
surviving Enum entry under the existing stale-entry policy.
The VxD in SYSTEM is removed only on a match with the trusted release
inventory, as with the printer monitor in record 0250. A queued
replacement must finish before uninstall can remove the destination.

The function-driver pin moves at the cut. Its inventory supplies the
VxD digest. The Windows 95 set uses the same pinned VxD as the native
set. The cut retains the preceding pinned digest when it changes.
The function-driver build checks the VxD's service list.
The hosted image's added imports are checked against the existing
rdc-winwdm names table.

## Setup on Windows 95

rdc-winwdm before 1.6 does not set up the Ports child, so the new driver
would give no COM port under it. Setup reads DisplayVersion of
rdc-winwdm's uninstall key (Software\Microsoft\Windows\CurrentVersion\
Uninstall\WdmKit), which its Setup writes on every install and update.
The images carry no version. The version is in one place in the code,
WWDM_SERIAL_MAJOR and WWDM_SERIAL_MINOR (rdcu_inst_wwdm.h), which the
message uses too. With an earlier, absent or unreadable
version Setup says what serial needs, and neither records nor writes any
of the three files: a new installation gets no serial driver, and an
adapter of an earlier release keeps its INF and driver, and with them
what that driver gave it. The
exit code does not change for this. A later run with 1.6 updates them.

With 1.6 or later, an adapter installed by 0.1.5.0 to 0.1.9.0 needs no
change of its own. Its driver key has RdcUsbSerialVcomm 1, which those
INFs wrote, and that value selects the new driver's Ports child. Setup
leaves any other value alone, as it is the user's. After the restart the
driver makes the child and Windows matches it with the INF in INF\OTHER.

Setup puts the port driver in SYSTEM first, then the INF, and the image
last and only if the INF is in place. The image is what changes the
ports, so a run that fails earlier leaves the adapter with the image it
had. As with the image, the INF copies no file for the Ports
child, so Windows asks for no disk.

A later run with rdc-winwdm 1.6 has the missing port driver as work of
its own, even if no controller is ticked. Uninstall removes the Ports
children and then the adapters. It knows an adapter by its driver key,
rdcuser.sys under the loader *WDMKIT, which only rdcuserw.inf writes, so
an adapter whose INF copy is gone is removed too.

A run that is cut while it copies the port driver can leave a partial
SYSTEM\rdcusrpd.RD$. Setup does not take it for an installed file: the
next run writes it again, and uninstall removes it with the recorded port
driver. An unrecognized or unreadable rdcusrpd.vxd or rdcusrpd.RD~, the
name an earlier file is set aside under, skips serial alone. The message
gives the path of the file and the run reports steps remaining.

rdcuserw.inf also serves NT 3.1 to 4.0, where HOSTCTL imports every
model line. The Ports child's lines are therefore comments with the
prefix ";95 " in the shared file. The packaging takes the prefix off in
the Windows 95 folder's copy alone.

## Setup on Windows 2000 and XP x86

The serial media contains rdcuser2.inf, rdcuser.sys and rdcuserc.inf in
USBDRV\serial\nt-x86. Setup stages the Ports child INF from the immutable
local media before completing the serial transaction or refreshing an
adapter. The receipt records the child's own digest. Setup checks staging
again on reuse. A different recorded child digest starts a new
transaction and the earlier child INF is retired once unused. The adapter
INF remains available for Have Disk and Setup stages it when refreshing
an owned binding. Retirement keeps the current
receipts and any earlier receipt that owns a shared OEM copy. Setup accepts
complete older two-file media as evidence and holds media while a staged
or bound child can still need its files.

Setup recognizes the earlier Ports adapter INF by published digests and
refreshes it to the MultiPortSerial class. The MosChip models can bind by
hardware ID. For the manual model Setup verifies the old binding before
setting the new class, then reopens the devnode for class driver selection.
Setup carries RdcUsbSerialMinPort, RdcUsbSerialRxTransfers and
RdcUsbSerialRxSize to the new driver key, accepting DWORD and four-byte
binary settings. A read error in the old driver key, settings or parent
PortName leaves the device alone. Before changing the device, Setup
flushes a per-instance SerialMove receipt under the serial row with the
old binding, settings and present mask, and old COM claim. It records
the release attempt before freeing the stale claim so the install can
enumerate children without it. It never repeats the attempt, and it keeps
the claim when another device's PortName is the same or unread. A claim
left behind can cause the child to take a higher COM number.
After interruption Setup reads the live binding once to decide whether
to retry the old binding, install an unbound device or complete the
candidate binding. An indeterminate read leaves the receipt pending.
Setup drops receipts for missing devices and when the live binding
identifies another INF. On completion Setup records a restart before
writing changed settings as DWORDs. A resumed completion honors that
restart even if the values already match. Setup clears the parent's old
PortName and flushes the System hive before deleting the receipt.
Where SetupAPI's compatible driver selection itself changes the class, the
missing old binding does not stop the install of a device with a receipt.
Untick and uninstall clear receipts after successful row withdrawal
and prune the row. /list leaves receipts alone.

At the upgrade, each port takes the lowest free COM number starting at
RdcUsbSerialMinPort, usually the one it had, and saves it for the adapter.
Check the COM number in Device Manager.

The child reports SilentInstall, and rdcuserc.inf is in place when it
appears. The x86 serial set has no catalog, so Windows XP still opens the
Found New Hardware wizard for each child, with the Windows Logo prompt.
Two emulator readings of rdc-usb-function-drivers on Windows XP SP3 show
it: the child had its COM port where the wizard was answered and no driver
where it was not. The same happens at the upgrade, since the class change
starts the adapter inside Setup. Setup does not wait for the wizard.

On Windows 2000 SP4 with an unsigned set, one single-port adapter and
both INFs staged beforehand, four emulator installs of
rdc-usb-function-drivers (three FTDI, one CH340) installed the COM port
child without input. No wizard and no digital signature message for the
child was seen; a box that closed by itself between two pictures could be
missed. The messages seen were for staging the INFs and for the adapter.
Not read: a child INF that is not staged first, a multi-port adapter, a
signed set and the move of a 0.1.9.0 adapter. The maintainers approved
the guide wording that Windows can open the wizard.

Setup verifies a bound serial child against the child INF, including
earlier complete media. A later release that changes rdcuserc.inf must
also refresh the bound children. Uninstall leaves device removal to
Device Manager and removes the owned staged INFs and PNF files once
unused. It keeps an in-use INF and its receipt for a later uninstall.
The rdcuser service is installed by Windows for the devices.

Host fixtures exercise staging, failure and reuse, ownership and media
retirement, manual and hardware-ID refresh, settings and COM release,
and uninstall. Guest readings on Windows 2000 and XP are owed to check
the Ports binding and the upgrade and uninstall paths. The XP rig keeps
the machine on and holds its final read until no install dialog has been
open for a while. A wizard answer is a note. The final state decides: the
child bound to the candidate rdcuserc.inf and started, its COM port
opened and no PortName on the parent.
For uninstall exit 2 or 4, the judge reads Setup's reported outcome
and requires the retained serial OEM INF to match the corresponding
parent or child binding in the final snapshot.

## Function-driver dependencies

rdc-usb-function-drivers supplies the Windows 95 and Windows 98 first
edition driver support, and the INF content for Windows 98. The Windows
95 Ports child in rdcuserw.inf has the values of rdcuser9.inf's. A
placeholder comment held rdcuserw.inf out of a cut until the Windows 95
readings below; it is removed, and the cut checks still reject it if it
comes back. The function-driver design also
describes the separate INT 14h interface.

## Checks

Host fixtures check offers and staging separately on 98 first edition,
Second Edition and ME. They also check a previous INF, replacement and
restart detection for an owned VxD, preservation of an unknown VxD on
update and uninstall, and a serial child with a missing Ports key.
Windows 95 host fixtures check the version forms, an earlier rdc-winwdm
on a new and on a 0.1.9.0 installation, and a failed copy of each of the
three files. Altered copies of rdcuserw.inf check that NT reads none of
the Windows 95 lines and that they bind only the Ports child.
Source checks cover the hosted import list and the INF placeholder.
Guest readings check the Ports binding, the VxD copy, opening the COM
port, restart after a queued update, and removal of the VxD, child and
Ports registration on uninstall.

## Windows 95 readings

Emulator readings, one run each, on Windows 95 first release and OSR2
in QEMU with an xHCI controller. The kit was an unsigned test ZIP of
branch head ab44757b9 (t95a.zip, SHA-256
71b3118fdb683ef498de590520caceede921d0d9219e66ee98c125974136e690), not
a release candidate. Its USBDRV\serial\95 held rdcuserw.inf
(af0a4d2f15c18a43819a9012219c45df1ad7953ab2a3ca28edf7402bafaf2a4d),
rdcuser.sys (c014e24249610c7ada70de33e0121b729761bc57edb289eb0a669fdb3ecdde24)
and rdcusrpd.vxd (5a1489a8a715d3d499a894e9064742131cf25fe584e2589adf9c379ae73b98e6).
rdc-winwdm was the 1.6 test kit, and 1.5 for the earlier-version legs,
each installed by its own Setup. The later commits change error paths of
Setup and documents only.

| Leg | What was read | First release | OSR2 |
|---|---|---|---|
| A, fresh install, FTDI 0403:6001 | the three files by hash, the Ports child (*vcomm, rdcusrpd.vxd), COM3 opened, 4 KB echoed at 9600 and 115200 | pass | pass |
| B, replug and restart | COM3 again, echo | pass | pass |
| C, uninstall and restart | no file, INF copy, COM entry or adapter devnode left; an empty Enum\RDCUSER key stays | pass | pass |
| D, upgrade from 0.1.9.0 on 1.6, CDC-ACM 2341:0043 | as A to C after the upgrade | pass | pass |
| E, upgrade from 0.1.9.0 on 1.5 | the "1.6 or later" line, exit 3, rdcuserw.inf and rdcuser.sys of 0.1.9.0 byte for byte, no rdcusrpd.vxd, COM3 as before | pass | pass |
| F, 1.6 over 1.5, Setup again | as D | pass | pass |
| G, fresh install on 1.5 | none of the three files, the rest installed | pass | pass |

On the first release each New Hardware Found box (the root hub, the
adapter, and after an upgrade the port) was answered with driver from
disk and C:\WINDOWS\INF\OTHER; no file was asked for. On OSR2 no
question came for the adapter. 0.1.9.0's Windows 95 INF has no
0403:6001, so the upgrade legs used a CDC-ACM device. A reading with
rdc-winwdm 1.5 gave the port no name and no COM number on either edition,
which is why serial there needs 1.6. Results: the rig's legs
rig95-t95a-abc, -d, -ef and -g on each system.
