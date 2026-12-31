# tests/guests/installer

Readings of the installer's own reading of a system: `RDCUINST.EXE /list` run once in a QEMU guest from a package on the medium. `/list` reads the system and prints the plan and changes nothing, so a reading shows what the installer finds, not what it does: the guard on an installed xHCI98, the NUSB classifier on Windows 98 SE, the USB stacks already on the system and the xHCI box's first state (design record 0002, sections 6 to 8). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). What was read with these scripts is in [`docs/testing/installer-list-first-reading.md`](../../../docs/testing/installer-list-first-reading.md) and [`docs/testing/installer-first-installs.md`](../../../docs/testing/installer-first-installs.md).

A reading on Vista and later keeps the guest's display on: the poller `tests/guests/rdcu-nt/guest/RPOLL.CMD` sets the display, disk, sleep and hibernate timeouts to 0 (`powercfg /change`, and the lock screen's `VIDEOCONLOCK`) at every logon, and the watcher (`tests/guests/rdcu-nt/screens.py`) sends a Shift press through the monitor when a screen dump has been all black for 60 s and logs it. Without that a Windows 10 install sat 2 h 32 min at its unsigned-driver prompt behind a display Windows had switched off; the fix and its reading (an emulator reading, single) are in [`docs/testing/installer-decisions-68-76.md`](../../../docs/testing/installer-decisions-68-76.md), note 1. Everything takes its paths as arguments: the guest images, the build and the work folder are the user's own and are never named here. Python 3 (standard library only); QEMU on `PATH`. Put the work folder outside any synchronised folder.

