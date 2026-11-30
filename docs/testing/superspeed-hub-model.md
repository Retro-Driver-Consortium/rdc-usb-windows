# A USB 3 hub in QEMU: the model, checked with Linux and with Windows 10's own drivers

Roadmap task 4.2 asks for both halves of a USB 3 hub, each with its own entry. Stock QEMU has no USB 3 hub: its `usb-hub` is a full-speed hub. This record is about a local QEMU build with a model of one. It says what the model does and how two systems with their own USB stacks ran against it: a Linux guest, and Windows 10 with its own `usbxhci`, `usbhub3` and `usbstor`. The maintainers ruled that each model is checked this way before any reading of this repository's driver on it counts. None of this repository's drivers ran here. The driver's readings behind the model are written as jobs and are not read yet in a guest (below, "This driver's readings"). Every reading here is an emulator reading, and each is single.

## Answer

**Both systems ran a SuperSpeed stick behind the model's SuperSpeed half and a High-Speed stick behind its USB 2.0 half. Each half was enumerated as a hub of its own, and both halves carried one container ID.**

- **Linux**: 23 of 23 checks passed. `lsusb -t` showed the SuperSpeed half as a 4-port hub at 5000M, with a stick at 5000M and a second SuperSpeed hub at 5000M behind it; that second hub carried a stick at 5000M. It showed the USB 2.0 half as an 8-port hub at 480M, with a stick at 480M, a keyboard at 12M and a mouse at 1.5M.
- **Windows 10**: 27 of 27 checks passed. Both SuperSpeed hubs (product 55ADh) and the USB 2.0 half (product 55ABh) ran on the `USBHUB3` service, status OK, problem code 0. Every USB device was OK.
- **The model's counters**: in both, the controller's checks of the slot contexts each system wrote found nothing wrong, and both SuperSpeed hubs' `x-hub-bad` counters stayed at zero.
- **A link that fell to SS.Inactive** was brought back by a warm reset, on both systems.

- **Pairing:** the two halves' BOS descriptors carry the same Container ID.
  - Linux reported `102f6a3c-4e9d-8a4b-a1f5-5b2d7e9c0a11` for both. It also linked the halves' ports as peers (`1-1-portN` with `2-1-portN`, and root `usb1-port1` with `usb2-port1`).
  - Windows gave both hubs the container `{102F6A3C-4E9D-8A4B-A1F5-5B2D7E9C0A11}`.
  - The second SuperSpeed hub, which was given no container ID, got one of its own.
- **Depth:** `SET_HUB_DEPTH` reached the first SuperSpeed hub with 0 and the one behind it with 1, on both systems. Each value matched the hub's tier (`x-depth-bad` 0).
- **The warm reset:** the model was told to drop the link of the port under the first stick to SS.Inactive (`x-link-fault=1`).
  - Linux logged `usb 2-1-port1: do warm reset, full device` and reset the stick.
  - Windows sent `BH_PORT_RESET` itself. The model's trace shows `warm 1 (asked warm 1), link was 0x6`, 6 being SS.Inactive.
  - On both, the stick worked after the reset, and the model counted one warm reset.
- **Unplug and plug:** the SuperSpeed stick was unplugged and plugged again behind the SuperSpeed half. Both systems enumerated it again and read it.
- **Data:**
  - Linux wrote 16 MiB to each of the three sticks and read it back identical.
  - Windows read an 8 MiB file on each stick, the host's SHA-256 matching, before and after the unplug and the fault. It also wrote 1 MiB to each stick before and after. The host read those files back from the images after the shutdown, and the SHA-256 Windows printed for each matched.
  - Linux read 64 MiB from the SuperSpeed stick at 849 MB/s, above the 60 MB/s that USB 2.0's 480 Mbit/s carries. This rate is the emulator's: QEMU is not bound by the link's rate, so it does not show a 5 Gbit/s link at work. The 5 Gbit/s is shown by the speed each system reported and by the slot context speed each wrote (4, SuperSpeed, which the model checked).

## The emulator

