# tests/guests/power

The power reading: standby, hibernation and selective suspend (`docs/roadmap.md`, tasks 7.1 to 7.3), read in QEMU guests of Windows 2000 to 10 with this project's package installed by its own installer. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"); what was read with it goes into `docs/testing/`.

The boots, the logon helper, the dialogs the host answers, the install and the record are the exit matrix's (`tests/guests/matrix/run_matrix.py`, which builds on `tests/guests/run_e0.py`), imported, not copied. The profiles are `run_e0.py`'s, read when the run starts, so a profile added there is offered here; the Windows NT family's alone (`family` `nt`). Windows 98 SE and ME are not served by this leg: their standby and hibernation go through another path (APM or ACPI under the 9x power manager) and need a leg of their own.

## What a run does

1. The overlay, the medium and the stick, as the exit matrix makes them; on the medium the exit matrix's `MLEG.CMD` becomes `E0MLEG.CMD` and this folder's `guest\PLEG.CMD` becomes `E0LEG.CMD`, the name E0HELP runs.
2. The set-up start, as the exit matrix's.
3. From the first start after the set-up on, a `usb-kbd` (bound to the display), a `usb-mouse` and the `usb-storage` stick are on QEMU's command line on root ports 1, 2 and 3 of `qemu-xhci` (`p2=4,p3=0`, as `run_e0.py` gives it), so that they are there again when the host starts QEMU after a hibernation. The Windows 7 standby install boot uses PS/2 for the publisher prompt and attaches the USB test mouse at the next cold boot. Its watcher closes the foreground Optional update delivery notification when it appears. Every start also has QEMU's trace of the root ports' link states (`-trace usb_xhci_port_link`, `-trace usb_xhci_port_notify`) written to `trace-<start>.log` (`-D`).
4. The phases, one per cold start, chosen by marker files in `C:\E0`:
   - phase 1: the exit matrix's phase 1, the install (`RDCUINST.EXE /yes`);
   - phase 2: the devices read (the keyboard by a token typed through it, the mouse by the host's motion and the screen, the stick by a copy written and compared, as the exit matrix reads them); then, before each sleep, no password asked at the wake (`powercfg /globalpowerflag off /option resumepassword` on XP, the `CONSOLELOCK` value set to 0 on Vista and 7; each exit said), since a Welcome or logon screen at the wake takes the host's keys; then standby: `powercfg /hibernate off` (an ordinary run skips this sleep if powercfg fails), `PSLEEP.EXE s3` (`guest\psleep.c`: the shut down privilege enabled, then `SetSuspendState(FALSE, FALSE, FALSE)`, which returns after the wake; its exit code and output go to COM1), the host waiting for QEMU's status `suspended` (QMP `query-status`, up to 300 s; it stops waiting, keeps a screen dump and sends no wake when the guest says the call returned first), leaving it there for `--sleep` seconds (default 30) and waking it with QMP `system_wakeup`; the devices read again; then hibernation: `powercfg /hibernate on`, `PSLEEP.EXE s4` (`SetSuspendState(TRUE, FALSE, FALSE)`); the machine switches itself off, QEMU ends, and the host starts it again on the same disk with the same command line; the leg goes on where it was, says `E0 BOOT RESUMED s4` (the start's first BOOT line, where the helper's `E0 BOOT` would be after a cold start) and reads the devices again; then selective suspend turned on for the next start: `RdcUsbSelectiveSuspend` `1` in the machine-wide key `HKLM\System\CurrentControlSet\Services\RdcUsb` (`docs/using/settings.md`), and in the `Device Parameters` key of each QEMU HID device (`USB\VID_0627&PID_0001`, found with `E0CM find`) `SelectiveSuspendEnabled` (binary `01`) and `EnhancedPowerManagementEnabled` (dword `1`); switched off;
   - phase 3: those values read back by name where `reg.exe` is present; an empty `usb-hub` plugged on root port 4 (taken as plugged only when QMP `device_add` answers without an error and `info usb` lists it); 240 s with no key, no motion and no copy, its start and end marked by the host in the trace (`E0 WANT mark idle-start`, `idle-end`); the devices read again; a last mark (`ss-done`) before `E0 END`, since the shut down that follows may suspend every port.
5. On Windows 2000 (its profile runs with ACPI off) phase 2 reads the devices once and says that standby and hibernation are not served; the machine-wide value is set from `guest\PSS.REG` (2000 has no `reg.exe`), the HID values are not set, and phase 3 does not read the values back.

`run_power.py summary --work <folder>` reads each run's folder and writes `power.txt` and `power.json`: the install's exit; the devices before any sleep, after the standby, after the hibernation and after the idle time (keyboard token, mouse pixels, stick write and read, and the host's read-back of the stick); the standby (seconds until QEMU said `suspended`, the status after the wake); how the hibernation came back (resumed in a new QEMU start that began with the leg's `BOOT RESUMED` line, returned in the same start, which means no hibernation, or returned in a start that began cold); the exit code of each selective suspend value written, device by device; from the trace of phase 3's start, the root ports in U3 during the idle time, a port already in U3 when it starts included (QEMU traces `pls 3` when the driver writes U3 to a port's link state, `hw/usb/hcd-xhci.c`), those of them brought back to U0 after it (from `idle-end` to `ss-done`), and whether the hub's port 4 was put into U3 before `ss-done`; a missing mark, an empty trace, a hub QEMU did not take or no link state on port 4 makes that item "not read", never "never"; and for each start the count of the test build's own lines about suspend in the port 0xE9 log (flavour `qemu` only: the installer takes only a release image, so a package made by `make_pkg.py` gives none).

