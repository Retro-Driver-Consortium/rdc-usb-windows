# rdcuehci.sys: split transactions behind a high-speed hub, the first readings

The first guest readings of `rdcuehci.sys` running full-speed and low-speed devices behind a high-speed hub, so through rdc-usb-core's EHCI split transactions with one transaction translator, the first release's operation (record 0015; rdc-usb-core's records 0022 and 0023; multiple translators wait for rdc-usb-core's task 3.30). Stock QEMU has no high-speed hub, so these readings use a local QEMU build with a high-speed hub model. Every reading here is an emulator reading, in that build, under TCG, and each is single.

## Answer

**The split transactions ran with no field the model checks found wrong, on Windows ME and Windows 98 SE.** Behind the hub, on `usb-ehci` alone (no companion controller), a full-speed keyboard and a low-speed mouse were enumerated by the core ("full speed, EHCI port 1 hub port 1", "low speed, EHCI port 1 hub port 2"), handed to Windows' HID drivers, and worked: the keyboard's tokens reached COM1 typed with that keyboard alone, and the pointer moved with the USB mouse. A high-speed stick behind the same hub was written and read (`RDSTICK.BAT`, then the host's read of the image). Unplugged and plugged again behind the hub (`device_del`, `device_add`), each device was logged removed, enumerated again and worked again; a hub unplugged with its devices took every one with it. The model's count of split fields found wrong, `x-split-bad`, stayed 0 in every start, over up to 156,831 checked splits.

- **Clear TT Buffer:** with the model told to fail the next split to the keyboard's endpoint 0 and keep that translator buffer busy (`x-tt-stick=2:0`), the core sent `CLEAR_TT_BUFFER` to the hub twice, `wValue` 0020h then 8020h (endpoint 0, address 2, control, OUT then IN), `wIndex` 1, the hub cleared the buffer, and the keyboard went on working; the same on ME with the single and the multiple translator hub and on 98 SE (USB 2.0, section 11.24.2.3; rdc-usb-core's record 0023, question 2: a control endpoint is cleared in both directions).
- **A multiple translator hub kept single:** with the hub offering a second interface setting (`tt=multi`, product 55ACh), no `SET_INTERFACE` reached it (no `usb_hub_set_interface` line, `x-tt-requests` 0 until the injected failure), the splits named its one translator, and the devices behind it worked as behind the single translator hub.
- **The split fields** as the model read them on ME behind the multiple translator hub: the keyboard's interrupt endpoint "hub 1 port 1, full speed, S-mask 01h, C-mask 1Ch", the mouse's "hub 1 port 2, low speed, S-mask 02h, C-mask 38h", the keyboard's endpoint 0 "hub 1 port 1, full speed, masks 0" (EHCI 1.0, section 3.6.2; the C-mask three microframes from the S-mask's plus two, section 4.12.2.1).

What a maintainer may want to see:

