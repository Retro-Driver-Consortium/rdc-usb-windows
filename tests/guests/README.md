# tests/guests

Readings in QEMU guests. Each run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). The scripts at this folder's top take reading E0 of design record 0001 (section 10.3): xHCI98 3.6.0.0's own release on the Phase 2 guests, the baseline this project's driver is later compared with. Its record is `docs/testing/e0-xhci98-3.6.0.0-baseline.md`.

The [release gate engine](gate/) stages jobs through the shared guest queue
and reads their evidence. The [stress](stress/), [upgrade](upgrade/) and [install](install/)
suites use it for the release checklist.
The [xHCI98 to RDC upgrade legs](upgrade/x98/README.md) cover present and late UAS and Bulk-Only disks, with an uninstall reading.

## What a run does

`run_e0.py` takes one installed system image and reads it:

1. A qcow2 overlay of the image is made in the work folder. The image itself is only read.
2. A medium is staged: the guest scripts of `guest/`, `E0CM.EXE`, a copy of the package folder (`PKG`), and two files of 1 MiB of random bytes (`E0DATA\RAND.BIN`, and `E0DATA\TESTDATA.BIN`, which is also the only file on the stick). QEMU presents the medium as a second IDE disk, read-only (its `vvfat` driver over the folder, writes discarded). The stick is a FAT16 qcow2 image made from a folder by `qemu-img convert` from `vvfat`.
3. Set-up start: the host waits for the desktop, cancels the Add New Hardware or Found New Hardware wizard the controller raises while it has no driver, types `E0SETUP` into Start, Run (Vista and 7: the Start menu's search, started elevated, the consent prompt answered), waits for `E0 SETUP OK` on COM1, and shuts Windows down. `E0SETUP` puts the poller (`E0POLL`) on the disk and starts it at every logon: on 98 SE and ME from a Run value, minimised; on 2000 to 7 with no window (`E0RUN.VBS`), from a Run value on 2000 and XP and from an elevated logon task on Vista and 7. On XP the set-up start also sets the unsigned-driver policy to Ignore through System Properties, as xHCI98's own XP preparation does; without it the install's questions open without the focus.
4. Every later start is cold (`-action reboot=shutdown`: a restart ends QEMU and the host starts it again). The poller says `E0 BOOT` and runs `E0LEG` from the medium, which runs one phase per start, chosen by marker files in `C:\E0`, and switches the machine off at the end of each:
   - phase 1: the package's list (`INSTALL /console /list`, what was there before), the device tree, then the install, `INSTALL /console /yes /nopause`, with its exit code and log;
   - phase 2: the driver file, the package's list again, the device tree, WMI's device list (2000 to 7) and the driver's own report (`XHCITR /report`); then, one at a time on root ports 1 to 4 of `qemu-xhci`: a keyboard (`usb-kbd`), a mouse (`usb-mouse`), a Bulk-Only stick (`usb-storage`) and a composite audio device (`usb-audio`, its output to `-audiodev wav` on Windows 98 SE, `none` elsewhere; on Windows 98 SE only bound to the test set's uac1, because its own `usbaudio.sys` stops Windows at the first sound, `docs/issues/0019` and `0032`, questions 1546 and 1593 to 1596: with no uac1 at hand the host leaves it unplugged, says so and records it in `not_plugged`, and the summary reads it as not plugged); then the controller disabled, enabled, removed and found again by a scan for hardware changes, the stick, the keyboard and the mouse read again after the enable and after the scan, and the tree and the report taken after each step. Where Windows refuses the disable, the refusal is recorded, the stick is unplugged and the disable made again, and if that is refused too the keyboard and mouse are unplugged and it is made a third time; whatever was unplugged is plugged again after the enable;
   - phase 3: `E0 END`.
   A start that has not switched off is ended by the host after a nominal 420 s wait following the guest's `E0 POWEROFF` (its polling, the readings below and the stop of QEMU can add a few seconds). On 98 SE and ME, if the guest is still running 60 s and 300 s after that line, the host first reads the processor's registers three times, 2 s apart (QEMU's `info registers`), keeps them in `poweroff-regs-<start>-<seconds>.txt` and writes one line each to `host.log`: CS, EIP, CR0's PE bit, CPL and HLT (`docs/issues/0031-me-shut-down-stops-at-black-text-screen.md`).
5. The host reads COM1 and acts on what the guest asks for (`E0 WANT plug ...`, `E0 WANT unplug ...`, `E0 WANT type ...`, `E0 WANT move ...`), answers the dialogs it knows (`screens.py`), and keeps a screen dump of every dialog it answers. At the end it splits the logs out of the serial files, reads the stick image back on the host and writes `result.json`.

`evaluate_e0.py <work>/<profile>` then reads that folder and writes `summary.txt`: for each item of E0 (the controller's start, the keyboard, the mouse, the stick, the composite audio device, the disable, enable, remove and scan) whether it was read working, read failing or not read, with the lines it rests on.

How each device is read:

- **Keyboard.** The `usb-kbd` is bound to the guest's display (its `display` property). Keys sent to that display's console with QMP `input-send-event` reach that keyboard and no other; `send-key`, which the host uses for every other key, reaches only the unbound PS/2 keyboard. Through the USB keyboard alone the host opens Start, Run and types `E0KBD.CMD <token>` (98 SE and ME: `E0KBD.BAT`), a token drawn at random for each reading; it comes back on COM1 (on 98 SE and ME through the leg, since COM1 belongs to the poller's MS-DOS box there). The token arriving is the reading. On 98 SE and ME the host first waits until no Add New Hardware dialog has been on the screen for two looks.
- **Mouse.** QEMU's `info mice` (which mouse is active: the guest's driver activates a USB mouse by polling it) and the screen read before and after relative motion sent with `input-send-event`: the pixels that changed and where. Each reading moves the other way from the one before.
- **Stick.** The guest waits for a drive holding `TESTDATA.BIN`, copies `RAND.BIN` to it under a new name, compares the copy with `fc /b` and compares `TESTDATA.BIN` with the medium's copy. After the run the host converts the stick image to raw, reads each file the guest wrote from its FAT and compares its SHA-256 with `RAND.BIN`'s.
- **Composite audio device.** The device tree after its plug: the device and the functions Windows made of it, each with its problem code. On Windows 98 SE the device is plugged only with the test set's uac1 staged for it (`guest/E0UAC1.BAT`: `rdcuuac1.inf` into the INF folder and the INF and image into `C:\RDCUUAC1` before the plug; the folder is the package's `USBDRV\test\uac1\98-me` or `run_e0.py --uac1`), because Windows' own `usbaudio.sys` stops Windows at the device's first sound (issues 0019 and 0032). The summary says which driver bound (every audio function must be the test set's, named "(RDC)"), whether `rdcuuac1.sys` reached `SYSTEM32\DRIVERS` (checked after the disable and enable, once the copy prompt has been answered) and what the start's capture held; with no uac1 the device is left unplugged and read as not plugged (`not_plugged`).
- **Disable, enable, remove, scan.** `E0CM.EXE` (`guest/e0cm.c`), on the controller (`PCI\VEN_1B36&DEV_000D`). On 2000 to 7 it makes the class-installer calls Device Manager makes (`DIF_PROPERTYCHANGE` with `DICS_DISABLE` or `DICS_ENABLE`, `DIF_REMOVE`; the scan is `CM_Reenumerate_DevNode` on the root). On 98 SE and ME it uses the configuration manager (`CM_Disable_DevNode`, `CM_Enable_DevNode`, `CM_Query_Remove_SubTree` and `CM_Remove_SubTree` with the device's key under `HKLM\Enum` deleted, `CM_Reenumerate_DevNode`); there Device Manager's own disable also sets the device's disabled flag in the hardware profile, which this tool does not. It is not Device Manager's window, and a record says so.

The controller is `qemu-xhci` with four USB 2.0 root ports and no SuperSpeed ports (`p2=4,p3=0`, as xHCI98's XP, Vista and 7 launchers give it), so the stick is a High-Speed device, as Phase 2 reads it.

## Vista and 7

The poller runs from a logon task made with the highest run level (`guest/E0SETUP.CMD`, `schtasks /rl highest`) and says at every start whether it runs elevated: `E0 NOTE elevation high` when its token holds the High Mandatory Level (S-1-16-12288 in `whoami /groups`), else `E0 NOTE elevation not-high` (`guest/E0POLL.CMD`). What it starts runs elevated, so a program whose manifest asks for an administrator (`RDCUINST.EXE`, `RDCUSCR.EXE`) starts with no consent prompt (see `docs/testing/cmdline-vista-7.md`). The one consent prompt the host answers is the set-up start's own, for `E0SETUP` started elevated from the Start menu's search (`setup-consent.png`).

The set-up start also changes, for the logged-on user and the active power scheme only: the foreground lock off (`ForegroundLockTimeout` 0), no screen saver, and the scheme's AC display, sleep and hibernation timeouts at never, so that a box the host waits on is not on a blanked screen.

Windows' own notices ("Windows is not genuine", "Windows Defender is out of date", the Windows Activation wizard at logon) are left as they are. A box of the Tree can be without the focus there (`docs/testing/cmdline-vista-7.md`), so the Tree's boxes are brought forward by the guest itself (`tree/guest/TRUN.VBS`), and the host sends no Alt+Tab there (`tree/README.md`, "The boxes").

7 can keep the out disk (an IDE disk on the second channel) offline, with no drive letter (`docs/testing/cmdline-vista-7.md`). `tree/guest/TLEG.CMD` and `cmdline/guest/CLEG.CMD` bring each disk diskpart lists as offline online when they find no out disk, and look again.

## Running it

Python 3 (standard library only), QEMU with `qemu-img` beside `qemu-system-x86_64`, and Visual C++ 6.0 for `E0CM.EXE` (`docs/build-and-test.md`, `tools/MSVC600`):

```
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\run_e0.py --guest <profile> --base <image> --package <xHCI98 release folder> --work <work folder> --e0cm <bin folder>\E0CM.EXE
python tests\guests\evaluate_e0.py <work folder>\<profile>
```

`--guest` is one of `98se`, `me`, `2000`, `xp`, `vista`, `7`: the machine, processor, memory, display and keyboard layout of the guest, as xHCI98's launchers set them for its images (`PROFILES` in `run_e0.py`). `--layout` overrides the layout (the host also tries the other one when the set-up line does not arrive). `--port` moves the QMP port (VNC on the next one, for looking at a guest by hand). Several runs can go at once, each on its own ports; `<work>/<profile>` must not exist.

Pass the pinned reference E0HELP.EXE with `--e0help` to use the Win32
logon helper in E0 or in a new matrix reading. See design record 0127
for the SHA-256. Without the option, these runners use the batch poller.
The power rig requires the Win32 helper.

A run writes `<work>/<profile>/`: the overlay, the medium, the stick image, `serial-<start>.log` (COM1 of each start), `host.log`, `screens/`, `logs/` (each log the guest sent, by name), `result.json`, and `summary.txt` once evaluated. Nothing of it is tracked.

The result's `usbd_prompt` describes the most recent observed 98 SE
usbd.sys source prompt. `none` means no prompt was observed, `seen` means
there is no pending submission or confirmed answer, `typed` means a path
was submitted and its outcome is unconfirmed, `answered` means a follow-on
screen confirmed progress after submitting a path, and `skipped` means
the watcher sent Skip File. `usbd_copy_events` lists observations and
actions in order across starts. Before phase 1 runs the installer, the
E0 and matrix legs check for `USBD.SYS` in `%windir%\SYSTEM` and
`%windir%\SYSTEM32\DRIVERS`. `usbd_existed_before_prompt` records `yes` if
either file exists, `no` if both are absent, or `unknown` if the COM1 line
is missing.

A run takes about 25 minutes (ME) to about an hour (Vista, 7) under TCG.

## What the guests may read from the registry

Guest scripts read only named registry values (WScript's `RegRead`, as `matrix/guest/M9VER.VBS`, `guest/E0VAL.VBS`, `installer/guest/NVAL9.VBS` and `rdcu-9x/guest/RDVAL.VBS` do) and never export the `CurrentVersion` or `Setup` branches with `REGEDIT /E`, `reg export` or `reg query /s`: those hold the product key, and no file or log of a reading may carry it. A value that is not there is left out of the file. Windows 95 has no Windows Scripting Host, so `rdcu-9x/guest/RDSNAP.BAT` there keeps only the `ver` line and notes that the rest was not read.

## Files

| File | What it is |
|---|---|
| `run_e0.py` | The run: overlay, medium, starts, the host's side of the protocol, the record |
| `evaluate_e0.py` | Reads a run's folder and says what each item of E0 showed |
| `qemuguest.py` | QMP, keys (with the US Dvorak map of xHCI98's NT images), screen dumps (PPM read, PNG written), QEMU's start and stop, the serial log, the stick's FAT read back |
| `screens.py` | The dialogs the host recognises on the screen and the keys that answer them. On 98 SE and ME a dialog is an active title bar with a window frame above it and a grey face (at least 35 per cent of a grid under it) below it, so a desktop painted navy and a console window, whose sampled grey share is below that threshold, are none and get no key; the text-mode messages ("Disk Write Error ... Press any key", 720 by 400) are answered with Escape at the second look in a row that shows the same message, the cursor cell masked; the 98 SE and ME exception messages ("A fatal exception", "An exception", ME's "An error has occurred") are not answered with Escape: the frame is kept, Enter is sent once and the reading stops with GUEST-FAULT <code> <segment:offset> (record 0258) |
| `screens_selftest.py` | Host checks of `screens.py` on made-up screens (`--altered`: altered copies of `screens.py`, each of which must fail them); no guest |
| `screens_9x_fault_test.py` | Host replay of the 98 SE and ME fatal and non-fatal exception captures and the matrix failure path |
| `build-e0cm.cmd` | Builds `E0CM.EXE` with Visual C++ 6.0 |
| `build-w32hb.ps1` | Builds `E0HELP.EXE` with Visual C++ 6.0 and can run `test-helper-pump.c` against a throttled sink |
| `guest/rig2/` | Win32 helper source and guest setup files for the `--e0help` medium |
| `helper_stream.py` | Reference parser for the stress helper relay. Finite legs continue to use direct COM1 lines. |
| `nt/` | The Windows NT 3.x and 4.0 guests and their load test, with their own `README.md` |
| `startprog/` | Named programs started on Windows NT 3.1 to 4.0 and Windows 95, what the loader or the program said kept (roadmap tasks 11.15 and 19.2, question 1190), with its own `README.md` |
| `cmrig/` | The connection manager `rdcucm.sys` on usb4-emu's Thunderbolt host: one leg to a run, the driver's log and the guest's device tree judged (task 2.12's legs), with its own `README.md` |
| `ehci/` | `rdcuehci.sys` on Windows 2000 and XP on QEMU's ICH9 EHCI set with its three UHCI companions, a full-speed keyboard on a companion and a high-speed stick on the EHCI, its checks pure functions of the guest's tree and log, with its own `README.md` |
| `guest/` | What runs in the guest: `E0SETUP`, `E0POLL` and `E0LEG` for each family (`.BAT` for 98 SE and ME, `.CMD` for 2000 to 7), their helpers, `E0RUN.VBS`, `E0LIST.VBS` (WMI's device list and the system's own version), `E0NORST.VBS`, `E0OFF.VBS`, `e0cm.c` |
| `winwdm/` | IDE disk identity, WDMHOST controller inventory and conversion refusal on NT 3.51 and NT 4.0, with its own [README.md](winwdm/README.md) |
| `pcihp/` | QEMU PCIe hot-add, enumeration, keyboard input and ejection of an RDC xHCI controller on Windows 7 SP1 x86, with its own `README.md` |
| `winwdm/` | IDE disk identity, WDMHOST controller inventory and conversion refusal on NT 3.51 and NT 4.0, with its own [README.md](winwdm/README.md) |

## Where it comes from

The method is the release matrix in the xHCI98 3.6.0.0 snapshot (`scripts/vm-matrix/`): a poller set up once from Start, Run, one phase per cold start chosen by marker files, the guest reporting on COM1 and the host deciding, devices plugged over QMP when the guest asks. Each file that adapts one of xHCI98's says which at its top.