QEMU numbers a controller's USB 2.0 ports after its USB 3 ones (`hw/usb/hcd-xhci.c`); with `p3=0` the trace's ports 1 to 4 are the root ports 1 to 4 the devices are plugged on.

## Running it

Pass the pinned reference E0HELP.EXE as `--e0help` (see design record
0127 for its SHA-256). Build the helper for host verification with
`tests/guests/build-w32hb.ps1` and Visual C++ 6.0, supplying `-Msvc6`
and a new `-OutputDir`.
The matrix stages E0HELP and records its SHA-256 with the other inputs.
E0HELP hands COM1 to the finite leg after the boot receipt.

```
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
tests\guests\power\build-psleep.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\power\run_power.py one --guest <profile> --base <image> --package <make_pkg.py folder> --e0cm <E0CM.EXE> --e0help <E0HELP.EXE> --psleep <PSLEEP.EXE> --work <work folder> --port <N> [--qemu <exe>] [--sleep <s>] [--standby keep|fallback] [--vga <device>]
python tests\guests\power\run_power.py summary --work <work folder>
python tests\guests\power\selftest.py
```

`--port` is the QMP port (VNC on the next one). `--vga` replaces the profile's display device for this run (as `cirrus-vga`). The ordinary run skips a sleep when its powercfg command fails. With --standby the rig logs a powercfg /hibernate off failure and still attempts S3, since the actual sleep and wake decide the fixture verdict. `<work>/<profile>` must not exist; the run writes there what the exit matrix's run writes, and `trace-<start>.log` for each start. Nothing of it is tracked.

`selftest.py` runs on the host alone: the trace and COM1 parsers fed known text, the command line built for a set-up start and a leg start, and every label `PLEG.CMD` calls or jumps to checked against the ones it defines. It prints each check and exits 1 when one fails.

## Files

| File | What it does |
|---|---|
| `run_power.py` | The run (`one`), the summary (`summary`), and the parsers the summary uses |
| `selftest.py` | The host self-test |
| `build-psleep.cmd` | Builds `guest\psleep.c` into `PSLEEP.EXE` with Visual C++ 6.0 |
| `guest\psleep.c` | `PSLEEP s3` or `s4`: `SetSuspendState` for standby or hibernation, with a 9x standby fallback and an optional retained file probe, on the medium as `PSLEEP.EXE` |
| `guest\PLEG.CMD` | The phases, on the medium as `E0LEG.CMD` |
| `guest\PSS.REG` | Windows 2000: `RdcUsbSelectiveSuspend` `1` in the machine-wide key |
| `guest\PSSET.VBS` | Reads back the machine-wide standby settings on Windows 2000 ACPI via WSH |

