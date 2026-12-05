# tests/guests/rdcu-nt

Readings of this project's xHCI bus driver, `rdcuxhci.sys` with its `rdcuxhci.inf` (`src/wdm`), in QEMU guests of Windows 2000, XP, Server 2003, Vista, 7, 8, 8.1 and 10, 32-bit and, where the system has it, 64-bit. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). What was read with these scripts is in [`docs/testing/rdcuxhci-first-reading-nt-family.md`](../../../docs/testing/rdcuxhci-first-reading-nt-family.md).

The method is the E0 reading's (`tests/guests/README.md`, after xHCI98's release matrix): a poller set up once, one phase per cold start chosen by marker files in the guest, the guest reporting on COM1, the host plugging devices over QMP when the guest asks and answering the dialogs it knows. `qemuguest.py` (SHA-256 `a7aa57865c32ce886dff75a230d885aa23c775b72bf23774aba7be6aabbfd918`) and `screens.py` (`f8c2e6f370c0037f5203a4f8948826497c1055455a9d47e0317726ba5113e80f`) are copies of that reading's files of the same names, taken unchanged as they stood when these scripts were written; they are copied, not imported, so a change there does not change these readings. One change has since been made to both copies of `qemuguest.py` alike, the accelerator switch `RDCU_QEMU_ACCEL` (`docs/build-and-test.md`, "QEMU's accelerator"), so the two stay the same file.

Everything takes its paths as arguments: the guest images, the build, the kits and the work folder are the user's own and are never named here. Put the work folder outside any synchronised folder.

## Files

