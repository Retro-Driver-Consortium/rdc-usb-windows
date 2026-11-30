# Issues 0011 and 0018: the controller's disable and enable on Windows ME and 98 SE, read

The readings that issues 0011 and 0018 call for before any change of code (roadmap question 380, option (a)): R1 to R3b on `rdcuxhci.sys` (issue 0011, "Readings that settle it"), and R4 on `rdcuehci.sys` (issue 0018, "Reading R4"), each against the hypotheses those issues set out. Every reading here is an emulator reading, in QEMU, under TCG; how many times each was read is stated with it. No line of code was changed.

## Answer

**`rdcuxhci.sys`: hypothesis H0 of issue 0011 held in every reading of R1 and R2.** On Windows ME and on two Windows 98 SE images, with the controller disabled and enabled through Device Manager's "Disable in this hardware profile" box and through `E0CM`, every device was kept dormant at the disable (`hcd: stopped PDOs kept dormant, port=`) and revived at the enable (`hcd: stopped PDOs revived, port=`), its class driver selected its configuration on the old PDO (`hcd: select, ConfigurationDescriptor=` with a non-zero address), and no `START refused`, no ghost start and no `device PDOs created` appeared; the keyboard typed, the pointer moved, the stick was written and compared in the guest and on the host, and the shell answered after each enable. R3a and R3b gave the lines issue 0011 names for a device gone and for a device replaced, with one correction to R3b's prediction (below). Issue 0011 is closed for this driver.

**`rdcuehci.sys`: R4 read hypothesis A of issue 0018, a hang.** On Windows ME, on `usb-ehci` alone with a high-speed `usb-kbd`, the controller's enable stopped the shell, once through Device Manager's box and once through `E0CM`. The driver's log shows the old devnode's descriptor request refused as a departed device's, and no hand-over of the device enumerated again to Windows. R4 stopped there, the defect described before any change is chosen: the mouse, the keyboard with a stick and the ICH9 set were not read. Issue 0018 stays open with what was read.

What a maintainer may want to see:

1. **R3b, a device with a serial number.** Issue 0011 predicted that a device plugged in the place of a dormant one, enumerated before the old START's wait ends, retires the dormant group at the new PDOs' creation, so the wait ends early with no `dormant PDO not revived` line. That holds for a device named by its place: read with a mouse given no serial number. For QEMU's mouse, which has a serial number, the group is named by its serial and is not retired for its place (`src/wdm/rdcu_hcd_pdo.c`, `HcdDevicePdoCreate`, the comment above `hcdDormantRetireLocked`: "A dormant group named by its serial is not retired for its old place ... its START's wait retires it"): the new PDOs were created, then the old START waited out its bound and logged `dormant PDO not revived, reported gone` before the ghost's answer. The outcome was the same in both: the old devnode removed, the new one started, the shell live.
2. **R4's hang.** The configuration manager kept the HID devnodes across the disable as issue 0018 says (problem 0, started flag clear); at the enable the core enumerated the keyboard again, the old devnode's `GET_DESCRIPTOR_FROM_DEVICE` (URB function `0x000B`) was failed with `USBD_STATUS_DEVICE_GONE` (`0xC0007000`), Device Manager marked "USB Human Interface Device" with a problem, and the driver logged nothing more: no `PnP: device 0 (0627:0001) to Windows' USB drivers` line, which `usbdi.c`'s `UsbdiNewFunc` writes when the tree's worker pass takes a device. So the state the issue drew from the code, a new devnode beside the stopped one, was not reached; ME stopped before it. Whether the pass did not run or did not take the device was not read. `rdcuxhci.sys`'s ghost answers the same request from its copies of the descriptors (R3a below); whether that difference is where ME stops was not read.
3. **The enable is not saved after the hang.** At the next start (after ScanDisk) the EHCI controller was still disabled, problem 22, as xHCI98's issue 9 found with its own hang; enabled then with no device behind it, it started and the keyboard typed.

