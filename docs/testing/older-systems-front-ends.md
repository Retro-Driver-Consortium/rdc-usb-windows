# The one x86 installer's front ends on Windows 95 and NT 3.1 to 4.0 (task 11.15-R)

What was read: whether the one existing x86 installer, built in the full release scope (the scope that carries the `winwdm` family, design record 0227), starts on Windows 95 (first release and OSR2) and on Windows NT 3.1, 3.5, 3.51 and 4.0, so that no separate installer build is needed for them (roadmap task 11.15; design records 0057, 0065 and 0227). Every reading is an emulator reading, in QEMU, and is single (one reading per build) unless it says otherwise. Nothing was read on a real machine. In the first readings no installer install or uninstall was run: every program was started with a list-only switch, with no switch, or answered by the helper's default button on a window, the plan output was read, and no Install page was reached. Later sections record installs through the windows on the merged tip. The rig did register rdc-winwdm in each guest (below), which is a change to the guest's overlay.

## Answer

The changes below are stated in [design record 0232](../design/0232-older-systems-front-end-start.md), which also puts the open question on the Tree (Q2150).

**Not yet "no separate build needed": one build serves every system listed, once five defects found by these readings are corrected, and two readings are still open.** Of the six systems:

- Windows 95 (first release, OSR2) and NT 4.0 SP1: the five x86 programs and the Tree start; the plan prints; the window shows its Welcome page. On Windows 95 the window then refuses to install and says so (design record 0227: the Setup window is not offered there).
- NT 3.51: the same as NT 4.0, after the corrections below.
- NT 3.5 and NT 3.1: the console programs `RDCUINST.EXE` and `RDCUSCR.EXE` print the plan; `SETUP.EXE` starts the console in the window's place after the last correction (read on NT 3.1 and NT 3.5, see the table); the window `RDCUWIZ.EXE` is not designed to load there (on NT 3.1 the loader refuses its 4.0 image; on NT 3.5 it ran 40 to 60 seconds with no window and the run did not end, see below), and the Tree refuses its window with its own text on NT 3.5 and is refused by the loader on NT 3.1 (open item 1).
- NT 3.1 refuses every x86 image that declares subsystem version 4.0 (error 193, "not a valid Windows NT application"): the console programs and `SETUP.EXE` are linked at 3.10 in the full scope (below). The 98-up release scope keeps 4.0 and is unchanged.

The defects the readings found, each corrected on this branch with a host check, and each read again in a guest where the table says so:

