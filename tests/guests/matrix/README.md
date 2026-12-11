# tests/guests/matrix

The exit matrix of Phases 2 and 3 (`docs/roadmap.md`): this project's package, built from one tree, installed by its own installer (`RDCUINST.EXE /yes`) on each 32-bit system of parity (and on the 64-bit profiles of "The legs" below), and the devices of the two exits read on QEMU's `qemu-xhci`. One command runs every system, at most three guests at once, and writes one table. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). What was read with it is in [`docs/testing/phase2-3-exit-matrix.md`](../../../docs/testing/phase2-3-exit-matrix.md).

The rig is reading E0's (`tests/guests/README.md`): `run_matrix.py` imports `tests/guests/run_e0.py` and uses its boots, poller (`E0SETUP`, `E0POLL`), host protocol, dialog answers (`screens.py`) and record, and `tests/guests/guest`'s helpers and `E0CM.EXE` for the device tree and the controller's disable, enable, remove and rescan. What it changes: the medium carries this project's package (`tests/guests/installer/make_pkg.py`) and this folder's legs in place of E0's; the devices include a hub and the devices behind it; the last start has them plugged from power-on; and on 98 SE and ME the Add New Hardware wizard for the controller is walked to its end at the set-up start (Enter on each page) rather than escaped, because the installer leaves the install to the next start after a cancelled wizard (`docs/testing/installer-first-installs.md`, note 2).

Everything takes its paths as arguments; the images, the media and the work folder are the user's own and are never named here. Python 3 (standard library only); QEMU with `qemu-img` beside it. Put the work folder outside any synchronised folder.

## The phases

One phase per cold start, chosen by marker files in `C:\E0`; each ends by switching the machine off.

1. **Install.** `RDCUINST.EXE /list` (what was there before), the device tree, then `RDCUINST.EXE /yes /nopause /notray /log`, its exit code, output and log.
2. **Root ports.** The driver file; `/list` again; the tree; the USB Tree's report (`RDCUTR32 /report`, the package's copy on the medium; `MLEG.CMD`'s `:report`, `M9REP.BAT` on 98 SE and ME), whose "RDC USB driver log" holds the driver's log ring and in it the notes `plat.facts` and `plat.wdm` (design record 0025, section 6), which leave the driver by that report or by `DbgPrint` alone, not by port 0xE9. A `usb-kbd` on root port 1 (the host types a token into Start, Run through it alone), a `usb-mouse` on port 2 (relative motion, the screen before and after), a `usb-storage` stick with the serial number `E0STICK0001` on port 3 (1 MiB written and compared in the guest, the stick's own file compared, read back on the host after the run), a `usb-audio` on port 4 (its functions read from the tree; on Windows 98 SE plugged only where the test set's uac1 is at hand, here and behind the hub, because its own `usbaudio.sys` stops Windows at the first sound, `docs/issues/0019` and `0032`, questions 1546 and 1593 to 1596; with none at hand the host says so, the record lists it in `not_plugged` and the summary reads "not plugged"). The cut copy: four copies of a 32 MiB file to the stick started in a window of its own, the stick unplugged by the host 2 s into them (the guest says whether they had ended by then: Windows' cache can end a copy before its writes reach the stick), what the copies printed 45 s later, then the stick plugged again, written and compared (on 98 SE and ME the cut copy comes last in the phase instead, and the phase ends after it with the stick left unplugged: there Windows raises one system message after another once the stick has gone, ME once restarted among them, and on 98 SE the poller's own box ended while it looked for the stick's drive; the stick is read again behind the hub after the next cold start). Then the controller disabled, enabled, removed and found again by a rescan with `E0CM.EXE`, as E0 does it (the refusals and unplugs of E0's leg kept), the stick, keyboard and mouse read after the enable and after the rescan; on Vista and later the newest Kernel-PnP events of the System log after the remove (what stopped a removal is event 225). On Windows 98 SE the `usb-audio` device is, with the uac1 at hand, bound to the test set's uac1 (`rdcuuac1.sys`, the package's `USBDRV\test\uac1\98-me`, staged by `guest/E0UAC1.BAT` as reading E0 does; see `../README.md`, "Composite audio device") and left unplugged when none is at hand; the summary's audio line says which driver bound.
3. **Hub.** Whether the controller runs on `rdcuxhci` (`bind-boot3`); on 8.1 and 10, where it does not, the package installed again with `/yes /xhci` and the binding read again (`bind-reinstall`): a remove that finishes at a restart lets Windows install the controller again, and there its own `USBXHCI` may take the controller instead of this project's package. Then a `usb-hub` on root port 1, and behind it the keyboard (port 1.1), the mouse (1.2), the stick (1.3) and the audio device (1.4), each read as in phase 2; the tree; the registrations of the USB device, hub and host controller interfaces (`GUID_DEVINTERFACE_USB_DEVICE`, `_USB_HUB`, `_USB_HOST_CONTROLLER`, `regedit /e` of each `DeviceClasses` key; design record 0014, section 1.5); on 2000 to 7 the property sheets of the controller, the root hub and the hub opened as Device Manager opens them (`devmgr.dll,DeviceProperties_RunDLL`), and walked tab by tab by the guest (`MTAB.VBS`: the sheet brought forward with WScript's `AppActivate`, then Ctrl+PgDn), a screen dump of each tab taken by the host when the guest asks (read by eye); then the stick unplugged from the hub and plugged into root port 3, written and compared, and the tree again (its instance id before and after).
4. **Cold start.** The host starts the machine with the hub, keyboard, mouse and stick on the command line, so that they are there when the driver starts: whether the controller runs on `rdcuxhci` (`bind-cold`, 2000 to 10), the tree, the Tree's report again, the keyboard, the mouse and the stick read. `E0 END`. On 98 SE and ME the host plugs them over QMP 10 s after power-on instead, once SeaBIOS has passed and before Windows loads the driver: with them on the command line SeaBIOS stopped in system management mode before the display came up (ME's disk, every time), and with `smm=off` as well Windows 98 SE then started no MS-DOS box ("CONAGENT must be run in MS-DOS mode"), so the poller did not run.

