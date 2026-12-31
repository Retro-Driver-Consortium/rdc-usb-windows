
# Guest stress suite

The release gate reads a candidate on single-CPU Windows 98 SE and XP SP3.
Each leg starts with a stock base and private overlay. The guest runs the
candidate's console Setup and compares the installed controller driver
with the candidate file. The 98 SE EHCI leg binds the candidate INF
through the new-hardware wizard. The XP EHCI leg explicitly selects the
candidate INF using the Have Disk helper on the controller with the
Windows inbox driver. UAS legs also verify binding to candidate rdcuas.
On 98 SE they compare the installed RDCUASIO.PDR in SYSTEM\IOSUBSYS
with the candidate's disk bridge.

| Leg | Guest and accelerator | Controller and coverage |
| --- | --- | --- |
| 98se-xhci | 98 SE, TCG | qemu-xhci, dual hub, all stress steps |
| 98se-ehci | 98 SE, TCG | usb-ehci and the USB2 hub |
| xp-xhci | XP SP3, local WHPX | qemu-xhci, dual hub, all stress steps |
| xp-ehci | XP SP3, local WHPX | usb-ehci and the USB2 hub |
| 98se-load-clean | 98 SE, TCG | Required UAS and Bulk-Only benchmark with Safely Remove before UAS detach |
| 98se-load | 98 SE, TCG | Required UAS and Bulk-Only load with forced UAS detach and recovery |
| 98se-uas-stall | 98 SE, TCG | Optional SuperSpeed UAS stall and recovery |
| 98se-bot-stall | 98 SE, TCG | Optional SuperSpeed Bulk-Only control, selected explicitly |
| xp-load | XP SP3, local WHPX | Required UAS and Bulk-Only benchmark |
| xp-ehci-dump | XP SP3, local WHPX | Optional xp-ehci with a kept crash dump |
| xp-ehci-verifier | XP SP3, local WHPX | Optional xp-ehci-dump with Driver Verifier |
| xp-ehci-inbox | XP SP3, local WHPX | Optional steps 1, 2 and 4 on the inbox usbehci |

