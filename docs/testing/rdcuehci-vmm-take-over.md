# rdcuehci.sys: controller take-over after VxD initialisation

Readings for [design record 0081](../design/0081-vmm-ehci-take-over.md),
[issue 0035](../issues/0035-me-ehci-stale-fat-sector-at-shutdown.md) and
roadmap task 24.12-R. Every run named here is an emulator reading, each
single. This record reads saved results, including the six K runs made
for this record. K-REPORT.txt describes their pre-run preparation; its
"No new guests ran" statement predates those runs.

## The guests and images

Issue 0035 records QEMU 11.1.0 for the original environment, with SeaBIOS,
QEMU's bundled firmware. The saved `cmdline-use.txt` files specify
`-machine pc -cpu pentium3 -m 256`, with `ich9-usb-ehci1` at 1d.7 and
`ich9-usb-uhci1`, `ich9-usb-uhci2` and `ich9-usb-uhci3` at 1d.0 to 1d.2.
The machine is `pc` with the ICH9 USB set, not a `q35` machine. A USB
keyboard is on port 1 and a `usb-storage` stick (`removable=on`, serial
`RDSTICK0001`) on port 3. The command lines do not themselves record the
QEMU executable's version.

The ME bases are `winme-stock-base.qcow2` for the two win-me-ehci runs and
`wme.qcow2` for the separate re-read leg, as their `result.json` records.
The 98 SE base is `w98se-nonusb.qcow2`, initially without a USB storage
class driver; the fix5 run stages the storage pair described below.
All fixed images below are the qemu flavour of `RDCUEHCI.SYS`.

| Runs | Source of the image | SHA-256 of RDCUEHCI.SYS |
|---|---|---|
| `memedata.fix3.win-me-ehci`, `memedata.fix3.me-ich9-reread`, `memedata.fix3.98se-ich9-reread` | First implementation, `787ad007` | `6732c7ada8633082105cf11bce737944e0a9a982f6136977f71fe635811dca94` |
| `memedata.fix4.win-me-ehci`, `memedata.fix5.98se-ich9-msc` | Final implementation head, `d0fd4ef0`, carried by lane head `3bbcec76` and merged on dev at `eb12c920` | `17b828d10c0b2abc3be705ca10ee43fe3153eb13ddf981453c6d7953051df60f` |

The hashes are recorded in each ME run's `new.json`, the fix3 98 SE run's
saved log and the fix5 98 SE run's `new.json` and leg's `SHA256SUMS.txt`.
The code changes in the two later commits, `db38a859` and `d0fd4ef0`,
touch only the start and power race paths; both also change documentation; `3bbcec76` changes the roadmap
fragment. The first-image cold re-read does not establish those race
paths for the final image.

## Before the fix: the firmware path ended too early

`memedata.timing.me-ich9`, `trace-use.log`: the last SeaBIOS SCSI tag-999
access is a sector-0 read. About 2.675 s later (approximately 3 s), the
driver resets EHCI; port resets follow. `seabios-use.log` records
`Timeout at ehci_wait_td` and `USB transmission failed`.
`log-info-ioslog.txt` records `Error issuing int 25h: unit 04, error
0000BABE` and `Unit number 04 going through real mode drivers.` As record
0081 explains, BABE is not the sector read's error code.

`log-info-drives.txt` shows E: fixed (type 2) and F: removable (type 1),
with the same serial, label and size for the stick. The independent
`memedata.infob.me-ich9` power-on reading shows the same two letters;
`memedata.infoh.me-ich9`, with the stick hot-plugged after the desktop,
shows only E: removable. These are single readings of each case before
the fix, not hot-plug coverage of the fixed image.

Together with record 0081's IOS reading, the timing identifies the cause:
controller take-over interrupted the BIOS path before IOS finished its
initial drive-letter table. The failed read left E: unmatched when
DISKTSD configured the USB disk, and ME assigned F: as well.

## ME with the fix

The stick is attached at power-on in all three runs. Each `summary.txt`
records install, started (6 ports), companions, keyboard, stick enumeration
and stick write/read PASS, with exit 0. Each `serial-use.log` records
`RD NOTE stick stick at E:`, `RD CHECK stick-write PASS` and
`RD CHECK stick-read PASS`: the reported stick letter is E:, with no
second stick letter reported. Each `debugcon-use.log` records controller
take-over deferred at VMM state `10000000`, then proceeding at `40000000`.

