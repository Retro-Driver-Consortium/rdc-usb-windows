# rdcuehci.sys: the device layer, its first build and its first reading on Windows ME

What was run for `rdcuehci.sys`'s device layer (roadmap task 24.5; design record 0016) and what it gave: its first build and checks, and the first reading of record 0016, section 10, on Windows ME in QEMU on `ich9-usb-ehci1` with its three UHCI companions and on `usb-ehci` alone. Every reading here is an emulator reading, in QEMU, under TCG, and each is single.

## Answer

**On Windows ME the device layer presented a USB 2.0 stick to ME's own storage drivers on both controller models, and the stick was written and read.** The stick's devnode, `USB\VID_46F4&PID_0001`, came up under the driver's root hub with Windows' hub ids, bound by ME's `usbstor.sys` (`USBSTOR.INF`, `USB\Class_08&SubClass_06&Prot_50`), its `USBSTOR` and `SCSI` children below it, every one problem 0, and a drive letter; 1 MiB written to it compared equal in the guest (`fc /b`) and on the host after the shut down, and a file already on it read back equal. The controller's disable and enable, the stick unplugged and plugged into another root port and back, and a start of the system each gave the stick back, written and read again.

- **ICH9 set:** 5 writes and reads on the stick that has a serial number, all equal, at the first start with the driver, after a restart, after the disable and enable, after a move to root port 5 and after the move back to port 3; and 2 on a stick with an empty serial number, on port 3 and on port 5. A high-speed keyboard (`usb-kbd` as QEMU makes it) was enumerated by the core, bound by ME's `hidusb.sys` under the root hub, and a token typed with it alone reached COM1.
- **`usb-ehci` alone:** 5 writes and reads, all equal: three in a row after a restart, then one after the disable and enable and after a move to root port 5. One start before them hung (below).
- **Hub and composite devices:** not read through the device layer. QEMU's hub (`usb-hub`), audio (`usb-audio`) and network (`usb-net`) devices are full speed only: on the ICH9 set they went to a companion and ran on ME's own `uhcd.sys` (the hub with problem 0; the wizards for the other two were cancelled), and on `usb-ehci` QEMU refused the hub ("speed mismatch ... (full speed) to bus ... (high speed)"). QEMU offers no high-speed hub and no high-speed composite device; record 0016's hub and composite paths and the composite split (`xhci_func.c`) wait for another source of such devices.

What a maintainer may want to see:

1. **One hang on `usb-ehci`, not seen again.** At the first start with the stick on `usb-ehci`, the second run of the stick script (`RDSTICK.BAT`) hung before its first line, in its search for the drive that holds `TESTDATA.BIN`: the command box stayed open and empty for over ten minutes, the clock running. QEMU's trace at that point (`usb_ehci_*` events) showed the asynchronous schedule running with the stick's two bulk queue heads idle, no transfer queued on either, and no packet sent; so the request ME was waiting for was not queued at the controller. The run before it had written to the stick (its checks failed only because the guest's `C:\RDC` folder did not yet exist), and that file was not on the stick when it was read on the host after QEMU was stopped. The driver's log had nothing after the stick's arrival. The next start, on the same image, ran the five writes and reads above with no hang. Cause not established; recorded as issue 0016.
2. **A disabled controller's devices are stopped, not removed, on ME.** While the controller was disabled (`CM_Disable_DevNode`), the configuration manager kept the root hub, the stick and its `USBSTOR` and `SCSI` devnodes in the tree, each with problem 0 and its started flag (`DN_STARTED`, 0x8) clear; the controller had problem 22 (disabled). The driver's log showed the stop, the core's removal of the stick and the core stopped. After the enable the same devnodes were started again, and the stick worked.
3. **The instance ids.** A device with a serial number took it as its instance id: `RDSTICK0001` for the stick, the same devnode on ports 3 and 5 and after the disable and enable; QEMU's own serial for the keyboard (`68284-0000:00:1D.7-1`). The stick with an empty serial number took the port (question 242's form): ME stored it as `3USB&RDCUEHCI_ROOT_HUB&0PCI&VEN_8086&DEV_293A&...` on port 3 and `5USB&...` on port 5, the configuration manager adding the parent's instance path to the port, so on another port it is another device to Windows, as a device without a serial number is under Windows' own hub driver. The root hub's instance id is stored the same way (`0PCI&VEN_8086&DEV_293A&...`).
4. **ME's warning at an unplug.** Unplugging the stick while it was in use raised ME's own "Unsafe Removal of Device" box on the ICH9 set; on `usb-ehci` no box was on the screen ten seconds after the unplug. Either way the driver logged the removal and the stick worked when plugged in again.