## What was built

This repository at `abcb03c` (`dev`), on branch `wt/r0011`, in its own worktree, with no change to any source file:

- `scripts\build-wdm.ps1 -Arch x86 -Flavour qemu`, the core a detached worktree of rdc-usb-core at `90f20c14f1d5d2fff4d4b87a13dcb10ecbd4ef1c`, the commit `src\wdm\core.commit` names; the Windows 2000 DDK and the WDK 7.1 as `docs/build-and-test.md` names them. 297 compiler or linker warning lines, as the arrived code has them.
- `scripts\build-ehci.ps1 -Flavour qemu`, the core a detached worktree at `9d85f66bcd8b1d2895d5fe334d352e86b67dc5b1`, the commit `src\wdm\ehci\core.commit` names; no warning.
- `E0CM.EXE` from `tests/guests/guest/e0cm.c` by `tests/guests/build-e0cm.cmd` with MSVC 6.0.

`src/wdm/rdcu_hcd_pdo.c`, `rdcu_hcd_pnp.c`, `rdcu_hcd_enum.c` and `src/wdm/ehci` are unchanged since `d5a0419`, so the line numbers of issue 0011's analysis hold.

| File | SHA-256 |
|---|---|
| `out\wdm\x86\qemu\rdcuxhci.sys` (608,285 bytes) | `be5ec183f0883f0ff21ccf732edce40004c7f3ed92ecf1aef56681cbfdcf8434` |
| `out\wdm\x86\qemu\rdcuxhci.inf` | `b5c5e78c09eb8ae548066acd82b1f578c25bb4ece96b70a6ef2c932ec769cad1` |
| `out\wdm\x86\qemu\rdcuhlpr.sys` (13,952 bytes; on the medium, not loaded on 98 SE or ME) | `e208024534298e6801d2a56bafac5ce86c73e99ab4a4df7eb825ab6973b5bff0` |
| `out\ehci\x86\qemu\rdcuehci.sys` (111,006 bytes) | `6d50a0c5ebf69e2879ab7fcf713062620007c0eec2f1c08e646547718d2ebf96` |
| `out\ehci\x86\qemu\rdcuehci.inf` as built | `276ff178e94841b2b2006c23ecc4afa1d0971a5d57adbc64800df3f35a01fe78` |
| the same INF on R4's medium, `RdcUsbDebugLevel` 4 in place of 2 (the one line changed, for the trace level issue 0018 asks for) | `72a82a0eda6d79da6a460340fdb6a7c0d0c74c7cd4c5889ebc40a7d8ae868561` |
| `E0CM.EXE` | `000584ac2daf788d42175140ba3b4d97917e69f2b4da1aac57863a97cf4baf20` |

## The guests

QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, abbreviated commit `e470268ff4`), TCG, by `tests/guests/rdcu-9x/vm9x.py` as the first readings ran it: `-machine pc -cpu pentium3 -m 256`, standard VGA, no network, a new qcow2 overlay of the base on IDE 0 master, the medium (`vvfat`, writes discarded) on IDE 0 slave, the system's CD read-only on IDE 1 master, `isa-debugcon` on port E9h; `qemu-xhci` with four USB 2.0 ports and no SuperSpeed port for `rdcuxhci.sys`, `usb-ehci` alone at 00:07.0 for R4. Each base was only read, each overlay deleted after. One guest ran at a time.

| Base | Read for | SHA-256 |
|---|---|---|
| ME: xHCI98's `vm/t37me/winme-stock-base.qcow2`, Windows ME 4.90.3000 with its own USB stack | R1, R3a, R3b; R4 | `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` |
| 98 SE: xHCI98's `vm/t26/win98-clean.qcow2`, NUSB 3.3 installed (`rdcuxhci-first-reading-9x.md`) | R2 | `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee` |
| 98 SE: xHCI98's `vm/t26/win98-sweetlow-base.qcow2`; its `SYSTEM32\DRIVERS` lists `USBEHCI.SYS`, `USBSTOR.SYS`, `USBNTMAP.SYS` and `USBAUTH.SYS` beside 98 SE's own HID files, and no `USBPORT.SYS` | R2 | `cbfc326844dcaad0b3e9cc2613220c0f5d3d43657b9bf7dba091eb6d3ba037d9` |