Use `--standby keep` or `--standby fallback` on an XP or Windows 10 ACPI profile for a focused S3 reading. Both settings request xHCI reinitialization and require a QEMU reset trace after wake. Keep enables BOT retention for standby. Fallback disables retention. PSLEEP holds one uncached file handle through S3. The reading requires the old handle to read the same bytes in keep, or to report an error in fallback. Both also require fresh keyboard and stick I/O and a host readback.

The `--guest 2000 --acpi-2000 --standby keep|fallback` fixture uses an
ACPI HAL base with a uniprocessor i440FX machine. The guest reads the
standby settings through WSH and uses the open-file probe without the
later systems' powercfg commands. The original non-ACPI 2000 profile
remains available for the selective suspend run.

## Where a power leg can run (UAS candidate readings)

- Windows 98 SE, ME, 2000 and Windows 7 legs run with the model QEMU
  (`qhub2`) on this PC. On the remote machine (box 3) that QEMU ends at start
  with 0xC0000135 (a DLL not found) in the guest queue's session; use the
  `rdc-models2` QEMU there, as the stress legs do. `qemuguest.start_qemu`
  adds `-L <qemu folder>\pc-bios` when the caller gave none and the folder is
  next to the executable.
- Windows XP standby needs a QEMU that has `qxl-vga` (the stock QEMU
  11.1.0 does; the model QEMUs do not), the XP QXL package and an x86
  `RDCUDEV.EXE` (see `--xp-qxl` above), and a `PSLEEP.EXE` built from
  `guest\psleep.c` by `build-psleep.cmd`: an older build lacks the
  "wake marker" line the rig requires, and the leg reads incomplete.
- Windows 98 SE and ME standby cannot be read in QEMU: those guests ask for
  the ACPI sleep state S1, which the PIIX4 power management does not enter,
  so QMP never leaves "running" and the rig's slept-and-woke check fails.

## Windows 7 standby grid

Use the 32-bit Windows 7 SP1 base on the `pc` machine. The leg enables
`PIIX4_PM.disable_s3=0`, logs the guest's `powercfg /a` output and requires
QMP to see suspended and running in sequence. The base is opened through a
new overlay. With `--standby keep` the rig sets `RdcUsbResumeKeep=1` and
`RdcUsbXhciResumeReinit=2`. The wake trace must contain `usb_xhci_reset`
between the QMP wake request and the end of the reading.

Supply the signed Windows 7 x86 QXL package as a local test input. Use
`qxl_w7_x86.zip` from the SPICE QXL 0.1-24 publisher directory at
<https://www.spice-space.org/download/windows/qxl/qxl-0.1-24/> (SHA-256
`286dff62094cc0830e1faea038994475444cde42cb36fe8f0b9e3c644e507a7c`).
Pass the extracted `w7/x86` directory as `--win7-qxl`. The guest stages
the package during setup and logs the result on COM1. Setup and the RDC
install use standard VGA for the unsigned-driver dialog. The next boot
uses QXL so the generic VGA driver does not veto standby.
The QXL standby fixture uses one virtual processor throughout the run.

```
tests\guests\power\build-prun.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\power\run_power.py one --guest 7 --standby keep --win7-qxl <w7/x86 folder> --uas on --keepbot 0 --ss 1 --base <x86 Win7 qcow2> --package <make_pkg.py folder> --psleep <PSLEEP.EXE> --prun <PRUN.EXE> --e0cm <E0CM.EXE> --e0help <E0HELP.EXE> --work <folder> --port <N>
python tests\guests\power\run_power.py summary --work <folder>
```

- `--uas on|off` attaches a separate FAT16 disk with the SCSI removable
  bit set or clear. It is a High Speed disk on root port 4. Enabling
  SuperSpeed ports would shift the USB 2.0 trace numbers for the keyboard,
  mouse and BOT stick. The package must contain, in `nt-x86`,
  `rdcuas.inf` and `rdcuas.sys`. Before sleeping, the guest requires a
  working `rdcuas` binding for `USB\VID_46F4&PID_0003\UAS0001` and a
  mounted volume containing the fixture files.
- `--keepbot 0|2|absent` overrides the BOT standby policy. `absent`
  deletes the machine-wide value and, after installation, the INF's copy
  under the controller's driver key. The guest cold boots again so the
  driver reads its default.
