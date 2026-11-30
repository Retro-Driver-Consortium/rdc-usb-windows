# QEMU models of tasks 4.3, 4.4, 4.5 and 6.5, and their checks

Four models were added to a local QEMU build so that roadmap tasks 4.3 (SuperSpeedPlus), 4.4 (the BOS descriptor at High and Full Speed), 4.5 (a SuperSpeed link that keeps failing, moved to USB 2.0) and 6.5 (controller quirks: identity, xHCI 0.96, the VL805's speed table) can be read in guests. Each model is an opt-in option of `qemu-xhci` or of the USB devices: with none set, the controller and the devices are QEMU's own. As the maintainers decided, each model was checked first with a Linux guest and with Windows 10's own USB drivers, before any reading of this repository's driver counts. This record says what each model does and what those checks read. The checks on the original build used Linux and Windows 10 drivers. Readings with `rdcuxhci.sys` on later builds are linked below. Every reading here is an emulator reading, and each is single.

## Answer

**Each model shows its controller or device as intended to a Linux guest and to Windows 10's own drivers.** A high-speed and a full-speed device declaring USB 2.1 had their BOS read by both systems, and each of the four BOS failures was seen by both: Linux went on without the BOS for `stall`, `short` and `bad` and gave up on `upset`; Windows 10 left every failing device with problem code 10. A stick on a port reporting speed ID 5, 6 or 7, with or without a PSI table, was named Gen 2x1, Gen 1x2 and Gen 2x2 at 10, 10 and 20 Gbit/s by Linux and was enumerated and served by Windows 10, which wrote speed 4 in its Slot Context. A SuperSpeed link in SS.Inactive, Compliance Mode or flapping put the stick on the USB 2.0 port after its set number of failures under both systems; a disable written to the port, and the move after it, were checked under Linux alone; Windows 10 showed `Unknown USB Device (Port Reset Failed)` for a link that never gives up. The VL805, Intel 9 series and 0.96 identities were chosen by name and version by both systems' drivers, Linux with a quirk word of its own for each.

## The build

| | |
|---|---|
| Source | the QEMU tree of the usb4-emu project, QEMU 11.1.2, local branch `qmodel-a` from the branch of `ehci-split-hs-hub.md` (`ehci-tt`, at `4cb9ba4`), nothing published; GPL, nothing of it in this repository |
| Commits | `1669ee9` (task 4.4), `cd2c0ff` (task 4.3), `2e83fd5` and `ef2fd28` (task 6.5), `862ca70` (task 4.5), then `9d0c045`, `992811e` and `73f91e2` (model fixes), each read by an independent review of the QEMU changes, its last verdict: use |
| Binary | `qemu-system-x86_64.exe` built at `73f91e2` (x86_64-softmmu, the MSYS2 UCRT64 toolchain of usb4-emu), SHA-256 `4cc534443305af045c8e7478835a0fe7fce6c6eb23062d483dc21119a91062a8`; `qemu-img.exe` `d25626dea4e724da7563e181b54e3584d0cfb31cf57d2b6511de6a74196ea58f`; run with its runtime libraries on `PATH` and its firmware folder given with `-L`. The original Linux and Windows 10 model checks ran on this binary |

This build covers the four models named above. The separate task 11.27 composite fixture patches and build are recorded in [qemu-composite-storage.md](qemu-composite-storage.md) and design record 0098.

## The models

### Task 4.4: `x-bcdusb` and `x-bos` on a USB device

Properties of every USB device whose descriptors QEMU serves itself (`usb-kbd`, `usb-mouse`, `usb-tablet`, `usb-storage` and the rest; refused on `usb-host` and `usb-redir`):

- `x-bcdusb=<BCD 0x0100..0x0299>`: the `bcdUSB` of the device descriptor (and the device qualifier) while the device runs at High, Full or Low Speed; at SuperSpeed the device's own descriptor stands. With 0210h or more the BOS carries the USB 2.0 Extension capability even for a device with no high-speed descriptors; one added this way claims no LPM (the extension QEMU already gives a high-speed device is unchanged).
- `x-bos=ok|stall|short|bad|upset`, settable while the guest runs: how `GET_DESCRIPTOR(BOS)` is answered. `stall` stalls it; `short` answers a read longer than the 5-byte header with the header alone; `bad` declares `wTotalLength` 4, less than the header's own size; `upset` stalls the request and every control request after it until the device's next bus reset (a device the request upsets, the case rdc-usb-core's `Usb2BosSkip` retries without the BOS).
- Counters `x-bos-requests`, `x-bos-faults`, `x-bos-upset-stalls` (`qom-get`); trace events `usb_desc_x_bcdusb`, `usb_desc_bos`, `usb_desc_bos_fault`, `usb_bos_upset_stall`, `usb_bos_upset_clear`.

USB 2.0 Link Power Management itself is not modelled (QEMU's xHCI has no hardware LPM), and rdc-usb-core does not enable it.

### Task 4.3: SuperSpeedPlus ports on `qemu-xhci`

- `x-usb3-rev=<BCD 0x0300..0x0399>`: the revision of the USB3 Supported Protocol capability (xHCI 1.2, section 7.2).
- `x-usb3-psi`, `x-usb2-psi=<dword>+<dword>...`: the PSI table of a protocol group (its PSIC and PSI dwords, section 7.2.1).
- `x-port-speed=<USB3 port>:<speed ID>+...`: the Port Speed PORTSC reports for a SuperSpeed device on that port (section 5.4.8).
- `x-port-lanes=<USB3 port>:2+...`: PORTLI reports Rx and Tx Lane Count 1 (two lanes each way) while the port is connected (section 5.4.10).
- When `x-usb3-rev` is set or either PSI table is not empty, the extended capabilities are generated and served at BAR offset 2C00h, HCCPARAMS1's xECP pointing there (section 5.3.6); the two capabilities at 20h then read 0. Port Speed follows the tables: the entries at 1.5, 12 and 480 Mb/s of a USB2 table and the symmetric 5 Gb/s SuperSpeed entry of a USB3 table give the IDs reported for those speeds. `x-psi-check` (on by default) refuses an `x-port-speed` ID absent from a USB3 PSI table that is not empty, or, with no table (PSIC 0), outside the default IDs of the group's revision (4; 4 and 5 for 3.1; 4 to 7 for 3.2), a PSIC of 0 with another revision, a USB3 table with no 5 Gb/s entry, and a USB2 table that does not list all three USB 2.0 rates; `x-psi-check=off` lets such a table through on purpose (the VL805 case below).
- Trace events `usb_xhci_xcap`, `usb_xhci_port_ssp`, and `usb_xhci_slot_speed`: the root port and the speed a guest wrote in the Slot Context at Address Device, which is what its driver decoded.

The device stays QEMU's SuperSpeed device: its descriptors and BOS carry no SuperSpeedPlus capability (question 1085), and the transfer rate under the emulator is not bound by the link speed reported.

### Task 4.5: `x-link-fail` on `qemu-xhci`

`x-link-fail=<USB3 port>:<n>:<mode>+...`, on USB3 ports that have a USB 2.0 pair. The modes, for a SuperSpeed device on the port:

- `inactive`: the link shows SS.Inactive (PLS 6), CCS and PED clear, PLC set, at the connection and again after every warm or hot reset;
- `compliance`: Compliance Mode (PLS 10) likewise, with no change bit (xHCI raises none for it; Linux, for one, finds Compliance Mode by polling on the controllers it lists);
- `flap`: the link trains (U0, CSC) and drops 30 ms later (RxDetect, CSC, the slot's transfers ended), coming back 50 ms after as a new connection, again and again;
- `ok`: the link trains as QEMU's own.

After the n-th failure (n above 0) the device gives SuperSpeed up and, 200 ms later, connects on the paired USB 2.0 port at its best USB 2.0 speed (question 1084); with n = 0 it never gives up by itself. On a modelled port, PED = 1, or PLS = Disabled with LWS, while the device is on the SuperSpeed side sends the link to SS.Disabled (CCS, PED and Port Speed clear, CSC where the link was connected, the slot detached; question 1083) and the device to the USB 2.0 port 200 ms later. SS.Disabled is held, port resets and other link-state writes ignored, until PLS = RxDetect with LWS or a controller reset. The device stays on the USB 2.0 port until it is unplugged; the connector is then whole again. PORTSC's change bits and writable controls are kept through every modelled transition. Counters `x-link-fails`, `x-link-fallbacks`, `x-link-disables` on the controller's `xhci-core` child; trace events `usb_xhci_link_fail`, `_disable`, `_fallback`, `_rearm`, `_restore`.

### Task 6.5: identity, interface version, the VL805's speed table

- `x-pci-vendor-id`, `x-pci-device-id`, `x-pci-subsystem-vendor-id`, `x-pci-subsystem-id`, `x-pci-revision` on `qemu-xhci` and `nec-usb-xhci`: the identity the function reports, so that a driver's controller list selects it. Identity only: nothing of the named controller's behaviour comes with it (question 1086).
- `x-hciversion=<BCD 0x0090..0x0199>`: the HCIVERSION reported (section 5.3.2), as 0096h; the version field only.
- The VL805 case: `x-pci-vendor-id=0x1106,x-pci-device-id=0x3483,x-usb2-psi=0x01E00023,x-psi-check=off`, a USB2 group whose PSI table lists High Speed alone (PSIV 3, 480 Mb/s); full- and low-speed devices on its root ports report the default IDs 1 and 2, which the table does not list.

The BOS, SuperSpeedPlus, link-failure and HCIVERSION models block migration while in use (their state is not migrated); the PCI identity properties alone add no blocker. Not modelled: a failure of the forced `msi=on` or `msix=on` set-up of the PCI function after the core has started still leaves the core as stock QEMU leaves it (the review's stated limit).

## The guests of the checks

| | |
|---|---|
| Linux | Kubuntu 26.04.1 desktop amd64 live image, read only, SHA-256 `831e4d4bb85098339ba43d3502cd6619b27e76daf37246a084cd68a6413090b8`, started with the kernel and initial RAM disk usb4-emu keeps for it (`vmlinuz` `0ad39b13e289e1a5cf806d14541ac8f221eefe849017f5915e0846917ed67785`, `initrd` `0d34300a307d5dd3fbb0ff61e5b43ee3887bcc2d0f6523d600714767f6df4092`), `-machine q35 -accel whpx -cpu max -smp 2 -m 3G`, `systemd.unit=multi-user.target`, a shell on COM1 |
| Windows 10 | the Windows 10 Pro 22H2 x64 base (build 19045.2965, no USB controller at its installation), SHA-256 `6ceaadee93418bb8ddd90b099c45878256403b5c4ae515b087f9c0f971cbe2a5`, only read, through a new overlay deleted after each run; `-machine pc -accel whpx -smp 2 -m 4096`; Windows installed its own `usbxhci.sys` and hub drivers for each controller; commands typed into Run with their output sent to COM1 (`pnputil /enum-devices /connected`) |

Both were driven by host scripts outside this repository (QMP, the serial console, the QEMU trace), each run queued on this machine. The Linux kernel's own messages and `sysfs` are the Linux reading; for Windows, the device list and its status, the counters and the QEMU trace (what the driver wrote in each Slot Context).

## The checks

### Task 4.4

**Linux** (29 steps, 0 failed). At start, on `qemu-xhci` (`p2=4,p3=4`): a high-speed `usb-kbd` with `x-bcdusb=0x0210` (root port 1), a full-speed `usb-mouse` (`usb_version=1`) with the same (port 2), a high-speed `usb-tablet` with `x-bcdusb=0x0210,x-bos=stall` (port 3). `sysfs` gave each `version` 2.10 at 480, 12 and 480 Mbit/s; `lsusb -v` read a BOS with one capability, the USB 2.0 Extension, for the keyboard (LPM claimed, as QEMU's high-speed devices have it) and for the mouse (no LPM, the extension added by `x-bcdusb`); the kernel logged `unable to get BOS descriptor or descriptor too short` for the tablet and enumerated it. The counters: the keyboard's BOS asked, no fault; the tablet's four requests, four faults. Hot-plugged on port 4 in turn: a keyboard with no option (`version` 2.00, its BOS never asked); `x-bos=short` (`unable to get BOS descriptor set`, the keyboard enumerated, one fault); `x-bos=bad` (enumerated, the kernel silent, one fault); `x-bos=upset` (the kernel's four attempts, three port resets between them, each ending `can't read configurations, error -32`, then `unable to enumerate USB device`, 20 control requests stalled, the upset ended by each port reset: Linux has no retry without the BOS for a device it does not list); then, `x-bos` set back to `ok` and the device unplugged, a new keyboard with `x-bcdusb=0x0210` on the port enumerated at 2.10. Every fault mode traced at least once.

**Windows 10** (two runs, 24 and 4 steps, 0 failed; an earlier run whose hot-plugged keyboards took the host's typed keys away from the boot keyboard is not counted). The same three devices at start: the high-speed keyboard and the full-speed mouse declaring 2.10 each had their BOS asked once, no fault, and were started on Windows' HID drivers; the tablet whose BOS stalls was asked for it four times and was left with problem code 10 (`CM_PROB_FAILED_START`, status C000000Eh), under an instance id built from its location, not its serial. A second run read a control: a plain `usb-tablet` and one declaring 2.10 with a working BOS were both started, the one whose BOS stalls again problem code 10. Hot-plugged on port 4, a mouse with `x-bos=short`, then `bad`, then `upset`: four enumeration attempts each, eight BOS requests for `short` (255 bytes then 12 per attempt) and four each for `bad` and `upset`; Windows reset the port between attempts (the upset ended by three bus resets, no other control request stalled while it lasted), and each was left with problem code 10. So Windows 10's own stack does not serve a High- or Full-Speed device declaring 2.10 whose BOS fails in any of these ways, where Linux served the `stall`, `short` and `bad` ones; rdc-usb-core's rule, to go on without the BOS and retry without it after an upset (`Usb2BosSkip`), is more tolerant than both.

### Task 4.3

**Linux** (two runs, 6 steps each, 0 failed). `qemu-xhci` with `x-usb3-rev=0x0320`, `x-port-speed=1:5+2:6+3:7`, `x-port-lanes=2:2+3:2`, a `usb-storage` stick on each USB3 port: once with a PSI table of four entries (`x-usb3-psi=0x00050134+0x000A4135+0x000A4136+0x00144137`: ID 4 at 5 Gb/s SuperSpeed, IDs 5 and 6 at 10 Gb/s and ID 7 at 20 Gb/s SuperSpeedPlus, all symmetric), once with no table (PSIC 0, the default IDs of a 3.2 group). Both times the kernel said `Host supports USB 3.2 Enhanced SuperSpeed` and `new SuperSpeed Plus Gen 2x1`, `Gen 1x2` and `Gen 2x2 USB device` for ports 1 to 3 and `new SuperSpeed USB device` for port 4; `lsusb -t` gave 10000M, 10000M/x2, 20000M/x2 and 5000M; `sysfs` gave `speed` 10000, 10000, 20000, 5000 with `rx_lanes`/`tx_lanes` 1, 2, 2, 1; 1 MiB read from each stick.

**Windows 10** (two runs, the same two configurations). Windows' own `usbxhci.sys` started the controller and each stick enumerated, its `USBSTOR` disk started and listed by `wmic diskdrive` (8,225,280 bytes each), in both runs. The trace showed PORTSC reporting IDs 5, 6 and 7 (with two lanes for 6 and 7) and Windows writing Slot Context speed 4 for every stick, these three included: the speed field holds the SuperSpeed class there, not the ID. The rate Windows itself reports for a device was not read (no command of the guest shows it), so this check shows that the stack accepts these ports and tables, not that it named the rates. The trace's `slot context speed 4` lines failed the check's own expectation of 5, 6 and 7, an expectation of the script, not of the model (1 of 4 steps failed in each run, the other 3 passed).

### Task 4.5

**Linux** (42 steps, 0 failed). `qemu-xhci` with `p2=6,p3=6` and `x-link-fail=1:3:inactive+2:3:compliance+3:3:flap+4:0:ok+5:0:inactive+6:1:compliance`, a stick hot-plugged on each port in turn:

| Port, mode | What Linux did | Where the stick ended |
|---|---|---|
| 1, `inactive`, 3 | two warm resets (each a second failure, then a third) | the USB 2.0 port, `1-1` at 480 Mbit/s, after 3 failures; unplugged, the connector whole again |
| 2, `compliance`, 3 | nothing: no change bit is raised in Compliance Mode and Linux does not poll this controller for it | neither side (1 failure shown) |
| 3, `flap`, 3 | three drops of the link traced | the USB 2.0 port, `1-3` at 480 Mbit/s |
| 4, `ok` | enumerated at 5000 Mbit/s; then PED = 1 written to the port's PORTSC from the guest (`resource0`), PORTSC 1203h to 20280h: SS.Disabled, CSC; Linux removed `2-4` | `1-4` at 480 Mbit/s; PLS = RxDetect with LWS then re-armed the port (PORTSC A0002A0h) and the stick stayed on USB 2.0; unplugged and plugged again it trained at 5000 Mbit/s |
| 5, `inactive`, 0 | ten `usb2-port5: Cannot enable. Maybe the USB cable is bad?` | neither side, until PED = 1 was written (PORTSC 6802C0h to 680280h): `1-5` at 480 Mbit/s |
| 6, `compliance`, 1 | nothing | the USB 2.0 port, `1-6` at 480 Mbit/s, 200 ms after its one failure |

Counters read before port 6: 60 failures shown (most of them port 5's), 4 moves to USB 2.0 (ports 1 and 3 by failure count, 4 and 5 by the disable), 2 disables; port 6's move came after; every expected trace event present.

**Windows 10** (27 steps, 0 failed). The same model with `x-link-fail=1:3:inactive+2:1:compliance+3:3:flap+4:0:ok+5:0:inactive`, a stick hot-plugged on each port in turn and the device list read 40 s later. Port 1: Windows warm-reset the port twice, and after the third failure the stick was on the USB 2.0 port, at 480 Mbit/s in QEMU's `info usb`, its `USB\VID_46F4&PID_0001` device and `USBSTOR` disk started; port 2 (`compliance`, 1): the stick on the USB 2.0 port, started; port 3 (`flap`, 3): three drops, then the USB 2.0 port, started; port 4 (`ok`): at 5000 Mbit/s, started; port 5 (`inactive`, 0): four warm resets by Windows, five failures shown, then `Unknown USB Device (Port Reset Failed)`, problem code 43, on the port. The trace: Slot Context speed 3 on root port 7 (the stick moved to USB 2.0), speed 4 on root port 4.

### Task 6.5

**Linux** (6 steps, 0 failed). Three controllers in one machine: the VL805 options with a high-speed keyboard and a full-speed mouse; `x-hciversion=0x0096` with a tablet; the Intel identity (8086:9CB1, subsystem 1028:062D, revision 3) with a keyboard. `lspci -nn` named the first `VIA Technologies, Inc. VL805/806 xHCI USB 3.0 Controller [1106:3483] (rev 01)` and the third `Intel Corporation Wildcat Point-LP USB xHCI Controller [8086:9cb1] (rev 03)`, `Subsystem: Dell Device [1028:062d]`. The kernel's `xhci_hcd` line gave `hci version 0x96` for the second, `0x100` for the others, and a quirk word of its own for each: `0x0000200000000890` (VL805), `0` (0.96), `0x000000000004b810` (Intel), where a controller with QEMU's own identity gave `0x10` (the task 4.3 runs). Every device was bound to `usbhid` at its speed (`lsusb -t`: 480M and 12M); on the VL805 the full-speed mouse's Slot Context speed was 1, the default ID its table does not list.

**Windows 10** (3 steps, 0 failed). The same three controllers: Windows' `usbxhci.inf` started each, named `VIA USB 3.0 eXtensible Host Controller - 1.0 (Microsoft)`, `Intel(R) USB 3.0 eXtensible Host Controller - 1.0 (Microsoft)` (`PCI\VEN_8086&DEV_9CB1&SUBSYS_062D1028&REV_03`) and `Standard USB 3.0 eXtensible Host Controller - 0.96 (Microsoft)`; the four devices behind them started; Slot Context speeds 3 and 1 as on Linux.

## The legs of this driver

The [post-split xHCI record](post-split-xhci.md) gives single
emulator readings on later QEMU builds. On `rdc-models2`, XP SP3
passed the xHCI 0.96 TD Size check against a 1.0 control and the
VL805 hub-child check (PASS after rejudging the saved run).
The release-round send-back build read the UAS-only case with streams
disabled. Paired-port fallback passed on Windows 2000 SP4 and XP SP3.
Refusal on an unpaired root port or behind a SuperSpeed hub passed on
those two systems, Vista SP2 x86 and 7 SP1 x86. The timeout configuration
suppressed the USB 2.0 arrival and read refusal after timeout on all four.

The release-round model legs use these commands (paths as placeholders; `<bin>` the binary's folder, its runtime libraries first on `PATH`; `<trace>` each of `usb_desc_bos*`, `usb_desc_x_bcdusb`, `usb_bos_upset*`, `usb_xhci_slot_speed`, `usb_xhci_port_ssp`, `usb_xhci_xcap`, `usb_xhci_link_*`, `usb_xhci_port_reset`, as a pair of `--qemu-arg=-trace --qemu-arg=<event>`):

```
python tests\guests\rdcu-nt\run_rdcu.py --guest <profile> --base <image> --package <package> --tool <tool> --work <work> --name <leg> --qemu <bin>\qemu-system-x86_64.exe --xhci-props <options> [--xhci-id <hardware id>] [--device <device> ...] --qemu-arg=-L --qemu-arg=<bin>\pc-bios --qemu-arg=-D --qemu-arg=<work>\<leg>-trace.log <trace>
python tests\guests\ss\run_ss.py one --guest <profile> --base <image> --package <package> --tool <tool> --work <work> --name <leg> --qemu <bin>\qemu-system-x86_64.exe --xhci-props <options> --qemu-arg=-L --qemu-arg=<bin>\pc-bios <trace>
```

`bos` and `bosfail` take the first, with `--xhci-props p2=6,p3=6` and their two devices on ports 5 and 6 (`--device usb-kbd,id=bk,bus=xh.0,port=5,x-bcdusb=0x0210` and `--device usb-mouse,id=bm,bus=xh.0,port=6,usb_version=1,x-bcdusb=0x0210`; for `bosfail` the keyboard with `,x-bos=upset` and `--device usb-tablet,id=bt,bus=xh.0,port=6,x-bcdusb=0x0210,x-bos=stall`); the `id-*` legs the first with `--xhci-id` (`PCI\VEN_1106&DEV_3483`, `PCI\VEN_1033&DEV_0194`, `PCI\VEN_8086&DEV_9CB1`); `ssp-*` and `link-*` the second. The `<options>` of each leg (`--xhci-id` names the identity to the guest's scripts only; the identity itself is the options'): `tests/guests/rdcu-nt/run_rdcu.py` (with `--xhci-props`, `--qemu-arg` and `--xhci-id`) and `tests/guests/ss/run_ss.py` (with `--xhci-props` and `--qemu-arg`, passed through to the reading it builds on) start a model build's options; Windows 98 SE is read by hand with `tests/guests/rdcu-9x/vm9x.py` (`start --controller-props`, `--qemu-arg`). On 98 SE, 2000, XP, 7 and 10:

| Leg | Model options | What it reads |
|---|---|---|
| `bos` | `p2=6,p3=6`, and the two devices given above | the BOS read at High and at Full Speed (task 4.4) |
| `bosfail` | `p2=6,p3=6`, and the two devices given above | a BOS that stalls tolerated; the upset device enumerated on a retry without the BOS |
| `ssp-gen2x1` | `x-usb3-rev=0x0320,x-port-speed=4:5` | the driver's rate, Gen 2x1 at 10 Gbit/s (task 4.3), the stick written and read |
| `ssp-gen1x2` | `x-usb3-rev=0x0320,x-port-speed=4:6,x-port-lanes=4:2` | Gen 1x2 at 10 Gbit/s, two lanes |
| `ssp-gen2x2` | `x-usb3-rev=0x0320,x-port-speed=4:7,x-port-lanes=4:2` | Gen 2x2 at 20 Gbit/s, two lanes |
| `link-inactive`, `link-compliance`, `link-flap` | `x-link-fail=4:3:inactive`, `x-link-fail=4:3:compliance`, `x-link-fail=4:3:flap` | the driver's recovery and give-up, the stick then at 480 Mb/s (task 4.5) |
| `id-vl805` | `x-pci-vendor-id=0x1106,x-pci-device-id=0x3483,x-usb2-psi=0x01E00023,x-psi-check=off` | the quirk selection by identity, the VL805's speed table (task 6.5) |
| `id-096` | `x-hciversion=0x0096,x-pci-vendor-id=0x1033,x-pci-device-id=0x0194,x-pci-revision=3` | the 0.96 policy and the NEC uPD720200 identity |
| `id-intel` | `x-pci-vendor-id=0x8086,x-pci-device-id=0x9cb1,x-pci-subsystem-vendor-id=0x1028,x-pci-subsystem-id=0x062d,x-pci-revision=3` | the Intel 9 series rows chosen by identity |

## Not read

- The BOS, SuperSpeedPlus and failing-link (`inactive`, `compliance`, `flap`) legs with `rdcuxhci.sys`, and the remaining controller identity cases (tasks 4.3-R, 4.4-R, 4.5-R and 6.5-R).
- Windows 98 SE, 2000, XP and 7 with their own drivers: Windows 10 alone was the system's own check, as the maintainers asked.
- A SuperSpeedPlus or link-failure model behind a hub (task 4.2's hub model is another branch), the behaviour of the quirked controllers themselves, USB 2.0 LPM, and any real controller, device or machine.

## Questions

Questions 1083 to 1086 in `docs/roadmap.md`.
