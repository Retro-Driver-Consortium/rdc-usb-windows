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
  there needs rdc-winwdm 1.6 or later. From 0.2.4.0 Setup needs 1.7 or
  later on Windows 95 for everything (record 0054, section 9), so the
  separate serial rule and its line are gone from Setup; what the sections
  below say of an earlier rdc-winwdm holds for the releases before.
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
As in 0.1.9.0, a Have Disk rdcuser9.inf from an older kit is not recognized.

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

## Setup on 64-bit Windows

Roadmap task 8.16. rdc-usb-function-drivers builds the whole amd64 serial
driver (its task 9.3, its design record 0038, section 13): rdcuser2.inf
and rdcuserc.inf carry NTamd64 models and name rdcuser.cat for amd64.
The package carries them in USBDRV\serial\nt-x64 as rdcuser2.inf, the
amd64 rdcuser.sys, rdcuserc.inf and rdcuser.cat, the release's signed
bytes unchanged, as the audio, gamepad and MIDI sets are carried.

What decides whether the set is carried is the pinned function-driver
release's own content, not this package's version: the set came with a
function-driver release later than the version rule of the 98-me and
nt-x86 sets, and the audio catalog was brought in the same way. The
pinned release has all four files or none; one, two or three of them
stop the packaging, the base download check and, through the inventory
refresh's mapping of every release file, the cut. A package made on a
release before the set carries no USBDRV\serial\nt-x64 and Setup does
not offer serial on 64-bit Windows from it.

On 64-bit Vista and 7 an installed adapter and its Ports children are
bound through two driver store packages, one of rdcuser2.inf and one of
rdcuserc.inf, each with the shared image and catalog. An update verifies,
stages and rebinds each device from the package of its own INF
(fn_image_inf, fn_release_store); test_ext_eng.c, test_serial_x64_pair,
covers both, a child package that does not verify, alone and after a
restart the adapter already asked for, a store path of the other INF, and
/list.

Setup offers serial on XP x64 and on 64-bit Vista and 7, the systems of
task 8.16, when the package has the four files. The media list of the
local copy has the four names, the catalog last; the steps are those of
2000 and XP x86 above: the Ports child INF staged from the local media,
the adapter INF for Have Disk, the same receipts, refresh, retirement and
uninstall. As for the other signed 64-bit sets, Setup adds the shared
function-driver certificate before it stages them, and uninstall keeps
it while a device is bound to rdcuser2.inf or rdcuserc.inf whose catalog
is the release's (by its digest, else by its signer, else by Setup's own
copy of an earlier release's media). The digest in Setup is a
zero placeholder until the pinned release has rdcuser.cat, and the cut
sets it from the inventory. The signing of the package leaves the set
out of its plan, as audio's, and the signed download's check
(fill-sign-win.py) holds the four files to the pinned bytes.

Host checks cover the offer and its systems, the four members and their
package paths, the 64-bit media list, the trust rows and placeholder, the
packaging's whole-or-none rule, the scope pattern and the download check.
Guest readings on XP x64 and 7 x64 are owed with the release that
carries the set.

## Uninstall: the kept COM numbers on Windows NT

