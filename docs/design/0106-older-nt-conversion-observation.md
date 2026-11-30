# 0106 - Disk observation for installed-system conversion on older NT

Status: Proposed.

Task 11.37, record 0002 section 9.8, questions 1994, 1995, 2004, 2026 and 2030.
Follow question 2004's standing instruction to use the available
system interfaces and refuse where evidence is unavailable.

## Release 1 recommendation

The lane recommends option (a) in roadmap question 2030. The maintainers'
answer is pending. The interim release 1 behavior keeps disk identity
and the controller and storage-path diagnostics for refusal.
The converter produces no fresh conversion plan for NT 3.1 through
NT 4.0. The USB-system upgrade guard stays in force under question 2002:
a disk whose USB descriptor enables the dedicated-port proof also sets
the guard, so even a complete proof ends in an ownership refusal. A
local disk or a disk of unknown bus type supplies disk identity alone.
Windows Setup from the driver disk is a separate route.

Option (b) would need an agreed guard rule and a verified target path
when Windows still resides on IDE, as required by question 1994.
Accepting the running USB disk's address as proof for conversion would
need a specific exception to the USB-system guard and an alternate
start path. Dropping the BusTypeUsb requirement would need independent
proof that the disk's own address identifies an RDC storage port, or a
separate verified address for the intended USB target. A local disk's
SCSI address alone does not establish that join.

## Disk identity

For NT 3.1 through NT 4.0, read the current DOS volume link and its
partition information. QueryDosDeviceA's documented first string is
the current mapping. Retry ERROR_INSUFFICIENT_BUFFER or a successful
full buffer without a NUL, starting at 256 characters and stopping at
32767. Refuse if the last buffer still needs a retry. The NT 4.0
KERNEL32.DLL build 4.0.1380.1 (SHA-256
1ca18eefe63e8c5db41bcab7e12bdbf52d2907df318088a154c47200b1c34409)
doubles the ANSI capacity and uses the low 16 bits as the wide buffer
length. The 32767-character bound keeps that byte count within 16 bits.
Accept a terminator written just beyond the reported count when it
falls within the supplied buffer. Use the same bounds for the NT 5.x
partition fallback. The KERNEL32.DLL exports in
docs/gap-analysis/user-exports.csv list the entry on all four systems.
Accept a direct HarddiskN/PartitionM target with a nonzero partition
number. The API contract is documented in
[QueryDosDeviceA](https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-querydosdevicea).
Check that PhysicalDriveN resolves to HarddiskN/Partition0
before examining its layout. Read both aliases again after the layout.
Require exactly one recognized layout entry with the partition number,
starting offset and length reported by the volume. Keep the nonzero
MBR signature, offset and length as the identity across starts.

These naming and layout requirements are acceptance conditions. The
drive-letter readings in docs/testing/rdcu-nt-letter-helper.md did
not record the targets, partition numbers or layout signature. The
NT 4.0 device name in docs/testing/rdcu-nt-class-cores.md is from a
removable disk prompt and establishes only that the partition device
name occurs there. The installed-system readings below check whether
the Windows volume uses that form, whether PhysicalDriveN uses
Partition0, whether the two IOCTLs report the ordinal in the link
and agree on the partition extent, and whether the layout reports
a nonzero signature.
A DOS mapping that exceeds the retry limit, a different link shape, a zero
partition number or signature, or an ambiguous or incomplete
observation results in a disk refusal.

The legacy volume and the NT 5.x partition fallback both open with
GENERIC_READ for IOCTL_DISK_GET_PARTITION_INFO. The NT 5.x volume
extent query retains its zero-access open. A caller without raw
volume read access can be refused at disk identity during /list.

## Setup run guard

The converter identifies Windows and system directories and reads the
Windows volume serial before taking the same named manual-reset event
as Setup. It takes the event before disk observation and mutation.
Use RdcuSetupRun on NT 3.1 through NT 4.0, as
the hosted Setup path does in src/installer/rdcu_inst_ntw.c.
The Global prefix requires the session namespace described in record
0065, section 6. Keep the prefixed event on NT 5.0 and later and the
unprefixed event on Windows 9x. Refuse if creation fails or another
process already holds the event.

## Controller evidence