| Run | Host after shutdown | Cold guest read |
|---|---|---|
| `memedata.fix3.win-me-ehci` | `host.log`: PASS, read back 1048576 bytes | Not recorded in this run |
| `memedata.fix3.me-ich9-reread` | `host.log`: 1048576 bytes EQUAL after each of two shutdowns; final host read-back PASS | `serial-use2.log`: `RD NOTE reread stick at E:` and `RD CHECK reread PASS` |
| `memedata.fix4.win-me-ehci` | `host.log`: PASS, read back 1048576 bytes | Not recorded in this run |

The separate re-read leg's first live snapshot, before shutdown, reports
1048576 bytes DIFFERS: only 2 of 128 data pieces equal and 125 are zero.
After shutdown all 128 pieces equal, both FATs have the full 128-cluster
chain (130 to 257), and the cold guest read passes. After the second
shutdown the full data and chain still equal. The live snapshot is not a
post-shutdown failure.

These readings show the ME power-on disk symptom fixed on dev for this
emulated ICH9 configuration, including the final image's host read-back.
The cold guest read here is a single reading of the first image. These
early fixed runs do not include `log-info-ioslog.txt`. The later K ME
power-on reading below supplies the fixed-image cold read and direct IOS
failed-read absence reading.

## 98 SE without a storage class driver

`memedata.fix3.98se-ich9-reread.log`: install, driver file, driver start
(6 ports), companions, keyboard and stick enumeration PASS. The high-speed
stick enumerated on EHCI port 3. The base has no USB storage class driver,
so no stick write or cold file read was made. The summary labels stick-rw
`not applicable`; the detailed log records RAND1.BIN absent on the host
and the cold-read command timing out. Neither is a storage read-back PASS.
The guest also failed to switch off within the limit and was quit.

## 98 SE with the function-drivers storage driver

`memedata.fix5.98se-ich9-msc` is a single emulator reading of Windows
98 SE (`log-use-curver.txt`: 4.10.2222, subversion A) on QEMU's ICH9 EHCI
and three UHCI companions. `cmdline-b1.txt` and `cmdline-b2.txt` have no
USB devices; `cmdline-use.txt` and `host.log` establish the stick on EHCI
port 3 from power-on for the one use boot. The machine, firmware and
keyboard configuration are as above. `rdcuehci.sys` is record 0081's final
head, qemu flavour, with the same SHA-256 as the fix4 ME image in the table.

The leg's `REPORT.txt` describes preparation, not the completed run.
After the EHCI install, `medata.py` runs RDMSC.BAT before the device boot:
RDCUMSC.SYS goes to the Windows SYSTEM32/DRIVERS directory,
RDCUMSIO.PDR to SYSTEM/IOSUBSYS, and RDCUMST.INF and RDCUMSPC.INF to INF.
The binaries and INFs are the unchanged function-drivers storage package,
whose recorded class head is `4c75cb4a5ed3c07f2a95362fd58271ffdfe233b7`.
`serial-b2.log` records `RD MSC STAGED PASS`; `host.log` confirms staging
before the use boot. The leg's `SHA256SUMS.txt` records:

| File | SHA-256 |
|---|---|
| RDCUMSC.SYS | `3a3b3856e1920b34661f251b8767fe1db2795a517a10808a1c7cafc88076f581` |
| RDCUMSIO.PDR | `b7d10692a8d1c0ea8d06ad69da2fc6b5e61b36f938c206eadf67a76bee690f40` |
| RDCUMST.INF | `605f4e8cd1be50c905a265c2fc177da61382352ec226708871e4dcec928ba826` |
| RDCUMSPC.INF | `2a21ab2b9f44bda8b0c0473d3c0b18cc16f7a2bf5bac973b0ce8c1cd89b2b9b1` |

`debugcon-use.log` records `controller take-over deferred` at VMM state
`10000000`, then `controller take-over proceeds` at `40000000`.
`summary.txt` records EHCI install, start (6 ports), companions, keyboard,
stick enumeration and stick write/read PASS. `serial-use.log` records
`RD NOTE stick stick at E:`, `RD CHECK stick-write PASS E:\RAND1.BIN` and
`RD CHECK stick-read PASS`. This is the same-boot guest comparison, not a
cold guest read.

