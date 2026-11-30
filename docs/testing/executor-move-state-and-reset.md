# The executor's move, first two steps: the core's state and the reset transition

What was run and read for the first two steps of the move of xHCI98's controller engine out of `src/wdm` into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-executor-move.md`, sections 10 and 11): the core's own state structure `XHCI_CORE`, allocated apart from `HCD_CONTROLLER`, with 150 of the fields the executor's six files name moved into it in four groups and every host access adapted; then the reset transition moved into the core. Each group was built and checked before the next. The guest readings are emulator readings, in QEMU, each single. Nothing here was read on a real machine.

## The commits

| Step | rdc-usb-core (branch `wt/move-1`) | This repository (branch `wt/move-1`) |
|---|---|---|
| Before | `2de08cb` (its `candidate/xhci98` the files of `1fc980587c71db9e089e633151b55733bdcb27f8`, which `src/wdm/core.commit` pinned) | `69fcc74` |
| The design (the note's section 10) | - | `7ecc33a` |
| 0, `XHCI_CORE` with no field, its allocation, the field-path rule | `da58ad8f0e5efb3973451819823d5f37a7801f1e` | `19f04be` |
| 1, the extension `Hc` | `b3a2738fc6766b609e5b4d7a31903703aaa6b779` | `71c7955` |
| 2, the counter block and the statistics | `b25c3c58c96470f3f449854a195b424b8b6feaad` | `8a4c8f1` |
| 3, the port and hold records and the slot table | `bb411190ac0613564e0b38771c25f775a8b6c6d9` | `3b9247a` |
| 4, the other 130 fields | `173cd7464d511faf72831e930b0aa1557b8f7a7e` | `e3d66da` |
| The reset transition | `419be5f9b28806b136a58d8b1c31d90b44c1ebbb` | `6e3c34a` |
| The records (no file built changes) | `49f471678c5a74a17644ac322fee6ff82e948860` | the commit of this record |

Each commit here sets `src/wdm/core.commit` to the rdc-usb-core commit of its step. The source is xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## The checks, after each step

| Check | 0 | 1 | 2 | 3 | 4 | Reset |
|---|---|---|---|---|---|---|
| rdc-usb-core `ranges.py check --map scripts/arrival/hcd-ranges.json` | 0 failures | 0 | 0 | 0 | 0 | 0 (7 sources, 139 ranges, 108 edits) |
| rdc-usb-core `strip_compare.py` (121 files, 619,324 code tokens) | 0 differences | 0 | 0 | 0 | 0 | 0 |
| `find_citations.py` over the new and moved files | 0 citations | 0 | 0 | 0 | 0 | 0 |
| `xhci_core.c` (and at the last step `xhci_reset.c`) compiled alone, MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST`, plain, with `DBG=1` and `XHCI_DBG_LIVE`, and with `XHCI_FLAVOUR_QEMU` | no warning, no error | the same | the same | the same | the same | the same |
| This repository's `arrival.py check` | 0 differences | 0 | 0 | 0 | 0 | 0 (140 regions, 50 line rules) |
| Its field-path rule (`field_moves`): entries, fields, sites | 0 | 1, 1, 1,357 | 2, 6, 1,866 | 3, 20, 2,139 | 4, 150, 2,860 | 4, 150, 2,857 |
| `arrival.py --self-test` (its seven new cases of the rule among them) | 0 failures | 0 | 0 | 0 | 0 | 0 |
| The four images, `scripts\build-wdm.ps1` with the core's worktree | built | built | built | built | built | built |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass | pass | pass | pass | pass | pass |
| Each image's imports, by `-Report`, against the images built before step 0 | the same | the same | the same | the same | the same | the same |
| `scripts\check-text.ps1` | pass | pass | pass | pass | pass | pass |

After the last step: rdc-usb-core's host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1), "Host tests PASSED", 40 suite runs, 2,338 checks, 0 failures; `scripts\check-settings.ps1 -CoreDir` exit 0, 104 settings; `tests\test-checks.ps1` 136 cases passed; the full `scripts\build.ps1 -CoreDir` (see below).

The rule's site count fell by three at the reset step: the three `hc->Left` sites of the moved `hcdSvcRequestReset` left this tree with the code, and the pin for `src/hcd_svc.c` followed.

## The images

Bytes, built in this repository's worktree:

| Image | Before | 0 | 1 | 2 | 3 | 4 | Reset |
|---|---|---|---|---|---|---|---|
| x86 release | 431,452 | 431,516 | 433,788 | 437,564 | 438,396 | 439,740 | 439,804 |
| x86 qemu | 525,678 | 525,838 | 528,334 | 532,494 | 533,326 | 534,894 | 534,958 |
| amd64 release | 488,960 | 488,960 | 493,568 | 498,176 | 499,200 | 500,736 | 500,736 |
| amd64 qemu | 977,920 | 977,920 | 979,968 | 986,112 | 987,136 | 990,720 | 991,232 |

The code section's virtual size:

| Image | Before | 0 | 1 | 2 | 3 | 4 | Reset | Growth |
|---|---|---|---|---|---|---|---|---|
| x86 release | 377,904 | 377,984 | 380,252 | 383,972 | 384,812 | 386,146 | 386,180 | +8,276 (2.2%) |
| x86 qemu | 463,658 | 463,746 | 466,232 | 470,384 | 471,226 | 472,752 | 472,790 | +9,132 (2.0%) |
| amd64 release | 455,906 | 456,114 | 460,546 | 465,042 | 466,178 | 467,218 | 467,218 | +11,312 (2.5%) |
| amd64 qemu | 934,052 | 934,292 | 936,100 | 942,580 | 943,604 | 946,820 | 946,964 | +12,912 (1.4%) |

Why the code grew: every host access to a moved field now loads the controller's pointer to the core's state first and reaches the field through it (`hc->Core->Field` where it was `hc->Field`): one load more per access, and an access that took the field's address now computes it from the pointer. The extension's group (1,357 sites) and the counter block's (509) gave most of it. The other sections: amd64 `.rdata` moved by 4 to 108 bytes and `.pdata` by 12 to 216 (the functions' unwind records and the linker's padding), x86 `.reloc` by 16 to 40 (relocations of the new code); `.data` and `INIT` did not change. Step 0 added `xhci_core.c`'s two functions and AddDevice's allocation. No behaviour was meant to change but the allocation of the state (below).

## What changed in behaviour, and what did not

- **The allocation.** AddDevice allocates the core's state from the driver's pool before any field is touched, and fails with `STATUS_INSUFFICIENT_RESOURCES` when it cannot; the removal frees it before the FDO is deleted. The log's `pool.outstanding` counts one more allocation per controller while it lives. Neither failure path was read.
- **The moved code.** Both comparisons hold the text: every moved line is xHCI98's, every host line the same but for the pinned regions and the field-path rule's `Core->`. The reset transition is xHCI98's but for its six pinned edits: the core's state in place of `HCD_CONTROLLER`, the place asked of the host, and `HcdSvcReportFailed` (report_failed) in place of `HcdThreadWake`, whose WDM body is that call.
- **No hook site moved:** the reset transition holds no fault-injection hook, so the hook table was not built in this step.

## The full build

`scripts\build.ps1 -CoreDir` with the core's worktree, the kits named by `RDCU_MSVC6`, `RDCU_NT4DDK`, `RDCU_W2KDDK` and `RDCU_WDK71`, did not end BUILD PASSED, for a reason outside this change: its steps ran in order and passed (the checks' self-tests, the text check, the settings check, `src/vxd` holding nothing yet) until `src/nt`'s build, which reads rdc-usb-core from `..\rdc-usb-core` beside the tree and not from `-CoreDir`, and stopped because that checkout was then at another commit of rdc-usb-core's `dev`, whose `src/include`, `src/common`, `src/uhci`, `src/ohci` and `src/ehci` differ from those of `src/nt/core.commit` (`7a3580e`). `src/nt` is unchanged by this work. Its step was then run by hand, `scripts\build-nt.ps1 -CoreDir` with a checkout whose files under those folders are those of `7a3580e`: `rdcuusb.sys` 126,036 bytes, no warning; then the import check of both flavours over everything built (`src/wdm`'s images above among them): 4 binaries within their lists each.

## The guest readings

The test build (`qemu`) of the reset step, read once each. QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG. The images: `x86\rdcuxhci.sys` SHA-256 `ab4ad9db2c4b8120c9ddbcbc18fc588e93dcae7ef6c8f562a7e372b16e349f39`, 534,958 bytes; `amd64\rdcuxhci.sys` as built `74c9a542bd7eb020d2bcc3bc33b1e620f466ee154bf5b1f007e8c6285f571b6a`, 991,232 bytes, and as signed in the package `e66a7cacf083a782c00063719b2db33912742ac52f5f61ecb6d0f5d1a389b230`, 992,696 bytes; the INFs as in `split-moves-4-to-6.md` (unchanged). Each guest ran on a qcow2 overlay of its base; the bases were only read.

The scripts are this repository's guest scripts, copied from their branches and run from a scratch folder: `tests/guests/rdcu-9x/` (branch `wt/guests-9x`, commit `87479fa`) unchanged, and `tests/guests/rdcu-nt/` (branch `wt/guests-nt`, commit `25c676f`) with two changes in the copy for this reading: phase 2 of `guest\RLEG.CMD`, after the stick, sets `RdcUsbQemuInject` to `0x011C0004` under `HKLM\System\CurrentControlSet\Services\RdcUsb` (the test build's trigger, the machine-wide key Windows 2000 to 10 read: sequence 01, fault 1C, one Host Controller Event with completion code 4 handed to the event drain), waits 60 s, reads the stick again under the name `RAND3.BIN`, and deletes the value; and `run_rdcu.py` reads `RAND3.BIN` back with the other two. The package was made by its `make-package.ps1`, which signs the amd64 image and the catalogs with a throwaway self-signed certificate made in the current user's store and deleted with its key at once.

### Windows 98 SE

xHCI98's `vm/t26/win98-clean.qcow2`, the machine of `rdcuxhci-first-reading-9x.md` (`-machine pc -cpu pentium3 -m 256`, `qemu-xhci` with four USB 2.0 ports and no SuperSpeed port), its CD attached read-only. Driven by hand, step by step, each screen read from its screendump.

| Item | Read |
|---|---|
| A first try | On the first overlay the copy of `usbd.sys` was keyed wrongly from the host (Enter pressed again while Windows was still reading the CD path), Windows reported "Windows was unable to install the PCI Universal Serial Bus device" and error 1FB, and after the restart the controller stayed problem 28 with no `RDCUXHCI.SYS`. The overlay was put aside and the reading began again on a new one; nothing of the first try is counted below |
| Install | The Add New Hardware wizard for "PCI Universal Serial Bus" found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys` and took it from `E:\WIN98`; it asked for a restart, answered Yes |
| The driver loads, the controller and root hub start | After the restart (a cold start): `SYSTEM32\DRIVERS\RDCUXHCI.SYS` 534,958 bytes; the configuration manager's devnodes of the controller (`PCI\VEN_1B36&DEV_000D`) and of the root hub (`USB\RDCUXHCI_ROOT_HUB`) problem 0 |
| Keyboard | The HID wizard (with the CD) for the USB keyboard; the token typed through the USB keyboard alone arrived (`K718204`) |
| Mouse | The HID wizard again; QEMU's `info mice` named the USB mouse as the active pointer; the pointer moved under it |
| Stick at High Speed | The storage wizard (`USBSTOR.INF`); drive F:; a 1 MiB file written and compared with `fc /b`, and the stick's own file compared: both passed; after the shut down, read back on the host: `RAND1.BIN` SHA-256 `03d94e04976b23ef729b49108952ef154da2a52212a02eff77ac16818a440160`, equal to the source's |
| The test build's trace (port 0xE9) | 0 lines at the install's start (the driver does not start before the restart, as in the first reading), 457 over the start after it, all prefixed `rdcuxhci: `; the lines that name a failure or a refusal are counters at zero; no error line |
| A controller failure | Not provoked on this system |

### Windows 7 SP1 x64

xHCI98's `vm/t28pre/win7-x64-base.qcow2`, the profile `764` of `run_rdcu.py` (`-machine pc -cpu qemu64 -smp 2 -m 2048`, `qemu-xhci` with four USB 2.0 and four USB 3 ports, none at the restart's start), in test-signing mode set at the set-up start; the reading ran its phases unattended, 1,527 s, and ended at its last phase.