QEMU's `usb-hub` is a full-speed (USB 1.1) hub; this QEMU has no USB 2.0 hub model, so the devices behind it run at full speed through it. The controller has four USB 2.0 root ports and no SuperSpeed port (`p2=4,p3=0`), as E0's.

## The legs

After phase 4, or straight after phase 1 with `--legs-only`, the readings of the group (b) rounds that the phases above do not make (`docs/roadmap.md`, tasks 2.5, 2.6, 2.7, 6.1, 6.6 and 6.7), one leg a Windows start, on 2000 to 10 (`MLEG.CMD`; 98 SE and ME have no legs yet). `--legs all` runs every leg that applies to the system in the order of the table below, `--legs im2,stage1` those named; a leg that does not apply, or whose input was not given, is left out with a line in `host.log` saying why, and in `legs.json`. The host writes `E0DATA\LEGS.TXT` (a line a leg: name, kind, number, argument), each leg's values as `E0DATA\L-<name>.REG`, and `E0DATA\LRESET.REG`, which deletes every value any leg sets. The start before a leg imports `LRESET.REG`, then the leg's file, says `E0 LEG <name> armed` and switches off; the next start says `E0 LEG <name> begin`, marks the leg done (`C:\E0\LD-<name>.ON`) before it runs it, so that a leg that stops the machine is not run again, then arms the next; when none is left the values are deleted and the guest says `E0 END`. The host makes each start's devices for the leg the start before armed. The values go into the key for every controller, `HKLM\System\CurrentControlSet\Services\RdcUsb`, which wins over the controller's own (`docs/using/settings.md`), and are read at the cold start that runs the leg.