## What was built

This repository on `wt/ehcidev` at `970f13e`, built in its own worktree with `scripts\build-ehci.ps1 -CoreDir <rdc-usb-core> -Ddk <Windows 2000 DDK>`, the core a detached worktree of rdc-usb-core at `ff006f817e1d980ae860318822c56687e2487492`, the commit `src\wdm\ehci\core.commit` names, with no change in it; the Windows 2000 DDK and MSVC 6.0 as `docs/build-and-test.md` names them. The image takes, beside the first image's files: `usbdi.c` (WINUSB 1.4's URB layer, arrived), `rdcu_ehci_tree.c`, `rdcu_ehci_usbdi.h`, and `xhci_func.c` with `xhci_func.h`, `xhci_hub.h` and `xhci_compat.h` from the core's `candidate/xhci98`. The guests read the qemu flavour:

| File | SHA-256 |
|---|---|
| `out\ehci\x86\qemu\rdcuehci.sys` (109,280 bytes), read in the guests | `a136519caeb3d6b062fa367beb721fb8dec39cc3ec0777c53a5fdc04c552b63f` |
| `out\ehci\x86\release\rdcuehci.sys` (109,054 bytes), not read in a guest | `d9e78f144712de3deb0c21dbe8c875afcce353539c5a0cc3d83c27cb76657e87` |
| `rdcuehci.inf` as staged (`DriverVer=...,0.1.0.0`) | `276ff178e94841b2b2006c23ecc4afa1d0971a5d57adbc64800df3f35a01fe78` |

## The checks

- **The build:** both flavours linked with no compiler or linker warning; release 109,054 bytes, qemu 109,280 bytes. The INF's line rules held (the `NTx86.6.0` models section present and empty, `PCI\CC_0C0320` the one PCI id).
- **The imports:** `check-imports.ps1` passed for both images, release 51 imports and qemu 53, each in `rdcuehci.sys-x86.allow`. The nine rows the device layer added (`ExQueueWorkItem`, `InterlockedCompareExchange`, `InterlockedDecrement`, `IoIsWdmVersionAvailable`, `IoReleaseCancelSpinLock`, `KeGetCurrentThread`, `memmove`, `MmMapLockedPages`, `RtlCompareMemory`) are each registered by `ntkern.vxd` on Windows 98 first edition (`gap-analysis/wdm9x.csv`) and each in the export table of Windows 2000's first release's `NTOSKRNL.EXE`, read from `win2k/win2k-pro-5.00.2195.1-retail-en.iso` (`7z e <iso> I386/NTOSKRNL.EX_`, then the cabinet expanded with 7-Zip, the export directory read with a script of the standard library), nothing run.
- **The arrival:** `scripts/arrival-nt/arrival.py check --plan scripts/arrival-nt/ehci-usbnt.json`: 1 file, 18,393 code tokens compared, 38 permitted regions, 0 differences; the arrival of `src/nt` checked with the same tool as before: 16 files, 326 regions, 0 differences.
- **The text and the settings:** `check-text.ps1` passed (689 files with this record and issue 0016, ASCII with CRLF endings); `check-settings.ps1` passed (129 settings).
- **The host suites:** `tests/run-host-tests.ps1` with MSVC 6.0 and, for the amd64 leg, WDK 7.1 named by `RDCU_WDK71`, `-CoreDir` the core worktree's `candidate/xhci98`: all 29 legs passed, `test_ehci` with 383 checks and 0 failures (344 before: the device layer's 39), `test_streams_map` 221 checks on x86 and 221 on amd64.
- **The checks' self-tests:** `tests/test-checks.ps1` passed, all 176 cases.
- **Not run:** the full build (`build-all.cmd`).

## The readings

The guests: QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu; abbreviated commit `e470268ff4`, as `rdcuehci-first-image.md` names it), TCG, by `tests/guests/rdcu-9x/vm9x.py` as the first image's readings ran it: `-machine pc -cpu pentium3 -m 256`, standard VGA, no network, a qcow2 overlay on IDE 0 master, the medium (`vvfat`, writes discarded) on IDE 0 slave, `isa-debugcon` on port E9h; `--controller ich9` (the EHCI at 00:1d.7, 8086:293a, with `ich9-usb-uhci1` to `3` as its companions) or `--controller ehci` (`usb-ehci` at 00:07.0, 8086:24cd). The image: xHCI98's `vm/t37me/winme-stock-base.qcow2` (Windows ME 4.90.3000, its own USB stack, no EHCI driver; SHA-256 `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` as `rdcuxhci-first-reading-9x.md` gives it), only read, through a new overlay for each controller model, both deleted after. The medium carried, beside `vm9x.py`'s files, `E0CM.EXE` built from `tests/guests/guest/e0cm.c` by `tests/guests/build-e0cm.cmd` with MSVC 6.0. The stick is `vm9x.py`'s: `usb-storage`, serial `RDSTICK0001`, a FAT16 image holding a 1 MiB `TESTDATA.BIN`; the second stick a copy of that image plugged with an empty `serial` property.

