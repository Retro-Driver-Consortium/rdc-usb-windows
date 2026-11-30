# rdcuxhci.sys on Windows 98 SE and ME: the first reading

The first reading of this project's xHCI driver, `rdcuxhci.sys`, on Windows 98 Second Edition and Windows ME: installed from its INF through the Add New Hardware wizard on QEMU's `qemu-xhci`, then a USB keyboard, a USB mouse and a Bulk-Only stick on root ports, a shut down and a cold start, and Device Manager's removal of the controller. Every reading here is an emulator reading, in QEMU, under TCG; how many times each was read is stated with it. Nothing here was read on a real machine. The installer and the helper `rdcuhlpr.sys` have not arrived, so the install is the INF's alone (design record 0001, E1 to E4, read by hand, not by xHCI98's harness).

## Answer

**On both systems, in both flavours, the INF installed and the driver loaded.** Device Manager showed "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" and "USB 3 Root Hub (RDC)", each "This device is working properly.", provider `Retro Driver Consortium`, and the configuration manager gave both problem 0. The keyboard, the mouse and the stick enumerated as High-Speed devices under Windows' own class drivers (98 SE: its HID drivers and NUSB 3.3's storage driver; ME: its own) and worked: a token typed with the USB keyboard alone arrived, the pointer moved under the USB mouse, and a 1 MiB file written to the stick compared equal in the guest and, read back on the host after the shut down, by SHA-256. Shut down was clean, the next cold start loaded the driver again, and Device Manager's removal of the controller stopped it and released its resources; Refresh found it again and the devices worked after it.

No failure of the driver was read. What was read that a maintainer may want to see:

1. **98 SE asks for its CD at the install.** The INF copies `usbd.sys` from Windows' own files (`Xhci.CopyOS`, through `LayoutFile=layout.inf`); the 98 SE image held no `USBD.SYS`, so Windows asked for "Windows 98 Second Edition CD-ROM" for `usbd.sys`. Without the CD in the guest (the first attempt, `C:\WINDOWS\OPTIONS\CABS` absent) the install stopped there and was abandoned; with the CD attached, `E:\WIN98` given, it went through and `USBD.SYS` was copied. ME, whose image holds `USBD.SYS`, asked for nothing. Windows' own HID install on 98 SE asked for the CD as well, as it does with any controller.
2. **The install asks for a restart on both systems** ("To finish setting up your new hardware, you must restart your computer."): Windows put the driver into `SYSTEM32\DRIVERS` as `RDCUXHCI.TMP`, and `RDCUXHCI.SYS` was there after the restart. The driver did not start before the restart (nothing on port 0xE9). The reinstall after a removal, with `RDCUXHCI.SYS` already in place, asked for no restart and started the driver at once.
3. **The test build's log carries no flavour or version line.** The lines on port 0xE9 all carry the prefix `rdcuxhci: ` (E4), but none names the flavour or the version. Both are only in the image's bytes: `RDCUXHCI_FLAVOUR_QEMU` and `rdcuxhci 0.1.0.0` in the test build, `RDCUXHCI_FLAVOUR_RELEASE` and `rdcuxhci 0.1.0.0` in the release build (`src/wdm/rdcu_hcd_entry.c`, `HcdFlavourMarker` and `HcdVersionString`, which `DriverEntry` reads and does not print).
4. **ME marks the controller's icon with a green question mark** in Device Manager, as it did the USB Mass Storage Device's; its Driver tab says "Digital Signer: Not signed". 98 SE shows no mark.

## What was read

The build: this repository at commit `bb3874c1d06a7ea7e4b062e37fd2b64055854386`, built in its own worktree with `scripts\build-wdm.ps1 -Arch x86 -CoreDir <rdc-usb-core>\candidate\xhci98`, the core a detached worktree of rdc-usb-core at `760e55c39266ef22e01cca372e23beaa04c72412`, the commit `src\wdm\core.commit` names, with no change in it; the Windows 2000 DDK and the WDK 7.1 as `docs/build-and-test.md` names them. The build reported 283 compiler or linker warning lines.

| File | SHA-256 |
|---|---|
| `out\wdm\x86\qemu\rdcuxhci.sys` (the test build, 525,681 bytes) | `8711693c76c7e09a510401f98e5ad856f05165772afc5fc8ed1dbb301cabb86d` |
| `out\wdm\x86\release\rdcuxhci.sys` (431,391 bytes) | `1d6126da2aba50e70009b3a4da0b4be7af98c0105156b598b663232a55214b88` |
| `rdcuxhci.inf`, the same in both folders (`DriverVer=...,0.1.0.0`) | `3150e27d65d0a4ce8ff5c599e4cc7e984996d775c067e4976bd41117e57c09fd` |

