# 0167. Safely remove the Windows 98 SE UAS load disk

The maintainers requested a paired release-candidate run. The 98se-load
worker runs CrystalDiskMark, the buffered and unbuffered UASLOAD passes,
and the copy and readback comparison. After the result it asks QEMU to
remove the disk. The Disk Write Error may be the first visible result of
failed I/O or of Windows writing back data after this removal.

The 98se-load-clean leg uses the same workload and disks.
It asks the candidate Tree to safely remove the UAS device identified
by its SDUAS serial and the mounted SDU.ID volume. Tree's Windows 98 SE
path uses the Config Manager query/remove transaction to let Windows
flush and dismount. This is the path the stress rig uses for Safely
Remove. xHCI98's Tree uses the same query/remove sequence for ordinary
USB devices. The rig verifies the confirmation screenshot, the Tree
exit, and disappearance of the original drive letter before issuing
QEMU device_del. If any part is unread the rig withholds the detach
and cannot pass the clean UAS check. The Bulk-Only leg and the
98se-load verdict keep their existing criteria.

The clean load leg is required and selected by default. The forced
98se-load leg is optional and selected explicitly (maintainers).
Its verdict remains visible when selected and does not decide the gate.
A diagnosis from a forced detach does not close issue 0061. That issue
records a failed first write after an EHCI mount.

The forced leg samples the Win9x System Monitor File System Dirty Data
counter before attaching UAS and again immediately before asking for
device_del. Microsoft KB Q174631 describes StartStat, StatData and
StopStat under HKEY_DYN_DATA\PerfStats. Matt Pietrek's Under the Hood
column on the Windows 95 System Monitor lists VFAT\DirtyData. The
xHCI98 disk benchmark uses the same PerfStats interface for CPU usage.
The probe reads the counter across all VFAT volumes from user mode.
Windows 98 SE describes the value in bytes under
`HKLM\System\CurrentControlSet\Control\PerfStats\Enum\VFAT\DirtyData`. The host matches the samples from the measured
boot to the indexed UAS detach and reports the final sample receipt
age on the host monotonic clock. A missing or failed sample is
reported without changing any leg check.

The report identifies a pre-detach value above the pre-attach baseline
with a screenshot-confirmed Disk Write Error observed after confirmed
removal and a final sample received 0 to 0.5 s before the detach command.
The 0.5 s window covers host handling. The guest counter may reflect an
earlier refresh, and the probe provides no bound on that age. The report
leaves lazy-write attribution inconclusive. An interpretation would
require a freshness bound for both samples relative to their collection
points. The counter covers all VFAT volumes. Check the UAS trace for
missing or failed WRITE completions, and use driver request acceptance
and callback timing to assess a delay before a WRITE reaches QEMU.

Both load legs record the detach command boundary, its completion and
the first recognized Disk Write Error on the measured boot's elapsed
host clock. The raw E9 log and timed driver tail accompany those records.
Receipt times mark host observation, with the timing resolution of the
reader and screenshot polling. A retail candidate may contain no FD
E9 output, so the run also archives the QEMU UAS trace for transport
context and keeps the exact release payload.

Host checks exercise positive and missing or out-of-order eject proof,
confirmation guarding and the existing disk error verdict. A paired
guest run can then compare the surprise and orderly removal paths.

Host checks also cover default selection, release verdict aggregation,
and missing, zero and nonzero forced-removal samples. The repeat report
compares the readings across three evidence directories.