1. **On Windows 98 SE with no other USB controller, Windows' HID drivers do not load: `usbd.sys` is not on the system.** The keyboard and the mouse were installed by the HID wizard from `HIDDEV.INF` and their devnodes then had problem 2 after the restart; `SYSTEM32\DRIVERS` held `HIDUSB.SYS`, `HIDCLASS.SYS` and `HIDPARSE.SYS` but no `USBD.SYS`, which 98 SE copies only with its own `usb.inf`, for a UHCI or OHCI controller. With `USBD.SYS` taken from the system's own source cabinets (`C:\WIN98`) into `SYSTEM32\DRIVERS` and a restart, both devices worked. `rdcuxhci.inf` brings `usbd.sys` through its layout file on 98 SE and ME (`Xhci.CopyOS`); `rdcuehci.inf` copies only its own image, on every system (question 430). ME was not affected: its `SYSTEM32\DRIVERS` holds `USBD.SYS` (`RDSNAP.BAT`'s listing).

   **Since this reading.** Commit `131e96bd` added `Ehci.CopyOS`. `rdcuehci.inf` now queues Windows' own `usbd.sys` through `layout.inf` on 98 SE, ME, 2000 and XP (design record 0015, section 3.2). This reading used the earlier INF.
2. **Issue 0016, seen twice more on ME, and narrowed.** At the first start of the driver on a new ME image, with the hub, keyboard, mouse and stick plugged in for the first time, the second run of `RDSTICK.BAT` hung before its first line, as in issue 0016. At that point the controller had completed the last transfer of every device and the driver had retired none: the stick's last bulk IN (its 13-byte status) and bulk OUT, the keyboard's and the mouse's last interrupt IN were all inactive in the guest's memory with no next transfer queued, and the USB keyboard and mouse no longer reached Windows, the PS/2 keyboard still did. This image polls (`RdcUsbUseInterrupts` 0, `USBINTR` 0), so completion made no progress; that no thread was running the core's poll is an inference from this, not read: no thread's state was captured. At the next start (after ScanDisk) the stick was written and read three times, then the keyboard and the mouse were unplugged behind the hub: neither removal was seen, a tablet plugged into root port 2 was not enumerated and the hub was sent no request at all, while the stick still worked; the shutdown stopped at a black text screen. The inference, again not read from any thread's state: the worker's pass (`WorkerThread`, `src/wdm/ehci/rdcu_ehci_pnp.c:339`) had stopped while something still polled. Not seen in the three starts after: the same steps on the same image, one start with a diagnostic image of the same sources that logs the worker's stall, ran every removal and plug. Cause not established (issue 0016; question 431).
3. **A full-speed stick behind the hub could not be made.** QEMU's `usb-storage` has no property that makes it full speed only (this build's `usb-storage` shows none either), and behind a high-speed hub it attaches at high speed; no full-speed bulk device was read through a split, and so no bulk split and no Clear TT Buffer for a bulk endpoint.

## The emulator

A local QEMU build with a high-speed hub model, `qemu-system-x86_64.exe`, SHA-256 `b662418e7458d12aaaf23794e08b5d2ff3bc65dc92aa02d94dede3e7f8cce9d0`, run with its own runtime libraries on `PATH` and its firmware folder given with `-L`; nothing of it is in this repository. What these readings used of it, by behaviour:

- `usb-ehci` with `x-split=on`: the controller checks each split it runs against the hub and device it reaches (the hub's address and port, the speed, the S-mask and C-mask, the maximum packet) and counts them, readable by `qom-get` on the controller: `x-split-checks` (splits checked), `x-split-bad` (a field wrong), `x-split-tt-nak` and `x-split-tt-err` (the translator's NAK and error answers); trace events `usb_ehci_split_ok`, `usb_ehci_split_bad`, `usb_ehci_split_tt`.
- `usb-hub` as a high-speed hub (480 Mb/s) with a transaction translator, `tt=single` (product 55ABh) or `tt=multi` (product 55ACh, a second interface setting for multiple translators), full-speed and low-speed devices behind it reached only by splits through its translator; `CLEAR_TT_BUFFER` and the other translator requests answered and counted: `x-tt-requests`, `x-tt-bad` (a request with a wrong field), `x-tt-clears` (a busy buffer cleared), `x-tt-stuck`; `x-tt-stick=<address>:<endpoint>`, settable with `qom-set`, fails the next non-periodic split to that endpoint and keeps its buffer busy, its splits answered NAK, until a `CLEAR_TT_BUFFER` naming it; trace events `usb_hub_tt_request`, `usb_hub_tt_clear`, `usb_hub_tt_bad`, `usb_hub_tt_stick`, `usb_hub_set_interface`.
- `usb-kbd` and `usb-mouse` with `usb_version=1` (full speed) and `x-low-speed=on` (low speed).

The overlays and sticks were made by `qemu-img` of QEMU 11.1.0, as the earlier EHCI readings were.