1. **NT 3.1 loader and subsystem 4.0.** Control images (one object linked twice, `/SUBSYSTEM:CONSOLE,3.10` and `4.0`, and 3.10 with OS version 4.0): NT 3.1 ran the 3.10 image and the 3.10 image with OS version 4.0 (exit 7) and refused the 4.0 image (error 193); NT 3.5 ran all three. So only the subsystem version matters on NT 3.1. Before the link change, diagnostic copies of the programs with the subsystem field of their PE header set to 3.10 (copies made only for this reading, never shipped or tested as a deliverable) were run on NT 3.1 to learn whether anything else stopped them: the console programs ran to their plan; the finisher and the window then stopped on missing imports (`GetShortPathNameA` in KERNEL32, `GetSysColorBrush` in USER32), which NT 3.1 lacks and the window is not designed to load against. In the full scope `SETUP.EXE`, `RDCUINST.EXE` and `RDCUSCR.EXE` now link at 3.10; `RDCUWIZ.EXE`, `RDCUFIN.EXE` and the Tree stay at 4.0 (Windows 95 treats an image below 4.0 as an older program, design record 0057, section 13). `scripts/check-imports.ps1` holds the full scope to 3.10 for those three and both scopes to 4.0 for the others. This is the earlier-known refusal (`docs/testing/nt31-msvc6-nt4ddk-load.md`; design record 0115) read on the installer itself.
2. **The wizard's property sheets and old COMCTL32.** `RDCUWIZ.EXE` exited with status 1 at once, with no window and no message, on NT 4.0 SP1 and NT 3.51. A probe on both: `PropertySheetA` returned -1 for a header with `dwSize` 52 (`sizeof(PROPSHEETHEADERA)` with MSVC 6.0's headers, `_WIN32_IE` 0x0400), and ran for 40 (`PROPSHEETHEADERA_V1_SIZE`); `CreatePropertySheetPageA` took both page sizes. The wizard now uses the V1 sizes for every sheet and page; `tests/host/check_wizard_sheet_sizes.ps1` rejects a plain `sizeof` there.
3. **Named objects with `Global\` below Windows 2000.** The window's log on NT 4.0 and NT 3.51 said `run guard: 3 (got -1, owner 0, error 3)` and "Setup's lock Global\RdcuSetupRun could not be taken (error 3)" (error 3 is `ERROR_PATH_NOT_FOUND`: NT 3.x and 4.0 without Terminal Server have no `Global\` name space), which greyed Next on the Welcome page and, because the engine's run guard comes before every run, would stop the console's install on those systems. A pure helper `inst_obj_name` now gives the plain name below NT 5 for the run guard, the maintenance, mark, Thunderbolt-ask and pfw objects, the tray's quit event and the xHCI98 tray's quit event; host cases cover NT 3.1, 3.51, 4.0, 2000 to 7 and non-NT.
4. **`SETUP.EXE` on NT 3.x.** (a) `MessageBoxA` with `MB_TOPMOST` returns 0 at once with error 1004 on NT 3.1 (a probe: the other flag forms return 1), so every refusal of `SETUP.EXE` was lost there; the dialog is retried without `MB_TOPMOST` and `MB_SETFOREGROUND`. (b) On NT 3.51 `ShellExecuteExA` returns FALSE with error 3 for every form tried (a probe), so `SETUP.EXE` exited 1; NT 3.51 now starts the window with `CreateProcessA`. (c) On NT 3.1 and NT 3.5 the console started in the window's place failed with "could not be started (error 2)": `CreateProcessA` took a quoted program path from the command line with no application name; the path is now passed as the application name too.
5. **Windows 95 named "Windows 98 SE".** The Welcome page said "Windows 98 SE (4.0.950)" and "(4.0.1111 B)". `inst_os_name` now returns "Windows 95" for non-NT 4.0 (display only; every caller was checked).

Open items (not corrected here, so not ticked):

1. **The Tree on NT 3.5 and NT 3.1.** On NT 3.5 `RDCUTR32.EXE` starts and refuses its window by design (design record 0065): it prints "The RDC USB Tree's window needs Windows NT 3.51 or later. /report <file> writes the report on this computer." and exits 1 (read, the program's own text). NT 3.1 refuses the stock 4.0 image (error 193); a diagnostic copy with its header set to 3.10, never shipped and made only to learn whether anything else stops it, printed the same text and exited 1. Not read: `/report` on NT 3.5 and NT 3.1, and the question whether the Tree is to be a second image at 3.10 for NT 3.1 (design record 0065, question 1655), which these readings put again: the stock image does not load there.
2. **The window's pages after Welcome.** The window stops at Welcome on every system here (below); a page beyond it was not read.

## What was run, and on what

| Part | Identified by |
|---|---|
| Build host and kits | the repository's build kits under the lane's scratch: MSVC 6.0 (`VC98\BIN\CL.EXE` SHA-256 prefix `1bf99f206271ecdb`), the Windows 98 DDK and Open Watcom for the Win16 helper; `scripts/build-installer.ps1 -ReleaseScope full`, x86 programs, with the rdc-usb-core checkout `2948aa8a` |
| Builds read | the branch's commits `f5fc3dadf` (subsystem and sheet sizes), `a78be9df4` (Windows 95 name), `5b2f63b90` (object names), `65ef11054` (SETUP.EXE dialog and NT 3.51 start) and `6accf8c92` (SETUP.EXE application name) and `28f59e4c4` (the tail forwarded to the window on NT 3.51, the per-directory subsystem rule). The table says which build each reading used; the programs other than `SETUP.EXE` of the last two builds differ only in build stamps |
| The final package's programs (build of `28f59e4c4`) | `SETUP.EXE` `6b1c15b332670a7fcf79f302214e8e51b3ba17356faa824ab47648f7540b0b9e`, `RDCUINST.EXE` `c891ca8302b8df2e07ad2772b3cd5b2c6a434c24b63fbf656661ad64f043f535`, `RDCUSCR.EXE` `1745fb00c6555f292b39d35aad619505f6d1f124035b6f92f20cee5cfd533bee`, `RDCUFIN.EXE` `4669d9a9b04040b07241972c6599a499b1f9f78553894b0911d2e02c0efef3ee`, `RDCUWIZ.EXE` `d56b00b7f0139e2a0e679f4df18118b90940a6bfc5c57f529e47f61c619a411f`, Tree `RDCUTR32.EXE` `c1081077327ff6b63f88ec2ee8fea017e5d64b251d363457f5682396a5276ea2` (built here with `scripts/build-tree.ps1 -Arch x86` from the branch at `5b2f63b90`, whose sources the Tree shares with the tip; the 0.1.2.0 archive's Tree was not used) |
| Package payload | not built at this tip: the installer-only build carries no drivers. The `winwdm\` folder is a finished earlier build's, taken from an earlier core-finishing whole build's `out\pkg\release\winwdm` (32 files, the hosted xHCI, EHCI, connection-manager, HID, storage, serial and printer sets and their INFs, `RDCUPFW.VXD`, `rdcupg.dll`, audio files), so the plan lists real file names; for the readings on Windows 95 `RDCUPFW.VXD` was removed because its release stamp differs from the programs' (the installer refuses it: "from another release"). The readings say what the programs make of this folder, not whether those drivers match this branch |
| rdc-winwdm | a dev-based whole build, `WDMHOST.SYS` `d3eb2aa87a71bbe5f194a64f0606235edbdb38cf27229c088dfccf7246927f6a`, `HOSTCTL.EXE` `bbb25d146ef709fd654fb9761e767da4a27f87ffa13c6f89edd6cdf8eba54cde`, `WINWDM.386` `ac79ffa5a3449afd1de385e388a78ef168d34cab64c6f9870ce31caccd26b6b6` |
| Guests | the repository's installed bases: Windows NT 3.10.528, NT 3.50.807, NT 3.51.1057, NT 4.0.1381 SP1, Windows 95 4.00.950 and OSR2 4.00.1111 B, each as a copy-on-write overlay of its base, QEMU `qemu-system-i386` |
| Rig | `tests/guests/startprog/run_prog.py` and the helper `rdcumsg.exe` (SHA-256 `028525b179dafe1c1199e759838474b5a11f9833685a0bb8b675c8f298f8bb4b`; it imports only what NT 3.1 and Windows 95 export): the package is the guest's second disk, the programs are started from a batch file on a floppy by the helper, which writes every window that appears with its texts and buttons, the exit status or the error `CreateProcess` gave, and what the program printed |

How rdc-winwdm was installed before each start, without a restart: on NT, `HOSTCTL host register` from the floppy (it copies `WDMHOST.SYS` to `System32\drivers` and makes the `WDMHOST` service), so the installer's check finds the service and its file; on Windows 95 `WINWDM.386` copied to `C:\WINDOWS\WINWDM` and `StaticVxD` of `Services\VxD\WDMKIT` written (the first release through `regedit /s` from the batch file, the real-mode `REGEDIT` of that release refusing the DOS 7.1 boot floppy). rdc-winwdm's host was not started: the installer reads the service and the file, not a running host.

The rig's own changes read with this record: per-program arguments (`FILE|ARGUMENTS`), the rdc-winwdm step (`--ww`), the Startup-folder start for Windows 95's first release, `--keys` (QMP keys sent while the programs run), and `--post` (batch lines before the end, to bring a guest log back). The host cases in `tests/guests/startprog/test_prog.py` cover the arguments, the batch files of the rdc-winwdm step, the Startup route and the post lines, and the check of the registration answer on NT (a failed registration fails the run); `--keys` has no host case, and the Windows 95 registration is not read back by the rig (the program's own text, "rdc-winwdm is installed", is the evidence).

## The readings

The columns are the five x86 programs and the Tree. "plan" means the program printed the installer's plan for the winwdm family (the boxes, the files copied, the hosted drivers, "/list: nothing was changed") and exited 0; the Welcome page is the window's first page (its texts: "RDC USB 3 drivers 0.1.2.0", the Windows line, "Log file: C:\RDCUINST.LOG"). The helper answers a dialog with its default button after 4 seconds, which ends the window; the window's own exit 1 after that is "closed before Install" (design record 0026).

Build of `65ef11054` (or `6accf8c92` for the rows marked so; the last reading on every system, below the table, is of the tip `28f59e4c4`); `RDCUINST.EXE /console /list /nopause`, `RDCUSCR.EXE /list`, `RDCUFIN.EXE` and `SETUP.EXE` with no arguments, `RDCUWIZ.EXE`, Tree:

| System | RDCUINST, RDCUSCR | RDCUFIN | SETUP.EXE | RDCUWIZ.EXE | Tree |
|---|---|---|---|---|---|
| Windows 95 first release (4.00.950) | plan, exit 0 | loads, exit 1 (no arguments) | Welcome page, named "Windows 95 (4.0.950)" | Welcome page | starts, window RdcuTrMain |
| Windows 95 OSR2 (4.00.1111 B) | plan, exit 0 | loads, exit 1 | Welcome page | Welcome page | starts |
| NT 3.1 (3.10.528) | plan, exit 0 (3.10 images) | refused, error 193 (4.0 image) | see the SETUP.EXE rows below | refused, error 193 | refused, error 193 |
| NT 3.5 (3.50.807) | plan, exit 0 | loads, exit 1 | see the SETUP.EXE rows below | `CREATE ok`, then the helper's TIMEOUT: the process ran for the helper's whole time with no window it could list, and in two runs the batch never ended; not read further (a popup is up on this guest, see below) | starts, prints that its window needs NT 3.51 or later, exit 1 (by design, open item 1) |
| NT 3.51 (3.51.1057) | plan, exit 0 | loads, exit 1 | Welcome page | Welcome page | starts |
| NT 4.0 SP1 (4.0.1381) | plan, exit 0 | loads, exit 1 | Welcome page | Welcome page | starts |

`RDCUFIN.EXE` is the finishing helper the window starts with its own arguments; started with none it exits 1 on every system where it loads, which is its answer to missing arguments, not a load failure.

On the NT 3.5 guest a "Service Control Manager: At least one service or driver failed during system startup" popup is up from the first logon in every run, before any program of these readings starts (a property of that base image); it does not stop the console programs, and it hid the window on that system, so what the wizard does on NT 3.5 is not read ("Still owed" below).

SETUP.EXE after the dialog and start corrections (rows marked by their build):

| System | `SETUP.EXE` |
|---|---|
| Windows 95 first release | `6accf8c92`: the Welcome page, "Windows 95 (4.0.950)" |
| Windows 95 OSR2 | `6accf8c92`: the Welcome page, "Windows 95 (4.0.1111 B)" |
| NT 3.1 | `f5fc3dadf` (subsystem corrected): loads, exit 1 with no window or text (the dialog was lost, correction 4a); `65ef11054`: the dialog "The installer's window, d:\tools\rdcuinst\RDCUWIZ.EXE, could not be started (error 2)", exit 1; `6accf8c92`: the console in the window's place, a console window titled `d:\tools\rdcuinst\RDCUINST.EXE`, `SETUP.EXE` exit 0 |
| NT 3.5 | `65ef11054`: the same dialog, exit 1; `6accf8c92`: the console window, exit 0 |
| NT 3.51 | `f5fc3dadf`: exit 1 with no window or text; `65ef11054` and `6accf8c92`: the Welcome page |
| NT 4.0 SP1 | `f5fc3dadf` onward: the Welcome page (before the corrections `SETUP.EXE` started the window, which exited at once, correction 2) |

The tip `28f59e4c4`, read last on all six systems with `RDCUINST.EXE /console /list /nopause`, `RDCUSCR.EXE /list` and `SETUP.EXE` (the package of the final hashes above): the two console programs printed the plan and exited 0 on every system; `SETUP.EXE` showed the Welcome page on NT 3.51, NT 4.0 SP1 and both Windows 95 releases (named "Windows 95") and started the console (a console window titled with the path of `RDCUINST.EXE`, `SETUP.EXE` exit 0) on NT 3.1 and NT 3.5. Single readings.

### The family choice and the refusal texts

- With no rdc-winwdm installed, `RDCUINST.EXE /console /list` in the full scope refuses before any change with design record 0054's text, naming the key it looked for and where rdc-winwdm comes from: on NT 3.1, 3.5 and 3.51 `System\CurrentControlSet\Services\WDMHOST` and "SETUP.EXE in its NT3 folder"; on NT 4.0 `...\WDMHOST` and "its DESKTOP folder"; on Windows 95 `...\Services\VxD\WDMKIT` and "its DESKTOP folder". Exit 1, "No changes were made." Read on all six systems.
- The 98-up release scope's `SETUP.EXE` (built here from the branch at `a78be9df4` for this reading only, so its launch-failure texts are the older ones) shows the dialog "This system is supported from release 2" on NT 4.0, on Windows 95 first release and on OSR2 (the dialog's title "RDC USB Setup", one OK button). On NT 3.51 and NT 3.5 it exited 1 and the helper captured no dialog; NT 3.1 refuses the image (error 193, it declares 4.0). The refusal text on NT 3.1, 3.5 and 3.51 is therefore not read.
- On Windows 95 the full-scope window, started with rdc-winwdm installed, now installs and uninstalls (design record 0232, section 9; read on the first release and OSR2 by tests/guests/installer/inst_w95win.py: Summary, Install, Finish, the restart state, the uninstall and its restart). Earlier it wrote "run INSTALL /console" (design record 0227's "no Setup window on Windows 95").

## What each correction was read with

| Correction | Reading |
|---|---|
| NT 3.1 subsystem | control images (above); then `RDCUINST.EXE` and `RDCUSCR.EXE` of the corrected build on NT 3.1: plan, exit 0 |
| Property sheet sizes | probe on NT 4.0 SP1 and NT 3.51, then the corrected window: Welcome page on NT 3.51, NT 4.0 and both Windows 95 releases |
| `Global\` names | the window's log on NT 4.0 SP1 and NT 3.51 before (error 3) and Welcome with the page's Next the next reading |
| `SETUP.EXE` | the dialog probe on NT 3.1 and NT 3.51; the `ShellExecuteExA` probe on NT 3.51 and NT 4.0; `SETUP.EXE` of the corrected builds, in the rows above |
| Windows 95 name | Welcome page of the first release reads "Windows 95 (4.0.950)"; the OSR2 page was read before the change as "Windows 98 SE (4.0.1111 B)" |

## Which control classes each system can create

A probe program, `tests/guests/startprog/ctlprobe.exe` (console, subsystem 3.10, no C runtime), calls `CreateWindowEx` for each class on a hidden parent, before and after `InitCommonControls` (and `InitCommonControlsEx` where exported), and inserts one item into a TreeView and a ListView. Single emulator readings, one start each, jobs `fe95nt-cp-nt31`, `-nt35`, `-nt351`, `-nt40` and `-osr2`; the system's own answer is in each run's `floppy\O1.TXT`.

| System | COMCTL32 file version | Exports of InitCommonControlsEx / CreatePropertySheetPageA | TreeView, ListView, tab, progress, up-down, toolbar | Status bar, trackbar | ListBox, ComboBox |
|---|---|---|---|---|---|
| NT 3.1 | 3.10.500.1 | no / no | none (error 1407) | none (error 1407) | yes |
| NT 3.5 | 3.50.795.1 | no / no | none (error 1407) | yes | yes |
| NT 3.51 | 3.51.1052.1 | no / yes | yes, an item inserted in each | yes | yes |
| NT 4.0 SP1 | 4.70.1144.1 | yes / yes | yes, an item inserted in each | yes | yes |
| Windows 95 OSR2 | 4.70.0.1146 | yes / yes | yes, an item inserted in each | yes | yes |

So the Tree's window cannot be made with a TreeView on NT 3.1 or NT 3.5, and NT 3.1 has no status bar either (design record 0232, section 8).

## The early-NT Tree image (`RDCUTR31.EXE`) and the normal Tree

Design record 0232, section 8; built from `wt/fe95nt` (`RDCUTR31.EXE` at subsystem and OS version 3.10, `RDCUTR32.EXE` at 4.0), full scope. Single emulator readings, one start each; the helper started each program (`/report a:\trrep.txt`, `/devices`, then no argument for the window, held while screens were taken) on a guest with no USB controller driven by this project and no devices. Jobs `fe95nt-tr31-<system>` and `fe95nt-tr32-<system>`; the helper's reports, the report file and every screen are under `E:\rdc-usb-scratch\fe95nt\tr\results`.

| System | Program | `/report` | `/devices` | Window |
|---|---|---|---|---|
| NT 3.1 | `RDCUTR31.EXE` | exit 0, report written | exit 2, "The device list could not be read." | opened: list box with My Computer, Thunderbolt and USB4, USB, PCI and bridge diagnostics, detail pane, status bar |
| NT 3.5 | `RDCUTR31.EXE` | exit 0, report written ("Windows 3.50") | exit 2, same text | opened as on NT 3.1 |
| NT 3.51 | `RDCUTR31.EXE` | exit 0 | exit 2, same text | opened (list box) |
| NT 3.51 | `RDCUTR32.EXE` | exit 0 | exit 2, same text | opened |
| NT 4.0 SP1 | `RDCUTR31.EXE` | exit 0 | exit 2, same text | opened: the list box, a white detail pane |
| NT 4.0 SP1 | `RDCUTR32.EXE` | exit 0 | exit 2, same text | opened: a TreeView with +/- boxes and dotted lines, a grey detail pane |
| Windows 95 OSR2 | `RDCUTR31.EXE` | exit 0 | exit 2, same text | opened: as on NT 4.0 |
| Windows 95 OSR2 | `RDCUTR32.EXE` | exit 0 | exit 2, same text | opened: as on NT 4.0 |

What this shows: the Tree's window now opens on NT 3.1 and 3.5, with the list box in the place of the TreeView; the early image uses the list box on every system it is run on (it does not look for a TreeView), so on NT 3.51 and later and on Windows 95 the normal image is the one with the TreeView. The detail pane is white in the early image and grey in the normal one, and the tree area differs as above; that is the look change the lower subsystem version (and the list box) brings on NT 4.0 and Windows 95 OSR2. `/devices` exits 2 on all of them because no device list can be read on a guest with no controller driven here; no system was read with a device behind a hosted controller. Not read: navigation (expand, collapse, Enter, the context menu), refresh, Settings, Save Snapshot with the typed folder, and a removal in the early image's window; Windows 98 SE for either image; the packaged `RDCUTR31.EXE` placement; the early image started from a package (it was started from the helper's disk).

## The console's install and the window's install on NT 4.0 and NT 3.51 (task 19.2-R, in part)

Design record 0232, sections 9 and 10. One emulator start pair each (the second start reads the state after a restart), a qemu-xhci with a keyboard, rdc-winwdm's host installed first. The rig is `tests/guests/installer/inst_ntw.py` (the console) and `inst_ntwin.py` (the window, driven by Return presses with a screen before each); the evidence is under `E:\rdc-usb-scratch\fe95nt\j1`, `j2` and `w1` (`results\<job>`).

| Job | System | What ran | Result |
|---|---|---|---|
| `fe95nt-j1-nt40-r6` | NT 4.0 SP1 | rdc-winwdm's desktop setup, then `RDCUINST.EXE /list`, `/yes`, the host started, `/uninstall /yes`, a restart | 41 of 41 checks: the plan, the three images and `usbd.sys` byte for byte, the host's driver keys, the install record and INFs, the host's tree (the controller and its root hub started on `rdcuxhci`, the keyboard behind it), the uninstall's exit 3, nothing left after the restart |
| `fe95nt-w1-nt40-r2` | NT 4.0 SP1 | the same setup, then `RDCUWIZ.EXE` (Welcome, Components, Summary, Install, Finish: "Done. No restart is needed."), then the console's `/uninstall /yes`, a restart | 31 of 31 checks, the same state checks without the `/list` and `/yes` lines |
| `fe95nt-j2-nt351-r4` | NT 3.51 | rdc-winwdm's NT3 kit (its wizard, answered by Return presses; it leaves the host unregistered, so the kit's own `HOSTCTL host register` follows), then the console's `/list`, `/yes`, the host, `/uninstall`, a restart | 26 of 26 checks that need no registry export |
| `fe95nt-w2-nt351-r5` | NT 3.51 | the same, with `RDCUWIZ.EXE` through Summary (the plan), Install and Finish ("Done. No restart is needed.") | 17 of 17 checks that need no registry export |

Single readings. What these do not show, and what is still owed under 19.2-R: the controller legs of the roadmap line (the ICH9 set, OHCI), the stop where rdc-winwdm is missing, the stop for an installed WINUSB, Windows 95 (both releases) and NT 3.1 and 3.5, and the window's Cancel before the apply. NT 3.51's `REGEDIT` has no `/E`, so the NT 3.51 legs export no registry keys and leave unchecked what only an export shows (the host's driver keys, `InstallDir`, the host's service key); the files, the host's tree, the uninstall's exit and the restart state are checked there. The NT 3.51 base took many minutes per page, so the Return presses are spaced 15 to 20 seconds apart.

Rig faults found on the way, all corrected in the rig and none in the installer: the NT3 kit's setup ignores `/S`; NT 4.0's `CMD` has no `copy /y`; NT 4.0 writes a hosted driver's `HardwareIds` as ANSI where NT 5 and later write UTF-16; the connection manager's ids are those of its INF and its INX; NT 3.51 raises a "No Disk" box on an empty drive probed for the medium's tag.

## The console's and the window's install on NT 3.51 and NT 3.5, with registry checks (task 19.2-R, in part)

Merged tip of `wt/fe95nt` with the early dialog host (`RDCUWZ31.EXE`, design record 0232, section 9, route 3), box3, one start pair each. The NT3 kit is the current build of rdc-winwdm's kit (its setup shows its own wizard whatever its switches, so the rig presses Return through it and then registers the host with the kit's own `HOSTCTL host register`); the host image on NT 3.5 is the WDMHOST of winwdm dev 8b4df4b7 (record 0077, the NT 3.5 controller start); registry keys are exported with `REGDMP31.EXE` (NT 3.1 to 3.51's `REGEDIT` has no `/E`), so every registry check is kept. Jobs `fe95nt-fin-<leg>-r5`, evidence under `E:\rdc-usb-scratch\fe95nt\fin\results`.

| Job | System | What ran | Checks |
|---|---|---|---|
| `fe95nt-fin-j2-console-r5` | NT 3.51 | `/list`, `/yes`, the host started with its tree, `/uninstall /yes`, a restart | 41 of 41 |
| `fe95nt-fin-j2-window-r5` | NT 3.51 | `RDCUWIZ.EXE` through Summary, Install and Finish, then the console's uninstall, a restart | 31 of 31 |
| `fe95nt-fin-j3-console-r5` | NT 3.5 | as the NT 3.51 console leg | 41 of 41 |
| `fe95nt-fin-j3-window-r5` | NT 3.5 | `RDCUWZ31.EXE` (started by `SETUP.EXE`'s route, the window brought forward) through Summary, Install and Finish, then the console's uninstall, a restart | 31 of 31 |

Single readings. With these, the NT 3.51 legs of the section above no longer leave the registry checks unread. Not read: NT 3.1; Windows 95; the roadmap line's controller legs (ICH9 set, OHCI), the stop where rdc-winwdm is missing and the stop for an installed WINUSB; the window's Cancel before the apply.

## Task 19.2-R on NT 3.1, NT 4.0 and NT 3.51: controllers, stops, packaged SETUP.EXE

Merged tip of `wt/fe95nt` (design record 0232, sections 9 and 10), jobs `fe95nt-fin-<leg>-<run>` and `fe95nt-old-c1-r1`; the rigs are `tests/guests/installer/inst_ntw.py`, `inst_ntwin.py`, `inst_ntwin31.py` and `inst_ntctl.py`; evidence under `E:\rdc-usb-scratch\fe95nt\fin\results` (a box3 run's results are on box3, and `fin-box3-results` holds those read from there). Single emulator readings.

| Job | System | What ran | Result |
|---|---|---|---|
| `fe95nt-fin-j4-console-r1` | NT 3.1 | `/list`, `/yes`, the host started with its tree, `/uninstall /yes`, a restart | 41 of 41 checks |
| `fe95nt-fin-j4-window-r1` | NT 3.1 | `RDCUWZ31.EXE` through Summary, Install and Finish, then the console's uninstall, a restart | 31 of 31 |
| `fe95nt-fin-c2-r3` | NT 4.0 | an OHCI controller and a keyboard: the install, the controller started on `rdcuehci` with its root hub and the keyboard behind it, the uninstall, a restart | 40 of 40 |
| `fe95nt-fin-s0-r3` | NT 4.0 | rdc-winwdm not installed: `/list` and `/yes` | 9 of 9: both exit 1 with the message that rdc-winwdm is needed and was not found and "Nothing has been changed"; the drivers folder and the host's keys unchanged |
| `fe95nt-fin-s1-r3` | NT 4.0 | rdc-winwdm installed, a `winusbnt` service key with Start 3 present: `/list` and `/yes` | 11 of 11: both stop, naming WINUSB's NT driver, with no change |
| `fe95nt-fin-c1-r3` | NT 4.0 | the ICH9 set (an EHCI and its three UHCI companions) and a keyboard, WDMHOST of rdc-winwdm dev 8b4df4b7 (sha 634dc753...) | not passed: the guest blue-screened at the host start after `/yes` (STOP 0x1E, 0xC0000005, address 80160882 in `ntoskrnl.exe`) |
| `fe95nt-fin-c3-r3` | NT 3.51 | the same machine and WDMHOST | not passed: the same stop (address 8015224F) |
| `fe95nt-old-c1-r1` | NT 4.0 | the ICH9 leg with the earlier WDMHOST (sha b7d461083f...) | 46 of 46 checks |
| `fe95nt-fin-j4-setup-r1` | NT 3.1 | the package's root `SETUP.EXE` starting the window | not passed: nothing was installed; the Return presses reached the console window (kept in front of "RDC USB Setup"), not the wizard; cause: the rig pressed Alt+Esc in setup mode, which pushed the wizard behind the console (the "Invalid switch - \w" text is a harmless message of the rig's `start /w` line) |
| `fe95nt-fin-j3-setup-r1`, `-r3` | NT 3.5 | the same through `SETUP.EXE` | `-r1` not run (the wrapper's local base path for NT 3.5 was wrong); `-r3` not passed, the same rig cause as on NT 3.1 |
| `fe95nt-nt31b-j4-setup-r2` | NT 3.1 | `SETUP.EXE` (with its foreground handoff retried for up to four seconds on the process's best visible window, then a topmost cycle) starting the window, Summary, Install, Finish, the console's uninstall, a restart | 31 of 31 (the nt31 helper's reading, on box3, rig without the Alt+Esc) |
| `fe95nt-nt31b-j3-setup-r2` | NT 3.5 | the same | 31 of 31 |

Causes as known: the ICH9 stop is a regression of the WDMHOST of rdc-winwdm dev 8b4df4b7 (record 0077, the NT 3.5 controller start): the same leg with the earlier WDMHOST passes, the OHCI leg passes with the new one, and the stop is on NT 4.0 and NT 3.51 both; it is not in this repository's installer or drivers as far as these readings show. The `SETUP.EXE` failures of the first runs were the rig's (Alt+Esc in setup mode); with that key removed and `SETUP.EXE`'s foreground handoff hardened (`rdcu_setup.c`), the packaged start installs on NT 3.1 and NT 3.5 (the last two rows). Not read: the ICH9 and OHCI legs on NT 3.1 and NT 3.5, the Windows 95 legs, the window's Cancel before the apply, and NT 3.5's controller legs with a WDMHOST that does not stop on the ICH9 set.

## The ICH9 legs with the corrected WDMHOST (task 19.2-R, in part)

The ICH9 stop of the section above was a latent double-REMOVE race in `hbus.c` of rdc-winwdm, on a failed child start during the handover from an EHCI controller to its companions; it is fixed in rdc-winwdm dev b69b7ee1 (the cause was not record 0077's reserve). These legs use that WDMHOST (sha256 0a5b779791e22cdb4a5d4f270343134c4b430d792da98abdcc6cbb349e8d594b, from the merged tip's build; the last commit there is documents only), the same rig, package and machines as the failed runs. The race depends on timing, so the NT 4.0 leg was read three times. Single emulator readings each.

| Job | System | What ran | Result |
|---|---|---|---|
| `fe95nt-fix-c1-a`, `-b`, `-c` | NT 4.0 | the ICH9 set (an EHCI and three UHCI companions) and a keyboard: the install, the host started with each controller on `rdcuehci` and its root hub, the keyboard behind one, the uninstall, a restart | 46 of 46 checks each time (no blue screen) |
| `fe95nt-fix-c3-a` | NT 3.51 | the same on NT 3.51, registry exports by `REGDMP31.EXE` | 46 of 46 |
| `fe95nt-fix-j3-a` | NT 3.5 | the console leg with the xHCI controller, to show the NT 3.5 controller start (record 0077's reserve) still works with this host | 41 of 41 |

Not read: the ICH9 set on NT 3.1 and NT 3.5, and the Windows 95 legs.

## The merged tip: the window on NT 4.0 and NT 3.1, and the Setup window on 98 SE and XP

These four readings are of the build made from this branch after 0.1.3.0 was merged into it (tip 3549dd505), the release 1 path. Single emulator readings each.

| Job | System | What ran | Result |
|---|---|---|---|
| `fe95nt-m1-w1-nt40` | NT 4.0 | the hosted window (route 1) through Welcome, the read, Summary, Install and Finish, then the registry and file checks | 31 of 31 checks |
| `fe95nt-m1-j4-window` | NT 3.1 | `RDCUWZ31.EXE` (the early dialog host) through the same pages, with `REGDMP31.EXE` for the registry | 31 of 31 checks |
| `fe95nt-m3-q98-se` | Windows 98 SE | `PKG\SETUP.EXE`: Cancel (Esc) during the read, then a second run: Next on five pages, Return on Summary (Install), the Finish page | the cancel closed the window; the second run installed; `rdcuas.sys` was in `SYSTEM32\DRIVERS` (the serial listing) |
| `fe95nt-m5-q98-xp` | Windows XP | the same: Cancel (Esc) during the read ("Setup was cancelled. No changes were made."), then Next on five pages, Install, the Windows Logo boxes answered with Continue Anyway, the Finish page, then the file listing | `rdcuxhci.sys` and `rdcuhlpr.sys` in `system32\drivers` |

Reading notes. The Finish page offers "Restart Windows now" selected; pressing Return on it restarts the guest, so the rig lists the files first and presses Return last (the first two XP runs, `fe95nt-m3-q98-xp` and `fe95nt-m4-q98-xp`, ended at that restart and are rig faults, not read as results). On 98 SE the third `dir` of the listing printed "File not found" on its screen: the script lists a folder that holds no rdcu INF there, which is not a product fault. The 98 SE and XP readings are in the lane's scratch (`E:\rdc-usb-scratch\fe95nt\q98\results`).

## The window's install and uninstall on Windows 95 (first release and OSR2), on the merged package

These two readings are of the package built from commit `e5ef76dae4bd7efd8edf1f94b3e65f74420968d4` of this branch (0.1.3.0 merged in), each a four-start leg: start 1 the install through the window, start 2 the restart, start 3 the uninstall through the window, start 4 the restart. Single emulator readings each. The leg's own checks read the registry, the file listings and the install record out of the guest after every start.

| Job | System | Machine | Rig | Result | Time |
|---|---|---|---|---|---|
| `fe95nt-w95win-n1-e6` | Windows 95 first release | box 3 | `087ff8731` | 23 of 23 checks, exit 0 | 2171 s |
| `fe95nt-w95win-n2-e7` | Windows 95 OSR2 | box 2 | `0d68a6118` | 24 of 24 checks, exit 0 | 3769 s |

The 18 names the first release's result file lists as missing (`1-rec-bak`, `1-rec-tmp`, `1-dires`, `1-dires-win` and the same for starts 2 to 4, and `3-rec`, `4-rec`) are exports of files that do not exist at that point (the install record and its temporary and backup names, the `RDCUDI.RES` files); no check needs them, and the checks that read them (the record after the install, the record and its other names gone after the uninstall) pass.

The two OSR2 runs before the pass, `fe95nt-w95win-n2-e5` and `fe95nt-w95win-n2-e6`, were cancelled and are rig faults, not readings of the product: in start 3 (the uninstall) OSR2's Update Device Driver Wizard for a device of the restart stood in front of the uninstaller's sheet and the rig did not answer it; the known driver-disk limitation of the lane that owns the Windows 95 INFs (the wizard asks for the "Retro Driver Consortium drivers" disk). The rig now reads the title bars of the system's device-install prompts, wherever they stand, and answers the wizard (Return), the Insert Disk box (Esc) and the Copying Files box (Skip File, Alt+S) in the window loop, as the restart loops do.

The hashes of the package (SHA-256 of each file, `PKG-e5ef76dae.txt`):

```
c26815d4ef9cda8d6ec4c1ff156390df954487e1ba66c56dbceafcb377349b27 *tools/rdcuinst/RDCUDI.EXE
313b1ade625d171b5f0c2e14cf1ffbdae13b061f5bff6a22b22a82cc21ede467 *tools/rdcuinst/RDCUFIN.EXE
2c91398710d084dc06ab524d80ae779bdf7e52afe5fbecfe5ce67af8115a1aea *tools/rdcuinst/RDCUINST.EXE
b08a40d25ca7fcab2e1b561aa1e4ad68298b4c85a7d60b265b216fe1948fad56 *tools/rdcuinst/RDCUSCR.EXE
a9711cc1128325958a6bbc337edaae4b4fa61857c9a50652c0c8b09bb9bcccad *tools/rdcuinst/RDCUWIZ.EXE
55c72ea5455d5ae81917ed614abd9ce3753ed65b7b18235ef47a2d2209d811d8 *WINWDM.386
134df44178444675237cf51fb1b7f7f60af1fc5f4170e8ceff5bd11d6965d6c9 *Boot.img
66023d0eccddb718c758b1455e79ef5a73cc0fdb784eda997014e59cb43b6c89 *winwdm/RDCUPFW.VXD
```

The results and screenshots are kept under `E:\rdc-usb-scratch\fe95nt-w95\evidence` (`n1-e6`, `n2-e7`, and the cancelled runs' evidence).

## Still owed

- The window on Windows 95: as read in the first rows of this record, the window on Windows 95 still stops at its own text ("run INSTALL /console"); the Summary and an install through the window on Windows 95 are the Windows 95 route's (design record 0232, section 9, route 2) and are not read here. The first readings on NT 4.0 and NT 3.51 above (the window went no further than Welcome, with the plan in its log and the run guard taken) are of the earlier build; the rows of the later sections read the window through Summary, Install and Finish on NT 4.0, NT 3.51, NT 3.5 and NT 3.1.
- The Tree: the window now opens on NT 3.1 and NT 3.5 (the early image, the section on `RDCUTR31.EXE`); not read there: expanding and collapsing, Enter, the context menu, refresh, Settings and a save with the typed folder; Windows 98 SE for either image. The wizard on NT 3.5 and NT 3.1 is `RDCUWZ31.EXE`, read through Install and Finish in the later sections.
- Windows 95 OSR2.5 and OSR2 with the OSR 2.1 USB supplement, the install itself, and the uninstall, on every system here (tasks 19.2 and 25.7).
- The refusal text of the 98-up `SETUP.EXE` on NT 3.1, 3.5 and 3.51.
- The payload of this branch's own whole build in place of the earlier build's `winwdm\` folder.
- A second reading of every row: each row is one reading per build; `SETUP.EXE` was read on more builds than the other programs, so its rows carry the build.

## Files

The control-class readings are under `E:\rdc-usb-scratch\fe95nt\cp\results`. The leg, its logs and every screenshot are kept under the lane's scratch (`E:\rdc-usb-scratch\fe95nt\leg\results`), with the helper, the packages and the hashes of every program of each build read.
