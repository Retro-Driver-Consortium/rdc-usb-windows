# Windows NT 3.x and 4.0 guests and the load test

Scripts that set up Windows NT 3.1, 3.5, 3.51 and 4.0 guests in QEMU, headless, and read whether a kernel driver built with MSVC 6.0 and the NT 4.0 DDK loads and runs there. What was read with them is in [`docs/testing/nt31-msvc6-nt4ddk-load.md`](../../../docs/testing/nt31-msvc6-nt4ddk-load.md).

Everything takes its paths as arguments: the install media, the kits and the work folder are the user's own and are never named here. Python 3 runs every script; QEMU (`qemu-system-i386`) must be on `PATH`. Nothing else is installed. Put the work folder outside any synchronised folder: the disk images are large and written constantly.

## Files

| File | What it does |
|---|---|
| `ntvm.py` | Starts QEMU for a system (machine options per system in `SYSTEMS`), detached, with QMP on a local TCP port; makes an empty disk (`newdisk`); and from the command line sends keys, types text, takes PNG screendumps, reads VGA text memory, changes the floppy and quits. |
| `textsetup.py` | Drives text-mode Setup from the boot floppies, or from the CD (`--boot d`, NT 4.0): reads the screen from VGA text memory, answers each screen it knows (`ANSWERS`), puts in each floppy Setup asks for by number, and stops when the guest restarts or at a screen it has no answer for. Saves every screen as text and PNG. |
| `guifloppies.py` | For NT 3.1, whose GUI-mode Setup goes on asking for floppies 9 to 22: finds Setup's "Setup Message" box by its pixels against a reference screendump and puts in the next floppy each time. |
| `runtest.py` | Starts an installed guest with the test floppy, logs on, opens a command prompt (from Program Manager, or from the Start menu with `--shell explorer` on NT 4.0) and runs `run.cmd` for each driver and program pair; reads `RESULT.TXT` and `NET.TXT` back from the floppy image. |
| `floppy.py` | Writes a 1.44 MB FAT12 image from files, lists and reads its root, and makes the NT 3.5 Disk 2 copy described below. |
| `checkexports.py` | Sets each import of a PE image against the exports of each system's own files (extracted from its install image), with `scripts/gap/pe.py`. |
| `loadtest/ldtest.c` | The test driver: `\Device\LdTest`, `\DosDevices\LdTest`, create and close, one buffered IOCTL returning `0x4C445431`, `DbgPrint` on entry and in unload. Test code, not a driver of this project. |
| `loadtest/ldtestu.c` | The console program: installs, queries and removes the service through the service controller, opens the device and sends the IOCTL; appends one line per step to the file `LDTEST_LOG` names. No C run time. |
| `loadtest/build.cmd` | Builds both with MSVC 6.0 and the NT 4.0 DDK, each in several PE header variants (listed in the file). |
| `loadtest/run.cmd` | Run in the guest from the floppy: `run SYS EXE` copies `SYS` to `System32\drivers`, installs the service, `net start`, queries, sends the IOCTL, `net stop`, queries, sends it again, removes the service. |
| `usbnt-baseline/` | The WINUSB 1.4 (its NT line, as it stood at 1.3) baseline ([`docs/testing/usbnt-1.3-baseline.md`](../../../docs/testing/usbnt-1.3-baseline.md)): `baseline.py` installs WINUSB 1.4's release in a guest with its own `usbinst` and reads it with each QEMU USB controller (a stick, a hub with keyboard, mouse and audio device, hot plug, restart, shutdown, removal, interrupts); `stick.py` writes and reads the FAT16 stick images; `inst.cmd`, `check.cmd`, `hot.cmd`, `remove.cmd` and `irq.cmd` run in the guest from a floppy; `summary.py` reads each run's results into one line. |
| `firstimage/firstimage.py` | The NT image's reading, the image retired (see "The first NT image's harness" below; `docs/testing/rdcu-nt-first-image.md`, `docs/testing/rdcu-nt-trimmed-image.md`): `floppy` writes the floppy (the driver image, `ntsvc.exe`, `run.cmd`; with `--reg` a `.reg` file as `RDCUUSB.REG`, with `--regset` its `Parameters` values as `REGSET.CMD`, with `--set NAME=VALUE` further values as `SET.CMD`); `read` starts an installed guest from a qcow2 overlay with a USB host controller (`--hc uhci`, `ohci`, `ehci`, `xhci` (`qemu-xhci`) or `nxhci` (`nec-usb-xhci`), or a list of them, the devices on the first, with `--mice` a mouse on each other; on an xHCI `--ss-stick` a stick at SuperSpeed and the hot-plugged stick on a USB 3.0 port; `--bridge` puts the first behind a PCI-to-PCI bridge) and its devices, COM1 to a file, logs on, runs `a:\run 1`, plugs a stick in and out by `device_add` and `device_del`, unplugs the keyboard, runs `a:\run 2`, with `--props` (NT 4.0) shows the driver file's Version tab, and keeps every screen. |
| `firstimage/ntsvc.c` | Its console program: installs a kernel driver as a service, writes a DWORD under the service's `Parameters` key, sets its start type, group and image path (`config`), starts, stops, queries and removes it, and reads the system's nonpaged pool in use (`pool`, the performance counter "Pool Nonpaged Bytes"); one line per step to the file `NTSVC_LOG` names. No C run time; built after `loadtest/ldtestu.c`. |
| `firstimage/build.cmd` | Builds `ntsvc.exe` with MSVC 6.0 and the NT 4.0 DDK's libraries, marked 3.10. |
| `firstimage/run.cmd` | Run in the guest: `run 1` copies the driver, installs the service `rdcuusb`, merges `RDCUUSB.REG` with `regedit` and exports the service's key to `PARAMS.REG` (NT 4.0, where the floppy holds it), calls `REGSET.CMD` and `SET.CMD` where the floppy holds them, writes `RdcUsbDebugPort` (0x3F8) and `RdcUsbDebugLevel` (2), `net start`, queries; `run 2` `net stop`, queries. |