| Item | Read |
|---|---|
| Install | `rdcudev update` exit 0; the root hub installed; switched off |
| The driver loads, the controller and root hub start | After a cold start: the controller and the root hub (`USB\RDCUXHCI_ROOT_HUB`) problem 0, provider "Retro Driver Consortium", service `rdcuxhci` running; again after the restart |
| Keyboard | The token typed through the USB keyboard alone arrived (`K665130`, on the second try, after 90 s) |
| Mouse, tablet | QEMU's `info mice` named the USB mouse, then the tablet, as the active pointer; the screen changed where each moved (288 pixels each) |
| Stick at SuperSpeed | Drive D: after 10 s; a 1 MiB file written and compared, the stick's own file compared: both passed |
| A controller failure, injected | The guest set the trigger (`reg add` exit 0); the trace: `event: HOST CONTROLLER EVENT, completion code=00000004`, `hcd: controller reset requested, calls=00000001` (the moved transition's own line), `qemu inject: fired=011C0004`, then the controller's whole sequence again (capabilities, port map, HCRST's post-reset pass, the No Op self-test matched), `hcd: slots invalidated, dropping every device`, the departed PDOs reported, and the ports reset and enumerated again |
| The stick after the recovery | 60 s after the trigger: drive D: at once; a file written as `RAND3.BIN` and compared, the stick's own file compared: both passed; the stick's device problem 0 |
| Stick at High Speed (the start after the restart, no USB 3 ports) | Drive D: after 5 s; written and compared, both passed |
| Read back on the host after the switch off | `RAND1.BIN` (SuperSpeed), `RAND3.BIN` (after the recovery) and `RAND2.BIN` (High Speed) SHA-256 `d666fffeb2006801f41dc8bdd6c6f900b3f6b26bd8a37a49dd626875b8e32463`, equal to the source's |
| The test build's trace (port 0xE9) | 234, 935 and 419 lines over the three starts after the set-up start, all the driver's; every line that names a refusal or a failure is a counter at zero, but for the injected failure's own lines above |
| Restart, uninstall | The restart ended QEMU (`-action reboot=shutdown`) and the next start was cold; `rdcudev uninstall` exit 0; switched off |

QEMU was started by the scripts and ended by them or by Windows' own shut down: the four processes `run_rdcu.py` listed in `pids.txt` and the three the 98 SE reading started were gone afterwards; no other QEMU process was touched.

## Not read

- The release flavour on a guest; a repeat of either reading; the other systems.
- A controller failure on Windows 98 SE; the recovery's other paths (a failure while a left command's debt stands, a placed request from the drain's staging); a failure of the state's allocation.
- On Windows 98 SE a stick at SuperSpeed, a restart after the devices, and the removal.
- The readings show that the images built after these steps load, serve devices and recover from one injected failure as before; they do not show that every moved path was taken.