| Leg | Kind | Values | Systems | What is read |
|---|---|---|---|---|
| `audio` | audio | | 2000 to 10 | The composite audio device (`usb-audio`) plugged, and a 5 s tone of 1 kHz (48 kHz, 16-bit, stereo, `E0DATA\TONE.WAV`, made by the host) played on it by `MPLAY.VBS`; the start's `-audiodev` is `wav`, so the host keeps what reaches the device's output (`audio-<start>.wav`) and calls the tone heard when at least 2 s of 50 ms windows carry 80% of their power at 1 kHz |
| `ftdi` | ftdi | | 2000 to 10 | QEMU's `usb-serial` (an FTDI FT232, `0403:6001`) plugged with its output to `usbser-<start>.log`, and FTDI's own driver put on it (`RDCUDEV update`, `ftdibus.inf`, then `ftdiport.inf` for the port it makes); `MSER.VBS` lists `SERIALCOMM`, a line with a token is written to the FTDI port, and the host looks for the token in the device's output. Needs `--ftdi` (FTDI's driver folder, fetched by the user: nothing of it is tracked) and `--rdcudev` |
| `dbgview` | dbgview | `RdcUsbLogDebugView` 1, `RdcUsbLogVerbosity` 4; on Vista and later also `Debug Print Filter`'s `DEFAULT` 0xF | 2000 to 10 | DebugView (`--dbgview`, Sysinternals' `Dbgview.exe`, fetched by the user) started with kernel capture to a file, the stick plugged and written, the file sent; the host counts its lines and those that name `rdcu` |
| `im0`, `im1`, `im2`, `im3`, `im4` | dev | `RdcUsbInterruptMode` 0 to 4 | `im3` Vista and later; `im4` 2000, XP, XP x64 | The USB keyboard types its token and the stick is written and compared, under the mode; the host reads the driver's start record from the start's port 0xE9 trace (the test build's `M86 S` line: mode, delivery, reason, status; `src/wdm/rdcu_hcd_msi86.c`, `HcdMsiTraceStart`) |
| `im2p` | dev | mode 2, `RdcUsbPollIdleMs` 200, `RdcUsbPollActiveMs` 4 | 2000 to 10 | As `im2`, with other polling periods |
| `im2f` | dev | mode 2, `RdcUsbPollFineTimer` 1 | 2000 to 7 and their x64 | As `im2`, with the finer system clock asked for |
| `stage1`, `stage16` | dev, big | `RdcUsbDmaStaging` 1, `RdcUsbStagePoolKiB` 256 or 16384 | 2000 to 10 | As `im0`, and the 32 MiB file written to the stick, the stick unplugged and plugged again (so that the compare reads the stick, not Windows' cache) and compared |
| `wide` | dev, big | `RdcUsbDmaStaging` 0, `RdcUsbWideMap` 1 | 2000 to 7 and their x64 | As `stage1` |
| `ering` | dev, big | `RdcUsbXhciEventRingTrbs` 1024 | 2000 to 10 | As `stage1` |
| `cancel` | cancel | | 2000 to 7, x86 | QEMU's `usb-ccid` (`08E6:4433`, whose bulk IN and interrupt IN NAK while it has nothing to say) plugged on root port 3 and `tests/guests/ctllen`'s `ctllen.sys` put on it (`RDCUDEV update`); its cancel program (`tests/guests/ctllen/README.md`) leaves an IN pending and ends it by `IoCancelIrp`, by `URB_FUNCTION_ABORT_PIPE`, and by the unplug the guest then asks for (the host holds the unplug until the trace says the last IN waits, at most 240 s, then waits for the program's end, and the guest goes on only once the reader has left the device tree; the host reads each controller's run from the trace between its plug and its unplug), writing each IN's IRP and URB status and timing to port 0xE9; then the same on a UHCI controller (`piix3-usb-uhci`) the host adds for this start, under Windows' own UHCI driver. Needs `--ctllen` and `--rdcudev`; the driver is x86 only |
| `inj01`, `inj08`, `inj26`, `inj05`, `inj06` | inject | `RdcUsbQemuInject`, written while the guest runs (`E0DATA\F-<name>.REG`) | 2000 to 10 | The stick written, the fault fired (rdc-usb-core's `src/xhci/xhci_inj.h`: 01 an interrupt lost, 08 a transaction error, 26 a device that stops answering, 05 the controller halted, 06 the controller dead, the last of all), the tree, the stick written again; the host counts the trace lines that name the injection. Needs the test build's package (`--flavour qemu`) |

What each leg's values do is `docs/using/settings.md`'s; a leg reads whether the system and its devices go on under them and, where the trace says it, how the driver started. The summary has a line a leg (`Leg <name> (task <n>)`).

**The 64-bit profiles** (`xp64`, `vista64`, `764`, `1064pc`, `8164`): the machines of `tests/guests/rdcu-nt/run_rdcu.py` (Vista and 7 x64) and `tests/guests/installer/inst_run.py` (XP x64, and 10 x64 on its i440FX base); `8164` (Windows 8.1 x64) is the 10 x64 machine, a base installed the same way, and takes the same legs; its set-up line is typed into an elevated console opened from the Win+X menu (A, consent Alt+Y), because Ctrl+Shift+Enter in the Run box started it without elevation there. The package must be made with `make_pkg.py --signed` (its `nt-x64` folder and `rdcutest.cer`). Before phase 1, `MLEG.CMD` adds the staged test certificate to the machine Root and TrustedPublisher stores. Vista and later x64 also set test-signing mode with `bcdedit` and switch off before phase 1. NT 5.x continues directly to phase 1, using native `certutil` when present or importing `E0DATA\CERT.REG` with native `regedit` and checking both stores. XP x64 uses the script logon bootstrap to run those tools in the native registry view. NT 5.x x86 runs phase 0 when the selected package has a test certificate. The controller's disable, enable and remove use the medium's 64-bit `RDCUDEV.EXE` (`--rdcudev`): the 32-bit `E0CM.EXE`'s are refused on 64-bit Windows (`tests/guests/rdcu-nt/build-rdcudev.cmd`). On Vista and 7 x64 the watcher accepts the archived Advanced Boot Options screen and selects Start Windows Normally when that entry is highlighted.

## The control reading

A leg can be read twice, once with this project's driver and once with xHCI98's own on the same system, so that a failure of ours can be told apart from one xHCI98 shares. `run_matrix.py one --xhci98 <xHCI98's release folder>` is the second reading: the folder goes on the medium as `X98` with a marker `X98.TXT`, and where the guest scripts find the marker they run `X98\INSTALL.BAT /console /yes /nopause /log` in place of `RDCUINST.EXE /yes`, look for `xhci98.sys` in place of `rdcuxhci.sys` and for the service `xhci98` in place of `rdcuxhci` (`bind-...`), and on 64-bit Windows add xHCI98's own test certificate (`X98\nt-x64\xhci98-test.cer`) in place of the package's. Every other step is the same: the same devices, the same unplugs, the same disable, enable, remove and rescan, the same cold start. `--package` is still given (the medium's tools are its own); on the 64-bit profiles `--rdcudev` is still needed. The record says `"driver": "xhci98"`. What differs by design (the install's exit and log, the driver file, the binding, the report's notes, the property sheets, which name this project's hub) is not compared. `rig98/run_rig98.py one --controller xhci --driver xhci98` is the same for the 98 SE and ME install reading (`--package` is xHCI98's release folder).

`pairverdict.py` reads the two records and compares, check against the same check, what the two have in common (the stick written and compared and read back on the host, the keyboard, the mouse, the hub and what is behind it, the exits and the devices after the controller's disable, enable, remove and rescan, and that the reading reached its end), then says one of: both pass; ours only fails (our defect); both fail (inherited from the emulator or the system, or a rig fault); xHCI98 only fails (a note); not decided (a check not read on one side, or a reading whose driver file or binding shows it did not run on the driver it was meant to: read again). Fixture failures are listed for either reading. A fixture-only reading or a legacy fixture abort leaves the pair not decided, and a completed reading with failed checks still has those failures compared. Other incomplete readings have a failed end check, so a hang of ours against a control that ended is "ours only fails". `pairverdict.py one --ours <folder> --control <folder>` judges one pair, `pairverdict.py table --pairs <pairs.json> --results <folder>` a list of them. `test_pairverdict.py` is its host self-test.

## Files

| File | What it does |
|---|---|
| `run_matrix.py` | `all` runs the named profiles as processes of `one`, at most `--jobs` (1 to 3, default 3) at once, with separate QMP and VNC ports starting at `--port` (default 48900). It then writes the summary. `one` runs one reading. `again` starts an interrupted reading in its own folder as `c1`, `c2`, and so on. Guest markers choose the phase. It merges the records, preserves earlier keyboard and mouse results, and records each run in `attempts`. At `--deadline` (default 3600 s) it saves the screen and last guest lines before stopping. `summary` reads the results and logs into `matrix.txt` and `matrix.json`. See exit codes below. |
| `legs.py` | The legs: the table, the choice per system, the files put on the medium, the tone and its analysis, the readers of the start record and of the cancel program's lines |
| `test_legs.py` | The host self-test of `legs.py`, of the legs' part of `run_matrix.py` and of `MLEG.CMD`'s labels (`python test_legs.py`; no guest) |
| `test_qinstall.py` | Host checks for QEMU driver installation and the generated install commands |
| `test_setup.py` | Host checks for poller setup, dialog handling and timeout diagnostics on 98 SE and ME |
| `pairverdict.py` | The paired verdict of a control reading: two records of the same leg, ours and xHCI98's, read into groups and judged ("The control reading") |
| `test_pairverdict.py` | The host self-test of `pairverdict.py` and of the guest scripts' control branch (`python test_pairverdict.py`; no guest) |
| `test_rigparsers.py` | The host self-test of every rig's "one" parser built on `run_matrix.py`: each reaches `prepare_legs` (`python test_rigparsers.py`; no guest) |
| `guest/MLEG.CMD` | The phases and the legs on 2000 to 10, put on the medium as `E0LEG.CMD` |
| `guest/MLEG.BAT` | The phases on 98 SE and ME, put on the medium as `E0LEG.BAT`; no property sheets (these systems have no command that opens one device's sheet) |
| `guest/M9AUDIO.VBS` | Checks for started USB audio and SysAudio nodes and for `ks.sys` during the 98 SE audio setup waits |
| `guest/MBIG.CMD`, `guest/M9BIG.BAT` | The cut copy's copy, started in a window of its own; nothing to COM1 |
| `guest/M9VER.VBS` | The system's version and name on 98 SE and ME, four named values of `CurrentVersion` read one by one: that key also holds the product key, so it is never exported whole |
| `guest/M9SNAP.BAT` | The device tree to COM1 under a name (98 SE and ME) |
| `guest/MPLAY.VBS` | The audio leg's player: Windows Media Player's control, else Sound Recorder |
| `guest/MSER.VBS` | The serial ports `SERIALCOMM` lists, read through WMI (the ftdi leg) |
| `guest/M9REP.BAT` | The USB Tree's report to COM1 as `report-<name>`, its exit code first (98 SE and ME) |
| `guest/MTAB.VBS` | A window brought forward by its title and keys sent to it: the property sheets' tabs (2000 to 7). Keys the host sends did not reach a sheet the windowless poller started on XP |

## Running it

`one` and `again` exit 0 for a completed pass, 2 for a completed
reading with a failed guest check or a stick readback checksum mismatch,
and 1 for an incomplete reading. Exit 3 means a fixture was the only
failure, including a run stopped by the older fixture-only abort.
`all` exits 1 if a requested base is missing, a check failed, or a run
was incomplete for another reason. It exits 3 when only fixture failures
prevent a pass. Fixture diagnostics remain in the summary alongside
failed checks and incomplete readings.

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\matrix\run_matrix.py all --bases <bases.txt> --package <package> --e0cm <bin folder>\E0CM.EXE --work <work folder>
```

The bases file has one line per profile, `<profile> <image> [<cdrom image>]`; lines starting with `#` are skipped. The profiles: `98se` (98 SE with NUSB 3.3), `98se-sl` (98 SE without NUSB; xHCI98's image of it carries SweetLow's USB 2.0 stack), `me`, `2000`, `xp`, `vista`, `7`, `10`, with the machine of `run_e0.py`'s profile of the same system.

On 98 SE and ME the supplied system CD is attached read-only. The host
presses Enter on the OK-only Insert Disk box. On 98 SE with a supplied CD,
file-location prompts with the same title get the CD's `WIN98` directory
without advancing the ordinary copy list. The CD follows the payload at
`E:`, and the host uses the first drive the guest reports holding the Windows
CABs. On ME and without a supplied CD, prompts use the ordinary copy
list, including `C:\RDCUSB`, `C:\RDCUUAC1` and
`C:\WINDOWS\OPTIONS\CABS`. Dedicated ME CD prompt handling is unverified.

With test audio staged, the guest waits up to twelve 10-second intervals
for the USB audio and SysAudio nodes to start and for `ks.sys` to be
present. It records any pending conditions and the device tree, then
cycles the controller and checks I/O through rescan. The watcher keeps
answering prompts. After rescan the guest allows the same settling
interval. If a source prompt remains open at the deadline after at
least two answers in that interval, the matrix records a fixture failure
and keeps the device tree and screen capture. The post-cycle I/O checks
remain in the record.

On 98 SE and ME a system message on the blue text screen ("Disk Write Error", "Error Reading Disk in Drive F:", which these systems raise when the stick goes during a write) stops the machine until a key: the host matches the archived message, keeps a screen dump and answers it with Escape. An unrecognised screen gets a dump and a 'modal not recognised' log entry. `--guests 2000,xp` runs those alone. "The legs" above adds the profiles `xp64`, `vista64`, `764`, `1064pc` and `8164`.

With legs, add `--legs all --flavour qemu --rdcudev <tests\guests\rdcu-nt\build-rdcudev.cmd's output folder> --ctllen <tests\guests\ctllen\build-ctllen.cmd's output folder> --ftdi <FTDI's driver folder> --dbgview <Dbgview.exe>`, each input only for the legs that need it. A reading with legs may take eight starts, one more a leg and two spare (`run_e0.py`'s `max_boots`); `again` makes one start a call.

A reading writes `<work>/<profile>/` as E0's does (the overlay, the medium, the stick, `serial-<start>.log`, `debugcon-<start>.log`, `host.log`, `screens/`, `logs/`, `result.json`; with legs also `legs.json`, `audio-<start>.wav` and `usbser-<start>.log`), with `pids.txt` listing each QEMU it started; `run-<profile>.log` is its console. The base images are only read. Nothing of it is tracked.

## QEMU package installation

With --flavour qemu, supply --rdcudev with the build folder holding
x86/RDCUDEV.EXE and amd64/RDCUDEV.EXE (the latter for x64 profiles).
The shared preparation stages the architecture's tool and QINSTALL.CMD.
The NT guest uses RDCUDEV havedisk on Windows 2000 and RDCUDEV update
on later systems, with PKG/nt-x86/rdcuxhci.inf or PKG/nt-x64/rdcuxhci.inf.
The first install and the 8.1/10 rebind use that same command. Its exit
and output are sent through the existing install/reinstall COM1 records.
This covers inj01, inj05, inj06, inj08 and inj26 and the x98reg subclass;
the legs' REG files and arming protocol are unchanged.

RDCUINST still requires RELEASE images. Release packages and external
control readings keep their existing install paths. On 98 SE/ME the
QEMU route stops before making an overlay: RDCUDEV update supports NT,
and the INF's DefaultInstall copies files without binding a device.
An automated Have Disk route on those systems remains unavailable here.