`log-info-drives.txt` shows E: removable (type 1), volume serial `FABE1AFD`,
label QEMU VVFAT. D: is fixed (type 2) with the same serial, label and size.
It is the separate IDE staging disk in `cmdline-use.txt`, not a second
letter for the stick: `log-info-enum-esdi.txt` assigns D to the IDE disk
and E to the removable disk under RDCUMS/GENDISK with USB serial
`RDSTICK0001`. F: is the CD-ROM. These logs show one stick letter, E:.
`log-info-dirs.txt` shows TESTDATA.BIN and RAND1.BIN at E:'s root.

The IOS.LOG capture, `log-info-ioslog.txt`, has one real-mode-unit
diagnostic line: `Unit number 04 going through real mode drivers.` It
also contains the driver inventory. There is no `Error issuing int 25h`
line or `0000BABE` in this capture. The real-mode line remains; this is
not evidence that all later firmware I/O works.

`host.log` records the host reading RAND1.BIN whole after the guest process
ended: 1048576 bytes, expected and actual SHA-256 both
`bb74908e4b3dd2b41ad5b9f25224f67341dc0cb7906836f218adf25760899143`.
The leg's reader converts the unlocked stick image and follows the FAT
chain. This is a full host comparison after forced exit, not proof of a
clean shutdown or a cold-start guest comparison. `stick-B.qcow2` preserves
the resulting medium.

The final summary exits 1, with storage-bind, one-letter, shutdown and
ended FAIL. Reading `medata.py` against the logs gives these limits:

- The storage-bind check requires RDCUMSC.SYS in `use-class-usb` and
  RDCUMSIO.PDR in `msc-class-storage`. The first is present: USB/0008 has
  `DevLoader=*NTKERN`, `NTMPDriver=RDCUMSC.SYS` and RDCUMST.INF, and the
  stick's USB devnode points to USB/0008. The second export was not
  captured: the serial ends after `RD INFO END`, without the RDMAP
  exports. Thus this FAIL does not establish a failed storage binding.
  `log-use-dyn.txt` shows the RDCUMS/GENDISK child and its ESDI disk child
  with problem zero; the ESDI export assigns the latter E:. The system
  file listing includes RDCUMSIO.PDR, and the disk I/O succeeds, but the
  Storage class's `PortDriver=RDCUMSIO.PDR` binding was not directly read.
- The one-letter check counts `RD MSC LETTER` markers and requires
  `RD MSC MAP END`. Neither arrived; `host.log` records the map timeout.
  Its reported root aliases `none` means no census markers were received,
  not that there was no stick letter. The drive and ESDI exports above
  supply the one-letter observation instead.
- The ended check requires `RD END`, which was not seen despite two
  attempts. Shutdown requires the guest to switch off without the quit
  fallback. `host.log` records `the guest did not switch off; quit` after
  further copy-files and dialog handling. These are real completion
  failures of this run, associated with the COM1 write-fault prompts
  described below; those prompts do not establish a driver shutdown hang. The full host comparison
  follows forced exit and is not a clean-shutdown PASS.

This adds a single 98 SE emulator reading of the fixed take-over boundary,
one removable stick letter and a complete host read-back. It does not
supply the owed cold guest read or clean-shutdown reading.

## QEMU hold hook: earlier host checks

Record 0081 adds RdcUsbQemuTakeOverHold for the owed zero-state and pending
cancellation readings. This is a QEMU-flavour-only DWORD, default zero,
read at start from the driver key, then the machine RdcUsb key, and kept
per FDO. Rigs write it; no INF writes QEMU test values. The exact debug
lines and the guest observations to collect are in record 0081, section 6.
The later guest readings below exercise this hook; these earlier host
checks alone did not meet 24.12-R.

Ran tests/run-host-tests.ps1 with -CoreDir naming the core checkout at
the pinned commit, RDCU_MSVC6 naming tools/MSVC600 and RDCU_W2KDDK naming
tools/ntddk, as described in docs/build-and-test.md.
The test_ehci suite passed 2418 checks with zero failures, including zero
hold at the VMM boundary and unsigned exit states, nonzero hold at every
state and NT ignoring the hold. The full runner exited 1: test_platxhci
failed its timer-routine lookup assertion, and the amd64 legs could not
find their compiler under tools\WinDDK71. Those files are unchanged.
No driver was built. These host cases do not exercise a guest's stop,
remove, surprise removal, power dispatch or shutdown.

