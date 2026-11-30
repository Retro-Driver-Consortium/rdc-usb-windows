# tests/guests/detect

Readings of what a Windows system shows about the USB host controllers it already serves: the facts the installer's detection (design record 0002, sections 7 and 8: the NUSB classifier and the per-controller-type boxes) is to be written against. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). What was read with these scripts is in [`docs/testing/usb-stack-detection-facts.md`](../../../docs/testing/usb-stack-detection-facts.md). Nothing here is installer code.

Everything takes its paths as arguments: the guest images, the kits, NUSB's packages and the work folder are the user's own and are never named here. Python 3 (standard library only); QEMU's `qemu-system-x86_64`, `qemu-system-i386` and `qemu-img` on `PATH`. Put the work folder outside any synchronised folder.

## The probe

`guest/rddet.c` builds into `RDDET.EXE`, a console program that only reads. One x86 image runs on Windows 98, 98 SE, ME, NT 3.51, NT 4.0 and 2000 to 10 (marked subsystem 3.10, no C run time; the configuration manager, `VERSION.DLL` and the newer service controller calls are looked up at run time); an amd64 build of the same source serves 64-bit Windows. `RDDET [file]` appends its report to the file, else writes it to stdout. The report, per section:

| Section | What it holds |
|---|---|
| header | the platform, version, build and service pack; the system's own version values (never a product id or an owner's name); which run-time parts were found |
| `[pci]` | every instance under the registry's `Enum\PCI`, with its class and its driver key (9x) or service (NT); `USB` marks one whose hardware or compatible ids hold `CC_0C03` |
| `[controller <instance>]` | for each such instance: every value of its `Enum` key (`reg.`), the type the registry's lists give by an exact `PCI\CC_0C03xx` entry, the hardware profile's flags (`profile.`, `CSConfigFlags`), the driver key with every value, the INF it names and whether that file is there, on 9x each `NTMPDriver` file and the `PortDriver`, on NT the service with every value, its image file (present, size, version) and its state from the service controller, the filters; then the configuration manager's answer: whether the device node is located (normal, then phantom on NT), its status and problem, each registry property with the size it says it needs and the value it gives, the type its lists give, and its children (the root hub) with theirs |
| `[usb]` | every instance under `Enum\USB` and `Enum\USBSTOR`, and the USB or storage ones under `Enum\ROOT`, with its driver key and whether its node is present |
| `[services]` | the services whose name or image names USB or a host controller, as above |
| `[files]` | the USB stack's file names in `SYSTEM32\DRIVERS`, `INF` and (9x) `SYSTEM\IOSUBSYS`: present or absent, size, version; `INF\OTHER` and `OPTIONS\CABS` (9x) or `oem*.inf` (NT) listed by name and size |
| `[dyn]` | 9x: the configuration manager's entries as `HKEY_DYN_DATA\Config Manager\Enum` holds them (hardware key, status, problem) |
| `[legacy]` | NT 3.51 and 4.0: `HARDWARE\DESCRIPTION\System`, `HARDWARE\RESOURCEMAP` and `HARDWARE\DEVICEMAP`, keys and values |
| `[tree]` | the configuration manager's whole tree: each node's id, status and problem |

A value is written `[t<type> n<bytes>] <text>`: strings as they are, a multi-string's items between ` | ` with their count, a DWORD in hex, binary as hex bytes (the first 64).

`condense.py` reads reports and prints one row per controller (ids, binding, files, presence, status, problem) with the rule's answer; as a module, `parse()` and `verdict()` are what a host test of the detection can be checked against.

## The drivers