The steps, each guest: the first start installed the companions' and other new hardware ME found and asked for a restart; the second raised the Add New Hardware wizard for "PCI Universal Serial Bus", answered as `tests/guests/rdcu-9x/README.md` gives it for ME (`D:\RDCU`), which found "USB 2.0 Enhanced Host Controller (RDC)" in `RDCUEHCI.INF`, installed it and asked for a restart; the third start loaded the driver. Then the stick on root port 3; `RDSTICK.BAT` (the copy of `RAND.BIN` to the stick, `fc /b`, `TESTDATA.BIN` compared with the medium's copy); `RDSNAP.BAT` (the configuration manager's devnodes, `HKLM\Enum\USB` and `\USBSTOR`, the USB class's driver keys, to COM1); a shut down, the stick read on the host (`vm9x.py readback`), a cold start. At the next start: the stick again; `E0CM.EXE disable` and `enable` on the controller (`PCI\VEN_8086&DEV_293A` or `&DEV_24CD`), `RDSNAP.BAT` while disabled (ICH9 set), `RDSTICK.BAT` after; the stick unplugged (`device_del`), plugged into root port 5, `RDSTICK.BAT`; on the ICH9 set unplugged again, plugged into port 3, `RDSTICK.BAT`; then on the ICH9 set the hub on port 4, the audio device on port 6, the network device on port 2 and the keyboard on port 1, the token typed with the USB keyboard alone (`RDKBD.BAT`), and on `usb-ehci` the hub; `RDSNAP.BAT`; a shut down and the stick read on the host. A fifth start of the ICH9 guest: the stick with no serial number on port 3, `RDSNAP.BAT`, `RDSTICK.BAT`, unplugged, plugged into port 5, the same again, a shut down and its image read on the host.

The driver's log on the ICH9 set at its fourth start, as written to port E9h (the lines carry the core's prefix):

```
usbnt: rdcuehci.sys loaded: EHCI host controllers and their devices (design records 0015 and 0016)
usbnt: controller start: registers at febf1000, 4096 bytes
usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem febf1000
usbnt: ehci: 6 ports, 3 companion controller(s)
usbnt: discovery over 1 started controller(s): 0
usbnt: 00:1d.7 (8086:293a): started, 6 ports
usbnt: device 0: 46f4:0001 class 00, high speed, EHCI port 3 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB HARDDRIVE
usbnt: device 0: no driver for this device
usbnt: PnP: device 0 (46f4:0001) to Windows' USB drivers
usbnt: controller stop: registers at febf1000
usbnt: device 0: removed
usbnt: no EHCI controller started: the core is stopped
usbnt: controller start: registers at 10010000, 4096 bytes
usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem 10010000
usbnt: ehci: 6 ports, 3 companion controller(s)
usbnt: discovery over 1 started controller(s): 0
usbnt: 00:1d.7 (8086:293a): started, 6 ports
usbnt: device 0: 46f4:0001 class 00, high speed, EHCI port 3 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB HARDDRIVE
usbnt: device 0: no driver for this device
usbnt: PnP: device 0 (46f4:0001) to Windows' USB drivers
usbnt: device 0: removed
usbnt: device 0: 46f4:0001 class 00, high speed, EHCI port 5 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB HARDDRIVE
usbnt: device 0: no driver for this device
usbnt: PnP: device 0 (46f4:0001) to Windows' USB drivers
usbnt: device 0: removed
usbnt: device 0: 46f4:0001 class 00, high speed, EHCI port 3 depth 0, addr 1
usbnt: device 0: QEMU QEMU USB HARDDRIVE
usbnt: device 0: no driver for this device
usbnt: PnP: device 0 (46f4:0001) to Windows' USB drivers
usbnt: device 1: 0627:0001 class 00, high speed, EHCI port 1 depth 0, addr 2
usbnt: device 1: QEMU QEMU USB Keyboard
usbnt: device 1: no driver for this device
usbnt: PnP: device 1 (0627:0001) to Windows' USB drivers
```