The fragment, text and list checks passed. The settings check reported no
EHCI hold error, but exited 1 on unchanged entries: stale not-arrived rows
for RdcUsbUasFastReset and RdcUsbUasNoAtaPassThrough (already written by
INFs), and RdcUsbPrinterResetOnCancel written by the installer with no
reader found in the tree. Its added EHCI flavour-guard self-check passed.


## Five further readings of 66187e2f

Each run below is a single emulator reading on the ICH9 configuration
above. All five use 66187e2f's qemu RDCUEHCI.SYS, SHA-256
`1fadbc2a792d55f01175928b89d510a4cece84268faed432727bd1d323878f90`.
The ME base is wme.qcow2; the 98 SE base is w98se-nonusb.qcow2 with the
function-drivers storage package staged before use. The evidence read is
each run's host.log, summary.txt, serial and debug-console logs under its
results folder, together with its queue log named `<run>.log`. No new
guest run was made for those five readings.

### Storage and desktop hot-plug

| Run | Stick attachment | One stick letter in use and cold use2 | Host B and D, each 1048576 bytes | Cold guest |
|---|---|---|---|---|
| memedata.r.g-98se-msc | Power-on | E: | Equal SHA-256 `45d0c7b4971f9bd13d55d5c1d381ba7c0d330ffcba55826cfb6719074b8d72a0` | PASS |
| memedata.r.g-me-hot | After desktop | E: | Equal SHA-256 `47a6fb7b76895afbb20c9ffa60597facb3e07479470f0d8e591507c724fd10f5` | PASS |
| memedata.r.g-98se-hot | After desktop | F: | Equal SHA-256 `133b514d7de2821d73a1641650e64bc717be0e709b5cede9a0f1513f372d669b` | PASS |

Each summary records install, driver start (6 ports), companions,
keyboard, stick enumeration and same-boot stick write/read PASS. The
98 SE summaries also record storage staging and binding PASS: the USB
instance points to RDCUMSC.SYS/RDCUMST.INF and the USB, RDCUMS GenDisk and
ESDI children are started with problem zero. This binding check does not
require a Storage class PortDriver export. It does not by itself supply
a direct RDCUMSIO.PDR binding reading missing from the earlier run.

The one-letter checks use RDINFO drive serials and the directory census,
excluding the IDE staging medium D:. serial-use.log names the table's
stick letter and records stick-write and stick-read PASS. serial-use2.log
names that same letter, records `RD CHECK reread PASS` and `RD CHK END`.
medata.py's RDCHK.BAT uses FC /B against the medium's RAND.BIN in a new
QEMU process over the same disk and stick. These are full cold guest
comparisons, independent of the earlier guest's cache.

host.log records full host comparisons B after the first exit and D after
the cold exit, with the table's equal expected and actual SHA-256 values.
Both exits in every g run used QMP quit. These comparisons establish
persisted file contents after forced exit; they do not establish normal
shutdown. In the hot legs, medtrace.py adds usb-storage by QMP only after
the desktop has been present for 70 s, on both use and cold use2; host.log
records the plug replies and the changed attachment description.

Each debugcon-use.log records take-over deferred at VMM state 10000000
and proceeding at 40000000. The 98 SE power-on IOS.LOG capture retains
`Unit number 04 going through real mode drivers.` without `Error issuing
int 25h` or `0000BABE`. The ME hot leg has no IOS.LOG capture; no direct
absence reading is claimed there.

### What the g legs' FAIL lines mean

All three summaries exit 1. Their failed completion checks remain failed:

- `shutdown-use FAIL: guest switched off without QMP quit fallback` (and
  shutdown-use2) has a misleading detail string, not an inverted result.
  medata.py always prints that detail regardless of the result. Its
  Boolean requires no forced shutdown and a stopped guest. Every host.log
  instead records `the guest did not switch off; quit` and then
  `FAIL (guest off, QMP quit fallback True)` for both use and use2.
  run_rig98.py waits 150 s before issuing QMP quit. These are real normal
  shutdown failures of the rig, associated below with COM1 write faults
  after RDINFO;
  they are not evidence of a driver shutdown hang.
- `ended FAIL: RD END not seen` and `ended-use2 FAIL` are real missing
  completion markers. RDCHK.BAT prints `RD CHK END`, not `RD END`, but
  medata.py explicitly calls RDEND.BAT after it, on use2 as well as use.
  The staged rig's RDEND.BAT does print `RD END` to COM1. Every host.log
  records two RDEND attempts and two 90 s timeouts per boot, and neither
  serial log contains the marker. Thus this is not merely a check for a
  marker that the cold boot never attempts to print. Copy-files/dialog
  handling is logged around these attempts. The screens identified below
  establish a COM1 critical-error prompt in the next batch after RDINFO.
  The cold data comparison passed before the missing completion marker.