| File | What it does |
|---|---|
| `ehcibox_9x.py` | EHCI box install and refusal legs on 98 SE and ME, using the matrix poller and COM1 protocol |
| `ehcibox_rig.py` | Shared ICH9 or isolated EHCI topology and QMP device requests, with full-speed HID for companion handoff |
| `ehcibox_eval.py` | Host checks of the EHCI plan, installer results, bindings, device ancestry, lifecycle and refusal inventories |
| `test_ehcibox_eval.py` | Made-up log self-test: required evidence removed and contrary values inserted; machine arguments, QMP requests and guest package selection |
| `guest/ELEG.CMD` | NT EHCI leg, copied as RLEG.CMD; uses RDCUINST.EXE and RDCUDEV |
| `guest/ELEG9.BAT`, `guest/E9ST.BAT` | 9x EHCI leg and binding/inventory exports, using E0CM and the existing T9RUN.BAT step sender |
| `guest/E9SLP.BAT` | Standby and post-wake checks for the 9x EHCI box leg |
| `guest/DEVUI.PS1` | Device Manager actions for manual selection and rollback |
| `make_pkg.py` | The package a reading runs from, laid out as the installer's package check expects it, from one build's `out` folder: the programs in `tools\rdcuinst`, the Tree in `tools\rdcutree`, `nt-x86\` and `98-me\` with the driver's INF and images, and with `--signed` `nt-x64\` from a folder `tests/guests/rdcu-nt/make-package.ps1` made of the same build and signed with a throwaway certificate (pass `out\basic\uas` as -UasDir when Setup carries UAS); `PACKAGE.TXT` lists each file's SHA-256; `--cm` adds the connection manager's parts and `--tbnet` with it Thunderbolt networking's `cm\tbnet\`, as `scripts/make-packages.ps1` lays them out. The flavour is release: the installer takes a driver image only when its build marker says RELEASE. The package carries the UAS files only when the installer build carries the UAS part (`INST_CARRIES_UAS`, task 11.30). `--uas` asserts that the installer build carries the part. |
| `inst_nt.py` | Windows 2000 to 10: one reading through `tests/guests/rdcu-nt`'s poller and boots and `tests/guests/detect`'s controllers (`detect_nt.py`, imported): a set-up start, then one start with the ten USB host controllers of the detection readings, in which `guest/ILEG.CMD` runs the program once the devices have settled and sends what it printed and its log to COM1. The profile `10pc` is a Windows 10 x86 base installed on the i440FX machine with autologon |
| `guest/ILEG.CMD` | The leg, copied onto the medium as `RLEG.CMD` |
| `inst_run.py` | Windows 2000 to 10: one install reading. A set-up start, then: the install (`RDCUINST.EXE /yes`; with `--two-runs` a run without and then one with `/xhci`, for Windows 8 and later), switched off; after a cold start the controller, root hub and services, a USB keyboard typed on, a file written to a High-Speed stick, compared in the guest and read back on the host, the install run again (the update), the keyboard and stick again, a restart; the state, keyboard and stick once more, the uninstall (`/uninstall /yes`), a restart; what is left, by `RDCUDEV snap` against the state before the install. The machine has one `qemu-xhci` with `p2=4,p3=2`: the stick's port has no SuperSpeed side. With `--short` it is the install and the uninstall alone, each with its start: the state after the cold start, the uninstall, a restart, and what is left (no keyboard, stick or update). With `--short --move` the install is followed, in the same start, by the class drivers' `CLASS` folder read through a move of the install folder in a run without the USB drivers (`/noxhci /to`), an update over a changed copy, a move with the USB drivers, a move one copy of which fails (a folder in the way of its `.TMP`) and the same move again, and on Vista and later a run and the uninstall with `CLASS` a junction, its target compared byte for byte (design record 0012, section 11.11); a `dir` of the folders after each. With `--two-xhci` (which implies `--short`) the machine has a second `qemu-xhci` at 00:0b.0, which the guest leaves with no driver before the install (`RDCUDEV nodriver`), and `/list` is run without a switch and with `/xhci` before the two install runs of `--two-runs`. With `--other` it is another reading, `/list` alone at each step: the controller with no driver; disabled (and `/list /xhci`); enabled and bound by `guest/OTHERHC.INF` to a service that takes no device (bound and not working; and `/list /xhci`); that one disabled (and `/list /xhci`, `/list /takeover`). With `--tb` it is the Thunderbolt and USB4 reading (below) |
| `guest/XLEG.CMD` | Its leg, copied onto the medium as `RLEG.CMD` |
| `guest/TLEG.CMD` | With `inst_run.py --tb`, the leg instead (below), copied onto the medium as `RLEG.CMD` |
| `tb_9x.py` | Windows 98 SE and ME: the Thunderbolt and USB4 reading (below), `tests/guests/matrix/run_matrix.py`'s reading of these systems subclassed, its leg `guest/TLEG9.BAT` put on the medium as `E0LEG.BAT` |
| `guest/TLEG9.BAT`, `guest/T9RUN.BAT`, `guest/T9ST.BAT` | Its leg; a program run with its own log, its exit code and what it printed sent to COM1; the Thunderbolt parts' state sent as one log |
| `tb_eval.py` | The Thunderbolt and USB4 reading's checks, read on the host from the guest's COM1 lines and logs; each expectation from the installer's own source (below) |
| `test_inst_w95.py` | The host self-test of `inst_w95.py`'s real-mode batch files: each command line's arguments within real-mode MS-DOS's 127 characters, `REGEDIT` run from `C:\WINDOWS` (`python test_inst_w95.py`; no guest) |
| `test_tb_eval.py` | Host self-tests for the Thunderbolt evaluators, guest switches, and older connection manager media. |
| `test_e0_stage.py` | Host self-tests for E0 and the historical Windows 98 first edition media. |
| `guest/ULEG.CMD` | With `inst_run.py --installed-uninstall`, the leg instead: the install from the medium's package, switched off; after a cold start the uninstall run from the installed copy (`C:\RDCUSB\RDCUINST.EXE`, on 64-bit Windows `RDCUIN64.EXE`, `/uninstall /yes /nopause`), which hands the uninstall to a copy of itself in a folder under TEMP: its exit code, what it printed and the log the two write, TEMP's `RDCU*` folders and the install folder after it and after the restart, and the registry's list of files to be deleted at the next start (design record 0002, section 9.2) |
| `guest/UWATCH.CMD` | Started by `ULEG.CMD` beside the uninstall: once a second, each `RDCU*` folder under TEMP that holds a program, its files and their access lists (`cacls`), once each |
| `guest/NLEG.CMD` | With `inst_run.py --unattended`, the leg instead (design record 0002, section 9.3): the script installer's `/list`; the window's unattended install (`RDCUWIZ.EXE /unattended`, on 64-bit Windows `RDCUWZ64.EXE`), started by `NWAIT.CMD` and waited for, and 20 s into it the script installer's own install, which the run's guard is to refuse; switched off; after a cold start the script installer on the same version and with `/force`, and the uninstall by the installed `C:\RDCUSB\RDCUSCR.EXE` (`RDCUSC64.EXE`); a restart and what is left. Each run's exit code, what it printed and its log go to COM1 |
| `guest/NWAIT.CMD` | Started by `NLEG.CMD` in a window of its own: the window run unattended and waited for (run directly, since `start /wait` on Windows NT 4.0 does not pass its exit code back), its exit code and an end marker written to `C:\RDCU` |
| `guest/NRUN9.BAT` | Windows 98 SE and ME (design record 0002, section 9.3, item 5): whether Windows' own `usbd.sys` and `usbui.dll` are in place and Windows' setup key, then `RDCUSCR.EXE /notray` and `RDCUWIZ.EXE /unattended /notray` (by `start /w`) from the medium's package, each exit code, output and log on COM1; typed into Start, Run by `tests/guests/rdcu-9x`'s `vm9x.py` |
| `guest/NHOLD9.BAT` | Windows 98 SE and ME, a test machine only (design record 0002, section 9.3, item 5): `NHOLD9 D 1` points Windows' `SourcePath` at a folder holding an empty CAB file, so that Windows asks for its CD while the helper installs the controller, sets the test knob `RDCUTESTCAP=60`, runs the script installer (held past the bound, its marker left) and at once a second run (refused), then renames the marker `RDCUDI.PN$`, as a crash between the marker's deletion and rename leaves it, and runs once more (refused); `NHOLD9 D 2`, after a restart, a third run (the marker cleared). Each run's exit code, output and log and the marker on COM1 |
| `guest/OTHERHC.INF` | A stand-in for another manufacturer's driver on QEMU's xHCI controller: a service of its own whose image is Windows' own `null.sys`. A guest test's file, never shipped |
| `tree_nt.py` | Windows 2000 to 10: `RDCUTR32.EXE` started through Start, Run on a new overlay, the tree's first item selected, Down pressed a given number of times, Enter (the Properties command's key), the Action menu opened, a screen dump at each step; ended by the host, nothing installed. With `--keep` it stops once the Tree has started and leaves QEMU running for steps by hand (`tests/guests/rdcu-9x/vm9x.py --port N keys`, `shot`, `hmp`), which the 10 reading needed: there the keyboard did not reach the tree control, and the item was clicked with a USB tablet plugged through the monitor. The dumps are read by eye |
| `wiz_nt.py` | Windows 2000 to 10: `RDCUWIZ.EXE` started through Start, Run on a new overlay, from the drive `--drive` names (the medium's letter in the guest, D unless told), Next pressed a given number of times, a screen dump at each page; ended by the host, nothing installed. The dumps are read by eye |
| `guest/XRUN9.BAT` | Windows 98 SE and ME: `RDCUINST.EXE /nopause` with the switches given, its exit code, output and log on COM1; typed into Start, Run by `tests/guests/rdcu-9x`'s `vm9x.py`, by hand, one step at a time, or as a `--run` line of `tests/guests/detect`'s `detect_9x.py` (with `/list`, a reading that changes nothing) |
| `guest/MV9.BAT` | Windows 98 SE and ME: `dir /s` of up to four folders on COM1 under a name, for the copies' folders around a move or an update |
| `guest/IRUN9.BAT` | Windows 98 SE and ME: the same, typed into Start, Run by `tests/guests/detect`'s `detect_9x.py` as a line of its own |

| `guest/UPLEG.CMD` | With `inst_run.py --upgrade`, the leg instead (section "The upgrade" below) |
| `upg_9x.py` | Windows 98 SE and ME: the upgrade reading on `tests/guests/matrix/run_matrix.py`'s reading of those systems, subclassed: its set-up start, poller, dialogs and record, with `guest/UPLEG9.BAT` as the leg (put on the medium as `E0LEG.BAT`) and `guest/U9UP.BAT` |
| `upg_eval.py` | The upgrade reading's checks, read on the host from the guest's COM1 lines and logs; used by `inst_run.py --upgrade` and `upg_9x.py` |
| `inst_w95.py` | Windows 95 under rdc-winwdm (design record 0057, step 6): one leg, `r1` to `r12`, `r15` (OSR2 with `pci-ohci`; its Update Device Driver Wizard answered with Enter where the rig's look recognises it, its first page, in every start, the restart's included; roadmap task 18.8, design record 0257), `r16` (the `r7` install and uninstall steps with the `r15` controller and wizard handling), or `t1` (the install with `/thunderbolt`, its files read from `95\cm\`; roadmap task 18.10), on an overlay of the first release, OSR2 or OSR2 with the USB supplement, with `qemu-xhci`, the ICH9 EHCI with its three `ich9-usb-uhci` companions, a PIIX3 UHCI alone (`r12`) or `pci-ohci`, a keyboard and a stick behind it. A set-up start from an MS-DOS 7.1 boot floppy copies the package's `tools\rdcuinst\`, `95\` and `USBDRV\<class>\95\` (with `src\installer\INSTALL.BAT`) to `C:\RDC\PKG` and the rig's scripts to `C:\RDC`, on legs with rdc-winwdm puts `WINWDM.386` in place, and leaves a `C:\AUTOEXEC.BAT` by which the disk's own MS-DOS, at the first start from the disk and before Windows loads, imports the rig's registry file and sends back what the import left: `WINWDM.386` registered as rdc-winwdm's installer does (`StaticVxD` of `Services\VxD\WDMKIT`, as `tests/guests/winwdm-usbd` does) and `C:\RDC\GO.BAT` under the `Run` key (the first release's real-mode `REGEDIT` refuses the floppy's MS-DOS 7.1: "Incorrect MS-DOS version"); no devnode is written, Windows finds the controller itself. Windows 95's own New Hardware Found box for a controller with no driver stops a start before the `Run` key's programs; in a start that does not follow an install, while `GO.BAT` has not begun, from 150 s into the start and at most once a minute, the rig looks at the screen and, where the box stands as the first reading's screen shows it (its title bar's place and colour, and pixel for pixel its title and the line of the choice "Do not install a driver"), sends the keys a user without a driver for it would (Alt+D, "Do not install a driver", then Enter). Each look, each key sent and each failure is in `host.log`, with the screen. A box in a start after an install (the root hub's, say) is left for the reading to show on legs without an explicit wizard setting. Each Windows start then runs that start's steps (`RDCUINST.EXE /dir 98-me` with `/list`, `/yes`, or `/uninstall /yes`, as `INSTALL.BAT` runs it, each with `/nopause` and its own `/log`; the record deleted; the window started), sends to COM1 the console's text, log and exit code, `regedit`'s exports of `HKEY_DYN_DATA\Config Manager\Enum`, `HKLM\Enum\PCI`, the USB class keys and `WDMKIT`, the folders `INF\OTHER`, `INF` and `SYSTEM32\DRIVERS`, `RDCUW95.REC` and its other two names and `RDCUDI.RES`, and shuts Windows down. `result.json` holds each leg's checks and question 1328's facts (each PCI devnode's `Status` and `Problem` with the type and length the export gives them, and the `qemu-xhci` entry's ids with their type). A block the guest did not send whole is never taken as a file not there: only its `RD LOG-MISSING` line is. The checks hold exit codes, the helper's verdict words, the record, the listings, the class keys and the debug console's starts; the plan's wording, the root hub, the stick, the window's text and SETUPX's own copies of the INFs are read by hand from the blocks. `selftest` makes each leg's media and reads them back, and runs the checks of `r1` and `r11` over made-up logs, each required line taken away and each contrary value put in turn; no guest. Two legs on OSR2 serve the release's last guest round: `w1`, design record 0054's check with no rdc-winwdm (`/yes` refused, exit 1, the message naming `Services\VxD\WDMKIT` and the `DESKTOP` folder, its log line, nothing changed), and `m2`, design record 0009, section 13 (roadmap question 1164): `SETUP.REG` also writes `RdcUsbInterruptMode` 4 and `RdcUsbLogDebugView` 1 in `Services\RdcUsb`, the key the driver reads before the controller's own, every start exports it, and after the install's restart the checks hold the controller served (its devnode, root hub and a device behind it), the notes `intr.mode.read` 4 and `intr.mode` 0 on the debug console, no `msg4.` note and `plat.facts` answering VMM; the selftest runs both over made-up logs the same way |
| `inst_ntw.py` | Windows NT 3.1 to 4.0 under rdc-winwdm (design record 0057, section 6; roadmap task 19.2): leg `j1` (or `j1t`, the same with `/thunderbolt`, its files read from `nt3-4\cm\`; roadmap task 18.10), NT 4.0 SP1 with `qemu-xhci` and a keyboard bound to the VGA's console, two starts on one overlay. The medium is a folder given to the guest as a FAT16 disk (QEMU's vvfat, its writes thrown away) holding the package's `tools\rdcuinst\RDCUINST.EXE`, `nt3-4\` and `USBDRV\<class>\nt3-4\` and rdc-winwdm's own `DESKTOP\SETUP.EXE`; a floppy carries `RUN.CMD` and takes back each step's text, as `tests/guests/winwdm-usbd`'s NT legs do (its `NtRun`). Start 1: rdc-winwdm's setup (`/S`); `/list` (exit 0, the plan, `WDMHOST`'s key as before, and the drivers folder's files the same name, size, date and time before and after, the four DIR columns compared; NT has no hashing tool, so a write that keeps a file's size and its time to the minute is not seen); `/yes` with the host stopped (exit 0 and the demand-start note; the three images and `usbd.sys` compared with the package's by `FC /B`; the `Drivers` keys with `ImagePath`, `HardwareIds` the package's INF lists and no `Start`, each of `rdcuxhci`'s controller ids in the package's INF with its `AddReg` key's `Function` 1 and `Class` USB and its `Driver` key's `RdcUsbResumeKeepBot` 1, on the same id; no `Services\<name>`; `InstallDir`; the record and the INFs); `HOSTCTL start`, `tree` and `log` (the controller and its root hub on `rdcuxhci`, a device behind it); `/uninstall /yes` with the host running (exit 3, the keys and `InstallDir` gone). Start 2: nothing left after the restart and no node on `rdcuxhci`. Typing on the keyboard is not read. `selftest` makes the medium and both floppies and runs the checks over made-up texts, each turned in turn; no guest |
| `test_upg_eval.py` | The host self-test of `upg_eval.py`'s checks for xHCI98 with its Thunderbolt part, of the two drivers' switches for it, of the legs' names and of `RDCUDEV filters` and `setfilt` (`python test_upg_eval.py`; no guest) |
| `test_manual_rollback.py` | Host checks for the driver choice, rollback action and active INF evidence |

### Upgrading the older hosted networking installs

Use `--prev-pkg DIR` with `inst_w95.py leg u1` (OSR2 with the `r15` OHCI and wizard handling) and
`inst_ntw.py leg uj1` (NT 4.0 with xHCI under the rdc-winwdm desktop kit).
Pass the unpacked 0.1.7.0 release. The rigs need
`tools\rdcuinst\RDCUINST.EXE`, the platform payload including its binaries,
and `rdcunetw.inf` and `rdcunet.sys` under `95\cm\tbnet` or
`nt3-4\cm\tbnet`. Windows 95 also needs the previous `RDCUDI.EXE`.
The checked-in version directory supplies the layout and SHA-256 inventory.
Pass the candidate separately with `--pkg`.

Both legs install the earlier package with `/thunderbolt /tbnet /yes`,
restart, install the candidate, then restart to read the remaining state.
On Windows 95 the rig imports a linked `Enum\RDCUCM\TBNET` instance and
`Class\Net` key on the overlay before the candidate runs. The machine
has no Thunderbolt controller to enumerate that adapter. The rig
reads those keys before and after the candidate, then again after restart.
It also checks both INF folders, the drivers folder, the retired setting,
the candidate plan, the removal lines, the restart exit code and the
surviving controller and connection manager. On NT 4.0, the previous Setup
records a machine-wide value supplied by the rig. Setup installs first to
`C:\RDCUSB`, then to `C:\RDCNEW`, so the read covers both INF locations.
It reads `WDMHOST\Drivers` and the machine-wide setting and checks that
`rdcucm` and the HOSTCTL controller remain.

Pass `--prev-pkg` to either rig's `selftest` to build and read back that
upgrade leg's media on the host.

## The EHCI box

These legs run `RDCUINST.EXE`, including its EHCI box that acts beside
Windows' own companions (design record 0002, sections 8.13 and 8.15;
design record 0015, sections 2, 5 and 9.2; tasks 24.9 and 24.10).
`--ehci-box` takes a base with no EHCI stack: 2000 SP3, XP's first
release, 98 SE with no EHCI stack, or ME. The base must already have
Windows' own UHCI and HID drivers. Windows 98 SE without NUSB has no
USB storage driver of its own: the guest package carries this project's
storage front end (task 11.21), `rdcumsc.sys`, `rdcumsio.pdr`,
`rdcumsc.inf` and `rdcumsio.inf` in `98-me\`. The NT bases have their
own USB storage driver. A 98 SE base after NUSB's own uninstall is not a
clean no-stack base (question 68).

For the 24.10-R reading, build the installer from this tree with the
release default (`RDCU_EHCI_OFFER=2`), omitting `-Defines`. Give that
installer folder to `make_pkg.py`. The default acts beside Windows'
companions. For a separate proof of the original restriction, build
with `-Defines RDCU_EHCI_OFFER=1` into its own output folder. Value 1
acts only without Windows' companions.

```powershell
& .\scripts\build-installer.ps1 -Arch @('x86','win16') -Out <release-installer>
& .\scripts\build-class.ps1 -ClassDir <function-drivers-at-class.commit> -CoreDir <rdc-usb-core> -Ddk98 <98-DDK> -Wdk <WDK-7.1>
python tests\guests\installer\make_pkg.py --out <build-out> --class <function-drivers> --inst-dir <release-installer> --to <ehci-package>
```

`--inst-dir` names the folder containing `x86\`, `win16\` and optionally
`amd64\`; it replaces the installer programs' source, with no fallback
to the ordinary installer folder. It also adds `rdcuehci.inf` and
`rdcuehci.sys` from `<build-out>\ehci\x86\release\` to both `98-me\` and
`nt-x86\`. Build those drivers first with `scripts/build-ehci.ps1`.
`--class` names the function-drivers checkout at the pin in
`src/wdm/class.commit`. `scripts/build-class.ps1` builds its storage
front end and stamps its INFs into `<build-out>\class\msc\` (normally
`out\class\msc\`); the four files above must exist there. A missing
storage file stops guest packaging. If the pinned FD tree contains
scripts/msboot-receipt.ps1, the same folder must supply RDCUMSBT.TXT.
The proof packager checks its FD revision, both descriptor claims and all
four artifact digests, then carries the receipt in 98-me/ and lists it in
the root SHA256.TXT. Pins without the script omit the receipt. Give `-CoreDir` explicitly when that
checkout has no sibling core checkout.
These commands stage a guest-test package with the release-default
installer programs and the pinned driver inputs. Use the window's
Components page for the checkbox reading in 24.10-R. The commands
below exercise the console path.

```text
python tests\guests\installer\inst_run.py --guest 2000 --base <2000-SP3-image> --package <ehci-package> --bin <tools> --work <work> --port <port> --ehci-box
python tests\guests\installer\inst_run.py --guest xp --base <XP-first-release-image> --package <ehci-package> --bin <tools> --work <work> --port <port> --ehci-box
python tests\guests\installer\ehcibox_9x.py --guest 98se --base <98-SE-no-EHCI-image> --package <ehci-package> --e0cm <E0CM.EXE> --cdrom <98-SE-CD> --work <work> --port <port> --ehci-box
python tests\guests\installer\ehcibox_9x.py --guest me --base <ME-image> --package <ehci-package> --e0cm <E0CM.EXE> --cdrom <ME-CD> --work <work> --port <port> --ehci-box
```

Each command uses QEMU's ICH9 set: `ich9-usb-ehci1` at 1d.7 and its three
`ich9-usb-uhci` companions at 1d.0 to 1d.2, connected by `masterbus` and
`firstport` as in `tests/guests/ehci/run_ehci.py`. Add `--ehci-alone` to
any command for a plain `usb-ehci` with no companions. Use a fresh work
folder for each reading. All device plugging is over QMP; the keyboard
and mouse take `usb_version=1` so that the EHCI hands them to a companion.
The stick on port 3 is a USB 2.0 device directly below the EHCI, without
a hub or transaction translator, and therefore runs at High Speed.

On the Windows 2000 and XP acting legs, setup disables the screen saver
for the guest user. The EHCI watcher answers XP's Software Installation
and Hardware Installation warnings with Alt+C (Continue Anyway). It
answers Windows 2000's Digital Signature Not Found warning with Enter (Yes).
The host log names the screenshot kept for each answer.

On XP RTM, setup sets CrashControl AutoReboot to 0 before the install
boot. Phase 1 appends `/sos /bootlog` to the overlay's boot.ini entry
before starting the install. The rig takes a screendump every 10 seconds
from Phase 1 and resumes each later boot's capture once QMP is ready.
After the run, it uses `qemu-img` and a 7-Zip build that can read QCOW2
and NTFS to extract boot.ini, ntbtlog.txt, MEMORY.DMP and any Minidump
files from the overlay into `logs/xp-boot`. Use `--seven-zip <path>`
if 7-Zip is outside the usual search paths. See the exit status below.

Add `--ehci-first-boot-only` to stop after the first start following
`/ehci /yes`. The result records whether that start supplied its
controller snapshot and any install exit seen. The accepted install exits
are 0 and 3. A restart can occur before the install reports its exit.
A dump may still be in the paging file if XP never reaches the point
where it saves the dump.

On NT, each binding reading uses the existing `RDCUDEV show PCI\`
command: every present PCI device, including unbound and Windows-served
USB host controllers, with its service, status and problem. `snap` remains
the service, registry and file inventory; its device filter is unchanged.
Rebuild `RDCUDEV.EXE` with `tests/guests/rdcu-nt/build-rdcudev.cmd` for
the acting leg's `waitpnp` command. On 9x, bindings use only the instance
keys of the REGEDIT export, below each hardware-id parent, intersected
with the current E0CM Config Manager tree. Ghost Enum keys are ignored;
only PCI instance hardware ids count as controllers, including when a
USB root-hub instance embeds the same PCI id.

The install start sends the binding state, `/list` (the plan's EHCI label,
the install line and the log's offered/ticked state), and `/ehci /yes
/nopause /log`. After a cold start the leg reads the controller on
`rdcuehci`, the companions on Windows' drivers, a stick written and
compared, and the keyboard and mouse beneath a companion in the device
tree; the keyboard types the rig's token. The stick is unplugged and
plugged again over QMP and written and compared again. The EHCI is
disabled and enabled with `RDCUDEV` on NT, including 2000, and `E0CM` on
98 SE and ME; each change's output and exit code are sent, followed by
the tree and bindings, and another stick comparison after enable. On the
isolated controller, QMP `info usb` and the guest physical BAR 0 read of
port 3's PORTSC go to `ehci-<boot>-before-enable.txt` and
`ehci-<boot>-after-enable.txt`. The files report an unread register or
a missed before-enable window when observed.
Then `/noehci /yes` must refuse, exit 1, with question 1720's line.
The watchers finish recognised PnP dialogs before `/uninstall /yes`.
NT also waits for the PnP queue and sends that result on COM1. If the
uninstaller itself times out waiting for pending installs (exit 4 and
the pending-install log message), NT powers off and starts cold for one
uninstall retry. The console output, installer log and exit code of
each attempt have separate tags (`uninstall` and `uninstall-retry`).
Only exit 0 or 3 from the final attempt schedules the restart and final
inventory. A blocked uninstall sends a diagnostic inventory under
`uninstall-blocked` and leaves the final checks unread. The final
EHCI must have no driver of ours and each companion must retain its
original driver. On the isolated controller the HID steps are omitted:
there is no companion to serve full-speed HID.

The refusal legs use an existing EHCI stack. They send the state,
`/list`, `/ehci /yes` (exit 1 and the line naming Windows' driver or
NUSB's USB 2.0 driver), and the state again. The bindings and file/INF
inventories must be unchanged; no EHCI installation call may be logged.

```text
python tests\guests\installer\inst_run.py --guest 2000 --base <2000-SP4-image> --package <ehci-package> --bin <tools> --work <work> --port <port> --ehci-refuse
python tests\guests\installer\inst_run.py --guest xp --base <XP-SP3-image> --package <ehci-package> --bin <tools> --work <work> --port <port> --ehci-refuse
python tests\guests\installer\ehcibox_9x.py --guest 98se --base <98-SE-NUSB-USB2-image> --package <ehci-package> --e0cm <E0CM.EXE> --cdrom <98-SE-CD> --work <work> --port <port> --ehci-refuse
```

`--ehci-alone` also applies to each refusal command. ME has no Windows
EHCI stack and is not a refusal profile. The refusal inventory compares
names and the NT snapshot's file sizes, bindings and registry values;
it does not hash every existing guest system file and cannot detect an
in-place write preserving those observations.

Acting NT legs use the SP3 and XP first-release machine profiles from
`tests/guests/ehci/run_ehci.py`: 2000 uses `pc,acpi=off`, a Pentium III
without APIC and 512 MB; XP uses `pc`, one Pentium III and 1024 MB.
Acting NT set-up tries both keyboard layouts and medium letters D, E
and F. The layout that receives `R SETUP OK` on COM1 is used for the
rest of the leg. On 2000 the rig records the base's known `msgina.dll`
failure screen and presses Enter for Restart when it recognises that
dialog. A set-up start that does not log on or say `SETUP OK` is tried
from cold again, up to `--starts 16` by default, with separate serial logs.
Each of the six letter/layout attempts can wait 120 seconds for COM1.
Including opening Run, typing the command and pressing Enter, the search
can take about 13 minutes per start. A 150-minute job limit
assumes the set-up is found early. To allow all 16 starts, budget about
208 minutes for the searches, plus time for booting and the rest of the
reading. Other installer modes, including refusal legs, keep their
existing profiles. The 9x set-up answers the optional hardware restart
No. ME takes one additional cold start for enumeration before
the binding reading. An acting 98 SE leg takes that start if the EHCI
PCI devnode is absent.

Both runners put `ehcibox_checks` and `ehcibox_verdict` in `result.json`.
Storage writes, subsequent comparisons and host readbacks are retained
separately in `storage_checks`; they do not gate the EHCI verdict. The
stick's initial High-Speed read remains required. A known unbound stick
(problem 28) with no storage front end is reported as
`stick not read: no storage driver`, leaving that read owed (`NOT READ`).
Exit 1 means END was not reached. An ended XP first-boot reading exits 2
if it recorded an install exit other than 0 or 3. After those checks, an XP
boot artifact collection error exits 4. Exit 2 also means an ended reading
with a failed or unread check, including a missing first-boot controller
snapshot. Exit 0 means the reading ended and its checks passed. Empty or
missing logs, missing COM1 block boundaries, repeated blocks and unknown
bindings never pass. Missing readbacks remain unread storage observations.
The three written stick files are also read back and compared by SHA-256
on the host. To judge a saved reading
again, using the same mode and topology switches as its runner:

```text
python tests\guests\installer\ehcibox_eval.py --reading <reading-folder> --family nt
python tests\guests\installer\ehcibox_eval.py --reading <reading-folder> --family 9x --ehci-refuse --ehci-alone
python tests\guests\installer\test_ehcibox_eval.py
```

These legs do not cover the window's Components page visually, a service
pack installed over this project's driver and its handback, suspend and
resume, controller removal/rescan, both possible controller load orders,
low-speed devices, hubs or transaction translators, or real hardware.
The release default is value 2 (design record 0002, section 8.15).
Task 24.10-R tracks the guest reading of the release-default package
and its Components page.

## The upgrade

The upgrade from xHCI98 (design record 0002, section 6.9, items 1 and 2; design record 0056). `--upgrade` (XP and later: the leg reads with `reg.exe` and `sc.exe`, which 2000 lacks) names xHCI98's release folder (`INSTALL.BAT` at its top), which goes on the medium as `X98`. Phase 1 installs xHCI98 by its own console install (`INSTALL.BAT /console /yes /nopause`), as reading E0 did (`docs/testing/e0-xhci98-3.6.0.0-baseline.md`); on 64-bit Windows xHCI98's test certificate is added to the Root and TrustedPublisher stores first. Then a restart. From the next start on, the keyboard and the stick are there from power-on: on the command line on 2000 to 10, and plugged over QMP 10 s after power-on on 98 SE and ME, as the matrix does on those systems. This way stage 1 keeps them as devices beneath the controller, and the finishing program's check, which runs before the logon, finds them again. Phase 2 reads the controller on xHCI98, types on the keyboard and writes and compares a file on the stick, then runs the script installer with `/upgrade /yes` and reads what stage 1 left (`:up`, `U9UP.BAT`): the journal's head, the result, the boot marker, the trigger (the service `rdcufin`, or the `RunServices` value on 98 SE and ME), the controllers' bindings, the helpers' starts, xHCI98's Tree's value at login and its uninstall entry. Then a restart. Up to five starts after that each read the same, with the finishing program's lines in `C:\RDCUINST.LOG`, the controller and its root hub, and at the first and the last the keyboard and the stick. The reading ends once the trigger is gone or after the fifth start. `--upgrade-how noswitch` runs the script installer with `/yes` alone, which is to stop with exit 5 before any change; the reading after it is compared with the one before. `--upgrade-how ref` runs xHCI98's own uninstall instead, then this package's install, then a reading at the next start: this is the end state's reference. `--upgrade-expect 1131` judges a build of task 11.31 alone: the journal stays `checked`, and after three charged attempts the spent result is written and the trigger removed. `1132` (the default for both `inst_run.py --upgrade-expect` and `upg_9x.py --expect`, with `1131` still selectable) judges a build with task 11.32: the journal ends and the trigger is removed. The rig exits 0 when the reading ended and every check passed, 2 when a check failed or was not read, and 1 when the reading did not end; `result.json` holds `upgrade_checks` and `upgrade_verdict`.

**With xHCI98's Thunderbolt part** (design record 0056, section 8; questions 1340 to 1343). `--upgrade-tb` (`upg_9x.py --tb`) installs xHCI98 with `INSTALL.BAT /console /thunderbolt /yes /nopause` (the medium's `X98TB.TXT`), from a package of `make_pkg.py --cm`, which the driver refuses to go without: a package with no connection manager replaces none of xHCI98's Thunderbolt part, and the upgrade would stop, exit 5 (question 1296). On XP and later each reading then also sends every device's and critical device entry's filter lists (`RDCUDEV filters`, read through the device installer as stage 1's sweep reads them), and every reading there, with or without the switch, sends the starts of `xhcicm`, `xhcimark`, `xhcipfw` and `xhcipff`, whether each one's key is there (absent only where `reg.exe` says so; any other failure sent as unreadable), and `xhcimark`'s state. On 98 SE and ME, which have no filter sweep and no mark service (design record 0056, section 8.3), each reading sends XHCIPFW.VXD's `StaticVxD` instead. `--upgrade-mark` (which implies `--upgrade-tb`) puts QEMU's `pci-bridge` at 00:09.0 in every start and, at phase 2's start, before any reading, plants two marks naming `xhcicm`: the bridge's `LowerFilters` (`RDCUDEV setfilt`, by the device installer, as the `Enum` keys are not the administrators' to write) and a critical device entry of the test's own, `rdcutest#plant`, whose `LowerFilters` names `e0keep` and then `xhcicm` (`reg add`). `upg_eval.py`'s `tb_checks` holds the upgrade to the record and the installer's source: the console's line that the support is installed without asking (`tb_question`); each of `xhcimark`, `xhcipfw` and `xhcipff` there before set to start 4 and its change logged, one not there left so (`inst_upg_mark_steps`, `inst_upg_tail_steps`; `UPG_R_SET` skips a value that is not there); the mark service's stop logged and the service stopped (state 1); every list that named `xhcicm`, `xhcipfw` or `xhcipff` before logged as changed and holding after the run each other name in its order, with nothing between them but this project's own names (the `rdcu` prefix), which the install's own steps add later in the run (questions 1298, 1343); a list of another type, on which stage 1 stops, keeps a listing from being whole; no list naming one after the run nor at the first start after it, each listing read whole; the finish's `upgrade: check passed`; with `--upgrade-expect 1132`, the keys of the services stage 2 removes gone by the last start; on 98 SE and ME `StaticVxD` there before, its change logged, and gone after. With `--upgrade-mark` both marks are to be read before the upgrade and `e0keep` kept after it. Not judged: whether XHCIPFW.VXD is loaded after the restart, and the host interfaces on `xhcicm`, which QEMU has none of (they need usb4-emu, roadmap question 27). The rollback by the test knob `RDCUTESTX98` and the 7 x64 leg are not runnable (question 1342).