The guests: QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG, `-machine pc -cpu pentium3 -m 256`, standard VGA, no network, the disk a qcow2 overlay on IDE 0 master, the medium (QEMU's `vvfat` over a folder, guest writes discarded) on IDE 0 slave, the system's CD read-only on IDE 1 master, `-device qemu-xhci,p2=4,p3=0` (four USB 2.0 root ports, no SuperSpeed port), `isa-debugcon` on port 0xE9 to a file, `-action reboot=shutdown`. Keyboard `usb-kbd` (bound to the display) on root port 1, mouse `usb-mouse` on port 2, stick `usb-storage` (a 1.5 MB FAT16 qcow2 image) on port 3, each plugged over QMP after Windows had started. The scripts and every step typed are in `tests/guests/rdcu-9x/` (its `README.md`).

| Image | What it holds, as read in the guest | SHA-256 |
|---|---|---|
| 98 SE: xHCI98's `vm/t26/win98-clean.qcow2` (in xHCI98's working tree, not tracked), the base of xHCI98's NUSB readings | Windows 98 4.10.2222 A; NUSB 3.3 installed (its `nusb33e.exe` on the desktop; `USBPORT.SYS`, `USBEHCI.SYS`, `USBHUB20.SYS`, `USBSTOR.SYS`, `USBNTMAP.SYS` in `SYSTEM32\DRIVERS`, `USBSTOR.INF` in `INF`), with an EHCI driver key and a USB 2.0 root hub left from a controller this machine does not have; no `USBD.SYS`, no `USBHUB.SYS`, no HID USB driver; no xHCI98 file and nothing in `INF\OTHER` | `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee` |
| ME: xHCI98's `vm/t37me/winme-stock-base.qcow2` | Windows ME 4.90.3000; its own USB stack (`USBD.SYS`, `USBHUB.SYS`, `UHCD.SYS`, `OPENHCI.SYS`, `HIDUSB.SYS`); no xHCI98 file and nothing in `INF\OTHER` | `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` |
| 98 SE CD: `win9x/win98se-4.10.2222.iso` (`docs/references/README.md`) | Attached read-only, a copy | `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584` |
| ME CD: `win9x/winme-4.90.3000-oem.iso` | Attached read-only, a copy; Windows asked for nothing from it | `aa7b36e0249e3fe4f100a976a98d2e06f94635cbd6b247610001a4f37ccb67c4` |

Neither image held xHCI98, so no uninstall was needed or made. Both images carry, from xHCI98's earlier use, a non-present `qemu-xhci` devnode at PCI device 4 (`Class` `Unknown`); the controller here is at device 3. Both show an "Unknown Device" in Device Manager before and after: QEMU's `ACPI\QEMU0002`, problem 28, as are two `PNP0A06` and a `PNP0103` devnode; none is USB.

Each guest was read on its own overlay, a fresh one per flavour, the two systems side by side.

## The table

"Read once" unless the cell says otherwise. Single readings throughout: each flavour on each system was installed once.

| Check | 98 SE, test build | 98 SE, release | ME, test build | ME, release |
|---|---|---|---|---|
| INF installs (the 9x sections, `Xhci.Dev`) | Yes, with the CD (above); without it, stopped at `usbd.sys` | Yes, with the CD | Yes, nothing asked | Yes, nothing asked |
| `RdcUsbResumeKeepBot` | `dword:00000000` | `dword:00000000` | `dword:00000000` | `dword:00000000` |
| Driver loads after the restart | Yes, problem 0 | Yes, problem 0 | Yes, problem 0 | Yes, problem 0 |
| Controller's name | "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" | the same | the same | the same |
| Root hub | "USB 3 Root Hub (RDC)", `USB\RDCUXHCI_ROOT_HUB`, installed with no wizard, problem 0 | the same | the same | the same |
| Device Manager, both | "This device is working properly." | not opened | "This device is working properly." | not opened |
| USB keyboard: token typed with it alone | Arrived; again after the restart and after removal and Refresh | Arrived | Arrived; again after the restart and after removal and Refresh | Arrived on the second try (the first Run box had no focus); again after the restart |
| USB mouse: QEMU's active mouse, pointer moved | Yes; again after the restart and after removal and Refresh | Yes | Yes; again after the restart and after removal and Refresh | Yes; again after the restart |
| Stick: write, `fc /b`, `TESTDATA.BIN` read | PASS three times (first start, after the restart, after removal and Refresh) | PASS | PASS three times, as for 98 SE | PASS twice (first start, after the restart); a first look at 60 s found no drive while Windows was still installing the storage class |
| Stick read back on the host after the shut down | `RAND1` to `RAND3` match `RAND.BIN`'s SHA-256 | `RAND1` matches | `RAND1` to `RAND3` match | `RAND1`, `RAND2` match |
| Storage class driver | NUSB 3.3's `USBSTOR.INF` (wizard, files present) | the same | ME's `USBSTOR.INF`, no wizard | the same |
| Log (port 0xE9) | 1,391 lines over two starts, prefix `rdcuxhci: `, no flavour or version line, no error line | nothing (none expected) | 1,454 lines over two starts, as for 98 SE | nothing |
| Shut down and cold start | Clean twice; driver loaded again | Clean twice; loaded again | Clean twice; loaded again | Clean twice; loaded again |
| Removal (Device Manager, Remove), Refresh | Removed, no restart asked; Refresh: the reinstall wizard named the controller, took the INF from `INF\OTHER`, asked for nothing; driver started at once; storage and HID wizards again (the CD for HID) | not read | Removed, no restart asked; Refresh found it again silently; "New Hardware Found: USB Disk" | not read |
| Unplug of all three | Port changes and cancelled transfers logged, no error line; the screen not read for a dialog | not read | Port changes logged; Windows' own "Unsafe Removal of Device" for the stick | not read |