"No driver for this device" is the core's class table finding none of its own class drivers; the next line hands the device to Windows' drivers through the device layer. The full-speed hub, audio and network devices leave no line: the core hands them to the companion before any enumeration. The `usb-ehci` guest's log showed the same lines for its controller (00:07.0, 8086:24cd, irq 10, "0 companion controller(s)"), the stick at ports 3 and 5, and the stop and the start at `10010000`. As in the first image's readings, ME moved the register window from `FEBF1000` to `10010000` at the enable.

The configuration manager's devnodes on the ICH9 set at the end of its fourth start (`RDSNAP.BAT`), each with problem 0: under the EHCI's PCI devnode `USB\RDCUEHCI_ROOT_HUB`; under it `USB\VID_46F4&PID_0001\RDSTICK0001` (hardware ids `USB\VID_46F4&PID_0001&REV_0000` and `USB\VID_46F4&PID_0001`, compatible ids `USB\CLASS_08&SUBCLASS_06&PROT_50`, `USB\CLASS_08&SUBCLASS_06`, `USB\CLASS_08`; ME's `USBNTMAP.SYS` as its upper filter) with `USBSTOR\DISK&VEN_QEMU&PROD_QEMU_HARDDISK&REV_2.5+` and its `SCSI` disk below; and `USB\VID_0627&PID_0001` (compatible ids `USB\CLASS_03&SUBCLASS_01&PROT_01` and the shorter two, driver `HIDClass`) with its `HID` child. The hub, `USB\VID_0409&PID_55AA`, is under the second companion's `USB\ROOT_HUB`. The `usb-ehci` guest at the end of its fourth start had the same stick devnodes under its root hub, each problem 0.

The host's reads of the stick images, each file's SHA-256 against the medium's `RAND.BIN`: ICH9 set `RAND1.BIN` to `RAND5.BIN` and the second stick's `RANDN3.BIN` and `RANDN5.BIN`, all equal; `usb-ehci` `RAND2.BIN` to `RAND6.BIN` equal, `RAND1.BIN` absent (the run before the hang).

## Since: dev merged, at rdc-usb-core 9d85f66, read again

`dev` was merged into `wt/ehcidev` (`108f631`): `src/wdm/ehci/core.commit` at rdc-usb-core `9d85f66bcd8b1d2895d5fe334d352e86b67dc5b1` (its record 0040: `CONFIGFLAG` kept at 1 at the stop of a controller with no companions) and the driver's own answer to `RdcUsbAmdSmbusRev` (record 0015, section 3.5), beside this branch's device layer. Built as above with the core worktree at that commit: both flavours with no warning, release 109,614 bytes (SHA-256 `af48da5e295e5e930a86e2be2e9b09444c9276ca005cb33efb737934310222aa`), qemu 109,808 bytes (`6a8b1ccb91e2186c9727396708cc8582d92f649c6d25c6be0473ba86644b6dca`), the staged INF as above; `check-imports.ps1` passed for both (51 and 53 imports, and every row of the two lists of `systems-9x.list` registered on each system named); `arrival.py check` for `ehci-usbnt.json` (38 regions) and `src/nt` (326 regions), 0 differences each; `check-text.ps1` passed (696 files); `check-settings.ps1` passed (130 settings); `tests/run-host-tests.ps1` as above, all 29 legs passed, `test_ehci` 394 checks and 0 failures (dev's SMBus checks with the device layer's); `tests/test-checks.ps1`: 180 of 182 cases passed, the two that failed being the packaging cases from a clean fixture (`pkg-clean`, `pkg-next-header-comment`), whose fixture writes `rdcuxhci.sys` alone while the packaging now also takes `rdcuehci.sys` and `rdcuehci.inf` from `out\ehci`: this branch changes neither `tests/test-checks.ps1` nor `scripts/make-packages.ps1`, so both files are `dev`'s as merged; the self-tests were not run on `dev` itself.

The qemu image read on new overlays of the same ME image, both deleted after, the steps of the first reading's fourth start after an install: on each controller model the stick on root port 3 at its first plug on that image, written and read; the disable and enable through `E0CM.EXE`, written and read; unplugged, plugged into port 5, written and read; a shut down; the three files equal on the host. On `usb-ehci` the controller's stop logged the core's new line, "ehci: halted with no companion controller; CONFIGFLAG kept at 1, its ports unserved until the next start", and the start after the enable found the stick again; at the end the root hub, the stick and its `USBSTOR` devnode were problem 0 on both. No hang (issue 0016: the first plug on a new `usb-ehci` image, as when it was seen, with the script's folder made first). The install on `usb-ehci` needed a second pass: the wizard keys were sent while ScanDisk ran after the first start's restart and the wizard was not answered; `E0CM.EXE remove` and `rescan` raised it again and it installed the driver as before. Emulator readings, single.