```
python tests\guests\installer\inst_run.py --guest xp --base <image> --package <package> --bin <tools> --work <work> --port <port> --upgrade <xHCI98 folder>
python tests\guests\installer\upg_9x.py --guest 98se --base <image> --package <package> --x98 <xHCI98 folder> --e0cm <E0CM.EXE> --cdrom <98 SE CD> --work <work> --port <port>
```

## Running it

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
python tests\guests\installer\inst_nt.py --guest 2000 --base <image> --package <package> --bin <tools> --work <work> --port <port> --bare-setup
python tests\guests\detect\detect_9x.py new --guest 98se --base <image> --bin <tools> --work <work>
python tests\guests\installer\inst_w95.py selftest --pkg <package> --boot <boot floppy> --winwdm <WINWDM.386> --winwdm-version <its kit's version> --work <work>
python tests\guests\installer\inst_w95.py leg r11 --base <image> --boot <boot floppy> --pkg <package> --winwdm <WINWDM.386> --winwdm-version <its kit's version> --run <work> --qemu <qemu-system-i386> --port <port>
python tests\guests\installer\inst_ntw.py selftest --pkg <package> --wwdm-setup <rdc-winwdm DESKTOP\SETUP.EXE> --work <work>
python tests\guests\installer\inst_ntw.py leg j1 --base <NT 4.0 SP1 image> --pkg <package> --wwdm-setup <rdc-winwdm DESKTOP\SETUP.EXE> --run <work> --qemu <qemu-system-i386> --port <port>
```

For the NT 3.5 (j3) and NT 3.1 (j4) legs in `inst_ntwin31.py`, build the
registry reader with `RDCU_MSVC6` set to the MSVC 6.0 kit folder. Run the
host test and copy `REGDMP31.EXE` to the guest package's `tools\rdcuinst`
folder before starting either mode.

```cmd
tests\guests\installer\build_regdmp31.cmd out\regdmp31
python -B tests\guests\installer\test_regdmp31.py out\regdmp31\REGDMP31.EXE
python -B tests\guests\installer\inst_ntwin31.py selftest --work out\ntwin31-selftest
```

`inst_ntcls.py` (task 25.5-R) runs one of those legs with the machine widened: a mouse and a stick (an 8 MB disk with one FAT16 partition holding `STICK.TAG`) beside the xHCI controller and keyboard, a longer wait before the host's tree is read, and checks added to the leg's own: the keyboard and the mouse each a started node of `rdcuhdu`, the stick a started node of `rdcumsc`, and `STICK.TAG` read by the guest from the stick's drive letter. Its first argument is the leg's script (`inst_ntw.py` for NT 4.0; `inst_ntwin.py` with `--no-window --keys 6 --regdmp31` for NT 3.51; `inst_ntwin31.py` with `--mode console` for NT 3.5 and NT 3.1: the window modes replace the batch this wrapper changes), the rest are that script's own arguments. `inst_ntset.py` (task 19.4-R) takes the same arguments and runs on NT 4.0 and NT 3.51:

```cmd
python tests\guests\installer\inst_ntcls.py inst_ntw.py leg j1 --base <NT 4.0 SP1 image> --pkg <package> --wwdm-setup <rdc-winwdm DESKTOP\SETUP.EXE> --run <work> --qemu <qemu-system-i386>
```

`inst_ntfilt.py` (hosted hidusbf lower filter, optionally with a fast polling mode), `inst_ntprn.py` (a spooler job to a simulated USB printer) and the settings runs of `inst_ntset.py` (task 19.1-R) take the same arguments as `inst_ntcls.py`; their environment variables are named in each file's header. `test_nt_judges_mutation.py` is their mutation self-test: given a retained passing run folder for each judge (`--set`, `--dbg`, `--filt`, `--plain`, `--fpf3`, `--fpf4`, `--prn`) it checks that the judge passes the folder as it is and then fails each of a list of mutated copies, each on the one check named by its exact id (restart lines removed, a slot changed to 7F, debug logs deleted or emptied, `fallbacks` or `opened` changed, the snapshot emptied or padded, the registry `HardwareIds` changed, the printer trace removed, altered or from another run), and exits 1 when any case is not as expected. The printer run's raw device trace is kept in its run folder as `printer-trace.jsonl`; its job carries a per-run nonce in the first bytes, so another run's trace cannot match.

`inst_ntgate.py` (tasks 17.1-R, 18.4-R, 19.6-R and 25.3-R, NT 4.0 only) takes a case and the `inst_ntw.py` arguments of leg `j1` (`python inst_ntgate.py CASE leg j1 ...`): `ser` (a CDC ACM adapter, QEMU model `usb-userial` of the combined build with `kind=acm`; judged by the host's tree, `SERIALCOMM` and the text the guest wrote to the port), `topo` (a High-Speed and a SuperSpeed hub with a stick behind each, a SuperSpeed stick and a SuperSpeed UAS drive on the root hub: nodes, tags, a file compared in the guest and found on the device's image, the model's speeds and UAS trace, and the shutdown's last screen), `ehci` (ICH9's EHCI, a hub and a stick) and `usbd` (the USBD exports install matrix with another maker's `usbd.sys`, `RDCU_FOREIGN_USBD`). It needs the `rel1w` QEMU build (the stock build has no `usb-userial`, `usb-hub3` or `usb-uas-storejet`). The shutdown box is compared by pixel hash with the box read once on NT 4.0 SP1 at 640 by 480.

`<tools>` is the folder `tests\guests\detect\build-rddet.cmd`, `tests\guests\rdcu-nt\build-rdcudev.cmd` and `tests\guests\build-e0cm.cmd` built into. For 98 SE, after `new`, the package is copied into the reading's `medium` folder as `PKG`, `guest\IRUN9.BAT` beside it, and 98 SE's own files (its cabinets extracted) as a folder the setup source path names (`tests/guests/detect/README.md`); then one start that sets the source path and one with the controllers:

```
python tests\guests\detect\detect_9x.py boot --dir <work>\98se --tag s0 --set none --port <port> --run "D:\RDDO.BAT D src regedit /s D:\SRCD98.REG"
python tests\guests\detect\detect_9x.py boot --dir <work>\98se --tag b1 --set all --stick --port <port> --copy-dir D:\W98 --copy-dir D:\W98 --question alt-n --quiet 240 --wait-run 900 --run "D:\RDRUN9.BAT D b1own" --run "D:\IRUN9.BAT D"
```

The base images are only read: each reading runs on a qcow2 overlay. QEMU's processes are started and ended by the drivers; `pids.txt` in a reading's folder lists each one.

## The Thunderbolt and USB4 readings

Design record 0002, section 9.4 (roadmap task 11.3) and design record 0032, section 11.3 (E1 and E2; tasks 10.1 and 10.2). QEMU has no Thunderbolt or USB4 controller, so each reading is the installer with the box ticked by `/thunderbolt` on a machine with none found. The package is `make_pkg.py --cm`'s for 98 SE, ME and the 32-bit NT systems; on 64-bit Windows it is a whole build's package with `nt-x64\cm\` signed by `scripts/sign-test.ps1` (its catalogs), since `make_pkg.py` puts no `cm\` in `nt-x64\`. On 2000 to 10 the machine also has QEMU's `pci-bridge` at 00:09.0 (`PCI\VEN_1B36&DEV_0001`), the emulator's tunnel port that `rdcucmf.inf` has a model line for, so that the filter's install on a bridge is read; on 98 SE and ME the filter INF is not installed (its head) and no bridge is added.

```
python tests\guests\installer\inst_run.py --guest xp --base <image> --package <package> --bin <tools> --work <work> --port <port> --tb pkg
python tests\guests\installer\inst_run.py --guest xp --base <image> --package <package> --bin <tools> --work <work> --port <port> --tb install [--tbnet]
python tests\guests\installer\tb_9x.py --guest 98se --base <image> --package <package> --e0cm <E0CM.EXE> --work <work> --port <port> --tb pkg|install [--tbnet] [--cdrom <CD>]
```

| Mode | What the guest runs | What `tb_eval.py` holds it to |
|---|---|---|
| `--tb pkg` | `/list /thunderbolt` on the medium's package; then copies of it in `C:\TBV`: without the family's `cm\RDCUPFW.SYS` (`RDCUPFW.VXD` on 98 SE and ME; none on 64-bit Windows, whose folder has no XHCIPFW file), without `tools\rdcumark\`, without the family's `cm\` (NT), each run as `/yes /thunderbolt`; on 98 SE and ME the copy without `cm\` is read by `/list /thunderbolt`, since those systems run no mark service and nothing refuses it (question 1280); the Thunderbolt parts and the device tree after | The whole package: exit 0, no "has no Thunderbolt / USB4 driver" line, the switch's line. Each copy: exit 1 and `rdcu_inst_parts.c`'s refusal word for word with the missing or unexpected file's path (the mark service `RDCUMARK.EXE`, on 64-bit Windows `RDCUMK64.EXE`); on 98 SE and ME without `cm\`: exit 0 and the note that the run goes on without the connection manager. After: no `rdcucm` service, no install folder, no device with a new problem code. E7: the whole run's `/list` names every part the system takes (the Thunderbolt support, the bus driver's INF, the bridge filter on NT, XHCIPFW's line where the system takes it) |
| `--tb install` | Phase 1: the device tree and the Thunderbolt parts before, `/yes /thunderbolt` (with `--tbnet` also `/tbnet`, and first `/list /thunderbolt` without and with `/tbnet`), the setup log's new lines, the parts after; switched off. Phase 2, after a cold start: the parts, the same install again (the update), the parts, the uninstall (`/uninstall /yes`); a restart. Phase 3: the parts; END | The install: exit 0 or 3, the switch's line, "No Thunderbolt / USB4 controller found.", the log's `thunderbolt:` line with present 0 and include 1; XHCIPFW chosen (`rdcupfw: chosen 1`) where `inst_pfw_sys` shows its box and not offered where it does not (64-bit Windows, 10 before version 2004); on NT `rdcucm.inf` staged ("Staged rdcucm.inf as oemN.inf.") and that INF there, on 98 SE and ME `rdcucm.inf` in the folder the run names. After the cold start: XHCIPFW's service (`rdcupfw` on 2000, XP and the 32-bit Vista and 7; `rdcupff` on the 32-bit 8, 8.1 and 10 from version 2004) or, on 98 SE and ME, its `StaticVxD` value; on NT the bridge bound to `rdcucmf.inf` (`InfSection` `CmF.Dev...`), started, problem 0; the mark service as the run's end decided it (`mark service: end-of-run action`, held to `inst_mk_end_action` with the `rdcucm` service read after the run), running where installed; no device with a new problem code. The update: exit 0 or 3, `rdcucm.inf` "already staged" as the same INF, no new OEM INF. After the uninstall's restart: the services gone, the staged INFs gone, the bridge back on Windows' own INF, no `rdcucm`, `rdcupf` or `rdcunet` file in `drivers`; on 98 SE and ME the `StaticVxD` value and the files gone. E4: on 98 SE and ME the VxD's values in `Services\VxD\RDCUPFW` show a finished scan with no line written. E5: the mark service runs the program for the architecture, writes no mark with no `\\.\RDCUCM<n>`, keeps its log within `RdcUsbMarkLogBytes`, passes `-selftest`, and after the restart its key and records are gone. E6: the bus driver's rows are the same at the cold start and after the update. E7: the install names no missing connection manager, `/list` names every part, and on NT the local copy holds the x86 helper once (never on 64-bit Windows) |
| `--tb install --tbnet` | As above | Also E2: both `/list` runs exit 0 with no "no network driver" or "incomplete" line, the log's `tbnet:` line include 0 without `/tbnet` and include 1 with it, and the switch's line; and E1: "Thunderbolt networking turned on (RdcUsbCmNet 1)", on NT `rdcunet.inf` staged and its INF there, the setup log's sections that name `rdcunet` with no error line (`#E` on 2000 and XP; `!!!` or a failed exit status on Vista and later), on Vista and later the driver store's `rdcunet` package holding the image the system's section installs (`rdcunet.sys` before 8, `rdcunet6.sys` from 8); on 98 SE and ME `rdcunet.inf` in the install folder and `rdcunet.sys` in `SYSTEM`; after the uninstall's restart the `rdcunet` service gone |

