# 0035 - Windows ME, `rdcuehci.sys`: a stick present at power-on is mounted twice, and the shut down writes a stale FAT sector 0

**State:** closed: fixed by design record 0081, merged on dev for ME and 98 SE (`eb12c920`), with the full readings of task 24.12-R recorded. Single emulator readings include power-on one-letter full host and cold guest comparisons, fixed-image IOS failed-read absence, desktop hot-plug, held waiting and pending stop/remove/power cancellation on both systems. The fix5 and g storage completion failures show blocking COM1 write-fault prompts after RDINFO; retained COM1 ownership is inferred. The earlier non-RDINFO fix3 98 SE forced exits remain unexplained. See [the take-over record](../testing/rdcuehci-vmm-take-over.md) for image hashes, evidence and limits. The earlier observations below describe the failure before the fix.

## Seen

Windows ME, QEMU 11.1.0, an ICH9 machine (`ich9-usb-ehci1` and its three companions), SeaBIOS, a QEMU `usb-storage` stick (`removable=on`) on port 3, `rdcuehci.sys` in its qemu flavour, the rig98 reading through `medata.py`: a 1 MiB file of random bytes (`RAND1.BIN`) copied to the stick from a DOS box (`RDSTICK.BAT`), the guest shut down, the image read by the host. Every reading with the stick attached at power-on failed: the host found 8192 bytes of the file. The root entry was right (size 1048576, first cluster 132) and all 128 data clusters equalled the file, but FAT1 and FAT2 sector 0 held the chain as it was before the copy, so the file ended after its first cluster. A second start's cold read of the file in the guest failed too. ME had also made a `_RESTORE` folder on the stick.

QEMU's `blklogwrites` write log and SCSI trace, and the qemu flavour's log of every bulk piece of the file system's own sectors and of every PnP, power and internal IOCTL request to the stick (single readings of each variant):

- **At boot** the firmware read the stick through its own EHCI driver (SCSI tag 999: sectors 0 and 63 read, sector 0 written) before Windows started.
- **First mount**, about 4 minutes after the driver loaded, once the stick's devnode had started (its PnP requests come just before): READ CAPACITY, the boot sector, FAT sector 0 to 7 read; then two pairs of one-sector writes of FAT1 and FAT2 sector 0 with the clean shut down bit of entry 1 cleared.
- **Second mount**, at the DOS box's first access to the drive, with no PnP, power or IOCTL request to the stick and no failed transfer since the first: TEST UNIT READY, READ CAPACITY, sectors 0 and 1 read and sector 1 written, PREVENT MEDIUM REMOVAL, the boot sector written with a new OEM name, the root read. No one-sector FAT write this time.
- **The copy**: the data clusters and two-sector writes of FAT1 and FAT2 sectors 0 and 1 with the new chain, all right; ALLOW MEDIUM REMOVAL some seconds later.
- **The shut down**: one-sector writes of FAT1 and FAT2 sector 0 holding the first mount's copy of the sector with the clean bit set. No READ of the sector came before them. These are the writes that leave the chain broken.
- Each data piece reached the driver in `USBSTOR.SYS`'s own buffer, an MDL describing non-paged pool at a system address (`c153c000`, `c153d000`), and the first 16 bytes the driver sent of each piece were the bytes in that buffer. The trace does not hold the bytes of the chain (entry 132 is at byte 264), so that the whole stale sector came to the driver as it went to the stick is an inference: the driver's copy of a piece is a plain copy of the client's bytes.

What does not change it: the driver's completions collected in the worker alone, with the timer's DPC switched off (as before design record 0023), fails the same way, with the same two mounts, and shuts down; and a driver that maps each piece of the client's MDL at the time of the copy fails the same way.

What does: the same reading with the stick plugged after the desktop has been up for 70 s (QMP `device_add`, as the rig plugs it on `qemu-xhci`) passed: the host read the whole file, the guest's cold read passed, no tag 999 command, no one-sector FAT write at the mount or the shut down, no `_RESTORE` folder. ME on `qemu-xhci` with `rdcuxhci.sys` and the stick plugged after the desktop passed the same way.

## What the readings show

