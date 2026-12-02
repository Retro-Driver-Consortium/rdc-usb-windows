# Windows 98 SE and ME storage binding host readings

Design record [0126](../design/0126-windows-9x-storage-bindings.md) and
[issue 0064](../issues/0064-w98se-uas-driver-staging.md).

The host fixtures read synthetic device records and an in-memory file
journal. The Windows 98 SE field log predates these changes. Runtime
readings of binding repair and manual drive-letter recovery on Windows
98 SE and ME remain open. The automatic disk check at logon is deferred.

| Fixture | Reading | Result when the behavior was removed |
| --- | --- | --- |
| test_ext_eng | 7788 checks, no failures. Exercises UAS placement and post-restart letter collection, including a present disk two levels below the IOS adapter. Exercises the engine clear with a device returning after backup, a conflicting backup and a failed flush. | The original absent-drive gate mutation failed the placement message. Limiting letters to the adapter failed two checks. Skipping the last absence check failed one, skipping the backup failed four, and ignoring its conflict failed one. |
| test_x98_inst | 107 checks, no failures. The stale-binding rule keeps the Windows drive, an unknown Windows path and live bindings. The IOS check requires a started rdcuasio child and a matching live letter. | Removing boot-path protection failed two checks. Using the next drive bit failed the two letter-association checks. |
| test_x98 | 163 checks, no failures. RDC INF ownership takes precedence over a shared ID. Refresh requires an older RDC INF. | Removing the ownership guard failed the shared-ID check. |
| test_pdr | 23019 checks, no failures. The one-file journal refreshes, rolls back a failed copy, restores the previous INF on install rollback, and cleans up interrupted refreshes on recovery or removal. | Skipping rollback after a failed one-file write failed the original-byte check. Sealing the one-file journal at staging failed four checks, including restoration of the previous INF. |
| test_names | 95 checks, no failures. The install keeps absent names and the uninstall can reconcile them. The name table, controller INF and documentation agree, including ASM1142 for PCI 1B21:1242. | Reversing the absent-name rule failed two checks in the earlier run. |

The documentation check also read the base tree at 0b754397 and the
updated tree. The issue, both installer readmes and the release notes
passed the four recovery and DevicePath text requirements in the
updated tree. All four checks failed on the base.

## Windows 98 SE reading owed

Use a QEMU usb-uas device with one MBR FAT disk. The expected present
Configuration Manager tree is USB\VID_<vid>&PID_<pid>\<instance>
(rdcuas, Prot_62) -> RDCUUAS\IosDisk\<instance> (Storage class,
DevLoader *IOS, PortDriver RDCUASIO.PDR) ->
ESDI\<disk hardware ID>\<instance> (DiskDrive class, IOS disk node
for the unit DCB). IOS may insert an intermediate node. The expected
HKLM\Enum location of CurrentDriveLetterAssignment is the ESDI disk
instance. Record the exact IDs, parent links, Driver values, the key
holding CurrentDriveLetterAssignment, and its live FAT volume letter.
Use the device tree and registry to record both the USB-to-adapter link
and the node holding the letter.

The Windows 98 SE QEMU emulator attempts in GUEST-REPORT-C001-0120.txt
ended in RIG on both legs. In U2 r3 the stopped hive showed the USB
instance with Prot_62 and no Driver value. Its offline-enum.txt line 10
recorded the RDCUUAS\\IosDisk key as absent. The observed letter
assignments belonged to the IDE disks and DVD drive. The IOS disk
parentage and location of its letter remain unverified.

## Undo pruning and disk status host reading

The test_ext_eng control passed 7813 checks. The prune fixture keeps an
undo record for an existing Enum instance without Driver, drops obsolete
records when the instance is missing or Driver is present, and preserves
unreadable records for retry. It checks that deletion stays in
StaleUsbBindings, preserves a journal with a subkey, and removes an empty
journal. The IOS fixture checks that an unstarted disk or a disk with a
problem cannot supply the letter even when that letter is live.