## What was read

| | |
|---|---|
| This repository | `wt/ehcitt` from `dev` at `e73ca76`; `src/wdm/ehci` as on `dev` |
| rdc-usb-core | a detached worktree at `9d85f66bcd8b1d2895d5fe334d352e86b67dc5b1`, the commit `src/wdm/ehci/core.commit` names, no change in it |
| The build | `scripts\build-ehci.ps1 -Flavour qemu -CoreDir <core> -Ddk <Windows 2000 DDK>`: 0 warnings, `out\ehci\x86\qemu\rdcuehci.sys` 111,007 bytes, SHA-256 `2dfaf40d0e4facc350ca7642380117a11d42359e7293ef4031d64d46531e4589`, read in every start but one; `rdcuehci.inf` as staged, `276ff178e94841b2b2006c23ecc4afa1d0971a5d57adbc64800df3f35a01fe78` |
| The diagnostic image | one ME start only (below): the same sources with lines added that write the worker's step and a walk of the stack frames to the log when its pass has not ended for 5 s, relinked with a map; not committed, nothing logged by it in that start |
| Windows ME | xHCI98's `vm/t37me/winme-stock-base.qcow2` (SHA-256 `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2`, as `rdcuxhci-first-reading-9x.md` gives it), only read, through one new overlay, deleted after |
| Windows 98 SE | the base `w98se-nonusb.qcow2` of `ehci-base-images.md` (SHA-256 checked, `4fe54dfb...c3c9`), only read, through one new overlay, deleted after |

The guests were run by `tests/guests/rdcu-9x/vm9x.py` as committed with this record: `start` takes `--controller-props`, added to the controller's `-device`, and `--qemu-arg`, one more QEMU argument each; `plug` takes `hub` and `--props`, added to the device's properties, and `--at` as a hub's port path. The machine is the one the earlier EHCI readings ran (`-machine pc -cpu pentium3 -m 256`, standard VGA, no network, `isa-debugcon` on port E9h). With the build named by `RDCU_QEMU` and its libraries on `PATH`:

```
python vm9x.py new --base <image> --dir <work>\me --driver out\ehci\x86\qemu
python vm9x.py --port <qmp> start --dir <work>\me --tag a1 --controller ehci --controller-props x-split=on --qemu-arg=-L --qemu-arg=<firmware folder> --qemu-arg=-trace --qemu-arg=usb_ehci_split_bad --qemu-arg=-trace --qemu-arg=usb_ehci_split_tt --qemu-arg=-trace --qemu-arg=usb_hub_tt_* --qemu-arg=-trace --qemu-arg=usb_hub_set_interface --qemu-arg=-trace --qemu-arg=usb_hub_mtt_alt_fault --qemu-arg=-trace --qemu-arg=usb_hub_attach --qemu-arg=-trace --qemu-arg=usb_hub_detach
python vm9x.py --port <qmp> plug hub --at 1 --props tt=single
python vm9x.py --port <qmp> plug kbd --at 1.1 --props usb_version=1
python vm9x.py --port <qmp> plug mouse --at 1.2 --props usb_version=1,x-low-speed=on
python vm9x.py --port <qmp> plug stick --dir <work>\me --at 1.3
python vm9x.py --port <qmp> hmp "qom-get /machine/peripheral/xh x-split-bad"
python vm9x.py --port <qmp> hmp "qom-get /machine/peripheral/rdhub x-tt-clears"
python vm9x.py --port <qmp> hmp "qom-set /machine/peripheral/rdhub x-tt-stick 2:0"
```