On Windows NT, rdcuser.sys keeps each adapter's COM number in a
registry key of its own, one REG_SZ value per adapter identity with the
COM name as data and no subkey (rdc-usb-function-drivers' design record
0038, section 12). Under WDMHOST the key is
HKLM\SYSTEM\CurrentControlSet\Services\WDMHOST\RdcUsbSerialPorts; on
Windows 2000 and later, XP x64 and 64-bit Vista and 7 included, it is
the RdcUsbSerialPorts subkey of the rdcuser service key. There the
driver's ports are Ports children, whose numbers are kept in PortName
(that record's sections 11.10 and 13), so the current driver does not
choose the table and the subkey is normally absent; Setup deletes it with
its own serial row, as below. That record
asks this package's Setup to delete both keys at the serial driver's
uninstall, under the maintainers' decision on its question 12.1, option
(a): state the driver keeps for itself is removed at uninstall.

On Windows NT 3.1 to 4.0 (rdcu_inst_ntw.c, un_serial_ports) the
uninstall deletes the hosted drivers' keys its record names, and the
table is not under Drivers\rdcuser. Where the record names
Services\WDMHOST\Drivers\rdcuser, the table is added to the inventory as one more key entry. It is then
listed, deleted with its values and any subkey, and reported as the
other keys are; it is kept with them where the system was installed
from the RDC USB driver disk. A record without the serial driver's key
leaves the table. Where the record is lost, nothing shows that Setup
installed the serial driver: the uninstall leaves the table and says so,
as it leaves the hosted audio and MIDI keys. Nothing else under Services\WDMHOST is touched.

On Windows 2000 and later (rdcu_inst_eng.c, fn_serial_ports_remove)
Windows leaves Services\rdcuser when the devices go, and the uninstall
deletes only the package's own services, so the service key is not
deleted wholesale. The serial row's withdrawal deletes
Services\rdcuser\RdcUsbSerialPorts, at uninstall and when USB serial
ports is unticked, whenever the per-driver rule withdraws the row. It
runs after the row's staging is withdrawn, so a withdrawal Windows holds
because an adapter still uses the driver keeps the table. It runs before
the last of the row's records goes, so a stopped run or a refused delete
is retried by the next run: Selection stays, and a row that has only
staging or move receipts left gets the value PortsOwed, saved before its
staging goes, until the delete succeeds. An absent key is no error. A
driver installed by Have Disk without Setup has no row, so its table
stays. So does the table where a device is still bound to rdcuser after
the row's own staging is gone: that device has the driver from a copy the
row does not own, and Setup says which device it is. A row kept for
the function drivers' certificate keeps its table: only the release
withdrawal (fn_remove_release) visits the serial row at uninstall, and
the final cleanup does not. /list runs the
row's withdrawal checks, names the key where they pass, and changes
nothing. What only the uninstall itself learns it does not foretell:
Windows can still refuse a delete, and a staging an earlier run left
unfinished is resolved, or found not resolvable, only then. The service key and its other
values stay.

Host checks: tests/host/test_ext_ntw.c, hosted_serial_ports_uninstall,
covers both keys present (the table with its values and subkey gone
with the driver's key), the table absent, the boot exception, a record
without the serial driver, the lost record, and a refused delete with the
next run after it. It checks that the host's key, its values and its
other subkeys stay, and that another vendor's serial keys stay.
tests/host/test_ext_eng.c, the 2000 and XP serial scenarios 11, 20 and
21, covers the table removed at uninstall and at untick, kept while the
withdrawal is held and while a device uses a copy the row does not own,
a refused delete kept for a retry with Selection and with staging alone,
a mark that cannot be saved, an absent table and /list; its fixture fails any other delete under the rdcuser service
key. The guest readings are in "Uninstall readings" below.

A plain Setup run after an uninstall, or after an untick, that stopped
between these steps can tick serial again, because the row's surviving
Selection reads as an installed driver. That run then installs serial
completely; the uninstall run again, or /nodrv:rdcuser, finishes the
withdrawal. Windows starts in either case.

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

## Uninstall readings

Emulator readings in QEMU, one run each. The package was the 0.2.0.0 kit
with Setup built from this branch before it was brought onto the later
release branch (RDCUINST.EXE, SHA-256
bd0e78ca283637de896d55b38b0532d3a9b5885e3ba906561ee6363311e51b60); its
source differs from the merged one only by the two xHCI setting rows of
that branch. No serial adapter was attached: the rig wrote a table with
two adapters' numbers, and beside it a value and a subkey of the service
key's own and another vendor's serial service with a table of the same
name. Setup had recorded the serial driver. On the 64-bit systems the kit
held the 64-bit serial set, signed with the test key.

| Leg | System | Result |
|---|---|---|
| uwserkeys-r1-xp | XP SP3 | pass |
| uwserkeys-r1-xp64 | XP x64 | pass |
| uwserkeys-r1-764 | 7 x64 | pass; the rig's first verdict failed one row because the console had wrapped the line it looked for, and the same logs pass with the wrap undone |
| uwserkeys-r4-nt40 | NT 4.0 with rdc-winwdm 1.6 | the serial checks pass |
| uwserkeys-ctl-xp | XP SP3, Setup without this change | fails the four table checks and no other, read from the saved logs by the corrected judge; the first one stopped on a file name |
| uwserkeys-ctl4-nt40 | NT 4.0 with rdc-winwdm 1.6, Setup without this change | the serial checks fail in the four table rows and no other |

In both NT 4.0 runs the install rig itself ended with one failed check of
its own: it expects four file comparisons and the output holds three, all
equal.

A pass means: /list named the table and changed nothing, the uninstall
said it removed it, the table was gone after the uninstall and after the
restart, and the other values, subkeys and the other vendor's key stayed.
On Windows NT 4.0 the driver's own key was gone as well and the host's
key stayed. Windows NT 3.1, 3.5 and 3.51, Windows 2000 and Vista were not
read.