Each guest: the driver installed from its INF through the Add New Hardware wizard as `tests/guests/rdcu-9x/README.md` gives it (98 SE asking for its CD for `usbd.sys` and the HID files), the restart, then the devices plugged over QMP: `usb-kbd` (bound to the display, so keys sent to it reach the USB keyboard alone), `usb-mouse`, the `usb-storage` stick (serial `RDSTICK0001`), and for one reading QEMU's `usb-hub` (full speed). The checks after each enable: a token typed with the USB keyboard alone (`RDKBD.BAT`) arriving on COM1; the pointer moved under the USB mouse (QEMU's active mouse) and read on a screendump, and once a click on Start; `RDSTICK.BAT` writing a 1 MiB file to the stick with `fc /b` and comparing `TESTDATA.BIN`; the taskbar clock and the Start menu two minutes after the enable; each file read back on the host after the shut down. The configuration manager's tree was read with `E0CM tree` to COM1, and `E0CM disable` and `enable` named the controller (`PCI\VEN_1B36` for `qemu-xhci`, `PCI\VEN_8086&DEV_24CD` for `usb-ehci`). Device Manager's disable and enable: the controller's Properties, the box ticked, OK; at least 30 s; the Properties again, the box cleared, OK.

## R1: Windows ME, `rdcuxhci.sys`

Each row is one disable and enable; the trace lines are those after the disable and after the enable. "Kept" and "revived" name the ports of `hcd: stopped PDOs kept dormant` and `hcd: stopped PDOs revived`; a device behind the hub is named by its root port.

| Devices | By | Kept | Revived | Other lines of H1 to H4 | After the enable |
|---|---|---|---|---|---|
| keyboard (port 1), mouse (port 2) | Device Manager, cycle 1 | 1, 2 | 1, 2 | none | select and endpoints opened on each old PDO; token typed; pointer moved |
| the same | Device Manager, cycle 2 | 1, 2 | 1, 2 | none | select on each; pointer moved |
| the same | Device Manager, cycle 3 | 1, 2 | 1, 2 | none | select on each; token typed; pointer moved |
| the same | `E0CM` | 1, 2 | 1, 2 | none | select on each; token typed; a click with the USB mouse opened Start |
| mouse (port 2), stick (port 3) | Device Manager | 2, 3 | 2, 3 | none | select on each; stick PASS; pointer moved |
| the same | `E0CM` | 2, 3 | 2, 3 | none | select on each; stick PASS; pointer moved |
| keyboard alone (port 1) | Device Manager | 1 | 1 | none | select; token typed |
| the same | `E0CM` | 1 | 1 | none | select; token typed |
| hub (port 4) holding a mouse (4.1) and a stick (4.2) | Device Manager | 4, 4, 4 (hub, mouse, stick) | 4, 4, 4 | none | select on the mouse's and the stick's old PDOs; stick PASS; pointer moved |
| the same | `E0CM` | 4, 4, 4 | 4, 4, 4 | none | the same |

The hub was "USB Hub (RDC)" in Device Manager. While disabled, Device Manager showed the controller with problem 22 and every device below it with the disabled mark; the configuration manager's tree had each devnode present, problem 0, its started flag (0x8) clear, as `rdcuehci-device-layer.md`, point 2, read for the EHCI driver. Each enable began with the device PDO's START (`hcd: device PDO PnP minor=00000000`) before the re-enumeration's `revived` line, as issue 0011, step 4, describes: the START waited and the revival ended the wait well within the bound. The shell answered after every enable (the clock advancing, Start opening), and the whole log of that start, 3,921 lines, has no `START refused` line. The eight files written to the stick in R1 and R3 matched `RAND.BIN`'s SHA-256 when read on the host after the shut down. Each configuration was read once by each path, the keyboard and mouse three times by Device Manager.