| Mutation | Failed checks |
| --- | --- |
| Treat ERROR_PATH_NOT_FOUND as unreadable | 5 |
| Prune records for existing Enum keys without Driver | 3 |
| Keep records for Enum keys with Driver | 4 |
| Delete undo values outside StaleUsbBindings | 29 |
| Skip deletion of the empty journal key | 1 |
| Ignore the disk devnode's own started and problem state | 2 |

## Late UAS staging, rollback and withdrawal

Design record [0146](../design/0146-xhci98-uas-upgrade.md). The rebuilt
host suites read the installer routes with file, registry, SetupX
helper and device fixtures.

- test_ext_eng passed 8479 checks. The Windows 98 SE and ME fixtures
  publish the parent and IOS child INFs and model a failed index job
  during upgrade. The failed and cancelled upgrades restore or remove
  the parent INF before rerunning the index job. A failed rollback
  index job is reported. Setup keeps and reports a newer owned OEM
  INF. General repair can clear other stale bindings during a failed
  upgrade and leaves xhciuas to the upgrade journal. The ME withdrawal
  fixture removes the owned no-copy INF and PNF even with no private
  source INF. An unreadable or locked fixed OEM INF keeps the image.
- test_ehcistage passed 250 checks. It reads the ordinary install's
  commit-before-repair ordering, the general repair on failed installs
  and upgrades, and the step reported when the repair is skipped.

Guest readings on Windows 98 SE and ME still owe the driver-index
result, prompt-free arrival, the problem-free UAS parent and IOS
child, and the drive letter and disk read.

## Follow-up host checks

The Windows 98 SE and ME fixtures in test_ext_eng passed 8504 checks.
The input has a blank line on each side of the parent CopyFiles entry.
The staged install section omits the directive and the source keeps it.
With an older OEM INF in place, the fixture verifies the saved copy and its
restoration, retries an index failure after restoration, and retries a
failed seal before deleting the backup. The ME withdrawal fixture keeps
the image when the fixed OEM INF is unreadable and differs in size.

The NT fixtures check the ordinary refresh and upgrade selection flags,
protect started or unread UAS units, and require a restart if install
parameters cannot be read after removal. The removal readback lists an
unrelated instance and an owned legacy node, then returns zero remaining
entries after the legacy node is removed. The overflow case stops with
the legacy list full.

test_jrn passed 330 checks, including retention of an already pending
boot marker after marker creation fails. test_upg passed 750 checks,
including the archive names and their manifest pins. test_ehcistage
passed 250 checks, including the cancellation exit with repair skipped.
Each corresponding alteration caused a host assertion to fail. The 98 SE
and ME guest readings listed above are still owed.

## Logon disk check deferred

The s1fix 98-s1 candidate wedged Windows 98 SE at first logon in three
of three emulator readings with `RDC USB disk check` present in HKLM's
Run key. The stall was in the stock IFSMGR.VXD DOS device lookup loop.
The single 98-s1-nochk emulator leg read the value back as absent after
removing it before the first post-install boot. It booted and reported
FIXED. The hardened sweep is parked at `dc5170525` on `wt/s1fixfin`
pending investigation of the DOS device chain root cause. These guest
readings used the earlier candidate.

The test_ext_eng fixture uses the install preamble and UAS placement
bodies with a Run key and nonce atom in memory. Against the earlier
installer, 4 of 8386 checks failed. Successful UAS placement wrote the
trigger, a candidate install left the trigger and nonce, the removal
line was missing, and a candidate command with a retry count also
stayed registered. On the updated installer all 8388 checks passed.
A clean install stayed clean, a screen preview left the registry alone,
and repeating cleanup produced no second removal line. Each nonce
release was checked against the exact atom name.

The earlier 98-s1-nochk emulator registry capture recorded
'"C:\RDCUSB\RDCUFIN.EXE" /uascheck 3167989510' before withdrawal.
A follow-up MSVC 6.0 run of test_ext_eng passed 8401 checks. The fixture
covers joined and separate nonce arguments, a retry count, an oversized
value, malformed nonces, empty and non-string values, and a deletion
failure. Cancelling uninstall preserves the trigger and nonce, while
confirming withdraws them and succeeds when the value is already absent.
The fixture also checks that a preparation failure still records a step
and that successful preparation creates no step, trigger or nonce for
the disk check.