## Setting up a guest

The media and their SHA-256 values are listed in `docs/references/README.md`, "Install media". Copy the setup floppies into the work folder first: QEMU opens a floppy image for writing.

1. An empty disk: `python ntvm.py newdisk WORK\nt31\disk.img 500`.
2. Text-mode Setup, NT 3.1 from its 22-floppy set (`Disk01.img` to `Disk22.img`, given in order):

   ```
   python textsetup.py --start --system nt31 --disk WORK\nt31\disk.img --port 4441 --work WORK\nt31\screens --floppies D01,D02,...,D22
   ```

   NT 3.5 and 3.51 boot from their three setup floppies with the CD (`--cdrom CD.iso`), on IDE for NT 3.51 and on the NCR 53C810 SCSI adapter for NT 3.5 (`--cdbus lsi53c810`): with the CD on IDE, NT 3.5's GUI-mode Setup stopped copying (the record). NT 4.0 boots from its CD: `--boot d --cdrom CD.iso`, no floppies. The NT 3.5 boot floppies held were written by the MS-DOS part of Setup: their Disk 2 carries a `WINNT.SIF` with `MsDosInitiated = 1`, and text-mode Setup then looks for files on the hard disk and stops ("Setup is unable to locate the hard drive partition prepared by the MS-DOS portion of Setup"). Give it a copy made with `python floppy.py nosif Disk02.img Disk02-nosif.img` instead.

   The script stops with the guest at "shutdown" when Setup restarts it.
3. GUI-mode Setup: `python ntvm.py --port N quit`, then `python ntvm.py start --system nt31 --disk WORK\nt31\disk.img --port 4441`. GUI-mode Setup is not driven by a script: its screens are graphics. Drive it with `ntvm.py --port N shot`, `keys` and `type`, reading each screen. For NT 3.1 the answers given were: a name; a computer name; the locale as offered; the four optional tasks (components, network, printers, applications) cleared; then, once Setup asks for floppy 9 in its "Setup Message" box, `guifloppies.py` with that screen saved as the reference (`ntvm.py` with `hmp "screendump REF.ppm"`), the box `222,171,432,186` and floppies 9 to 22; a blank Administrator password (and OK to leave it blank); no local account; the paging file and the time as offered; a blank 1.44 MB image as the Emergency Repair Disk; Restart.

   The other systems' GUI-mode Setup was driven the same way; what was answered is in the record. NT 3.5 asks for a Product ID and accepts it left empty. Setup asked for no product key on NT 3.1, 3.51 and the NT 4.0 image held. If a Setup asks for one, stop there: no key is supplied by these scripts.
4. Keep a copy of the installed disk and run each test on a copy of it.

## Running the load test

```
loadtest\build.cmd MSVC600 DDK OUT
python floppy.py make OUT\test.img OUT\ldtest.sys ... OUT\ldtestu.exe loadtest\run.cmd
python runtest.py --system nt31 --disk WORK\nt31\run.img --port 4441 --floppy OUT\test.img --work WORK\results LDTA31:LDTESTU LDTEST:LDTESTU
```

For NT 4.0 add `--shell explorer`; for NT 3.5 give the CD as it was installed, `--cdrom CD.iso --cdbus lsi53c810`.