| File | What it does |
|---|---|
| `make-package.ps1` | The package a reading installs, from one build's `out\wdm` and one flavour: per architecture the build's `rdcuxhci.inf` and `rdcuxhci.sys` as they are (and for x86 the helper `rdcuhlpr.sys`, which the 32-bit INF names) and `rdcuxhci.cat` made over them with WDK 7.1's MakeCat; the amd64 image signed in place and both catalogs signed with a throwaway self-signed SHA-1 code-signing certificate made in the current user's store, used once by WDK 7.1's SignTool and deleted with its key; its public half kept as `rdcutest.cer`; `PACKAGE.TXT` lists each file's SHA-256 |
| `build-rdcudev.cmd` | Builds `guest\rdcudev.c` into `x86\RDCUDEV.EXE` with MSVC 6.0 and `amd64\RDCUDEV.EXE` with WDK 7.1's amd64 compiler |
| `run_rdcu.py` | One reading on one guest: overlay, medium, set-up start, the phases, the record (`result.json`); `--setup-only` stops after the set-up start, for a control with nothing installed |
| `again_rdcu.py` | One more start of an ended reading (or a `--setup-only` control): a new overlay over the reading's disk, its medium with this folder's guest scripts and an `AGAIN.TXT`, one start with `qemu-xhci`'s USB 3 ports present (`--usb3 4`) or absent (`--usb3 0`), in which `RLEG.CMD` reads the state and the system's state once (its phase "again") and switches off; the reading's folder is only read |
| `guest\RFAIL.REG` | Sets the QEMU test driver's late start-failure setting for the route fixture |
| `qemuguest.py`, `screens.py` | QMP, keys, screen dumps, QEMU's start and stop, the stick's FAT read back; the dialogs the host answers (copies, above) |
| `guest\RSETUP.CMD` | Once per guest: the poller onto `C:\RDCU`, started at every logon (a Run value on 2000 and XP, an elevated logon task on Vista and later); on Vista and later `rdcutest.cer` added to Root and TrustedPublisher with `certutil`, and on 64-bit Windows `bcdedit /set testsigning on`. Acting EHCI installer media also supply `YSAVER.VBS`, which disables the screen saver from the next logon. A cscript error reports `R SETUP FAIL`. |
| `guest\RPOLL.CMD`, `RRUN.VBS`, `RSETNT.REG` | The poller, its windowless start, 2000's registry values (2000 has no `reg.exe`). On Vista and later the poller first sets the display, disk, sleep and hibernate timeouts to 0 (`powercfg /change ...`, and `VIDEOCONLOCK` for 10's lock screen), so that no prompt waits unseen behind a switched-off display; `screens.py`'s watcher also sends a Shift when a dump has been all black for 60 s |
| `guest\RLEG.CMD` | The phases (below) |
| `guest\RELEV.VBS` | The program it is given, run elevated through the shell's `runas` verb: `run_rdcu.py --elevate vbs`, tried once for the set-up start of Windows 10 x86 and failed (`docs/testing/rdcuxhci-helper-and-32bit-nt.md`, note 5); Windows 10 x86 now takes `runbox` (below) |
| `guest\RINFO.VBS` | The system's own report, a file's size, the part of a log written after a given size, a file's version |
| `guest\RKBD.CMD` | Typed through the USB keyboard: says a token on COM1 |
| `guest\rdcudev.c` | The device tool: the device tree, one device's names, status, problem code, service and every value of its driver key (a binary value of up to 256 bytes in full, as little-endian dwords, so the driver's `RdcUsbMode4Refusal` record can be read), a service's state, the install (`update`: `UpdateDriverForPlugAndPlayDevices` with `INSTALLFLAG_FORCE`; `havedisk`: the INF's driver selected as Device Manager's Have Disk selects it and installed with `DIF_INSTALLDEVICE`, a file the copy cannot find skipped and named), disable, enable, remove, rescan, the uninstall (the device removed and its OEM INF deleted), and `off` and `restart` (`ExitWindowsEx`, forced: 2000 has no `shutdown.exe`), `restart-clean` (a graceful `ExitWindowsEx` reboot); `flush` (`FlushFileBuffers` on a volume, as `tests/guests/w2k-stick`'s `WSTK flush`); `snap`, the system's state an uninstall is compared by (every service key with its start, image and `DeleteFlag`, the USB class key's filters and driver keys, every device present or not of the controller or named for this package with its `Enum` key's values, `System32\drivers\*.sys`, `inf\oem*.inf` and which of them name `rdcuxhci`, the driver store's folders, pending renames), one line per item; `svcdel` (the service stopped where it can be and deleted) and `delfile` (a file deleted, or marked for deletion at the next start); `filters`, every device's `UpperFilters` and `LowerFilters`, present or not, read through the device installer, and every critical device entry's, one line per list and an end line with the errors (the upgrade's reading of design record 0056, section 8); `setfilt`, a present device's list set through the device installer, a test's planted mark |

## The phases

1. **Install.** The system's report, the controller (`PCI\VEN_1B36&DEV_000D`) and the device tree before; on 2000 and XP the Found New Hardware wizard the controller raises is cancelled by the host; then the install from `PKG\rdcuxhci.inf`: on 2000 and XP `havedisk`, on Vista and later `update`, and `havedisk` after it when `update` fails. The part of `setupapi.log` (2000, XP) or `setupapi.dev.log` (Vista and later) the install wrote, and the controller, root hub (`USB\RDCUXHCI_ROOT_HUB`), service `rdcuxhci` and driver file, and the helper's service `rdcuhlpr` and file `rdcuhlpr.sys`, a minute after. Switched off.
2. **Read.** After a cold start: the same state; a `usb-kbd` (the host types a token into Start, Run through it alone), a `usb-mouse` (relative motion, the screen before and after), a `usb-tablet` (absolute positions), each on its own root port; a `usb-storage` stick, which QEMU attaches at 5 Gbit/s: the guest waits for its drive letter, copies a 1 MiB file to it and compares it byte for byte, and compares the stick's own file with the medium's copy; the device lists. Then a restart (`shutdown -r`; on 2000 `rdcudev restart`), which ends QEMU (`-action reboot=shutdown`).
3. **Restart and uninstall.** The host starts this boot with `qemu-xhci,p3=0` (no USB 3 ports), so the stick attaches at 480 Mbit/s: the state again, the stick read as in phase 2, then its volume flushed (`rdcudev flush`) and 20 s let pass before the host is asked to unplug it, since Windows 2000 writes a copied file's directory entry and FAT 8 to 13 s after the copy returns (`docs/testing/w2k-highspeed-stick-directory-loss.md`); then the uninstall the medium's `UNIMODE.TXT` names (`--uninstall`): `remove`, `rdcudev uninstall`, or `restore` (8.1 and 10), Windows' own `usbxhci.inf` installed on the controller by `rdcudev update` and every OEM INF naming `rdcuxhci` deleted with `pnputil -f -d`; a rescan, the log part, the state, the OEM INFs left, the system's state (`snap`). A restart.
4. **After the uninstall's restart.** The state and the system's state again; then what is left of the package deleted: the services `rdcuxhci` and `rdcuhlpr` (`rdcudev svcdel`), their images (`rdcudev delfile`), every OEM INF naming `rdcuxhci` (on Vista and later `pnputil -f -d`, which also takes the package out of the driver store; on 2000 and XP the INF and its PNF); the state and the system's state. A restart.
5. **After that restart.** The state and the system's state. Switched off.

The system's state is read before the install (phase 1, before the wizard is closed), and on Vista and later `pnputil -e` with it; `result.json`'s `snap_diff` holds, for each later reading of it, the lines new and gone against the one before the install.

After the run the host reads the stick image back and compares the SHA-256 of each file the guest wrote with the medium's, and writes `result.json` with every COM1 line, the keyboard tokens, the mouse and tablet screen changes, and for each start the port 0xE9 log's line count and the lines that look like errors (the test build, flavour `qemu`, writes its trace there).

## Running it

```
tests\guests\rdcu-nt\build-rdcudev.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <tool folder>
powershell -NoProfile -ExecutionPolicy Bypass -File tests\guests\rdcu-nt\make-package.ps1 -Build <tree>\out\wdm -Flavour qemu -Out <package folder> -Wdk <WDK 7.1 folder>
python tests\guests\rdcu-nt\run_rdcu.py --guest <profile> --base <image> --package <package folder> --tool <tool folder> --work <work folder>
```

`--guest` is one of `2000`, `xp`, `xp64`, `vista`, `vista64`, `7`, `764`, `8`, `81`, `8164`, `864`, `10`, `1064`, `2003x64`: the machine, processor, memory, display, disk controller and keyboard layout the base was installed under (`PROFILES` in `run_rdcu.py`). `--name` names the reading's folder (default: the profile); `--port` moves the QMP port (VNC on the next one, for looking at a guest by hand). `--elevate` replaces the profile's way to the set-up start's elevated prompt; `vbs` types `wscript <medium>:\RELEV.VBS <medium>:\RSETUP.CMD <medium>` into Run and answers the consent; `runbox` (the default of both Windows 10 profiles) types `cmd /c <medium>:\RSETUP.CMD <medium>` into Run, takes it with Ctrl+Shift+Enter, Run's own way to run a line elevated, and answers the consent every 15 s until the set-up speaks on COM1 (under TCG the consent came 20 s to a minute after the keys). `--uninstall remove` (default) or `restore` chooses phase 3's uninstall. `--device <spec>` (repeatable) adds a QEMU `-device` to every start, as a second device on the controller's interrupt line for interrupt mode 4's refusal of a shared line (design record 0009); `cmdline-<start>.txt` records it. For a local QEMU model (`docs/testing/qemu-models-intel-pch.md`), `--xhci-props <k=v,...>` adds properties to the controller's own `-device` (as `x-legsup=bios` or `x-pci-device-id=0x9cb1,msi=off,msix=off`), `--xhci-id <hardware id>` names the controller the guest scripts install on and read where those properties give it another identity (`XHCID.TXT` on the medium, which `RLEG.CMD` reads in place of `PCI\VEN_1B36&DEV_000D`), `--xhci-root` (q35 profiles) puts the controller at 00:14.0 on the root bus in place of behind a root port, `--piix-ide` (q35 profiles) puts the disk and the medium on a `piix3-ide` at 00:1e.0, for a base installed on the i440FX machine with an IDE disk (the Windows 10 bases), and `--qemu-arg=<arg>` (repeatable, written with `=`) adds one argument before the controller, so that a `-global` or a `-device` the controller's properties name comes first; `cmdline-<start>.txt` records them too. `--usb3-hub` needs a QEMU build with the USB 3 hub model of `docs/testing/superspeed-hub-model.md` (`usb-hub3`, `usb-hub` `container-id`, `qemu-xhci` `x-split-ports` and `x-route-check`; stock QEMU has none of them): both halves of a USB 3 hub on connector 4 (its SuperSpeed half on USB port 4, its USB 2.0 half on USB port 8), the stick behind the SuperSpeed half (`4.1`) and, in the start after phase 2's restart, behind the USB 2.0 half (`8.2`), the keyboard and mouse on USB ports 5 and 6, the tablet behind the USB 2.0 half (`8.1`), and QEMU's trace of the hub and of the controller's route checks in `trace-<start>.log`. Several runs can go at once, each on its own ports. A run writes `<work>/<name>/`: the overlay, the medium, the stick, `serial-<start>.log`, `debugcon-<start>.log`, `cmdline-<start>.txt`, `pids.txt`, `host.log`, `screens/`, `logs/` (each log the guest sent, by name) and `result.json`. Nothing of it is tracked.

## What the host answers

- **2000 and XP:** the Found New Hardware wizard the controller raises while it has no driver is cancelled (Escape), and later ones walked with their defaults; 2000's "Digital Signature Not Found" is answered Yes; on XP the unsigned-driver policy is set to Ignore through System Properties at the set-up start (as the E0 reading does). 2000's Standard PC HAL stops at "It is now safe to turn off your computer": QEMU is ended by the host once the screen and the disk are still.
- **Vista and 7 (i440FX images):** xHCI98's 64-bit images open Windows Boot Manager's Advanced Boot Options at every start; the host walks to its last entry, "Start Windows Normally", by the highlight it reads on the screen, and takes the Boot Manager's single system with Enter. "Windows can't verify the publisher" is clicked through where it appears.
- **64-bit Windows:** test-signing mode (`bcdedit /set testsigning on`, set by `RSETUP.CMD` at the set-up start and in effect from the next start; xHCI98's 8.1 and 10 images have it on already) and the package's throwaway certificate in Root and TrustedPublisher. No boot option that disables signature enforcement is chosen.

QEMU's processes are started by `run_rdcu.py` and ended by it; `pids.txt` lists each one it started.


## Disable and reconnect-loop readings (design record 0225)

- `--disable-read` (`RLEG.CMD`, `:dis`): phase 2 reads the controller's and root hub's status (`DN_DISABLEABLE` is `0x2000`) with nothing attached, with the stick, and with the stick and the keyboard, and does Disable then Enable of the controller with the stick (its drive must come back, a file written before and after reads back) and with the keyboard as well (Windows refuses: error 3758096945). `--ehci-control` with `--device usb-ehci,id=ehc0` gives Windows' own EHCI a keyboard too and reads its status and Disable, the control that shows the refusal is Windows' own.
- `--flap-read` (`:flap`): a full-speed mouse on root port 2 is deleted and added every 0.15 s from the host (a connect about every 0.3 s); the tree must stand still, the Tree's report (`--tree`, the 64-bit Tree on 64-bit guests) must carry the guard's note and "(on hold)", and after the back-off the release note; then the loop stops and a real replug on the same port and a keyboard must work. `--inf-value RdcUsbUsb2FlapGuard=0` is the guard-off control (a 32-bit guest: the INF's catalog no longer covers it).

Use --renesas norom or --renesas ready with --guest xp and the x86 qemu
controller built with the [capture fixture](../s5-handback/README.md),
with its helper. Both use the same Renesas PCI ID (1912:0014 by
default, or --renesas-device 0015) and the extended QEMU build. The
--renesas-switch option names the ROM-less CNR model property, default
x-renesas-cnr. The ready control gives the modeled controller the same
PCI identity with that property set to zero.

The rig installs the driver once and inspects the controller and root
hub on the following cold boot. The ROM-less verdict requires an
unstarted devnode with Code 10 and the matching start.renesas.nofirmware
note on that boot. The ready control requires both devnodes started,
a captured driver ring on each boot, and no no-firmware note on either.
The cold boot must reach the probe's end and the guest must switch off.
The fixture mirrors the ring as it drains to port 0xEA. The host keeps
ring-b1.log and ring-b2.log and records their Renesas notes in result.json.
Run test_rdcu_renesas.py for the host verdict checks.

### Intel port routing actions

With an Intel port-mux QEMU model and a matching controller identity,
`--route-action` stops the ordinary lifecycle after the install and
reads one of disable, remove, shutdown or failed start. The powered-on
read boot must show the RDC binding. The host saves the model's trace
offset before the requested action and, for disable or remove, again
before the final shutdown. A return during final shutdown does not pass
a disable or remove reading. Failed start uses the existing QEMU-flavour
late start fault. It requires the switch and write-back in the read
boot before the controller is reported with problem 10.

The host-only route verdict tests run with python test_rdcu_route.py.