## Per system

### Windows 98 SE

- **Install.** At the first start the Add New Hardware wizard offered "PCI Universal Serial Bus"; with `D:\RDCU` given it found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" and listed the class match from the same INF, "USB 3 Controller (RDC)", as the other driver. Windows saved the INF as `INF\OTHER\Retro Driver ConsortiumRDCUXHCI.INF` and wrote under the controller's driver key `InfSection` `Xhci.Dev`, `NTMPDriver` `rdcuxhci.sys`, `DevLoader` `*NTKERN`, `ProviderName` `Retro Driver Consortium`, `DriverVersion` `0.1.0.0`, each `RdcUsb...` value of `[Xhci.AddReg]` as a DWORD, and no setting named for xHCI98. Asked for `usbd.sys` from the CD (above), and for no file the INF names that does not exist: `rdcuhlpr.sys`, in `SourceDisksFiles`, is copied only by the NT sections.
- **Load.** After the restart the log reads the controller (HCIVERSION 0x100, 64 slots, 4 ports, one USB 2 protocol group), `init complete, USBSTS=00000008`, the No Op self-test matched, `root hub PDO created`, `root hub FDO attached`. The root hub took its driver with no wizard.
- **Devices.** Each device: `port reset`, `enable slot`, `address device`, the descriptors, `device PDOs created`; the keyboard (`0627:0001`) and the mouse through Windows' HID wizard (`HIDDEV.INF`, files from the CD), "HID-compliant keyboard" and "HID-compliant mouse"; the stick through the wizard to NUSB's `USBSTOR.INF`, at `F:`.
- **Shut down.** The log ends `quiesce: halted`, `SuspendController: halted`, `save: declined - the controller does not declare FSC`; QEMU ended.
- **Removal.** `root hub detaching, dropping every device`, `stop controller`, the controller thread exited, the poller, interrupt, DPC, timers, DMA and BAR released, `dma.ledger: after the release, live/kept+00: 00000000 00000000`.

### Windows ME

- **Install.** The wizard ("Specify the location of the driver") found the same driver and installed it with no question but the restart; the same driver key as on 98 SE.
- **Load and devices.** As on 98 SE, but every device installed with no wizard, and the stick with ME's own `USBSTOR.INF`.
- **Shut down.** Clean, the same log lines. One observation before this project's driver was installed: at the first shut down of the ME overlay, with the controller still without a driver and a DOS box just closed, Windows stopped at "An error has occurred ... Error: 0E : 016F : BFF78430" and then a black screen; QEMU was ended by the host. Read once; no later shut down repeated it.
- **Removal.** As on 98 SE; Refresh found the controller again with no wizard and no restart.

## Not read

- **Windows 98 first edition.** No installed image exists; installing one needs a product key, which these readings may not use. Not read.
- **98 SE without NUSB.** The only installed 98 SE image is the NUSB 3.3 one.
- **The release flavour's removal, unplugs and Device Manager Properties**: only install, load, devices, shut down and cold start were read for it.
- **Device Manager's disable and enable, and a scan with devices behind the controller as E3 reads them; the composite audio device; `usb-tablet` and `usb-bot`** (E2's rows not read here).
- **`RdcUsbLogDebugView` 1 and DebugView** (E4's first half).
- **The comparison with xHCI98 3.6.0.0 on the same images** (E5).
- **`usbui.dll`**: Windows did not ask for it; whether it was copied or already present was not read.
- **SuperSpeed**: the controller had no SuperSpeed port.
- **Repeats**: each flavour was installed once per system; the devices were read once per start as the table says.
- **Real machines:** none.
