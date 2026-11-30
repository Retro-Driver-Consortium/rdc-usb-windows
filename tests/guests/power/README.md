# tests/guests/power

The power reading: standby, hibernation and selective suspend (`docs/roadmap.md`, tasks 7.1 to 7.3), read in QEMU guests of Windows 2000 to 10 with this project's package installed by its own installer. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"); what was read with it goes into `docs/testing/`.

The boots, the poller, the dialogs the host answers, the install and the record are the exit matrix's (`tests/guests/matrix/run_matrix.py`, which builds on `tests/guests/run_e0.py`), imported, not copied. The profiles are `run_e0.py`'s, read when the run starts, so a profile added there is offered here; the Windows NT family's alone (`family` `nt`). Windows 98 SE and ME are not served by this leg: their standby and hibernation go through another path (APM or ACPI under the 9x power manager) and need a leg of their own.

## What a run does

1. The overlay, the medium and the stick, as the exit matrix makes them; on the medium the exit matrix's `MLEG.CMD` becomes `E0MLEG.CMD` and this folder's `guest\PLEG.CMD` becomes `E0LEG.CMD`, the name the poller runs.
2. The set-up start, as the exit matrix's.
3. From the first start after the set-up on, a `usb-kbd` (bound to the display), a `usb-mouse` and the `usb-storage` stick are on QEMU's command line on root ports 1, 2 and 3 of `qemu-xhci` (`p2=4,p3=0`, as `run_e0.py` gives it), so that they are there again when the host starts QEMU after a hibernation. Every start also has QEMU's trace of the root ports' link states (`-trace usb_xhci_port_link`, `-trace usb_xhci_port_notify`) written to `trace-<start>.log` (`-D`).
4. The phases, one per cold start, chosen by marker files in `C:\E0`:
   - phase 1: the exit matrix's phase 1, the install (`RDCUINST.EXE /yes`);
   - phase 2: the devices read (the keyboard by a token typed through it, the mouse by the host's motion and the screen, the stick by a copy written and compared, as the exit matrix reads them); then, before each sleep, no password asked at the wake (`powercfg /globalpowerflag off /option resumepassword` on XP, the `CONSOLELOCK` value set to 0 on Vista and 7; each exit said), since a Welcome or logon screen at the wake takes the host's keys; then standby: `powercfg /hibernate off` (an ordinary run skips this sleep if powercfg fails), `PSLEEP.EXE s3` (`guest\psleep.c`: the shut down privilege enabled, then `SetSuspendState(FALSE, FALSE, FALSE)`, which returns after the wake; its exit code and output go to COM1), the host waiting for QEMU's status `suspended` (QMP `query-status`, up to 300 s; it stops waiting, keeps a screen dump and sends no wake when the guest says the call returned first), leaving it there for `--sleep` seconds (default 30) and waking it with QMP `system_wakeup`; the devices read again; then hibernation: `powercfg /hibernate on`, `PSLEEP.EXE s4` (`SetSuspendState(TRUE, FALSE, FALSE)`); the machine switches itself off, QEMU ends, and the host starts it again on the same disk with the same command line; the leg goes on where it was, says `E0 BOOT RESUMED s4` (the start's first BOOT line, where the poller's `E0 BOOT` would be after a cold start) and reads the devices again; then selective suspend turned on for the next start: `RdcUsbSelectiveSuspend` `1` in the machine-wide key `HKLM\System\CurrentControlSet\Services\RdcUsb` (`docs/using/settings.md`), and in the `Device Parameters` key of each QEMU HID device (`USB\VID_0627&PID_0001`, found with `E0CM find`) `SelectiveSuspendEnabled` (binary `01`) and `EnhancedPowerManagementEnabled` (dword `1`); switched off;
   - phase 3: those values read back by name where `reg.exe` is present; an empty `usb-hub` plugged on root port 4 (taken as plugged only when QMP `device_add` answers without an error and `info usb` lists it); 240 s with no key, no motion and no copy, its start and end marked by the host in the trace (`E0 WANT mark idle-start`, `idle-end`); the devices read again; a last mark (`ss-done`) before `E0 END`, since the shut down that follows may suspend every port.
5. On Windows 2000 (its profile runs with ACPI off) phase 2 reads the devices once and says that standby and hibernation are not served; the machine-wide value is set from `guest\PSS.REG` (2000 has no `reg.exe`), the HID values are not set, and phase 3 does not read the values back.

`run_power.py summary --work <folder>` reads each run's folder and writes `power.txt` and `power.json`: the install's exit; the devices before any sleep, after the standby, after the hibernation and after the idle time (keyboard token, mouse pixels, stick write and read, and the host's read-back of the stick); the standby (seconds until QEMU said `suspended`, the status after the wake); how the hibernation came back (resumed in a new QEMU start that began with the leg's `BOOT RESUMED` line, returned in the same start, which means no hibernation, or returned in a start that began cold); the exit code of each selective suspend value written, device by device; from the trace of phase 3's start, the root ports in U3 during the idle time, a port already in U3 when it starts included (QEMU traces `pls 3` when the driver writes U3 to a port's link state, `hw/usb/hcd-xhci.c`), those of them brought back to U0 after it (from `idle-end` to `ss-done`), and whether the hub's port 4 was put into U3 before `ss-done`; a missing mark, an empty trace, a hub QEMU did not take or no link state on port 4 makes that item "not read", never "never"; and for each start the count of the test build's own lines about suspend in the port 0xE9 log (flavour `qemu` only: the installer takes only a release image, so a package made by `make_pkg.py` gives none).

QEMU numbers a controller's USB 2.0 ports after its USB 3 ones (`hw/usb/hcd-xhci.c`); with `p3=0` the trace's ports 1 to 4 are the root ports 1 to 4 the devices are plugged on.

## Running it

```
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
tests\guests\power\build-psleep.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\power\run_power.py one --guest <profile> --base <image> --package <make_pkg.py folder> --e0cm <E0CM.EXE> --psleep <PSLEEP.EXE> --work <work folder> --port <N> [--qemu <exe>] [--sleep <s>] [--standby keep|fallback] [--vga <device>]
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