- `--ss 0|1` sets `RdcUsbSelectiveSuspend` machine-wide before the
  standby boot. On guests with reg.exe, the leg also sets the QEMU HID
  device parameters used by the selective suspend phase and cold boots
  again. The storage probes keep issuing I/O. The switch alone is not evidence a device
  entered selective suspend.
- `--expect-bot kept|dropped` requires the corresponding old-handle
  verdict. `--expect-uas kept` requires both PSLEEP UAS reads to pass, PRUN
  alive at wake and exit 0. `--expect-uas dropped` requires PRUN to report
  HOLD_READ_FAILED, HOLD_DATA_FAILED, PAGE_DATA_FAILED, an NTSTATUS of
  at least `0x80000000`, or `died`.
  A completed Windows 7 reading requires a successful install, settings
  readback, S3, wake, reset, fresh I/O and host readback of the file written
  to the BOT stick. UAS legs also require the uas-binding and prun-ready
  checks. KeepBot absent requires the keepbot-default check that records
  successful deletion. UAS legs require a successful PSLEEP wake marker
  and a clean PRUN exit or a drop outcome. A missing or failed marker or
  a PRUN rig failure makes the leg incomplete with exit 1 and a reason,
  even with no expectation set. XP, Windows 10 and ACPI Windows 2000
  keep their original keep and fallback verdicts with the original arguments.

PLEG starts `PRUN.EXE` from the UAS volume, so the image and the mapped
32 MiB pattern file both live on that disk. It checks one byte per page
and reads an aligned 4 KiB file through the same uncached handle each
pass, with a 200 ms pause between passes. It flushes each heartbeat to
`C:\E0\PRUN.LOG`. On the wake marker from PSLEEP, PRUN starts trimming
its working set before every remaining pass. Page touches can be soft
faults while the pages remain on the standby list. The uncached read
decides whether the held file still serves device I/O. A structured
exception records its NTSTATUS, including `0xC0000006`
(`STATUS_IN_PAGE_ERROR`) if the system cannot page in the mapping.

PSLEEP opens its own uncached handles on both disks before sleep and
checks each immediately after wake and again after a 45-second settle.
Both reads must pass for the handle to count as kept. PSLEEP samples the
PRUN process as soon as the suspend call returns. After the fresh I/O
reads, PLEG signals PRUN to
stop, waits up to 30 seconds for the wrapper's exit file and sends the
exit and log over COM1. A missing exit file with no probe process is
reported as died. A probe still running after the wait is reported as
a timeout. After those probes, PLEG runs the release Tree's
`RDCUTR32 /report` when present and waits up to 30 seconds for
`C:\E0\WAKEREP.TXT`. PLEG sends the matching
`resume.keep`, `resume.keep.port` and `pnp.pdo` log lines to the host.

The summary prints one row per standby leg with the settings, both old
handles, PRUN state at wake and exit, fresh I/O and the reset verdict.
It includes the driver log lines when captured.

### Shipped baseline prediction

Run all eight combinations of removable on/off, KeepBot 0/2 and SS 0/1
with the shipped Windows and function drivers at 0.1.1.0. The prediction
is that the removable UAS disk is dropped (`NOT_QUIET`) and PRUN dies
or fails. With the removable bit clear, the UAS disk is kept and PRUN
exits 0. The BOT stick is predicted to drop with KeepBot 0 and stay with
KeepBot 2. Both selective suspend values are included in the grid.

For XP x86 standby on a base where the standard VGA driver leaves S3
unavailable, use `--xp-qxl DIR --rdcudev BUILD`. DIR holds the XP x86 QXL
package and BUILD is the output folder of `rdcu-nt/build-rdcudev.cmd`. The rig
uses QXL throughout, installs the display driver on the first install boot
and writes the update exit, display service state and powercfg output to
COM1. Only the overlay receives the driver.

The local test input is SPICE QXL 0.1-18 for XP x86, INF version
5.1.0.10018. Fetch `qxl_xp_x86.zip` from the publisher's
[QXL download directory](https://www.spice-space.org/download/windows/qxl/).
The archive SHA-256 is
`104473aaf558e5064b4db456cb335e34fb5b68d795d82a24daa9a4bd2e9576dd`.