ME handled the stick attached at power-on as the firmware's disk: it kept the clean shut down bit on it (the one-sector writes at the first mount and at the shut down) and made System Restore's folder on it, neither of which it did for the stick plugged later. At the DOS box's first access it mounted the medium a second time, from nothing the driver reported. The shut down then wrote the first mount's copy of FAT sector 0 back with the clean bit set, over the chain the second mount's copy had written.

## Questions before the fix

- Whether ME on its own USB stack, with a firmware that reads the stick at boot, mounts it twice and writes the same sector.
- What in ME pairs the firmware's disk with `USBSTOR.SYS`'s, and what at the DOS box's access makes it mount the medium again.
- Whether this project's drivers should do something here: design record 0075's handling of the firmware's disk at the controller's take-over (the Windows side of starting 95, 98 and ME from a USB disk) is the nearest place; no code of it was tried.
- 98 SE with the stick attached at power-on was not read.

## The fix

[Design record 0081](../design/0081-vmm-ehci-take-over.md) delays
rdcuehci.sys's controller take-over on VMM until VxD initialisation is
complete. The supplied IOS static reading and emulator timing reading
identify the earlier take-over as the cause of IOS's failed BIOS-sector
read: E:'s letter-table entry could not be matched to USBSTOR's disk, so
ME assigned F: as well. Keeping the firmware path through IOS init is a
release-1 driver task (24.12). This does not replace record 0075's boot VxD
or cover real-mode I/O after take-over and before DISKTSD configuration.
The ME readings are now recorded in
[rdcuehci-vmm-take-over.md](../testing/rdcuehci-vmm-take-over.md).
`memedata.timing.me-ich9` shows the EHCI reset about 3 s after the last
SeaBIOS tag-999 access, firmware transfer timeouts and IOS's failed drive
read; `memedata.infob.me-ich9` shows E: fixed and F: removable at power-on,
while `memedata.infoh.me-ich9` shows only E: removable after hot-plug.