Use `--place xp-xhci=box2,xp-ehci=box2,xp-load=box2` to run the three XP
legs on box2 under WHPX. Use `--place 98se-xhci=box2` to run the 98 SE
leg there under TCG. See the [shared gate site
settings](../gate/README.md#site-settings).

Run the pair with `--legs 98se-uas-stall,98se-bot-stall`. Both prove
keyboard input in the full-screen DOS batch before the 45 s idle. The
host starts the copy by key only after QEMU confirms the read throttle.
The judge requires QEMU's device trace to show a read of the test file that
was held at least 15 s and ended in a device reset (UAS) or a cancelled
command (Bulk-Only). Missing proof leaves the leg incomplete.
The host saves VGA text and PNGs before and after prompt answers. DOS
answers require a new echo and Windows messages must disappear. Disk
errors and fatal exceptions remain failure evidence after dismissal.
After a failed copy, a bounded probe checks the disk directly. If replug
is needed, the probe waits for the old marker to vanish before it checks
for the marker's return. The judge checks the host's detach and attach
receipts. The Bulk-Only control checks the bound driver and compares
rdcumsc.sys and RDCUMSIO.PDR with the package.

Hot-plug uses six cycles in all, two on each of the two hub paths and
the root path. The copy checks compare 3 MiB written and read back and
2 MiB read from the seed disk. On xHCI the host explicitly attaches UAS
after adding the USB and SCSI devices, and requires 5000 Mb/s. QEMU's
usb-uas requires SuperSpeed, so EHCI omits the UAS check.

The host answers Safely Remove and Restart Controller confirmations after
identifying the active dialog in a screenshot. On xHCI, Restart Controller
must return zero. The three Bulk-Only sticks (both hub paths and the root
port) and the UAS disk must all mount before and after the restart. The
rig safely ejects each disk, detaches it, and waits for its drive letter
to disappear before requesting the restart. On EHCI the command must
return 2 and print "No rdcuxhci controller has the instance ID ..." to
the captured output. Quick save requires the report and settings on both
controllers and the device report, decoded dump and port-state capture
on xHCI. The raw extension image is saved when the driver's snapshot
level provides it. The separate report command must return zero and
produce a non-empty file.

A stopped heartbeat counts as a freeze only with eight HLT=0 samples in
one ring-0 area. The known Windows 98 SE shutdown stall (FLAKE-0031) must
follow a guest poweroff request. The host captures the screen and
registers before QMP quit. A leg with a known flake still needs every check.

Each load leg uses separate 2 GiB FAT32 disks behind the hub. Windows
98 SE tries CrystalDiskMark 2.2 9x at 100 MB. After it exits, the native
helper runs without a dialog and supplies the fallback if CrystalDiskMark
could not start a measurement. XP runs the native helper directly. The
helper repeats the existing buffered and unbuffered 100 MiB passes on
each disk until it has accumulated at least 30 minutes on the guest
clock. The judge checks the pass receipts and the post-load copy and
compare. All three load legs are required.

Set a leg's `load_minutes` in `suite.json` to increase the guest duration
and raise `max_minutes` with it. At the default, the 98 SE queue budget
is 300 host minutes per leg and XP has 240. The 98 SE budget estimates
up to three host minutes per guest minute for each of the two disks,
with the rest reserved for setup, CrystalDiskMark, the final passes,
removal and shutdown. Actual TCG timings need a guest run.

Select both 98 SE variants with `--legs 98se-load,98se-load-clean`.
After the copy and compare, the clean leg runs the candidate Tree's
Safely Remove for the SDUAS instance through TREELEG.EXE. It requires a
confirmed dialog, exit zero and disappearance of the original drive
letter before sending QEMU `device_del`. The site must provide
`tools.treeleg` for this leg alongside `tools.uasload`.

After the timed load and first comparison, `98se-load` starts another
100 MiB pass and forces removal while I/O is active. The worker logs
the completion receipt as a `PULL RECEIPT` line and checks that it says
`interrupted`. The disk must then mount again with the candidate UAS
driver, and a fresh copy and comparison must pass. The
recovered disk stays attached through shutdown. A hang, stop or failed
recovery blocks the release. A recognized Disk Write Error between QEMU's
confirmed forced detach and the replug is recorded and can be dismissed
with Escape after a live screen check. A Disk Write Error outside that
confirmed pull window fails the leg and requires a known-issue
decision at the cut. Only the 98 SE text screen is matched. See [issue 0061 - Windows 98 SE, USB 2.0 (EHCI): first
write to a USB stick right after it mounts can fail](../../../docs/issues/0061-w98se-ehci-first-write-after-mount.md).
The leg reports the guest-wide `VFAT\DirtyData` counter before
UAS attaches and just before requesting QEMU detach. The readings in bytes
and host receipt-to-detach time are in `result.json` under `removal_dirty`.
The judge and repeat report verify the readings from the timed helper
journal and indexed detach receipts. The judge prints the measurements
with the leg verdict. The repeat report marks unverified evidence as
unavailable.

Build `SDDIRTY.EXE` with Open Watcom's Win32 environment from the same
source tree as the rig. Run this command in the build output directory.

    wcl386 -zq -wx -we -bt=nt -l=nt -fe=SDDIRTY.EXE <suite>\guest\sddirty.c advapi32.lib

Use `--stage-tool sddirty=<path-to-SDDIRTY.EXE>` to send the probe with
a queued job. A prepared site can supply it through `stage_tools.sddirty`
or the per-machine `tools.sddirty` setting. The leg can still give
its workload verdict if the probe is unavailable.

    python tests/guests/stress/report_removal_dirty.py <evidence/98se-load-a> <evidence/98se-load-b> <evidence/98se-load-c>

The report flags a pre-detach reading above its pre-attach baseline when
a screenshot confirms a Disk Write Error observed after confirmed detach
and the final receipt precedes `device_del` by 0 to 0.5 s. The window
covers host handling. Windows may refresh the guest-wide gauge before
the probe reads it, and the age of the counter values is unknown.
The report leaves lazy-write attribution inconclusive. Check the UAS
trace for missing or failed WRITE completions and use driver acceptance
and callback timing to assess delays before QEMU.

In both runs, `host-evidence.jsonl` timestamps the detach request,
confirmed detach and any recognized Disk Write Error on the same
elapsed host clock as `helper-<boot>.timed.tsv` and
`debugcon-<boot>.timed.tsv`. Each boot keeps raw E9 output and a
`debugcon-<boot>.tail.tsv` with up to 256 driver lines, starting no
earlier than 30 seconds before the first detach or detected popup.
If the window has no driver lines, the tail keeps up to 256 framed E9
helper lines within 30 seconds of that boundary or the end of the boot.
These are host observation times. FD output depends on the candidate's
build flags. `uas-trace-<boot>.log` records the QEMU UAS commands,
status and sense alongside the guest evidence. See [design record
0167](../../../docs/design/0167-98se-load-clean.md).

## XP stop pages and crash dumps

On every XP leg the stop observer covers setup, install (Have Disk can
load the candidate driver there), the measured boot and shutdown.
It checks throughout those phases, during helper stall diagnosis and
on step-timeout screenshots. It checks again before teardown while
QEMU still runs. An attested stop takes precedence over a recovered
stall, and a stop page never produces a helper stall classification.
The standard stop heading and STOP prefix must match exactly. The keyguard also reads the screen again at the send
boundary: a stop page, or any 640 x 480 navy text page, withholds the
key and is handed to the observer, and a target that lost the focus
refuses it. Text is checked the same way before every character. A stop
page never receives a key.

Driver Verifier's I/O stop page is a second verified layout. It has no
STOP line; its heading reads "IO SYSTEM VERIFICATION ERROR in <driver>
(WDM DRIVER ERROR <n>)" and the next line "[<driver>+<offset> at
<address>]" (relgates-xpdump-v1, rdcuehci.sys error 240 at +c5d7). Its
fixed heading start is an exact crop of that capture
(fixtures/dialogs/xp-verifier-heading); the rest is read by the glyph
cells of that capture plus the STOP line glyphs, which are the same font
two rows lower in the cell. OCR fills in only cells without a reference
glyph; their positions are kept as stop.ocr_chars and marked in the
reason, for example [OCR characters: error #1]. Its identity for the
capture pair is both lines, fully drawn, and their pixels; the dump
progress below may change.

The first stop frame sets the retention latch before anything is
written, so a failed screenshot, OCR or evidence write cannot lose the
overlay. The runner keeps capturing, 1 s and then 5 s apart, at most 12
capture slots, until two consecutive slots show the same fully drawn
STOP line (its glyphs and pixels; the dump progress below may change).
A failed read uses up its slot. screens/xp-stop-N.png are the captures;
the xp-stop event lists every slot (captures), the agreeing pair
(screenshots), the boot and phase (install, stress, stress-shutdown,
stress-teardown and their setup or install equivalents). The stop code and four parameters are read from the
fixed-font STOP line. OCR fills in only digits without a reference
glyph; their positions are kept as stop.ocr_digits and marked in the
reason, for example [OCR digits: p4 #8]. The page names its stop code
only when all eight digits were read by glyph.

The judge needs two distinct, consecutive capture slots with the same
STOP line. Any readable 640 x 480 stop screenshot without such a pair,
or a claim without its frames, is an unconfirmed stop: INCOMPLETE,
never PASS. A confirmed stop fails the leg with BUGCHECK only once the
leg's install receipt, controller binding and variant settings are
attested; before that it is INCOMPLETE with the stop and what is
missing. A 640 x 480 navy page that is no known stop layout is kept
(screens/xp-blue-unread-<boot>.png, overlay retained) and leaves the
leg INCOMPLETE without a product verdict; on a dump leg the runner
still waits for its dump, unless the screen leaves the navy page for
three readable looks (the guest went on). A readable STOP or Verifier
page that appears during this wait goes through the same confirmation
procedure. A confirmed Verifier page
fails the leg with "DRIVER VERIFIER: IO SYSTEM VERIFICATION ERROR in
<driver> (WDM DRIVER ERROR <n>) at <driver>+<offset>" under the same
attestation rule; an unconfirmed one is INCOMPLETE and named. Its
paging file dump counts as its own only with an empty inventory and a
header of STOP 0x000000C9 whose first parameter is the page's error
number. Any XP stop keeps the run
folder, overlay included. With run_root set, XP runs live under
<run_root>/stress-keep for that reason.

The three optional xp-ehci variants are diagnostic and keep a complete
crash dump. During the install boot they delete any MEMORY.DMP and
minidumps, then set CrashDumpEnabled=1, AutoReboot=0, Overwrite=1, the
dump and minidump paths, and a fixed 1536 MiB paging file. The guest
has 1 GiB of RAM, so the base's 768 MiB paging file is too small for a
complete dump. The measured boot records the crash settings, the paging
file size and whether MEMORY.DMP or a minidump exists (E0 DUMP
INVENTORY). SDRUN appends these readings to the helper journal before
waiting for guarded TREEGO. The judge requires CrashDumpEnabled=1, AutoReboot=0 and a
C: paging file of at least the QEMU -m size plus 1 MiB. After a stop
page, confirmed or not, the runner waits up to 15 minutes for "Physical
memory dump complete.", QEMU's exit or the deadline; read errors and
frames without the stop page do not end the wait. The runner then stops
QEMU. XP copies the dump out of its paging file only at the next boot,
and the rig never reboots a stopped guest. qemu-img flattens the
overlay chain, and 7-Zip reads MEMORY.DMP, Minidump and pagefile.sys
from the NTFS volume. A paging file with a dump header is kept as
crash-dump/MEMORY-PAGEFILE.DMP. With tools.kd (and optionally
tools.kd_sha256, which it must match, and tools.kd_symbols) in
site.json, `kd .dump /m` derives
MEMORY-PAGEFILE-MINI.DMP from it, which kd must then open as a Mini
Kernel Dump File with the same stop code; a failure is recorded as
steps.crash_dump.minidump_error. steps.crash_dump records each file's
SHA-256, size, header and whether the header's DumpType and
RequiredDumpSpace say the file holds the whole dump.

The judge reads the collected files again: a file that is missing, or
whose size, SHA-256 or header differs from its record, is named so and
never used. The paging file dump gives the reason's stop code and
parameters only when the inventory shows no earlier dump, and every
STOP line digit read by glyph agrees with its header. Otherwise the
screen reading stays the reason, with the reason the dump is not
associated, and other headers are reported separately. A dump that is
header only, shorter than its RequiredDumpSpace, or whose stop page
never showed the dump complete is named so. Set tools.7z in site.json
or put 7z on PATH. Each variant also needs run_root.

xp-ehci-verifier runs `verifier /flags 187 /driver rdcuehci.sys
rdcuxhci.sys` before the reboot into the measured boot: 187 is 0xBB,
XP's standard checks (special pool, IRQL checking, pool tracking, I/O
verification, deadlock detection, DMA verification). Windows 2000's
verifier read /flags as decimal; if the level read back is not 0xbb,
`/flags 0xbb` is tried. The judge requires VerifyDrivers to be exactly
the two drivers, VerifyDriverLevel 0xbb, and on the measured boot's
`verifier /query` Level 000000BB, only those drivers listed and
rdcuehci.sys loaded at least once (rdcuxhci.sys has no controller on
EHCI). xp-ehci-inbox leaves the inbox usbehci bound and skips the Have
Disk selection. The judge requires exactly one controller line, naming
usbehci, and no Have Disk receipt. It runs the hot-plug, copy and
Safely Remove steps. The Tree reports and controller restart need the
candidate driver. A stop on this leg is reported with "(usbehci bound)";
the other RDC drivers in the package are not ruled out.

## Run and collect

    python tests/guests/stress/gate.py plan --candidate <zip-or-folder> --out <out>
    python tests/guests/stress/gate.py submit --candidate <zip-or-folder> --out <out> --queue <guestq> --round <round> --site <site.json>
    python tests/guests/stress/gate.py collect --out <out> --queue <guestq>
    python tests/guests/stress/gate.py judge --out <out> --evidence <out>/evidence

The PowerShell twin takes the same arguments. The gate stages the suite
and guest modules, generates site.json, and stages and hashes
inputs/candidate.zip. Run guests through the queue. For a host-only render in
an existing stage, set GUESTQ_ID, GUESTQ_MACHINE and GUESTQ_PORTBASE.
GUESTQ_MACHINE must equal queue_machine in the staged site.json.

    powershell -File <stage>/suite/leg.ps1 <leg-id> -DryRun

### Machine settings

Use the gate site schema for python, qemu and bases. The qemu_qhub2
setting gives the executable or its directory. Use a verified qhub2 build
with usb3-hub, split-port support and the USB2 hub extensions.
tools.qhub2_sha256 can pin the executable. qemu_bios and qemu_img can
give separately installed PC BIOS and image tool paths. Use
w98se-nonusb.qcow2 with win98se-4.10.2222.iso, or winxp-base.qcow2.
isos.98se can give the machine's ISO name.

Build the helpers from an external working directory using the VC98 x86
environment for TREELEG and Open Watcom's Win32 environment for UASLOAD.

    cl /nologo /W3 /WX /O2 /MT <suite>\guest\treeleg.c /FeTREELEG.EXE /link /SUBSYSTEM:CONSOLE,4.0 user32.lib advapi32.lib
    wcl386 -zq -wx -we -bt=nt -l=nt -fe=UASLOAD.EXE <suite>\guest\uasload.c advapi32.lib

Set tools.treeleg to TREELEG.EXE and tools.uasload to UASLOAD.EXE.
For XP, build SDREADY with the same Open Watcom Win32 environment
and set tools.sdready and tools.sdready-sha256 in the local site.

    wcl386 -zq -wx -we -bt=nt -l=nt -fe=SDREADY.EXE <suite>\guest\sdready.c

After a plug on XP, SDREADY identifies the fixture by its marker and
waits for SetupAPI to report no pending installs. It opens and reads
the marker twice, two seconds apart, through the same letter and DOS
device target, then checks the install queue again. The guest logs
READY with time spent checking PnP and time spent waiting for a stable
marker, in milliseconds, before using the drive. After a physical unplug it logs UNMAPPED when the old letter
has no DOS device target. Each XP wait uses the caller's limit up to
120 seconds. If CMP_WaitNoPendingInstallEvents times out or fails, or
the helper fails or exceeds the guest watchdog, the guest records
RIG STORAGE and the leg is INCOMPLETE unless an independent check
failed. With the PnP queue empty at expiry, a marker that never settles
or an old letter that stays mapped is a product FAIL. The guest
records STORAGE MISS and the step failure, and stops before any further
plug if the old letter is still mapped. Only XP legs require and stage
SDREADY.
Build both from the current sources so Tree dialog and load records append
to the same SDM.TXT journal. The checked heartbeat helper is E0HELP.EXE
built from the shared tests/guests/guest/rig2/w32hb.c.
[Design record 0153](../../../docs/design/0153-treeleg-receipt-relay.md)
describes its TREELEG relay. The helper has SHA-256
6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f.
From the stress directory in the worktree, MSVC 6.0 builds the helper
and the guest SHA-256 verifier with

    powershell -File build-w32hb.ps1 -Msvc6 <kit> -OutputDir <new bin folder>

Add -TestPump to run the host FIFO test with a throttled sink.
Provide the pinned binary as tools.e0help and the built E0HASH.EXE as
tools.e0hash. Use stage_tools for copies sent to another queue machine.
If supplied, tools.e0help-sha256 must match the suite pin.
The runner hashes E0HELP.EXE on the staged medium. E0SETUP hashes the
installed copy in the guest and reports the digest on COM1 before enabling
the Run entry.

QEMU adds isa-debugcon on every guest. Only measured 9x boots select
E9 for framed helper records, with COM1 as the fallback. XP uses COM1
and waits for guarded TREEGO before running the workload. The helper
aims for a 400 ms heartbeat and rechecks the queue after at most 100 ms.
It reports the ExitWindowsEx result on the selected transport. The host
checks for a zero QEMU exit and a guest-shutdown QMP event. On 98 SE
a stalled shutdown also saves screens and register samples at 60 and 300 s.
Both raw logs are retained along with helper-<boot>.timed.tsv and the
E9 diagnostic timeline. Install still runs the finite E0LEG batch on COM1.
The judge can also read archived stress boots that used plain COM1.

The xp-ehci and xp-load legs also need tools.rdcudev-x86 pointing to the x86
RDCUDEV.EXE built by tests/guests/rdcu-nt/build-rdcudev.cmd.
Set tools.uasload-xp-capture to UASLOAD.EXE built from the current source
for xp-load. The separate path lets already staged jobs keep their helper.
tools.uasload-xp-capture-sha256 can pin the helper.
tools.cdm points to DiskMark9x.exe or its directory with the resource
folder. The helpers and benchmark are copied to the guest medium during
run staging. The gate supports stage_tools for transferring locally built
helpers. The runner probes the host's en-US Windows OCR recognizer before
starting a guest. The XP Tree restart confirmation and benchmark use OCR.
The 98 SE disk-write error matches the title and body through "drive"
and reads the letter separately with OCR. The active caption and expected
layout must match before input.

The measured boots of 98se-ehci, 98se-xhci, xp-ehci and xp-xhci record
timestamped QEMU Bulk-Only Transport events in `msd-trace-<boot>.log`.
Run `python msd_timing.py <log> [<log> ...]` for command counts, data bytes,
trace span and separate read and write timings for commands of at least
4096 bytes. Add `--json` for the same report as JSON.

### XP load evidence

The xp-load measurement boot records QEMU's USB mass-storage command,
status and reset events in xp-load-trace-<boot>.log. This includes
usb_msd_cmd_*, usb_msd_send_status, usb_msd_maxlun, usb_msd_fatal_error,
and usb_msd_reset. The trace omits per-packet and data-transfer events
to reduce guest overhead. It also keeps usb_xhci_port_*, usb_hub_* and
usb_xhci_run_noop, the No Op TRBs the xHCI model runs. A QEMU without
that event warns about its name and goes on.
The qhub2 build needs the log trace backend. The BOT helper re-reads the
marker, records the drive's volume GUID and DOS target, collects mountvol
and fsutil fsinfo drives, and records the mapping again before the workload.

The first failed create starts a detached UASLOAD --xp-retry process.
It reads the failed creates' mappings and the last 32 KiB of setupapi.log,
and starts RDCUTR32 /report and the RDCUDEV and mount probes. The Tree
report contains the drivers' logs and uses the same path as Quick Save.
Release rdcuxhci has no E9 mirror, so debugcon may be empty. Independent
workers retry the first failed mode at 2 and 10 seconds using separate
temporary names. Receipts include the actual retry times, Win32 and
cleanup errors, or a timeout. The unbuffered start records its tick and
whether the capture process, retries and probes are active. The child
records probe start ticks and wait results.

UASLOAD returns the original I/O result independently of the capture.
The guest script reports that result and gives the child up to 75 seconds
to finish its export before detaching the stick. The judge can read a
failed original create from the open step if the guest timed out before
writing its result.

XP enumerates COM2 during setup. The COM2 file xp-load-capture-<boot>.txt
contains the child's receipts and labelled sections for before and
failure command outputs, the setupapi tail, and the Tree report.
XPLOAD EXPORT END marks a complete transfer. If the export fails,
the guest script relays available driver hashes and the export error
through the workload journal. steps.xp_load_capture in
result.json lists the capture and trace sizes and SHA-256 hashes, the
XPLOAD serial lines, the exported receipts, and the on-disk driver
hashes with their candidate comparisons. The package hash is recorded
separately.

### Dialog handling

Build TREELEG from the current source. During Tree commands it
requests foreground activation only for a visible, enabled dialog with a
known title owned by the Tree process it launched. The host still has to
match the screenshot before it sends a key. Foreground activation failures
and the eight-minute TREELEG dialog timeout appear in the serial transcript
and host evidence. This replaces Alt+Tab from
the full-screen DOS poller, whose active window cannot be confirmed from
the text-mode screen. XP setup can use Alt+Tab through the keyguard when
the foreground window has a known title. The expected destination has to
be confirmed before any dialog key follows. If the foreground title is
unknown, the rig records the screen and waits or ends unread.
Each step keeps up to 20 distinct unmatched graphical frames and records
how many further unmatched observations it skipped. Text-mode frames are
excluded from dialog evidence.

Developer wrappers accept -Sys or -EhciSys (Python --sys or --ehci-sys)
for shakedowns. The substitution affects the private candidate copy.
The override SHA-256 is recorded and the gate judges the result INCOMPLETE.

## Evidence and host tests

The wrapper writes its end line to runs/GUESTQ_ID.log. The per-job run
directory contains result.json, guest serial transcripts, screenshots,
host USB and shutdown receipts, QEMU logs and any freeze samples. The
judge reads these files and checks the staged ZIP SHA-256. For a folder
candidate the runner also records the verified listing hash in `steps`.
The overlays and generated media live in a private temporary directory.
After the run the generated media are deleted. The Windows disk stays, and
result.json names it in `steps.kept_disks`, so that what only Windows
wrote, such as setupapi.log, can still be read after a failed row. After a
stop the whole directory stays. Delete old ones by hand.

    python -B -I tests/guests/stress/test_stress.py

Screenshot fixtures are base64 ASCII for the repository text check. The
Safe Remove crops match the active caption and default OK/Cancel controls
on 98 SE and XP independently of the drive details. The 98 SE restart
confirmation uses a template. TREELEG captures the restart result as
text on both guests. An unmatched frame is saved and recorded without
sending a key. A step that never gets a confirmed dialog remains unread
when confirmation is required. The keyguard fixtures exercise 98 SE and
XP title masks, XP's Run control, and both captured XP setup error layouts.

During each measured boot, a dedicated reader timestamps complete helper
records while the screen watcher runs. It checks both transport files.
The host checks queued gaps before dispatching the first resumed marker
and uses the latest completed scan of both files to check open silence.
Guest heartbeat gaps from 5 s to under 30 s are warnings. A gap of 30 s
or more on the guest or host clock fails liveness. The host collects
screens, CPU registers and IRQ state at a live stall. The 98 SE recovery
watch lasts up to 300 s and resumes workload evidence gathering if the
helper returns. XP continues gathering workload evidence only if helper
traffic returns during its initial diagnosis.

Each episode records the boot, active step and cycle, classification,
silence duration and evidence paths in result.json. For UASLOAD, cycles
1 and 2 identify its buffered and unbuffered modes. A gap already closed
at diagnosis has UNKNOWN classification and the timed receipt archive.
A recovered stall fails the measured step as STALL-RECOVERED, preserving
its separate workload result. The judge rejects any recovered-stall
receipt in the counted boot.

The FIX3 port follows the STALL120 RIG-PORT.txt with SHA-256
b73593fd9f63206600c218adbb64e1d518a5ae5051db4d9734339ef0b12d8206.
The reference's XP clock-area exclusion and OCR TextAngle field are specific
to its OCR-based desktop guard. This suite checks Luna taskbar pixels,
rejects active and inactive captions, and recognizes setup dialogs by
caption and layout. The desktop guard never reads or locates clock text.
The resumed-marker test now waits with a deadline for the reader to report
the resumed record. REPIN-FINAL.txt identifies the reference rig's files. The current
helper streams complete TREELEG output lines while the child runs
and reports its exit status before acknowledging the request. This suite
uses its own runner, load tool, stage and gate judge.

The SHAKE4 XP fixture models receipt times across a wizard pause
using guest ticks and intervening COM1 byte offsets. Original host
receipt times during the pause are unavailable.

A confirmed Windows stop or Tree eject refusal fails its check.

The xp-run-autocomplete.png.b64 fixture is the 1024 x 768 XP frame from
the ehcirm lane after typing D into Run (design record
[0150](../../../docs/design/0150-xp-run-autocomplete.md)).
