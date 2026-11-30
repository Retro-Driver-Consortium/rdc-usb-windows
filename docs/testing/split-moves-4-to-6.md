# The fourth to sixth moves of the split

What was run and read for the fourth to sixth moves of `src/wdm`'s split into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-split-survey.md`, section 10.2): from `rdcu_hcd_retry.c` the retry's seven entries that reach the extension alone, from `rdcu_hcd_quirk.c` the quirks' four entries that reach the quirk state alone, from `rdcu_hcd_dev.c` five call-outs the driver answered with nothing and a queue's sum, each moved into rdc-usb-core's `candidate/xhci98`. Each move was built and checked before the next. The guest readings are emulator readings, in QEMU, each single. Nothing here was read on a real machine. The method is that of the first three moves (`split-first-moves.md`).

## The commits

| Move | rdc-usb-core (branch `wt/split-2`) | This repository (branch `wt/split-2`) |
|---|---|---|
| Before | `8ab4bca7` (its `candidate/xhci98` the files of `259f46bb0704986709d64923d87b3ba903085bc5`, which `src/wdm/core.commit` pinned) | `1281492` |
| 4, the retry's entries | `39291f8ed3ba41268c55e3a04438bb9bd076ce43` | `6f25d55` |
| 5, the quirks' entries | `c5defab693c5262b868f599b5573162c8c706393` | `a9a4dc6` |
| 6, the device layer's call-outs | `454c958f2b8fc3de12d2c149e4b50646d1685498` | `2511d64` |

Each commit here sets `src/wdm/core.commit` to the rdc-usb-core commit of its move. The source is xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## The checks, after each move