With record 0081, `memedata.fix3.win-me-ehci` (787ad007's qemu image) and
`memedata.fix4.win-me-ehci` (the final head's qemu image) each pass the
1048576-byte host read-back after shutdown. The separate
`memedata.fix3.me-ich9-reread` also passes the cold guest read and both
post-shutdown host comparisons. Each reports E: and take-over deferred at
VMM state 10000000, proceeding at 40000000. These are emulator readings,
each single. The later k-me-pwr reading supplies the cold guest read-back
of the 66187e2f image.

The fix is on dev for ME and 98 SE. The earlier
`memedata.fix3.98se-ich9-reread` had no USB storage class driver and
established no storage read-back. `memedata.fix5.98se-ich9-msc` stages the
function-drivers RDCUMSC.SYS/RDCUMSIO.PDR pair before the power-on stick
boot, using record 0081's final qemu image. It records take-over deferred
at 10000000 then proceeding at 40000000, E: removable with volume serial
FABE1AFD, and a full 1048576-byte host read-back with equal SHA-256.
D: is the separate IDE staging disk with the same volume serial, not a
second stick letter. IOS.LOG retains the single real-mode-unit diagnostic
but has no failed int 25h read line. USB/0008 binds the stick to
RDCUMSC.SYS; the RDCUMS/GENDISK and ESDI disk children have problem zero.
The Storage class PortDriver export was not captured, so direct
confirmation of the RDCUMSIO.PDR binding remains absent.

The rig's storage-bind FAIL requires that missing export; its one-letter
FAIL received no census markers, while the drive and ESDI exports show
E: alone for the stick. Shutdown and ended FAIL are genuine run completion
failures of the rig: the next batch stopped at a COM1 write fault after
RDINFO, with retained COM1 ownership inferred; no RD END arrived and the rig forced QMP quit. The host comparison follows that forced exit, not a
clean shutdown. These limits are recorded in the take-over record.

The further readings of 66187e2f, each a single emulator reading, are
recorded in the take-over record. memedata.r.g-98se-msc adds the cold
guest comparison and full host comparisons for the power-on stick, at E:.
memedata.r.g-me-hot and memedata.r.g-98se-hot read desktop hot-plug,
one stick letter and full host and cold guest comparisons. All three
storage runs lack RD END and normal shutdown: QMP quit was used on both
boots. The shutdown summary detail is misleading, but its FAIL is real.
The cold boot explicitly attempts RDEND.BAT, so its missing RD END is
also a real completion failure, separate from the passed cold comparison.

memedata.r.h-me and memedata.r.h-98se show hold-enabled waiting without
proceed, CM removal cancelling before shutdown, and an independent held
boot cancelled by shutdown's power path, with normal shutdown of both
held boots. They simulate the state-remaining-zero decision as record
0081 section 6 specifies, without changing the VMM service's actual answer.

The K readings use the same 66187e2f qemu image, SHA-256
`1fadbc2a792d55f01175928b89d510a4cece84268faed432727bd1d323878f90`.
With RDINFO corrected, memedata.r.k-98se-msc and memedata.r.k-me-pwr
record one stick letter E:, full 1048576-byte host comparisons after each
shutdown and a cold full guest comparison, RD END and clean switch-off
on both boots. k-me-pwr exports IOS.LOG on both boots with no failed
int 25h line. k-me-hot likewise completes both hot-plug boots, with one
letter and full host and cold guest comparisons; its missing IOS.LOG is
expected without a firmware disk, so its IOS checks are not applicable.

k-98se-hot completes its first hot-plug boot and clean shutdown; its
second desktop was not reached after the rig answered a copy-files prompt
into Explorer. Its cold comparison was not made; the earlier g-98se-hot
supplies that reading. The fix5 and g forced exits followed blocking
COM1 write-fault prompts after RDINFO. The cited screens and corrected K
boots support a console-lifecycle explanation; retained COM1 ownership
is inferred, and this does not explain the non-RDINFO fix3 98 SE exits.

k-98se-stop records held STOP cancellation before shutdown, no proceed,
RD END and clean shutdown on both boots. k-me-stop records the same on
its first boot. Before the second boot the rig restores the pre-disable
disk; debug output records controller start, hold and defer. The screen
shows `Error: 0E : 0177 : BFF77328`, followed by a held-desktop timeout
and forced quit. Disable was not attempted, so that boot supplies no
second STOP or power reading; h-me supplies ME's independent power
cancellation. Each run is a single emulator reading.

The subsequent PE analysis for `memedata.r.k-me-stop` places BFF77328
in the supplied ME 4.90.3000 KERNEL32.DLL's .text (image base BFF60000,
size 83000, RVA 17328, .text RVA range [9000, 5702F), all hexadecimal).
The DLL's SHA-256 is
`8fa6c29b7977af9f1b6c350de0fcd40be6da8e8a5ddefe6ea61dde76eb9888ff`.
This uses its preferred mapping; no runtime module map was captured,
and the remote image's DLL was not collected, so its identity against
the supplied copy was not verified. Selector
0177 has requested privilege level 3 (`0177 & 3 = 3`), identifying a
user-mode fault in KERNEL32, not a fault executing in a ring-0 driver.
rdcuehci.sys logged no fault and held take-over as designed. This
identifies the fault location, not its cause.

The same leg's two further runs, `memedata.r.k-me-stop-rr1` and
`memedata.r.k-me-stop-rr2`, pass every check on both boots: held before
CM disable, CM_Disable_DevNode CR 0, STOP cancellation logged before
shutdown, no proceeds, RD END and normal shutdown without QMP quit,
with actual process exit 0. Both summaries exit 0. Their evidence is in
the queue logs named `memedata.r.k-me-stop-rr1.log` and
`memedata.r.k-me-stop-rr2.log`; each is
a single emulator reading of the same qemu driver image, rr1 on the
remote winme-stock-base.qcow2 and rr2 on the local wme.qcow2. The error
was one occurrence in this leg; not repeated in its two reruns. The
evidence neither attributes the fault to the driver nor clears it; its
cause stays unexplained. The same screen and BFF77328 address were
already recorded in [issue 0021](0021-me-kernel32-fault-at-start-with-ehci.md),
which remains open.

Every named item of 24.12-R now has a recorded reading on ME and 98 SE;
the task is ticked and issue 0035 is closed. The take-over record retains
the individual run failures and limits, including the simulated zero-state
case. The earlier questions describe the evidence before these readings.