`MSVC600` is the unpacked `MSVC600.zip` and `DDK` the NT 4.0 DDK's `ddk` folder (`inc`, `lib\i386\free`) extracted from its image with 7-Zip; its installer is not run. `runtest.py` prints `RESULT.TXT` and `NET.TXT` and keeps the screens. By hand, in a guest started with the floppy: open a command prompt and type `a:\run LDTA31 LDTESTU`.

A line of `RESULT.TXT` is `LDTESTU <step> <result> <hex>`: for `query state`, 1 is stopped and 4 running; `win32-exit-code` is the service's exit code (`0xC1`, 193, is `ERROR_BAD_EXE_FORMAT`); `open failed 00000002` after `net stop` means the symbolic link is gone, which the driver's unload routine deletes.

## The first NT image's harness

The image `firstimage` read, `rdcuusb.sys` of `src/nt`, was retired with the NT 3.1 to 4.0 host (roadmap question 493); its class-core, letter-helper and text-mode Setup scripts and the lifecycle's programs went with it, and what they read stays in `docs/testing/`. `firstimage/firstimage.py` stays as a harness (its `Guest` class: logon and a command prompt on a started guest; imported by `tests/guests/detect/detect_ntold.py`); the shim's rig that imported `lifecycle/lifecycle.py`, with the shim, was retired too (roadmap question 492's later answer), so that file went. The commands of `firstimage.py` that write the retired image's floppy and read it name that image and are not run.

## Machine options

`ntvm.py`, `SYSTEMS`: `-machine pc`, IDE disk, standard VGA, no network, `-rtc base=localtime`, 64 MB, one processor. NT 3.1, 3.5 and 4.0: `-cpu pentium`; the media's own note says NT 3.1 Setup does not recognise processors newer than the original Pentium. NT 3.51: `-cpu pentium,-apic` and `-icount shift=auto,sleep=on`; WINUSB 1.4's README gives the `-icount`, and without `-apic` its text-mode Setup stopped with STOP 0x50 (the record says what was tried). NT 4.0 needed nothing more.

`ntvm.py start` (and `textsetup.py`) also take `--cdbus lsi53c810`, the CD on a QEMU `lsi53c810` adapter in place of IDE, and `--cpu MODEL` in place of the system's. `ntvm.py start` also takes `--hdb IMG`, a second disk on IDE 1, and `--srcdir DIR`, a host folder as a FAT16 disk (QEMU's `vvfat`, writes kept in a temporary overlay), at `--srcindex`: both were tried for NT 3.5's GUI-mode Setup, whose CD reads stopped, and did not get it through (the record).

QEMU on a Windows host serves one QMP client at a time and can take many seconds to notice a closed connection before it greets the next one; each script holds one connection for its whole run, and `ntvm.py` from the command line waits for the greeting.

## The WINUSB 1.4 (its NT line, as it stood at 1.3) baseline

On a copy-on-write overlay of each installed disk (`qemu-img create -f qcow2 -b DISK -F raw LAYER.qcow2`), with a floppy made by `floppy.py make INST.img` from the release's `usbnt.sys`, `usbinst.exe`, `usbmon.exe`, `usbtree.exe`, `usbeject.exe`, `usbcam.exe`, `usbntcap.dll` and `usbnt-baseline\inst.cmd`:

```
python usbnt-baseline\baseline.py install --system nt31 --disk LAYER.qcow2 --port N --floppy INST.img --work DIR
```

Then, for each machine, on an overlay of that layer, a fresh stick (`stick.py make STICK.img 64 USBNTB README.TXT KNOWN.BIN BIG.BIN`, `stick.py make HOT.img 32 USBNTH HOT.TXT`) and a fresh check floppy (`baseline.py floppy --media MEDIA CHECK.img`, `MEDIA` holding `KNOWN.BIN` and `WRITE.BIN`):

```
python usbnt-baseline\baseline.py check --system nt31 --disk RUN.qcow2 --port N --floppy CHECK.img --stick STICK.img --hot HOT.img --media MEDIA --hc uhci --work DIR
python usbnt-baseline\summary.py RUNDIR ...
```

`--hc` is `uhci`, `ohci`, `ehci`, `ehcic`, `xhci` or `nxhci`; `--irq` runs `irq.cmd` and restarts first; `remove` in place of `check` reads the removal. NT 4.0 takes `--shell explorer`; NT 3.5 `--cdrom CD.iso` (on the NCR 53C810, as installed); NT 3.51 `--cdrom CD.iso` (on IDE 2) and `--time-scale 3`. `baseline.py` writes each QEMU process id to `DIR\pids.txt` and quits QEMU at the end of each boot.