| Check | Move 4 | Move 5 | Move 6 |
|---|---|---|---|
| rdc-usb-core `scripts/arrival/strip_compare.py` (121 files, 619,324 code tokens) | 0 differences | 0 differences | 0 differences |
| rdc-usb-core `scripts/arrival-usbnt/ranges.py check --map scripts/arrival/hcd-ranges.json` | 5 sources, 33 ranges, 67 edits; 0 differences | 6 sources, 47 ranges, 85 edits; 0 differences | 7 sources, 55 ranges, 87 edits, 3 new files; 0 differences |
| rdc-usb-core `ranges.py check` with its own map (WINUSB 1.4's), unchanged | 0 failures | 0 failures | 0 failures |
| rdc-usb-core self-tests: `strip_compare.py` (51 checks), `ranges.py`, `apply_renames.py` (33), `find_citations.py` (42), `arrival-usbnt/arrival.py` | 0 failures each | 0 failures each | 0 failures each |
| `find_citations.py` over the moved files | 0 citations | 0 citations | 0 citations |
| rdc-usb-core host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1) | "Host tests PASSED", 40 suite runs, 2,338 checks, 0 failures | the same | the same |
| Each moved file compiled alone, MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST`, plain, with `DBG=1` and `XHCI_DBG_LIVE`, and with `XHCI_FLAVOUR_QEMU` | `xhci_retryctl.c`: no warning, no error, no kit header | `xhci_quirkctl.c`: the same | `xhci_devcall.c`: the same |
| This repository's `scripts/arrival-wdm/arrival.py check` | 56 files, 110 regions, 46 line rules; 0 differences | 118 regions, 47 line rules; 0 differences | 119 regions, 48 line rules; 0 differences |
| `arrival.py --self-test` | 0 failures | 0 failures | 0 failures |
| The four images, `scripts\build-wdm.ps1` with the core's worktree (Windows 2000 DDK with MSVC 6.0 for x86, WDK 7.1 for amd64) | built | built | built |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass | pass | pass |
| The imports of each image, by `-Report`, against the images built before the moves | the same | the same | the same |
| `scripts\check-settings.ps1 -CoreDir` | exit 0, 104 settings | exit 0, 104 settings | exit 0, 104 settings |
| `tests\test-checks.ps1` | 136 cases passed | not run | 136 cases passed |
| `scripts\check-text.ps1` | pass | pass | pass |

Move 5 was built and checked with the core's worktree detached at its commit, since move 6's core commit was already made; the core's branch was put back after. The warning lines of each build (281 x86 release, 283 x86 qemu, 0 amd64 release, 8 amd64 qemu) are those of the build before the moves.

## The images

Bytes, built in this repository's worktree (its path as long as the first moves' worktree's, so the x86 debug records are comparable with `split-first-moves.md`'s last column):

| Image | Before | Move 4 | Move 5 | Move 6 |
|---|---|---|---|---|
| x86 release | 431,421 | 431,389 | 431,453 | 431,453 |
| x86 qemu | 525,615 | 525,679 | 525,711 | 525,679 |
| amd64 release | 488,960 | 488,960 | 488,960 | 488,960 |
| amd64 qemu | 977,920 | 977,920 | 977,920 | 977,920 |

The sections' virtual sizes; only those named changed:

| Image | `.text` before | Move 4 | Move 5 | Move 6 |
|---|---|---|---|---|
| x86 release | 377,858 | 377,868 (+10) | 377,904 (+36) | 377,904 |
| x86 qemu | 463,612 | 463,622 (+10) | 463,658 (+36) | 463,658 |
| amd64 release | 455,826 | 455,858 (+32) | 455,906 (+48; `.rdata` 13,856 to 13,860) | 455,906 |
| amd64 qemu | 933,940 | 934,004 (+64) | 934,052 (+48) | 934,052 |

Why the code changed: each move puts the moved functions in an object of their own, linked in a new place, so their alignment padding changes (amd64 aligns each function to 16 bytes); the call sites of moves 4 and 5 pass the extension's address and, for the quirk state's copy, the counter block's, where they passed the controller. Move 6 moved functions unchanged, with no call site changed, and no section changed. The x86 file sizes moved further with no section changing, by the debug records after the sections, as in the first moves. No behaviour was changed by any move.

## The guest readings

The test build (`qemu`) of the last move, read once each. QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG. The images: `x86\rdcuxhci.sys` SHA-256 `f788f5aa0a69558df06b87309efba4929dbff5ded10a164638c811bae6216c06`, 525,679 bytes; `amd64\rdcuxhci.sys` as built `5e87b2698195990791a234dffa1649d9f4c92cea19203a909d5f464c77166302`, 977,920 bytes, and as signed in the package `64bbf3773e286ffa4d4f64ba7ae8ea7c1c0d13e2d53993f63f85a960218dbb6b`, 979,384 bytes; the x86 `rdcuxhci.inf` `c6074ca7870a507adfe65d6632299ff7d2cc81062b2629b573f9ad4e1e479221`, the amd64 one `fd19042a12c7ae8de947052cfa21a6c997f10f4a330a62de8644d788831cda30`. Each guest ran on a qcow2 overlay of its base; the bases were only read.

The scripts are this repository's guest scripts, copied unchanged from their branches and run from a scratch folder: `tests/guests/rdcu-9x/` (branch `wt/guests-9x`, commit `87479fa`) and `tests/guests/rdcu-nt/` (branch `wt/guests-nt`, commit `25c676f`), with the device tool built by its `build-rdcudev.cmd` and the package made by its `make-package.ps1`, which signs the amd64 image and the catalogs with a throwaway self-signed certificate made in the current user's store and deleted with its key at once.

### Windows 98 SE

xHCI98's `vm/t26/win98-clean.qcow2` (SHA-256 `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee`), the machine of `rdcuxhci-first-reading-9x.md` (`-machine pc -cpu pentium3 -m 256`, `qemu-xhci` with four USB 2.0 ports and no SuperSpeed port), its CD (SHA-256 `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584`) attached read-only. Driven by hand, step by step, each screen read from its screendump.

| Item | Read |
|---|---|
| Install | The Add New Hardware wizard for "PCI Universal Serial Bus" found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys`, as in the first reading, and took it from `E:\WIN98`; it asked for a restart |
| The driver loads, the controller and root hub start | After the restart (a cold start): `SYSTEM32\DRIVERS\RDCUXHCI.SYS` 525,679 bytes; the configuration manager's devnodes of the controller (`PCI\VEN_1B36&DEV_000D`) and of the root hub (`USB\RDCUXHCI_ROOT_HUB`) problem 0 |
| Keyboard | The HID wizard (with the CD) for the USB keyboard; the token typed through the USB keyboard alone arrived (`K482913`) |
| Mouse | The HID wizard again; QEMU's `info mice` named the USB mouse as the active pointer; the pointer moved under it |
| Stick at High Speed (480 Mbit/s; this machine has no SuperSpeed port) | NUSB 3.3's storage wizard; drive F:; a 1 MiB file written and compared with `fc /b`, and the stick's own file compared: both passed; after the shut down (Windows' own, QEMU ended by it), read back on the host: `RAND1.BIN` SHA-256 `493ba7c53e43edf40b384c77055e05abe756e355cc4c78c179620716f2075023`, equal to the source's |
| The test build's trace (port 0xE9) | 0 lines at the install's start (the driver did not start before the restart, as in the first reading), 456 over the start after it, all prefixed `rdcuxhci: `; the lines that name a failure or a refusal are counters at zero; no error line |

### Windows 7 SP1 x64

xHCI98's `vm/t28pre/win7-x64-base.qcow2` (SHA-256 `c1a2faf9740cfbd0303890435a23e42cf991bbe66851ba27ac72b6cba7d70e9a`), the profile `764` of `run_rdcu.py` (`-machine pc -cpu qemu64 -smp 2 -m 2048`, `qemu-xhci` with four USB 2.0 and four USB 3 ports, none at the restart's start), in test-signing mode set at the set-up start; the reading ran its phases unattended, 1,514 s, and ended at its last phase.

