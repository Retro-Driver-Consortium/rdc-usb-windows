# Issue 0018: where Windows ME stops, and the dormant devnodes read

What was read for issue 0018 (`docs/issues/0018-ehci-me-reenable-new-devnode-beside-stopped.md`): reading R4's hang reproduced with a trace of every Plug and Play request `rdcuehci.sys`'s objects received, then the change of design record 0016, section 14 (questions 560 to 564), read on Windows ME and Windows 98 SE, with task 24.6's power paths on ME. Every reading here is an emulator reading, in QEMU, under TCG; each is single unless a count is given. Nothing was read on a machine.

## Answer

- **Where ME stops.** At the enable the old keyboard devnode's START came before the restarted controller had found the keyboard; it was answered success with no device behind it; `hidusb.sys`'s first request, `GET_DESCRIPTOR_FROM_DEVICE`, was failed as a departed device's (`USBD_STATUS_DEVICE_GONE`); the devnode then received a STOP, the root hub's relations were asked, and nothing more reached the driver's objects: no REMOVE of the devnode, and no request of any kind. The keyboard enumerated again was held back by `usbdi.c`'s instance-id barrier, waiting for that REMOVE (`covered ... held back by dead func`). The shell stopped. That is the state `rdcuxhci.sys`'s ghost start names: ME stops a stack whose start failed, and `hidusb.sys` then waits at the REMOVE for good.
- **With the change, ME went past every enable read.** On `usb-ehci` alone: the keyboard by `E0CM` and by Device Manager's box; the keyboard, a mouse and the stick together by `E0CM`. On `ich9-usb-ehci1` with its companions: the keyboard and the stick by `E0CM`. Each device's devnode was kept dormant at the disable and given back at the enable (`left while stopped: its devnode kept dormant`, `given back to its stopped devnode`), the first START waiting 370 to 961 ms for its device and every other START finding its device already given back; no new devnode, no wizard, no failed request at the enable; the keyboard typed a token after each enable, the stick was written and compared in the guest and on the host, the mouse's reports reached its driver, the shell answered.
- **On Windows 98 SE** (no NUSB, the ICH9 set) the keyboard's devnode was kept dormant at an `E0CM` disable and given back at the enable, its START coming after the giving back; the keyboard typed after, and a shut down ended QEMU at S5. On `usb-ehci` alone 98 SE could not load its HID driver at all (problem 2: the image has no `usbd.sys` until Windows' own UHCI driver is installed, which needs the companions), so the reading moved to the ICH9 set.
- **Task 24.6's paths on ME (ICH9 set, `--sleep`) read as before:** the standby's system query, S3, D3 with the core's suspend `USB_OK` (two ports suspended), D0 with its resume, S0, then ME's refusal ("cannot hibernate or standby at this time because it may be configuring a device"), as `rdcuehci-suspend-resume.md` read it; the stick written and read and the keyboard typed after; no devnode kept dormant by it. A shut down (on `usb-ehci`) and a restart (on the ICH9 set) each ended QEMU, the log showing S5, D3 with the S5 stop and the device request returned, and the devices removed, none kept dormant.
- **After an independent review** (below, "The ghost start and the place"): the START's bound, read with the keyboard unplugged while its controller was disabled, answered as `rdcuxhci.sys`'s ghost; with the first build of it the held reads' cancel through the queues' cancelled list stopped ME with a page fault, and with the second, whose ghost cancels its held reads itself, ME removed the ghost, the shell answered and the keyboard plugged again was handed to Windows and typed.
- **Two blue screens before any USB device was plugged**, each in a guest's first start after the driver was put in place and each not seen at the next start: ME, "Error: 0E : 0177 : BFF77328", on an image that had hung in the reproduction and been given the changed driver by a copy; 98 SE, "A fatal exception 0E has occurred at 016F:BFF86EBD", at the cold start after the install. Each was followed by a black screen; the 98 SE image started in Safe Mode next, then normally. With no device the changed code acts on nothing: the worker runs the tree's pass, with its new steps (the re-keying of devnodes given back, the hubs' giving back), on every iteration, and those steps find no devnode or hub to act on; every other change is on a device's or a hub's devnode's path. The cause was not read; issue 0021 (`0021-me-kernel32-fault-at-start-with-ehci.md`) records the same screens, the same address on ME among them, with `dev`'s build, which has none of this change. (First written "none of the changed code runs", which an independent review found too strong: the pass runs unconditionally.)

## What was built

This repository on `wt/iss18`, in its own worktree, the core a detached worktree of rdc-usb-core at `b999a7976dba73186e8437badb025b649081372e`, the commit `src/wdm/ehci/core.commit` names; `scripts\build-ehci.ps1`, the Windows 2000 DDK and MSVC 6.0 as `docs/build-and-test.md` names them; no compiler or linker warning.

| Image | Bytes | SHA-256 | Read |
|---|---|---|---|
| The reproduction: `dev` at `2ac16c6`, qemu flavour, with trace lines added and not committed (each Plug and Play request's minor function at the dispatch's entry and exit; `usbdi.c`'s Plug and Play and power entries with the function's state; the barrier holding a device back; a wait of 5 s for the core's mutex) | 127,070 | `c9606e132c5f91b97ba78f120711590c6e5ecac6ac9d76a11ead0076e8c10967` | ME, starts a1 to a3 |
| The change, `fc8d589`, qemu flavour | 129,278 | `0b7eafc01077b0e73014cb66ce025665e991e9a5574d129bd0027c561871679f` | ME and 98 SE, every later start |
| The change, `fc8d589`, release flavour | 128,572 | `be0df5c294755a3078a48f9e63de9dde09072a176658bc84e6134dac1a4895dc` | not read in a guest |

The INF on every medium: the built one with `RdcUsbDebugLevel` 4 in place of 2, the one line changed (`e82bb2dc92ced7cd72ef9c2f8188910ce5338757950957c7ac7e0bcb3b58a515`). `E0CM.EXE` from `tests/guests/guest/e0cm.c` by `tests/guests/build-e0cm.cmd` with MSVC 6.0 (`7edfa1c00f52c0466c75aadfce7626ea991f2d8d89b474834ab80dff572081cb`).

## The checks

- **The build:** both flavours at `fc8d589`, no warning.
- **The imports:** `check-imports.ps1`: the release image, 53 imports, each in its list (none added: the START's wait sleeps through the seam's `OsSleepMs`).
- **The arrival:** `arrival.py check --plan scripts/arrival-nt/ehci-usbnt.json`: 1 file, 19,157 code tokens, 57 permitted regions, 0 differences; the regions made by `arrival.py regions` with the reason naming this issue and section 14, the one region they merged with (the tree's view of a function, appended) keeping its first reason before the new one; the manifest row by `arrival.py manifest`.
- **The text and the settings:** `check-text.ps1`, 847 files; `check-settings.ps1`, 183 settings (none added).
- **The host suites:** `tests/run-host-tests.ps1 -Rebuild` with MSVC 6.0, `-CoreDir` the core worktree: all 34 legs passed, `test_ehci` 789 checks and 0 failures (667 before).
- **The altered copies:** 22 copies of `rdcu_ehci_pure.c`, each with one of the new decisions changed, built into `test_ehci` as the runner builds it, and run; the unaltered file passes (789 checks); every copy fails:

| Behaviour changed | How it failed |
|---|---|
| The keep: a removal, the report, the stop ignored | 2 failures each |
| What a device found makes: the identity ignored; the instance ignored; another device left dormant | 1, 2 and 1 failures |
| The strings: one byte short of `RDCU_EHCI_TEXT_MAX`; compared without case; a NULL string not read as empty | 1 failure each |
| The device descriptor: its last byte; a NULL kept copy | 1 failure; the program stopped on the NULL |
| The configuration: its length, its value, its last byte, a NULL copy | 1, 1, 1 and 2 failures |
| The speed; the product, serial number and manufacturer strings | 1, 4, 1 and 2 failures |
| The START: the bound exclusive; a devnode not dormant waiting; no expiry | 2, 3 and 4 failures |

- **Not run:** the full build (`build-all.cmd`), the checks' self-tests (`tests/test-checks.ps1`).

## The guests

QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, abbreviated commit `e470268ff4`), TCG, by `tests/guests/rdcu-9x/vm9x.py`: `-machine pc -cpu pentium3 -m 256`, standard VGA, no network, a new qcow2 overlay of the base, the medium (`vvfat`, writes discarded), no CD, `isa-debugcon` on port E9h; `--controller ehci` (`usb-ehci` alone at 00:07.0) or `--controller ich9 --sleep`. Each base was only read, each overlay deleted after; at most two guests ran at once, the host's processors below 75 percent at each start.

| Base | SHA-256 |
|---|---|
| ME: xHCI98's `vm/t37me/winme-stock-base.qcow2`, Windows ME 4.90.3000 | `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` |
| 98 SE: `w98se-nonusb.qcow2` (`ehci-base-images.md`) | `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9` |

Each guest: the driver installed from its INF by the Add New Hardware wizard as `tests/guests/rdcu-9x/README.md` gives it, the restart (98 SE: a shut down and a cold start), then the devices plugged over QMP: `usb-kbd` on port 1 (bound to the display), `usb-mouse` on port 2, the stick (`usb-storage`, serial `RDSTICK0001`) on port 3, each high speed. The checks: a token typed with the USB keyboard alone (`RDKBD.BAT`) arriving on COM1; `RDSTICK.BAT` writing a 1 MiB file to the stick with `fc /b`, and comparing `TESTDATA.BIN`; the files read back on the host after the shut down; the taskbar clock and the screen 60 and 120 s after the enable. `E0CM disable` and `enable` named `PCI\VEN_8086&DEV_24CD` (`usb-ehci`) or `PCI\VEN_8086&DEV_293A` (the ICH9 EHCI).

## The reproduction (ME, `usb-ehci`, the keyboard, `E0CM`)

The driver installed, the restart, the keyboard plugged (`PnP: device 0 (0627:0001) to Windows' USB drivers`), a token typed. The disable: STOP (minor 4) to the keyboard's devnode, the root hub's FDO and PDO, then the controller, each answered; before them `hidusb.sys` aborted its pipe and selected no configuration (`job 2`, `job 0`). The enable, in order (`kind` 1 the controller, 2 the root hub's PDO, 3 its FDO, 4 the keyboard's devnode):

```
DIAG pnp> kind 1 ... minor 0                     controller START
usbnt: controller start ... started, 6 ports
DIAG pnp> kind 3 ... minor 0 / kind 2 ... minor 0 root hub START
DIAG pnp> kind 4 ... minor 9                     the keyboard's capabilities
DIAG usbdi pnp: func ... minor 0 reported 0 dead 1 dev 00000000 gen 1
DIAG pnp< kind 4 ... minor 0 st 0                its START answered success
usbnt: usbdi: irp c1538ba0 urb b failed c0007000 GET_DESCRIPTOR_FROM_DEVICE, device gone
DIAG pnp> kind 4 ... minor 4                     STOP
DIAG pnp> kind 3 ... minor 7                     the root hub's relations
usbnt: EHCI port 1 connected (225)
usbnt: device 0: 0627:0001 class 00, high speed, EHCI port 1 depth 0, addr 1
usbnt: DIAG covered: device 0 gen 2 held back by dead func c151d000 (pdo c151dbb8, retiring 0)
```

and no line after it but the worker's polling: no REMOVE, no power request, no wait on the core's mutex. The screen and its clock unchanged for over three minutes; Ctrl+Esc opened nothing; QEMU's processor in ring 0, not halted. The keyboard was enumerated again only after its old devnode's START had been answered, which is the first fact the change rests on.

## ME, the change

**`usb-ehci`, the keyboard, `E0CM`.** At the disable `device 0: removed` and `PnP: device 0 (0627:0001) left while stopped: its devnode kept dormant`. At the enable:

```
usbnt: EHCI port 1 connected (225)
usbnt: device 0: 0627:0001 class 00, high speed, EHCI port 1 depth 0, addr 1
usbnt: PnP: device 0 (0627:0001) given back to its stopped devnode
usbnt: device 0: its stopped devnode given back (was device 0)
usbnt: device 0: its START waited 385 ms for its device
```

then `hidusb.sys`'s descriptor requests and interrupt reads served; no failed request. The token typed after; the clock advanced at 60 and 120 s.

**`usb-ehci`, the keyboard, Device Manager's box** (the controller's Properties, "Disable in this hardware profile" ticked, OK; then cleared, OK): the same lines (`waited 370 ms`); while disabled the controller, the root hub, the USB HID device and the HID keyboard marked disabled; after the enable no mark; the token typed.

**`usb-ehci`, the keyboard, the mouse and the stick, `E0CM`:** all three kept dormant and given back (`device 0`, `1`, `2`), the keyboard's START waiting 961 ms, the mouse's and the stick's finding their devices already given back. After: the token typed; the stick written and compared (`RAND2.BIN`, after `RAND1.BIN` before the cycle); the mouse's interrupt reads completed with data after QEMU moved it, and the pointer was seen moved once on a screendump (QEMU's active mouse the USB mouse, `info mice`). No line of the enable's log reports a failed request. The shut down then ended QEMU: S5, D3, the three devices removed, `S5: the controller ... stopped`, the device request returned; both files equal `RAND.BIN` on the host.

**`ich9-usb-ehci1` with its companions, the keyboard and the stick, `E0CM`:** both kept dormant and given back, the keyboard's START waiting 742 ms; the token typed; the stick written and compared before (`RAND1.BIN`) and after (`RAND2.BIN`). Then the standby and the restart of "Answer"; `RAND3.BIN` written after the standby; all three equal on the host.

## 98 SE

**`usb-ehci` alone, first:** the driver installed (the wizard, `D:\RDCU`), a shut down and a cold start, the keyboard plugged: `PnP: device 0 (0627:0001) to Windows' USB drivers`, the HID wizard (`C:\WINDOWS\INF\HIDDEV.INF`), then, after a shut down and a cold start, no request reached the keyboard's devnode and no token arrived. `RDSNAP.BAT`: the devnode `USB\VID_0627&PID_0001\68284-0000:00:07.0-1` at problem 2, and no `USBD.SYS` in `SYSTEM32\DRIVERS`: this image gains `usbd.sys`, which `hidusb.sys` imports, only when Windows' own UHCI driver is installed (`ehci-base-images.md`), and `usb-ehci` has no companion. Not a reading of the change. The blue screen of "Answer" came at this image's first cold start after the install.

**The ICH9 set:** a new overlay; the three wizards for "Standard Universal PCI to USB Host Controller" (`C:\WINDOWS\INF\USB.INF`), then the EHCI's (`D:\RDCU\RDCUEHCI.INF`, "USB 2.0 Enhanced Host Controller (RDC)"), a shut down and a cold start: the driver started (`found EHCI at 00:1d.7 (8086:293a)`, 3 companion controllers). The keyboard plugged, the HID wizard (`HIDDEV.INF`); its requests served at once, no restart asked; a token typed. `E0CM disable` (CR 0): `device 0: removed`, `PnP: device 0 (0627:0001) left while stopped: its devnode kept dormant`. `E0CM enable` (CR 0):

```
usbnt: EHCI port 1 connected (225)
usbnt: device 0: 0627:0001 class 00, high speed, EHCI port 1 depth 0, addr 1
usbnt: PnP: device 0 (0627:0001) given back to its stopped devnode
usbnt: device 0: its stopped devnode given back (was device 0)
```

with no `START waited` line: on 98 SE the keyboard's START came after the giving back. No failed request; a token typed after; the clock ran at 60 and 120 s. A shut down then ended QEMU: S5, D3 with the S5 stop, `device 0: removed`, the controller stopped, the device request returned.

## The ghost start and the place

An independent review of the first fix found three defects (issue 0018, "After an independent review"; design record 0016, section 14, "After an independent review"; questions 564 revised, 565 to 567). The changes, built on `wt/iss18` after `dev` at `d5f0cb4` was merged in (`src/wdm/ehci/core.commit` there: rdc-usb-core `e5884efead15b013e20e94f3b7219b78c3628567`, a detached worktree of it), read on ME on `usb-ehci` alone, a new overlay of the same base, the INF built at the merge with `RdcUsbDebugLevel` 4 (`f51a8d4893741d4398f9e96fe9cd9a797a46307a9abfc9e3092ce613118e1001`). Single readings.

| Image | Bytes | SHA-256 | Read |
|---|---|---|---|
| `00f2419`, qemu flavour | 134,062 | `034791bf5bdf8f92576575b025e1c14cf9bc0cd8f2db39b72c2db97c4ba53cc3` | starts h3 |
| `937d353`, qemu flavour | 134,414 | `195032630990d8cc15d08c5f4299d49d75cf79060bfa1a6c31429cb5ebbab4ae` | start h5 |

The release flavour at `00f2419` (133,356 bytes, `6f495b7e4f8111a61f081af0604f5aed2ff56ed1ca85d1aabd7afd7226fe4bd4`) built with no warning and passed the import check (53 imports); it was not read in a guest.

**The keyboard's disable and enable, `E0CM`, `00f2419`:** `left while stopped: its devnode kept dormant`, then `given back to its stopped devnode`, the START waiting 412 ms; the controller's registers were at `10010000` after the enable and at `febf1000` before it, the place being the controller's PCI location and not its registers; the keyboard typed after.

**The bound, `00f2419`:** the keyboard typed; `E0CM disable`; the keyboard unplugged (`device_del`); `E0CM enable`. The log:

```
usbnt: PnP: device 0 (0627:0001) not found again: its dormant devnode goes
usbnt: PnP: device 0 (0627:0001): START answered, its device gone (ghost)
usbnt: usbdi: device 0: ghost answered a descriptor, type 1
usbnt: usbdi: device 0: ghost answered a descriptor, type 2
usbnt: usbdi: device 0: ghost answered a descriptor, type 2
usbnt: usbdi: device 0: ghost answered SELECT_CONFIGURATION, 1 interface(s)
usbnt: usbdi: device 0: ghost refused URB function 1b
usbnt: usbdi: device 0: ghost held a transfer
usbnt: usbdi: device 0: ghost held a transfer
usbnt: usbdi: device 0: ghost refused URB function 1b
usbnt: usbdi: cancel irp c1463090 req c150fbd0 wire 0
usbnt: usbdi: irp c1463090 done 10000
usbnt: usbdi: irp ff0669a0 completed
```

the same answers as `rdcuxhci.sys`'s ghost in issue 0011's R3a; then the first held read's cancel went through the queues' cancel routine, which hands a request not on the wire to the worker by its cancelled list, and the worker completed a pointer that was not the IRP (`ff0669a0` for `c1463090`). The cause, found later: issue 0022, the worker's move of that list given to the 2000 DDK's `InsertTailList`, which evaluates its entry argument four times, as `RemoveHeadList(...)`. The log ended there; the keyboard plugged again was not enumerated; at 120 s the screen read "Error: 0E : 0028 : C0012D2C", a page fault in ring 0. Ended from the host; the next start ran ScanDisk. Why the cancelled list gave that pointer: issue 0022.

**The bound, `937d353`** (the ghost's held transfers cancelled by a cancel routine of their own and completed there; the driver file replaced in `SYSTEM32\DRIVERS` and read back, 134,414 bytes, before this start): the same sequence to the second `SET_IDLE` refusal, then

```
usbnt: usbdi: irp c146c800 held by a ghost, cancelled
usbnt: usbdi: irp c14fbce0 held by a ghost, cancelled
```

and no failed request after. The clock ran at 60 and 120 s; Ctrl+Esc with the PS/2 keyboard opened Start. The keyboard plugged again: `PnP: device 0 (0627:0001) to Windows' USB drivers`, the old function having been freed at the ghost's remove (the barrier lets the new one through only then), and a token typed with it. Then the keyboard's disable and enable gave it back as before (`waited 385 ms`), the token typed, and a shut down ended QEMU at S5 (S5, D3 with the S5 stop, `device 0: removed`, the controller stopped, the device request returned).

**The host checks of the ghost start and the place:** both flavours with no warning; `test_ehci` 959 checks, `tests/run-host-tests.ps1 -Rebuild` all 35 legs passed; 43 altered copies of `rdcu_ehci_pure.c` (the 22 above as changed for the new found rule, and 21 more: the place, a hub's instance id, the configuration walk, the ghost's request rule), every one failing; the import check (53 imports); the arrival check, 62 permitted regions, 0 differences, its manifest row made again; `check-arrival-sha.ps1` (9 manifests, 250 rows); the settings check (184 settings) and the text check.

**Not read with the ghost start and the place:** 98 SE; a ghost on Windows 2000 or XP (refused there); a device given back behind a hub, or a hub replaced while disabled (a high-speed hub needs the local QEMU build of `ehci-split-hs-hub.md`); a serial-numbered device moved to another port while disabled.

## After issue 0022's fix

Issue 0022 (`docs/issues/0022-ehci-cancelled-list-double-evaluation.md`, fixed in `52bbaf3`), a retired hub devnode that the keep's rule could mark dormant again, and a ghost transfer that could be held past its drain (both fixed in `3536f69`) were found and fixed; `dev` at `cc90375` was merged in (`3e5351a`; `core.commit` unchanged, rdc-usb-core `e5884ef`). Read on ME, `usb-ehci` alone, a new overlay of the same base, the driver installed by the wizard; single readings.

| Image | Bytes | SHA-256 | Read |
|---|---|---|---|
| `3536f69`, qemu flavour | 134,526 | `bc93e21574f984c41f0307fb4b5137c258bb188a5cf121ffa8c8c7927f40a4f5` | start k3 |
| `3536f69`, release flavour | 133,756 | `33c8281c473c2f364cb0925221c4a8c5bce7c3c1120c3036f4bb27d81acccc8b` | not read in a guest |

The INF as in "The ghost start and the place" (`f51a8d48...1001`, `RdcUsbDebugLevel` 4).

- **The keyboard's disable and enable, `E0CM`:** `left while stopped: its devnode kept dormant`, then `given back to its stopped devnode` with no `START waited` line (the START came after the giving back); a token typed before and after.
- **The bound, the keyboard unplugged while the controller was disabled, `E0CM`:** `not found again: its dormant devnode goes`, `START answered, its device gone (ghost)`, the descriptors and the select answered, `SET_IDLE` refused, two reads held, then both `held by a ghost, cancelled`; no failed request; the clock ran at 60 and 120 s; Ctrl+Esc opened Start; the keyboard plugged again was handed to Windows (`PnP: device 0 (0627:0001) to Windows' USB drivers`) and typed.
- **A shut down** then ended QEMU at S5 (S5, D3 with the S5 stop, `device 0: removed`, the controller stopped, the device request returned).

**The checks after issue 0022's fix:** both flavours with no warning; `tests/run-host-tests.ps1 -Rebuild`, all 35 legs passed, `test_ehci` 1,021 checks; 47 altered copies of `rdcu_ehci_pure.c` (the 43 above, the move of issue 0022 twice, the hub keep twice), every one failing; the import check (53 imports); the arrival check, 65 permitted regions, 0 differences; `check-arrival-sha.ps1` (9 manifests, 250 rows); the settings check (184 settings); the text check. Not read: no cancel of a request before the wire with a device behind it was provoked, so issue 0022's path was read only through the first ghost build's crash, before its fix.

## Not read

- The mouse alone; any device behind a hub; a composite device; a device replaced while its controller was disabled (`another device where a dormant devnode stood`). A device unplugged while disabled was read with the ghost start (above).
- Device Manager's path on the ICH9 set; 98 SE by Device Manager's box, with a mouse, and with a stick (the image has no USB storage driver).
- Windows 2000 and XP (a rebalance's STOP would take the same path; their disable removes, and does not).
- The release flavour in a guest; real machines.