## Since: the cancel race, the busy devnode and the lost parents fixed

At `1240d38`: `usbdi.c`'s `Queue` inserts a request and sets its cancel routine under `UdLock`, then reads the IRP's Cancel flag (`RdcuEhciQueueCancel`), and a new request's link starts self-linked; a device PDO's PnP dispatch marks its devnode busy while it uses the function with the core's mutex let go, and the worker's pass and a parent's removal leave a busy devnode (`RdcuEhciNodeDeletable`); the pass's set of changed parents holds every parent there can be, and a set that fills invalidates every parent (`RdcuEhciDirtyAdd`). Built as above at rdc-usb-core `9d85f66`: both flavours with no warning, release 110,622 bytes (SHA-256 `f192d493990003908919b4ec5114ccdbb48fc905ad72ec339676be4b6ea5d5ee`), qemu 110,848 bytes (`3aae6be4c972f0c4be51dc68f9194fb2229f8fda995c7fec34089b4c56976bd7`); `check-imports.ps1` passed (51 and 53 imports, as before); `arrival.py check` for `ehci-usbnt.json`, 42 regions (the four of `Queue` and `NewReq` added, each with its reason), and for `src/nt`, 326 regions, 0 differences each; `check-text.ps1` passed (696 files); `tests/run-host-tests.ps1` with MSVC 6.0 and WDK 7.1 for the amd64 leg, all 29 legs passed, `test_ehci` 417 checks and 0 failures: the deletion rule with the order of a remove and a pass, the set of changed parents and its overflow, and the queue's three outcomes against a cancel. The races themselves are not reproduced by the host suite or the guest; the suite holds the rules the code now follows.

The qemu image read on a new overlay of the same ME image on `ich9-usb-ehci1` with its companions, deleted after: installed from the INF as above; the stick on root port 3, written and read; the controller disabled and enabled through `E0CM.EXE` (both `CR 0`), written and read; unplugged and plugged in again on port 3, written and read; the three files equal on the host after the shut down; the driver's log as the fourth start's above for those steps, and at the end the root hub, the stick and its `USBSTOR` and `SCSI` devnodes problem 0. `usb-ehci` alone was not read again. Emulator reading, single.

## Since: the pass's order, and dev merged again

At `7d636eb` the tree's pass invalidates each changed parent before it deletes the devnodes due (`RdcuEhciPassEnd`): a hub or composite devnode never reported that goes with its children was in the set of changed parents, which holds no reference, and was invalidated after `IoDeleteDevice` had freed it. A parent PnP has not yet been given is now not invalidated at all; its relations are read when it is reported. `test_ehci` holds the order with a fake tree (each parent, then the deletes; with an overflow, every parent first). `dev` was then merged (`1402644`; `src/wdm/ehci/core.commit` still at rdc-usb-core `9d85f66`). Built with the core at that commit: both flavours with no warning, release 110,814 bytes (SHA-256 `45e664d5ec4ac38ccbb3a71f98c2dff5e3a8bff1fe8609cdebda69ff6fc34c64`), qemu 111,008 bytes (`03d6705a7a6ee0fbf9f32733efd78f74f3c19d47b4fb5029065670c69d15524d`); `check-imports.ps1` passed (51 and 53 imports); `arrival.py check` 0 differences for `ehci-usbnt.json` (42 regions) and `src/nt` (326); `check-text.ps1` passed (739 files); `tests/run-host-tests.ps1` with MSVC 6.0 and WDK 7.1, `-CoreDir` the core at `src/wdm/core.commit`'s `90f20c1`, all 31 legs passed, `test_ehci` 422 checks; `tests/test-checks.ps1` passed, all 185 cases. No guest was read with this image: the change is the order of the pass's last two steps, which no QEMU device here reaches (it needs a hub or composite devnode that goes before it is reported).

## Not read

- A hub and a composite device through the device layer, and so the composite split (above); a device behind a hub.
- Windows 98 SE with no EHCI stack and Windows 2000 SP3 (record 0015, section 9.2: not yet installed), and XP's first release (not yet obtained).
- The release flavour in a guest.
- Device Manager's own disable and Remove (the disable here is the configuration manager's call through `E0CM.EXE`, which does not set the hardware profile's disabled flag), the unload, and the user-mode requests (question 244: not in this step).
- The hang on `usb-ehci` with the driver's log at `RdcUsbDebugLevel` 4 (issue 0016).