| Item | Read |
|---|---|
| Install | `rdcudev update` exit 0; the driver key's `InfSection` `Xhci.Dev6`, `InfSectionExt` `.NTAMD64`; the root hub from `RootHub.Dev6`; service `rdcuxhci` running (state 4) a minute after |
| The driver loads, the controller and root hub start | After a cold start: "USB 3 Controller (RDC)" and "USB 3 Root Hub (RDC)" (`USB\RDCUXHCI_ROOT_HUB`), problem 0; `System32\drivers\rdcuxhci.sys` version 0.1.0.0, 979,384 bytes (the signed image); again after the restart |
| Keyboard | The token typed through the USB keyboard alone arrived (`K262323`, after 85 s) |
| Mouse, tablet | QEMU's `info mice` named the USB mouse, then the tablet, as the active pointer; the screen changed where each moved (288 pixels each) |
| Stick at SuperSpeed (QEMU: port 4, 5,000 Mbit/s) | Drive D: after 15 s; a 1 MiB file written and compared, the stick's own file compared: both passed |
| Stick at High Speed (the start after the restart, no USB 3 ports; QEMU: port 4, 480 Mbit/s) | Drive D: after 5 s; written and compared, both passed |
| Read back on the host after the switch off | `RAND1.BIN` (SuperSpeed) and `RAND2.BIN` (High Speed) SHA-256 `a7b7c93142714bbb440f8fd2f83d928993a931680e477b7fdeb030ac80376df4`, equal to the source's |
| The test build's trace (port 0xE9) | 234, 631 and 417 lines over the three starts after the set-up start, all the driver's; every line that names a refusal or a failure is a counter at zero; no error line |
| Restart, uninstall | The restart ended QEMU (`-action reboot=shutdown`) and the next start was cold; `rdcudev uninstall` exit 0; switched off |

QEMU was started by the script and ended by it: each process it listed in `pids.txt` (four), and the two the 98 SE reading started, were gone afterwards; no other QEMU process was touched.

## Not read

- The release flavour on a guest; a repeat of either reading; the other systems.
- On Windows 98 SE a stick at SuperSpeed (the machine of the 98 SE scripts has no SuperSpeed port), a restart after the devices, and the removal.
- The behaviour of what moved could not differ by construction (the code is the same, as both comparisons show); the readings show that the images built after the moves load and serve devices as before, not that every moved path was taken.