The model is a local QEMU build. It starts from QEMU (https://gitlab.com/qemu-project/qemu.git) version 11.1.2, with the high-speed hub model of `ehci-multi-tt.md` (local branch `ehci-tt` at `4cb9ba4`) and this model on top of it. The model is local commit `cca4eb074ece3dd05b4022e070d902b4b406b819` of branch `qmodel-b`; it is GPL code, kept outside this repository, and not in stock QEMU. At that commit, the SHA-256 of `hw/usb/dev-hub3.c` is `c4c52a4505afd8bb69bc1001fc22e0bbbdd8a2bfce0ddc9817bc00625a837203`, of `hw/usb/dev-hub.c` `47b21be9da7ed2ada8689be12b24cf8b688f2201b5b9f0b9d959bbb2609c89b6`, and of `hw/usb/hcd-xhci.c` `08f30d54bd8e16239d896581e59ffe9baac7384664848bfa0c385e2e69cf6a69`, each as committed. It was built with its MSYS2 UCRT64 toolchain; the build's `qemu-system-x86_64.exe` has SHA-256 `7dbf94aeced512effb227b7004aae8e7d5e50e22a19ae9757652aa0c4aa8cefe`.

The build's runtime folder must come first on `PATH`, ahead of any other QEMU or mingw runtime. Started with its runtime folder last on `PATH`, after another QEMU's and another mingw runtime's folders, the build ended with a process failure (0xC0000374, heap corruption, or 0xC0000005) within 20 s of starting with `-boot order=c`, with no disk and no USB device. With its runtime folder first, the same binary and the same command line ran for the 20 s. That two-way comparison is all that was run: that the failure came from the other folders' DLLs being loaded is an inference from it. The model's own code was not in the failing line. Other options may meet the same failure.

All of the following is off unless asked for. With none of it on, the build's devices behave as before.

- **`usb-hub3`**: the SuperSpeed half of a USB 3 hub, after USB 3.2 chapter 10.
  - **Descriptors**: device class 9, protocol 3, bcdUSB 0300h, `bMaxPacketSize0` 9. The status change endpoint has a SuperSpeed companion. The hub descriptor is type 2Ah, 12 bytes (Table 10-5): `ports` (default 4, at most 15), per-port power switching, `bPwrOn2PwrGood` 5, `wHubDelay` 40h. The BOS carries the USB 2.0 Extension, SuperSpeed USB and Container ID capabilities (9.6.2); the Container ID comes from `container-id`, or is a random one of its own when none is given.
  - **Requests**: `SET_HUB_DEPTH` (10.16.2.9), refused above 4 and counted in `x-depth-bad` when it is not the hub's tier. `GET_PORT_ERR_COUNT` (10.16.2.5). `GET_PORT_STATUS` with `wPortStatus` and `wPortChange` at SuperSpeed (Tables 10-13 and 10-14): the link state field, `PORT_POWER` at bit 9, and `C_BH_PORT_RESET`, `C_PORT_LINK_STATE` and `C_PORT_CONFIG_ERROR`.
  - **Ports**:
    - After a reset of the hub, every port is powered off until the host powers it. A port's connection comes `bPwrOn2PwrGood` after `PORT_POWER`. A SuperSpeed port is enabled when its link trains, with no reset needed.
    - A port reset takes 10 ms of virtual time, with `PORT_RESET` set. A hot reset asked in U3, Loopback, Compliance Mode or SS.Inactive is done as a warm one (7.4.2). A finished reset sets `C_PORT_RESET`, and `C_BH_PORT_RESET` too when it was warm.
    - `PORT_LINK_STATE` accepts U0, U3, SS.Disabled and Rx.Detect.
    - The port also takes U1 and U2 timeouts, the remote wake mask, and `FORCE_LINKPM_ACCEPT`.
  - **Device and interface requests**: device `U1_ENABLE`, `U2_ENABLE` and `LTM_ENABLE`, and interface `FUNCTION_SUSPEND` with its remote wake enable.
  - **Refusals**: `x-hub-bad` counts selected malformed or out-of-state requests, most of them stalled. Some stalls are not counted, such as a `GET_PORT_STATUS` naming no port. `SET_HUB_DEPTH` before configuration is counted but accepted.
  - **Fault injection**: `x-link-fault=<port>[:inactive|compliance|config]` drops a trained link at run time.
  - **Counters**: `x-hub-depth`, `x-hot-resets`, `x-warm-resets` and `x-link-faults`.
  - **Downstream ports are SuperSpeed only**: a device with no SuperSpeed descriptors cannot be plugged into one.
- **`usb-hub` with `container-id=<uuid>`** (with `tt=single` or `tt=multi` only): the hub becomes the USB 2.0 half of a USB 3 hub. Its bcdUSB is 0210h, and its BOS carries the USB 2.0 Extension (no LPM) and that Container ID.
- **`qemu-xhci` with `x-split-ports=on`**: each connector has a USB port per half. USB ports 1 to `p3` are the SuperSpeed halves (xHCI ports 1 to `p3`). USB ports `p3`+1 to `p3`+`p2` are the USB 2.0 halves. So connector *n* is USB port *n* and USB port `p3`+*n*, and both halves of a USB 3 hub can sit on one connector. Stock `qemu-xhci` keeps one USB port per connector, which a device takes at its fastest speed.
- **`qemu-xhci` with `x-route-check=on`**: the Slot Context a guest writes is checked against where the device sits (xHCI 1.2, section 6.2.2). Each finding is counted in `x-route-bad` and traced (`usb_xhci_route_bad`); `x-route-checks` and `x-route-hubs` count the checks.
  - At Address Device: the speed; the Route String with no port after a zero nibble; the TT Hub Slot ID, TT Port Number and MTT of a low- or full-speed device behind a high-speed hub, and all three zero for any other device; the Hub flag, Number of Ports and TTT zero. Each SuperSpeed hub on the way must have had its depth set. A device behind a SuperSpeed hub port that is not up is refused.
  - At Configure Endpoint: a function's Hub flag and Number of Ports zero. For a hub flagged as one, its Number of Ports, and at high speed its TTT and MTT. A hub configured with the Hub flag clear is not counted: Linux sends the hub's fields in a later Configure Endpoint.

**What the model does not do:**
- U1 and U2 entry, the device's Function Wake notification, over-current, and a SuperSpeedPlus hub's extended port status are not modelled.
- Every reset that reaches the hub is modelled as a power-on reset (its ports powered off); a hot reset passed on to the downstream links is not.
- Packets still reach a device whose hub port went down after it was addressed.
- A device the hub resets is reset without the controller first stopping its transfers.
- The model is not migratable.

## The readings

Both guests ran on the local machine, through the shared guest queue, under WHPX. Each was a single run.

| | |
|---|---|
| Linux | Kubuntu 26.04.1 desktop live image, only read (kernel and initrd booted directly, `boot=casper`), `-machine q35 -cpu max -smp 2 -m 3G` |
| Windows 10 | Windows 10 Pro 22H2 x64, build 19045, the project's base image (SHA-256 `6ceaadee93418bb8ddd90b099c45878256403b5c4ae515b087f9c0f971cbe2a5`), only read, through a new qcow2 overlay deleted after; `-machine pc -cpu max -smp 2 -m 4096`; no driver of this project installed |

The USB devices, the same for both:

```
-device qemu-xhci,id=xh,p2=4,p3=4,x-split-ports=on,x-route-check=on
-device usb-hub3,id=h3,bus=xh.0,port=1,container-id=3c6a2f10-9d4e-4b8a-a1f5-5b2d7e9c0a11
-device usb-hub,id=h2,bus=xh.0,port=5,tt=single,container-id=3c6a2f10-9d4e-4b8a-a1f5-5b2d7e9c0a11
-device usb-storage,id=ss1,bus=xh.0,port=1.1,drive=d1,serial=SS1
-device usb-hub3,id=h3b,bus=xh.0,port=1.2
-device usb-storage,id=ss2,bus=xh.0,port=1.2.1,drive=d2,serial=SS2
-device usb-storage,id=hs1,bus=xh.0,port=5.1,drive=d3,serial=HS1
-device usb-kbd,id=kb,bus=xh.0,port=5.2,usb_version=1
-device usb-mouse,id=ms,bus=xh.0,port=5.3,usb_version=1,x-low-speed=on
```

The model was given the Container ID as a UUID string. Linux printed the UUID's first three fields with their bytes reversed (`102f6a3c-4e9d-8a4b-...`). Windows printed the same bytes as a GUID, `{102F6A3C-4E9D-8A4B-...}`. Both read the same 16 bytes.

### Linux

| Read | Seen |
|---|---|
| Speeds (`lsusb -t`) | bus 2: hub 4p 5000M; behind it a stick 5000M and a hub 4p 5000M with a stick 5000M; bus 1: hub 8p 480M; behind it a stick 480M, a keyboard 12M, a mouse 1.5M |
| Container ID (`lsusb -v`) | the same on both halves; another on the second SuperSpeed hub |
| Peers (`/sys/.../peer`) | `usb1-port1` with `usb2-port1`; `1-1-port1` to `1-1-port4` with `2-1-port1` to `2-1-port4` |
| Data | 16 MiB written and read back identical on each stick; 64 MiB read from the SuperSpeed stick at 849 MB/s |
| Unplug, plug | the SuperSpeed stick gone from `lsusb -t`, then back at 5000M |
| Link fault | `link state change`, five `Wait for inactive link disconnect detect`, `do warm reset, full device`, `reset SuperSpeed USB device number 6`; the stick back at 5000M |
| Counters at the end | depth 0 and 1, `x-depth-bad` 0, `x-hub-bad` 0 on both hubs; `x-warm-resets` 1 and `x-link-faults` 1 on the first; `x-route-checks` 61, `x-route-bad` 0, `x-route-hubs` 6; the USB 2.0 half's `x-tt-bad` 0 |

### Windows 10

| Read | Seen |
|---|---|
| The hubs (`Get-PnpDevice`, `Get-PnpDeviceProperty`) | `USB\VID_0409&PID_55AD` at `Port_#0001.Hub_#0001` on `ROOT_HUB30`, `USB\VID_0409&PID_55AB` at `Port_#0005.Hub_#0001` on `ROOT_HUB30`, and `USB\VID_0409&PID_55AD` at `Port_#0002.Hub_#0002` behind the first; each service `USBHUB3`, status OK, problem 0 |
| Container | the first two `{102F6A3C-4E9D-8A4B-A1F5-5B2D7E9C0A11}`; the third its own |
| The sticks | `USB\VID_46F4&PID_0001\SS1` and `\SS2` with a 55ADh hub as parent, `\HS1` with the 55ABh hub; their `USBSTOR` disks OK |
| Keyboard and mouse | both HID devices OK; a token typed on the full-speed keyboard behind the USB 2.0 half's TT alone reached COM1 |
| Data | an 8 MiB file on each stick read with the host's SHA-256, before and after the unplug and the fault; 1 MiB written to each stick at each stage, its SHA-256 as Windows printed it matched by the host's read-back of the image after the shutdown |
| Link fault | Windows sent `BH_PORT_RESET` (trace: `warm 1 (asked warm 1), link was 0x6`); the stick read again after |
| Counters at the end | depth 0 and 1, `x-depth-bad` 0, `x-hub-bad` 0; `x-warm-resets` 1; `x-route-checks` 63, `x-route-bad` 0, `x-route-hubs` 6; `x-tt-bad` 0 |

The Windows rig wrote each stick as a raw image whose MBR disk signature was its own. With every stick made by QEMU's `vvfat` driver, all of them carried the medium's signature, and Windows took them offline (`partmgr` event 58).

## This driver's readings

`tests/guests/rdcu-nt/run_rdcu.py --usb3-hub` runs the rdcuxhci reading's phases behind this model, in a QEMU build that has it:
- both halves on connector 4;
- the stick behind the SuperSpeed half, and in the start after phase 2's restart behind the USB 2.0 half;
- the keyboard and mouse on USB 2.0 root ports, the tablet behind the USB 2.0 half;
- the hub's and the route checks' trace for each start.

The readings of 2000, XP, 7 x86, 7 x64 and 10 x64 with it are written as guest jobs. They are not read yet in a guest. 98 SE and ME have no hub leg in `tests/guests/rdcu-9x` yet. Task 4.2 stays open.

## Not read

- This repository's drivers behind the model, on any system.
- U3 at a SuperSpeed hub port: the runtime-suspend command picked the High-Speed stick (`1-1.1`), which stayed active. No suspend of the SuperSpeed stick was asked for, so no host-requested U3 was read.
- Remote wake, `x-link-fault` with `compliance` or `config`, the multiple-TT hub as the USB 2.0 half, a SuperSpeedPlus hub.
- Windows 10 x86, and any other system with its own USB 3 stack.
- Any real USB 3 hub.

## Questions

Questions 1093 to 1095 in `docs/roadmap.md`.