A check with nothing to read (a log not sent, a phase not reached, a section of a log missing, empty or holding a line that is neither a file nor `dir`'s "File Not Found", a bridge listed without its status or its `InfSection`, the registry reader on 98 SE and ME leaving no file) counts as not passed: nothing unread is taken as removed. `make_pkg.py --cm --tbnet` adds `cm\tbnet\` to `98-me\` and `nt-x86\` for the networking readings. The record `result.json` holds each check and the verdict; the program exits 0 when the reading ended and every check passed, 2 when it ended and one did not, 1 when it did not end. Under usb4-emu, with a controller found (the box ticked by default), and on a linked pair (design record 0032, section 11.4) nothing here is written yet.

With `--native-restore`, use a Windows 8 or later base with in-box USBXHCI, a release package, and the RDCUDEV tools. The rig reads the original binding, installs with /xhci, reads the RDC binding after restart, uninstalls and reads the restored binding after a second restart. It requires the same controller instance, a restoration record in the installer log, and a USB stick write and read verified in the guest and on the host.

The `--missing-restore-source` leg publishes the guest-only OTHERHC.INF on a disposable Windows 10 x86 base that accepts unsigned fixture packages. Its service names the inbox null.sys and copies no binary. The reading checks that the package actually bound before takeover. Once the controller is running on RDC, the rig removes only the former controller package with PnPUtil and checks that its published INF is absent. It requires the uninstall to diagnose the missing INF and report the resulting state, and checks the same takeover record after uninstall and restart. The final controller must be on USBXHCI or left without a working restored driver.

`--guest 1064pc --manual-rollback` uses the English Windows 10 x64
image and an unmodified signed RDC package. It opens Device Manager
and drives Have Disk and Roll Back Driver through the visible controls.
The fixture judges the same controller after each restart, reads the
active OEM and inbox INF paths and checks fresh USB stick I/O after
rollback. It also keeps both wizard transcripts and the controller logs.

## Console refusal on Windows 98 SE and Windows 2000

For task 11.30-R, prepare a guest-only x86 console build from a scratch
copy. In the scoped refusal block of rdcuinst.c, initialize the message
to "This system is supported from release 2" in place of the
inst_eng_scope_refusal call. Build only the 98-up console.
The build keeps the guest's actual console handles and process probes.
Run the guest copy without a package attached.

On each guest, double-click the console image in Explorer. Save a
screenshot of the refusal and Enter prompt before pressing Enter.
Run the following batch beside the test image in an open command
interpreter, with all three streams attached to the console.

~~~bat
@echo off
RDCUINST.EXE
if errorlevel 2 goto other
if not errorlevel 1 goto other
echo REFUSAL RETURNED 1
goto end
:other
echo REFUSAL RETURNED AN UNEXPECTED CODE
:end
~~~

Save a screenshot showing the refusal and completion marker without
pressing Enter. Keep the guest version, build commit, test image hash
and both screenshots with the reading.

## Windows 95 compatibility mode refusal

For task 11.30-R, use the unmodified 98-up package on disposable XP and
either Windows 7 or Windows 10 guests. In the Compatibility tab of
each executable's properties, set Windows 95 compatibility mode for
SETUP.EXE, RDCUINST.EXE, RDCUWIZ.EXE and RDCUSCR.EXE separately. Launch
each image directly from the guest. Use an open command interpreter
and wait for the process when recording the exit code of a windowed
image. Also run RDCUSCR.EXE /selftest with the same setting and record
that it gives the same refusal and exit code before the selftest.

For each launch, record the setting, the refusal "Turn off compatibility
mode for Setup and run it again.", exit code 1, and whether a log,
wizard page or package change appeared. Keep the guest version, image
hashes, refusal screenshots or console output and exit codes with the
reading.

## G3 X27.5 Intel port switch on XP SP3

Run inst_run.py with --guest xp and --psw fresh or --psw update. Use
a clean XP SP3 base, an installer package with RELEASE drivers and a
matching USB Tree, and G3 QEMU. The stick starts on connector 1 of the
ICH9 EHCI. The Intel 8086:1E31 xHCI shares the connector through the
model's port mux.

- Fresh reads the machine-wide value absent, runs the installer and
  requires Results before the successful write of 1 in the installer log.
  After restart
  it reads the value, the driver route, the live stick and the model's
  connector owner. It writes and reads the stick and compares the
  written file's SHA-256 from the host.
- Update seeds a machine-wide DWORD 0 before an initial install, takes
  a restart, verifies the zero and runs the installer again. It reads
  0 immediately after the update and again after restart. The stick
  stays with the EHCI throughout the recorded starts.

The result keeps the checks, USB and qtree snapshots and mux routes.
The physical connector stays represented by its EHCI qdev parent even
when the model routes it to the xHCI. The mux trace identifies the
live owner. Each leg has a 60 min queue budget.
Run python -B tests/guests/installer/test_psw.py for the offline fixtures.