The installer reads HKLM\Enum\PCI with 9x-specific instance names
(src/installer/rdcu_inst_eng.c). Those names supply a PCI location
for that route. Even a PCI entry with class and location in an older
NT registry would lack the running disk to port association and the
controller ownership proof this route requires. Microsoft's
[KB 102988, "REG: Device Driver Entries, PART 1"](https://www.betaarchive.com/wiki/index.php/Microsoft_KB_Archive/102988)
describes the volatile entries under
HKLM\HARDWARE\DESCRIPTION\System\MultifunctionAdapter in "Description
Entries for Adapters." It identifies the Hardware Recognizer and ARC
database as sources and shows controller and peripheral descriptions. Its bus and controller descriptions do not
provide the required PCI function to disk-port join. The NT 4.0 and
NT 3.51 readings also record whether those registry paths exist.
The converter does not rely on either registry tree being absent.

Read the running WDMHOST inventory using the v1 wire layout in
rdc-winwdm's `src/include/wkhostinv.h` (design record 0056),
SHA-256 `dc65e643fc57f902885b737ae3e96e32535184d09bb60edbabd2a00a6c8f6c01`,
Git blob `501c1c0dea77e2294ffbd2cf86b387bb064caf1b` (maintainers: "Accept (Recommended)").
The inventory requires a running rdc-winwdm host with that interface. The BOOT
WDMHOST image identified by hashes in docs/legal-provenance.md lacks
WK_IOCTL_HOST_CONTROLLERS. The pin stays in place. Packaged inventory
evidence would require moving the pin to an inventory-capable build.
An installed host that returns STATUS_INVALID_DEVICE_REQUEST
(ERROR_INVALID_FUNCTION to the converter) has no inventory interface.
Report this separately from failure to open WDMHOST and from incomplete
inventory, including busy retry exhaustion.

Open the control device for read access. Bound inventory negotiation to
1 MiB and six requests including busy retries. Refuse malformed replies,
unknown versions and incomplete snapshots. Read the declared header and
row sizes so fields appended to v1 can be skipped. A malformed controller
row means the snapshot is incomplete. Zero or multiple matching rows
mean there is no unique selection.

Require a unique eligible PCI USB controller, or a unique match for the
requested BDF. Require its live started node. The inventory does not
identify the function driver. Join its node number to the started
function service in the read-only WDMHOST tree (record 0003 and
src/host/hbus.c at the same commit). Bound the buffered tree request to
64 KiB, as hostctl.c does, and refuse an unreadable or truncated tree.
Require rdcuxhci for xHCI and rdcuehci for EHCI, UHCI and OHCI, as bound
by src/wdm/ehci/rdcuehcw.inf. The controller identity records PCI
location, vendor and device. Require a single started row and no lower
or upper filters on either matched node, in line with the NT 5.x
ownership check.

Read the SCSI address from the same open physical disk used for the
verified partition layout, using IOCTL_SCSI_GET_ADDRESS from the DDK's
ntddscsi.h. Attempt the inventory only when the verified Windows disk
reports BusTypeUsb. Report a skipped inventory separately on non-USB
or unidentified buses. Require a unique matching full-width port number
with known controller and storage nodes.
The controller node must match the selected controller. Check that the
live storage function service is rdcuas, whose per-function port and
path/target zero are described by record 0056 and its cited source.
An unknown field cannot serve as a match. Version 1's unknown disk
number and path/target/LUN supply no per-unit proof. Refuse a matching
row that supplies any of these fields until the converter can validate
their values. The dedicated provider and the disk's own address suffice
for the port-level join.
Shared ports, native disks and other storage providers require further
evidence. Inventory and tree observations are read again during existing
plan rechecks. The boot-provider recipe of record 0068, the decision in
record 0074 section 1.1, the live USB guard and the alternate-start
check still apply.

## Readings

Host tests cover DOS mapping parsing, both volume open paths, layout
entry matching and bounds, and alias rechecks. Exercise alias growth,
terminated and unterminated full buffers, retry exhaustion and other
API errors, a denied volume open or partition query, Partition0 as a
volume link, and an ordinal mismatch. Exercise the Setup event name on
every supported family, including contention and creation failure.
The WDMHOST mock covers prefix negotiation, busy retry at both sizes,
unsupported IOCTLs, size bounds, expanded strides, malformed and
duplicate controller rows, and EHCI service binding for UHCI and OHCI.
Exercise unreadable or ambiguous tree evidence, filtered stacks,
invalid SCSI addresses, shared and duplicate ports, wrong controller
nodes and non-UAS storage functions. A dedicated port observation
passes through the planner and converter to the USB-system refusal in
both list and apply modes.

On the existing IDE installs of NT 4.0 and NT 3.51, record DOS targets,
volume partition information and disk layout, and capture HOSTCTL
controllers /machine, HOSTCTL tree and the converter's refusal. Install
the inventory-capable WDMHOST built from f26463a0 on the disposable
guest disk for the independent probes. Use system start (Start=1), as
[the rdc-winwdm driver host guide](https://github.com/Retro-Driver-Consortium/rdc-winwdm/blob/f26463a0fcae8f021ff264687a133a4dc6df2a03/docs/using/wdm-driver-host.md)
at that commit specifies for hosted images stored on disk. Disable
the QEMU machine's default USB controller and add one xHCI at 00:05.0.
Require its v1 row (class 0C/03/30) and match its started node to
rdcuxhci and the same PCI vendor and device in the tree. Node zero is
valid, and 0xffffffff means unknown. Replay the NT 4.0 inventory, tree
and startup capture and reject a reading with a broken node match.
Check debugcon for host and hosted driver start failures.
A completed PCI walk with an empty inventory is a WDMHOST fault to
investigate. Check that the converter skips the inventory on the IDE
system disk and refuses conversion. Repeat disk identity observations
on NT 3.1 and 3.5. Task 11.37-R retains disk identity, independent
controller observation and refusal. Under recommended option (a) of
pending question 2030, the dedicated USB system disk, full conversion
and alternate-path restore readings would move to release 2 (11.42-R).
The two IDE emulator readings are recorded in
[older NT conversion observation](../testing/older-nt-conversion-observation.md).
The refusal wording is draft in the cvnt3 installer fragment.