| File | Guests | What it does |
|---|---|---|
| `detect_nt.py` | 2000 SP4, XP SP3, XP x64, Vista SP2 and 7 SP1, 32-bit and x64 | One reading of four cold starts through `tests/guests/rdcu-nt`'s poller (`RSETUP.CMD`, `RPOLL.CMD`, `RRUN.VBS`, imported with `run_rdcu.py`'s boots and dialog answers), the leg replaced by `guest/DLEG.CMD`: (1) the controllers with the system's own drivers, the standalone EHCI disabled with `RDCUDEV disable` and read again; (2) read with it disabled after a cold start, enabled again, the OHCI driver's service set to Start 4 (`guest/OHCIOFF.REG`; 2000's `OPENHCIOFF.REG`); (3) read with that service disabled, Start 3 put back; (4) read with the standalone EHCI, the second OHCI and the NEC xHCI taken away by the host. `--bare-setup` starts the set-up boot with no USB controller |
| `detect_9x.py` | 98 SE, ME | One start at a time, driven from the host: `new` (overlay, medium, stick), `boot` (the controllers, the stick on the PIIX3 UHCI, the Add New Hardware wizards and file copies answered by `rdcu-nt/screens.py`'s watcher until the screen is quiet, then each `--run` line typed into Start, Run, then Windows shut down), `logs` |
| `detect_ntold.py` | NT 3.51, NT 4.0 | One start through `tests/guests/nt` (`firstimage.py`'s logon and command prompt, `ntvm.py`, `floppy.py`): `RDDET.EXE` from a floppy; with `--usbnt`, WINUSB 1.4's own `usbtree /dump` as well |
| `build-rddet.cmd` | | Builds `x86\RDDET.EXE` with Visual C++ 6.0 and `amd64\RDDET.EXE` with WDK 7.1 |
| `guest/RDRUN9.BAT`, `RDDO.BAT` | 98 SE, ME | The report, or one command's output, sent to COM1 between `RD LOG-BEGIN` and `RD LOG-END`, then `RD DONE` |
| `guest/SRCD98.REG`, `SRCDME.REG` | 98 SE, ME | The setup source path set to a folder of the medium, so that Windows copies its own USB files from there |
| `guest/PROFOFF.REG`, `PROFON.REG` | 98 SE, ME | The ICH9 UHCI3 disabled in hardware profile 0001 (`CSConfigFlags` 1), as Device Manager's "Disable in this hardware profile" sets it, and enabled again |
| `fixtures/` | | Excerpts of the reports, one controller each, with the answer the record's rule gives (`expected.txt`) and `check.py`, which sets `condense.py`'s `verdict()` against them |

The controllers (`detect_nt.py`, `ALL`), each at a fixed PCI address: `piix3-usb-uhci` (00:05.0), two `pci-ohci` (00:06.0, 00:07.0), `usb-ehci` (00:08.0), `ich9-usb-ehci1` with `ich9-usb-uhci1` to `-uhci3` (00:09.7, 00:09.0 to 00:09.2), `qemu-xhci` (00:0a.0) and `nec-usb-xhci` (00:0b.0).

## Running it

```
tests\guests\detect\build-rddet.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <bin>
tests\guests\rdcu-nt\build-rdcudev.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <bin>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin>\x86
python tests\guests\detect\detect_nt.py --guest xp --base <image> --bin <bin> --work <work> --port <port> --bare-setup
python tests\guests\detect\detect_9x.py new --guest 98se --base <image> --bin <bin> --work <work> [--extra <folder>]
python tests\guests\detect\detect_9x.py boot --dir <work>\98se --tag b1 --set all --stick --port <port> --copy-dir D:\W98 --question alt-n --run "D:\RDRUN9.BAT D b1own"
python tests\guests\detect\detect_ntold.py --system nt40 --disk <overlay> --port <port> --rddet <bin>\x86\RDDET.EXE --work <work> --shell explorer [--usbnt]
python tests\guests\detect\condense.py <report> ...
```

The base images are only read: each reading runs on a qcow2 overlay. Ports in a range Windows reserves (`netsh int ipv4 show excludedportrange protocol=tcp`) cannot be used for QMP. NUSB's packages and the system's own files are put on a guest's medium only, never tracked.