### Held take-over, removal and independent power cancellation

memedata.r.h-me and memedata.r.h-98se each comprise a held use boot with
CM removal and an independent held use-power boot without CM action.
Each is a single emulator reading of its system, with summary exit 0.
The exported machine DWORD RdcUsbQemuTakeOverHold is 1 before use. Both
boots' debug-console logs show `controller take-over held:
RdcUsbQemuTakeOverHold`, deferred at actual VMM state 10000000, and no
`controller take-over proceeds` throughout the boot. This exercises the
indefinite waiting decision as if state remained zero; it does not show
the VMM service actually returning zero.

In each serial-use.log, E0CM records CM_Query_Remove_SubTree CR 0 and
CM_Remove_SubTree CR 0. The debug-console log records `controller
take-over cancelled: remove`; holdrig.py freezes that evidence after the
CM request and before shutdown, requiring no earlier cancellation or
proceed. No disable fallback was used. This is removal cancellation,
not a separate observation of pending STOP or surprise removal.

holdrig.py saves the offline hold-enabled disk before CM deletion and
restores it for use-power, so that boot independently starts held without
a CM request. Its debugcon-use-power.log records `controller take-over
cancelled: power change` and no proceed. Each summary records normal
shutdown without QMP quit and QEMU process exit for both boots; the rig
requires the process to exit with code zero. These power-path shutdowns
passed with the hold still enabled. They do not turn the g legs' storage
shutdowns into passes.

## RDINFO completion fault and six K readings

K-REPORT.txt and its cited screens show a rig completion blocker in the
fix5 and g storage runs. A finished RDINFO DOS window remained while the
next RDMAP or RDEND batch stopped at `Write fault error writing device
COM1` and `Abort, Retry, Ignore, Fail?`. In memedata.r.g-me-hot,
`screens/use-retry-RD_MSC_MAP_END-1245.png` shows Finished - RDINFO behind
RDMAP's prompt; memedata.r.g-98se-msc's
`screens/use-retry-RD_END-1636.png` shows RDINFO behind RDMAP and RDEND
faults. The report also cites the same fault in the fix5 98 SE storage
run and the g-98se-hot run. Serial logs had already reached RD INFO END;
RDINFO was not waiting for an IOS or registry export. Retained COM1
ownership is inferred from the finished window, scripts and prompts;
the blocking COM1 write fault itself is directly visible.

The three earlier ME legs without RDINFO, memedata.fix3.win-me-ehci,
memedata.fix3.me-ich9-reread and memedata.fix4.win-me-ehci, recorded
RD END and normal shutdown. The non-RDINFO 98 SE leg
memedata.fix3.98se-ich9-reread instead needed QMP quit; its completion
failure is not explained by the RDINFO COM1 evidence. The corrected K rig calls RDINFO, RDMAP and
RDEND in one DOS window, then CLS/EXIT; RDINFO also ends with CLS. The
completed K storage boots below now emit RD END and switch off themselves.
This supports the console-lifecycle explanation for the fix5 and g
completion failures, with retained COM1 ownership still an inference;
it does not turn the old forced exits into clean shutdowns.

These six runs are single emulator readings with the same ICH9 USB
configuration and 66187e2f qemu driver image as the five readings above.
Their new.json files name winme-stock-base.qcow2 for k-me-pwr and
k-me-stop, wme.qcow2 for k-me-hot, and w98se-nonusb.qcow2 for all three
98 SE legs, with the function-drivers storage package staged. Queue logs
record k-98se-msc and k-me-hot as local, the other four as remote. The
saved command lines identify QEMU executables but not their versions;
the K evidence does not establish their QEMU builds, including the remote
build. The earlier QEMU 11.1.0 report is not a version reading of K. Each `new.json` records
RDCUEHCI.SYS SHA-256
`1fadbc2a792d55f01175928b89d510a4cece84268faed432727bd1d323878f90`.
Evidence read: `leg-<leg>/results/memedata.r.<leg>/` host.log, summary.txt,
new.json, serial-use.log, serial-use2.log where present, debug-console logs
and IOS exports, with queue logs `memedata.r.<leg>.log`. The STOP rigs
name the second boot use-power; the 98 SE second boot attempts another
disable, while ME never reaches that attempt. Neither is an independent
power-cancellation reading.

| Run | Attachment and letter | Full host comparisons B and D, each 1048576 bytes | Cold guest and completion |
|---|---|---|---|
| memedata.r.k-98se-msc | Power-on, E: on both boots | Both equal SHA-256 `499f046b84882e607935a8d4e623479ba486d36f014ba0dc20f75e7ca225e351` | Cold PASS; both RD END and clean switch-off; exit 0 |
| memedata.r.k-me-pwr | Power-on, E: on both boots | Both equal SHA-256 `1f7e544d1f97c1fcb19e17283df88023913cf2110fdcb48a2e326ef029005ed6` | Cold PASS; both RD END and clean switch-off; exit 0 |
| memedata.r.k-me-hot | Desktop hot-plug, E: on both boots | Both equal SHA-256 `4fccac1b99619419fb6958a01a2066134f8e765dc57cff2dd9d5495cc08888e2` | Cold PASS; both RD END and clean switch-off; exit 2 for inapplicable IOS checks |
| memedata.r.k-98se-hot | Desktop hot-plug, F: on first boot | B equal SHA-256 `f6ff2a08ba2d558e4716379404c28478e77db369df4ec0aed88ad6e475fce829`; D not read | First boot PASS and clean switch-off; second desktop not reached; exit 1 |

The completed storage boots record install, driver start (6 ports),
companions, keyboard, stick enumeration and same-boot write/read PASS.
The census excludes the IDE staging disk D: and records one stick letter.
Cold PASS is RDCHK's full FC /B comparison with the medium's RAND.BIN in
a new guest process. Host B and D compare the full file's length and
SHA-256 after each exit. Clean switch-off means no QMP quit fallback.
The debug-console logs show defer at 10000000 and proceed at 40000000.

The k-me-pwr exports `log-info-ioslog.txt` and
`log-use2-info-ioslog.txt` actually contain IOS.LOG, with no `Error issuing
int 25h` line. This is the direct fixed-image ME IOS reading previously
owed. The k-98se-msc exports likewise contain no such line. In k-me-hot,
IOS.LOG is absent on both boots, as expected with no firmware disk at
power-on. Its IOS export and no-int25 checks are not applicable to that
hot-plug case; their FAIL lines do not negate the storage and completion
readings or prove absence of a failed-read line in an exported file.

In k-98se-hot the first boot's checks all pass. On the second boot the
rig answered a copy-files prompt into Explorer instead;
`screens/use2-w001-copy-files.png` shows the opened WIN98 folder.
The rig never recognised the desktop and never plugged the stick.
This is a rig fault, not a failed cold data comparison: no cold comparison
or host D reading was made. The 98 SE hot-plug cold reading remains
memedata.r.g-98se-hot's full comparison at F:, whose two shutdowns used
the quit fallback because of the RDINFO fault described above. K supplies
the clean first-boot hot-plug shutdown without claiming a second one.

### Pending STOP

memedata.r.k-98se-stop records hold enabled, CM_Disable_DevNode CR 0,
`controller take-over cancelled: stop` in the CM-only interval before
shutdown, no `controller take-over proceeds`, RD END and normal shutdown
with actual process exit 0 on both boots. The driver was still held when
CM disable delivered STOP; controller cleanup alone is not the evidence.
The summary exits 0.

memedata.r.k-me-stop records the same sequence and PASS on the first boot.
For its second boot, holdrig.py restores disk-held-base.qcow2, saved
before the first held boot and its disable. debugcon-use-power.log records
controller start, held take-over and defer at 10000000. The screen
screens/use-power-w001-message.png shows `Error: 0E : 0177 : BFF77328`.
host.log records the message at 594 s, a 700 s held-desktop timeout, and
QMP quit after shutdown did not switch off. result.json records
disable-use-power FAIL, not attempted, and exit 2. No second STOP reading
was made in this run. The first boot's pre-shutdown STOP cancellation
remains a single successful reading. The ME independent power-path
reading remains memedata.r.h-me's, not this failed second disable trial.

The subsequent PE analysis for `memedata.r.k-me-stop` places BFF77328 in
the supplied ME 4.90.3000 KERNEL32.DLL's .text at RVA 17328, with image
base BFF60000, image size 83000 and .text RVA range [9000, 5702F) (all
hexadecimal). The DLL's SHA-256 is
`8fa6c29b7977af9f1b6c350de0fcd40be6da8e8a5ddefe6ea61dde76eb9888ff`.
Selector 0177 has requested privilege level 3 (`0177 & 3 = 3`): this was a user-mode fault in KERNEL32,
not a fault executing in a ring-0 driver. The module identification uses
the supplied DLL's preferred mapping; no runtime module map was captured,
and the remote image's DLL was not collected, so its identity against
the supplied copy was not verified.
rdcuehci.sys logged no fault and held take-over as designed. The fault
location alone does not establish what caused it, and the evidence does
not support a retained-disabled state or a rig-design diagnosis.

The same STOP leg was run twice more as `memedata.r.k-me-stop-rr1` and
`memedata.r.k-me-stop-rr2`, each a single emulator reading. Their queue
logs are named `memedata.r.k-me-stop-rr1.log`
and `memedata.r.k-me-stop-rr2.log`.
Both use the same 66187e2f qemu RDCUEHCI.SYS hash above; rr1 uses the
remote winme-stock-base.qcow2 and rr2 the local wme.qcow2. Every check
passes on both boots in each run: held before CM disable,
CM_Disable_DevNode CR 0, STOP cancellation logged before shutdown, no
proceeds throughout the boot, RD END, and normal shutdown without QMP
quit, with actual QEMU process exit 0. Both summaries exit 0. The error
was one occurrence in this leg; not repeated in its two reruns. The
evidence neither attributes the fault to the driver nor clears it; its
cause stays unexplained. The same screen and BFF77328 address were
already recorded in [issue 0021](../issues/0021-me-kernel32-fault-at-start-with-ehci.md),
which remains open.

## Release image size

The saved build-m3c.log reports release 228685 bytes; build-m6.log reports
release 230909 bytes (2224 more), with zero compiler or linker warning
lines for each. This is not a comparison of the hold hook alone: the
former used core pin 1126f4cd85bc7abefa84ccd90ed9068a86a88a66, while
66187e2f uses bcb947168951a8cf7b0f5aab05e364832734002b. That pin update
changes the embedded common, EHCI, UHCI and OHCI code and headers.
The hold change also extends RdcuEhciTakeOverWait to three arguments;
release passes literal zero and the shared predicate tests Hold.
No byte-by-byte attribution between those changes was made here.

The new hold and cancellation log calls, hold field and registry read
are all guarded by RDCU_EHCI_FLAVOUR_QEMU. The release branch of FdoPower
and FdoStop retains the unlogged interlocked operations. Reading the
built release image finds neither `controller take-over cancelled` nor
`RdcUsbQemuTakeOverHold`; the cancellation log lines are not in release.
The size increase must not be described as release cancellation logging.

## Decision on 24.12-R and issue 0035

24.12-R is ticked and issue 0035 is closed: fixed by design record 0081,
with the following single emulator readings covering every named item.

| Required reading | ME | 98 SE |
|---|---|---|
| Power-on stick, one letter, full host and cold guest read-back | k-me-pwr supplies all on 66187e2f with both clean boots; earlier fix3 me-ich9-reread supplies all on the first image; fix3/fix4 win-me-ehci supply host comparisons only | k-98se-msc, both clean boots |
| Fixed-image IOS failed-read line absent, defer/proceed states | k-me-pwr | k-98se-msc, also fix5 and g-98se-msc |
| Pending STOP cancellation before shutdown | k-me-stop first boot; k-me-stop-rr1 and k-me-stop-rr2 both boots each | k-98se-stop both boots |
| Pending remove cancellation and independent power cancellation | h-me | h-98se |
| State-remaining-zero waiting decision | h-me with the QEMU hold | h-98se with the QEMU hold |
| Desktop hot-plug, one letter, host and cold guest read-back | k-me-hot | g-98se-hot; k-98se-hot adds a clean first-boot shutdown |

The table abbreviates the run prefixes used above. The hold exercises
indefinite waiting without changing the VMM service's actual answer,
as record 0081 section 6 specifies. No actual zero service answer,
separate surprise-removal reading or real-machine reading is claimed.
The K limits, including the unexplained ME second-boot KERNEL32 error
(one occurrence in this leg; not repeated in its two reruns), and old
forced exits remain recorded. ME STOP is supported by
k-me-stop's first boot and both boots of each of its two passing reruns;
independent power cancellation is supplied by h-me. None leaves a named
item of 24.12-R without a reading on either system.