## R2: Windows 98 SE, `rdcuxhci.sys`

On each of the two 98 SE images: the mouse on port 2 (installed through the HID wizard from the CD) and the stick on port 3 (through the wizard, to the image's `USBSTOR.INF`), the controller disabled and enabled once through Device Manager's box and once through `E0CM`.

| Image | By | Kept | Revived | Other lines | After the enable |
|---|---|---|---|---|---|
| NUSB 3.3 | Device Manager | 2, 3 | 2, 3 | none | select on each old PDO; stick PASS; pointer moved; no wizard |
| NUSB 3.3 | `E0CM` | 2, 3 | 2, 3 | none | the same |
| `win98-sweetlow-base` | Device Manager | 2, 3 | 2, 3 | none | the same |
| `win98-sweetlow-base` | `E0CM` | 2, 3 | 2, 3 | none | the same |

The devnodes were revived, not made anew: no Found New Hardware wizard came after any enable, which answers what reading E0 left open for xHCI98 3.6.0.0 on 98 SE (its wizards after the enable came on an image without its setup files, with a different driver). Neither log has a `START refused` line; each stick's three files matched on the host. Single readings per image and path. The first `RDSTICK.BAT` on the NUSB image failed for want of the guest's `C:\RDC` folder, as the EHCI record found; it passed once the folder was made.

## R3a: Windows ME, a device unplugged while disabled

The keyboard on port 1, the mouse on port 2; `E0CM disable`; the mouse unplugged (`device_del`); `E0CM enable`. The lines, in order:

```
hcd: stopped PDOs kept dormant, port=00000001
hcd: stopped PDOs kept dormant, port=00000002
hcd: stopped PDOs revived, port=00000001
hcd: select, ConfigurationDescriptor=C1582B50
hcd: dormant PDO not revived, reported gone, port=00000002
hcd: START answered, device gone (ghost), port=00000002
hcd: ghost answered a descriptor, type=00000001
hcd: ghost answered a descriptor, type=00000002
hcd: ghost answered a descriptor, type=00000002
hcd: ghost answered SELECT_CONFIGURATION, interfaces=00000001
hcd: ghost refused a control request, bmRequestType/bRequest/wValue=210A0000
hcd: ghost refused, function=0000001B
hcd: ghost held a transfer, function=00000009
hcd: ghost held a transfer, function=00000009
```

then the ghost's REMOVE (`hcd: device PDO PnP minor=00000002`). As issue 0011 predicted for a device PDO: the 10 s wait, `not revived`, the ghost's answer; the HID stack's start went through on the ghost's copies (the descriptors and the select answered, its `SET_IDLE` class request refused, its interrupt reads held), and ME then removed the devnode. The tree after it held the keyboard alone under the root hub; the keyboard typed; no box was raised; the shell answered. Single reading, through `E0CM` only.

## R3b: Windows ME, a replacement plugged in while disabled

The keyboard on port 1 and a mouse on port 2; `E0CM disable`; the mouse unplugged and the stick plugged into port 2; `E0CM enable`. Read twice, once with each kind of mouse:

- **QEMU's mouse, which has a serial number** (instance id `89126-0000:00:03.0-2`): `revived, port=1`; `device PDOs created, port/count=00020001` for the stick; then the old START's `dormant PDO not revived, reported gone, port=00000002` and `START answered, device gone (ghost), port=00000002` with the same ghost lines as R3a; the old devnode's REMOVE; the new PDO's START and its select. No `revived` for port 2.
- **A mouse plugged with an empty `serial` property**, so named by its place (instance id `2USB&RDCUXHCI_ROOT_HUB&0PCI&VEN_1B36&...`): `revived, port=1`; `device PDOs created, port/count=00020001`; the old START answered as a ghost's at once, with no `dormant PDO not revived` line, as issue 0011 predicted; the REMOVE; the new PDO started.

Both times the tree after it held the keyboard and `USB\VID_46F4&PID_0001\RDSTICK0001` under the root hub, each problem 0; the stick was written and compared (`RAND7.BIN`, `RAND8.BIN`, both equal on the host); the keyboard typed; the shell answered. The difference between the two is the serial rule quoted in point 1 above. Single readings, through `E0CM` only.

## R4: Windows ME, `rdcuehci.sys` on `usb-ehci` alone

The driver installed from its INF ("USB 2.0 Enhanced Host Controller (RDC)"), the restart, `usb-kbd` on root port 1 at high speed: the core enumerated it ("device 0: 0627:0001 class 00, high speed, EHCI port 1"), handed it to Windows, ME bound its HID drivers (`USB\VID_0627&PID_0001\68284-0000:00:07.0-1`, "HID-compliant keyboard"), and a token typed with it arrived.

**Device Manager's box.** The disable: the HID driver's two interrupt reads cancelled, "controller stop", "device 0: removed", "ehci: halted with no companion controller; CONFIGFLAG kept at 1 ...", "no EHCI controller started: the core is stopped". While disabled: the controller problem 22; the root hub, the USB HID devnode and the HID keyboard present, problem 0, started flag clear. The enable:

```
usbnt: controller start: registers at 10010000, 4096 bytes
usbnt: found EHCI at 00:07.0 (8086:24cd) irq 10 mem 10010000
usbnt: ehci: 6 ports, 0 companion controller(s)
usbnt: discovery over 1 started controller(s): 0
usbnt: 00:07.0 (8086:24cd): started, 6 ports
usbnt: EHCI port 1 connected (225)
usbnt: EHCI port 1 reset: 0 speed 2
usbnt: device 0: 0627:0001 class 00, high speed, EHCI port 1 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB Keyboard
usbnt: device 0: no driver for this device
usbnt: usbdi: irp c153bb20 urb b failed c0007000
```

and nothing after it. Device Manager showed "USB Human Interface Device" with the problem mark and the keyboard as before. The taskbar clock stayed at the minute of the enable for over four minutes; Ctrl+Esc and a click on Start opened nothing; the PS/2 pointer moved. QEMU's monitor (issue 9, section 2, step 4): the processor in ring 0 and not halted (EIP `c000b61f`, then `c000b5d2`); the timer's IRQ 0 counting (1,130 in 5 s), no count for the controller's IRQ 10, the driver polling (USBINTR 0); `USBCMD` `0x00010031` (running, both schedules on), `USBSTS` `0x0000C008`, `PORTSC1` `0x00001005` (connected, enabled, powered), `CONFIGFLAG` 1; `info usb` the keyboard at port 1, 480 Mb/s. QEMU was ended from the host.

The next start ran ScanDisk and found the controller still disabled (problem 22, its devices gone from the tree); enabled through Device Manager with nothing below it, it started, and with the keyboard plugged again a token arrived.

**`E0CM`.** `E0CM disable` (CR 0) and `E0CM enable` (CR 0, "parent reenumerated CR 0"): the same lines as above, ending with `usbdi: irp c14f9470 urb b failed c0007000` and no `PnP:` line; the clock stopped, Start did not open; the monitor as before (`USBCMD` `0x00010031`, `PORTSC1` `0x00001005`).

So R4 reads hypothesis A of issue 0018 with a keyboard, by both paths: ME's shell stops at the enable. What the trace adds is in point 2 of the answer. Single readings by each path.

## Not read

- R4 with `usb-mouse`, with the keyboard and the stick together, and on `ich9-usb-ehci1` with its companions: R4 stopped at the first hang.
- R3a and R3b through Device Manager's box; R3 on 98 SE.
- Windows 98 first edition; the release flavours; real machines.
- Where ME waits in R4, and whether the tree's worker pass ran after the enable.