The controller is `xh` and the hub `rdhub` in these commands (`vm9x.py`'s ids). The keyboard token is `RDKBD.BAT` typed with the USB keyboard alone (`ukeys`, `utype`), the stick's write and read `RDSTICK.BAT` (after `md C:\RDC`), the devnodes `RDSNAP.BAT`, as `tests/guests/rdcu-9x/README.md` gives them. A control transfer to the keyboard was made by Caps Lock on it (Windows sets the keyboard's lights with a class request).

## The readings

### Windows ME, the single translator hub

The install as the earlier readings (`usb-ehci` alone, the wizard pointed at `D:\RDCU`), two restarts. The hub plugged on root port 1 bound at once to "USB 2.0 Hub (RDC)" (`USB\RDCUEHCI_HUB&VID_0409&PID_55AB`) with no wizard; the keyboard, mouse and stick each bound by ME with no wizard. The driver's log at the third start:

```
usbnt: device 0: 0409:55ab class 09, high speed, EHCI port 1 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB 2.0 Hub
usbnt: device 0: hub with 8 ports
usbnt: device 0: a hub of 8 ports, as a devnode
usbnt: device 1: 0627:0001 class 00, full speed, EHCI port 1 hub port 1, addr 2
usbnt: device 1: QEMU QEMU USB Keyboard
usbnt: device 1: no driver for this device
usbnt: PnP: device 1 (0627:0001) to Windows' USB drivers
usbnt: device 2: 0627:0001 class 00, low speed, EHCI port 1 hub port 2, addr 3
usbnt: device 2: QEMU QEMU USB Mouse
usbnt: device 2: no driver for this device
usbnt: PnP: device 2 (0627:0001) to Windows' USB drivers
usbnt: device 3: 46f4:0001 class 00, high speed, EHCI port 1 hub port 3, addr 4
usbnt: device 3: QEMU QEMU USB HARDDRIVE
usbnt: device 3: no driver for this device
usbnt: PnP: device 3 (46f4:0001) to Windows' USB drivers
```

| Start | Image | What was done | `x-split-checks` | `x-split-bad`, `-tt-nak`, `-tt-err` | Hub: `x-tt-requests`, `-bad`, `-clears`, `-stuck` |
|---|---|---|---|---|---|
| 3 | build | hub, keyboard (token arrived), mouse (pointer moved, QEMU's active mouse the USB one), stick at its first plug: `RDSTICK.BAT` failed for want of `C:\RDC`, its second run hung (above, 2) | 156,831 at the end | 0, 0, 0 | 0, 0, 0, 0 |
| 4 | build | after ScanDisk: token, pointer, the stick written and read 3 times (the first file equal on the host; the other two not on the stick's image after QEMU was stopped by hand); the keyboard and mouse unplugged behind the hub and plugged again: not seen (above, 2) | 66,827 at the end | 0, 0, 0 | 0, 0, 0, 0 |
| 6 | diagnostic | the keyboard unplugged and plugged again, then the mouse, with no stick: both logged removed and enumerated again, token and pointer after; the stick plugged, written and read twice, a tablet on root port 2 enumerated and unplugged, the keyboard and mouse unplugged and plugged again, token after; the stick unplugged and plugged again, written and read; `x-tt-stick=2:0` and Caps Lock: Clear TT Buffer as in the answer, token after; a shut down with every device plugged in; the stick's three files equal on the host | 153,798 before the injected failure | 0, 0, 1 (the injected failure) | 2, 0, 1, 1 |

The stall's state at the third start, read with QEMU's monitor (`xp`) while it hung: the stick's bulk IN queue head's current qTD at token `00008d00` (not active, 13 bytes done), its bulk OUT's at `00008c00`; the keyboard's interrupt qTD at `80008d00` (8 bytes done), the mouse's at `80008d00` (4 bytes done); each queue head's next qTD pointer terminated; `USBSTS` `C009h` with `USBINT` set and `USBINTR` 0. At the fourth start's stall the hub's interrupt qTD had completed (2 bytes, the port change) and was not followed by another, and in six seconds of the hub's trace (`usb_hub_get_port_status`, `usb_hub_control`) no request reached it, where the core reads every port at least every 2 s (`HubService`, rdc-usb-core `src/common/usbhub.c`). The core's synchronous transfer waits for its completion with no bound once it has timed out and cancelled, polling meanwhile (`XferSync`, `src/common/usbxfer.c:392` to `400`); a worker held there, or held waiting for the core's mutex while another thread polls, fits the fourth start, and a thread blocked without polling fits the third; neither is established.

### Windows ME, the multiple translator hub, and the high-speed stick behind it

Start 7, the build's image again: the hub with `tt=multi` on root port 1 (a new devnode, `USB\RDCUEHCI_HUB&VID_0409&PID_55AC`, bound with no wizard), the keyboard on its port 1, the mouse on its port 2, the stick on its port 3 (high speed, beside the two split devices). Token and pointer; the stick written and read twice, both files equal on the host after the shut down; the keyboard and the mouse unplugged and plugged again, each logged removed and enumerated again; `x-tt-stick=2:0` and Caps Lock: the two `CLEAR_TT_BUFFER` requests with `wIndex` 1, token after; the hub unplugged (devices 0 to 3 logged removed), a single translator hub and the keyboard plugged again, token after. No `usb_hub_set_interface` and no `usb_hub_mtt_alt_fault` line in the start. `RDSNAP.BAT` at the end: the root hub, the hub, the keyboard's `USB\VID_0627&PID_0001` and its `HID` child, problem 0. Counters before the hub was unplugged: `x-split-checks` 104,321, `x-split-bad` 0, `x-split-tt-nak` 0, `x-split-tt-err` 1; hub 2, 0, 1, 1.

### Windows 98 SE

The install from `D:\RDCU` (Enter, Enter, Alt+L, the folder), a restart; the hub bound with no wizard; the keyboard and the mouse each raised the HID wizard, which found `C:\WINDOWS\INF\HIDDEV.INF` and asked for a restart. After it, both devnodes had problem 2 and neither device reached Windows (above, 1). `USBD.SYS` extracted from `C:\WIN98`'s cabinets into `SYSTEM32\DRIVERS` (`for %f in (C:\WIN98\*.CAB) do extract /y /l C:\WINDOWS\SYSTEM32\DRIVERS %f USBD.SYS`), a shut down and a cold start: the token arrived and the pointer moved with the USB mouse; the keyboard and the mouse unplugged and plugged again behind the hub, each logged removed and enumerated again, token after; `x-tt-stick=2:0` and Caps Lock: the same two requests, `wIndex` 1; then the hub unplugged with its devices and the multiple translator hub plugged with the keyboard and mouse behind it: token and pointer, no `SET_INTERFACE`. Counters: with the single translator hub `x-split-checks` 43,754, `x-split-bad` 0, `x-split-tt-nak` 0, `x-split-tt-err` 1, hub 2, 0, 1, 1; at the end `x-split-checks` 66,887, `x-split-bad` 0, the multiple translator hub 0, 0, 0, 0. No stick: 98 SE has no USB storage class driver.

## Not read

- Windows 2000 and XP: the NT guest scripts (`tests/guests/rdcu-nt`) start the xHCI controller only, and no EHCI script for those systems is in the repository (question 432).
- A full-speed bulk device behind the hub, so a bulk split and a bulk endpoint's Clear TT Buffer (above, 3); isochronous splits (QEMU's `usb-audio` behind the hub was not tried).
- The interrupt mode (`RdcUsbUseInterrupts` 1); the release flavour.
- The hub's own errors (`x-mtt-alt`, a translator reset), which nothing here asks for: the driver never selects the multiple translator setting.
- The cause of the stalls (above, 2), and whether the stick's first plug, the hub or the first install of ME's drivers is needed for them.

## Questions this reading leaves

Questions 430 to 434 in `docs/roadmap.md`, each decided under the maintainers' standing instruction by its recommended option, an independent review still to check them.
