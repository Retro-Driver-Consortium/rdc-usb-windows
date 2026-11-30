# Windows 98 SE and ME guests: the first reading of rdcuxhci.sys

Tools for reading this project's xHCI driver, `rdcuxhci.sys`, installed from its INF in QEMU guests of Windows 98 Second Edition and Windows ME, headless. What was read with them is in [`docs/testing/rdcuxhci-first-reading-9x.md`](../../../docs/testing/rdcuxhci-first-reading-9x.md).

The reading is driven by hand from the host, one command at a time, reading each screen from its screendump: the Add New Hardware wizard and Device Manager are graphics, and a first reading meets dialogs no script knows yet. The method is reading E0's (`tests/guests/README.md`, `run_e0.py`): the same machine for each system, the same controller, a medium made from a folder, a stick made from a folder, the guest reporting on COM1, the USB keyboard bound to the display. Each step below says what is typed.

Everything takes its paths as arguments; the images, the media and the work folder are the user's own and are never named here. Python 3 (standard library only) runs `vm9x.py`; QEMU's `qemu-system-x86_64` and `qemu-img` must be on `PATH`, or `RDCU_QEMU` (or `--qemu`) names `qemu-system-x86_64`, with `qemu-img` beside it. Put the work folder outside any synchronised folder.

## Files

| File | What it does |
|---|---|
| `vm9x.py` | `new`: a qcow2 overlay of an installed image (the image is only read), the medium (the guest scripts, `RDCU\RDCUXHCI.SYS` and `RDCU\RDCUXHCI.INF` from a build's output folder, `RDDATA\RAND.BIN` and `RDDATA\TESTDATA.BIN`, 1 MiB of random bytes each) and a FAT16 stick holding `TESTDATA.BIN`, with the files' SHA-256 in `new.json`. `start`: QEMU detached, headless, QMP on a local TCP port and VNC on the next, COM1 to `serial-<tag>.log`, port 0xE9 to `debugcon-<tag>.log`, the system's CD read-only with `--cdrom`, the controller with `--controller` (`xhci`, `ich9`, `ehci`), properties added to the controller's `-device` with `--controller-props` (a QEMU build's own switches), and further QEMU arguments with `--qemu-arg=ARG`, one each. With `--port`: `shot` (PNG), `keys` and `type` (the PS/2 keyboard), `run` (Start, Run, a line, Enter), `ukeys` and `utype` (the USB keyboard alone), `plug` and `unplug` (`kbd`, `mouse`, `stick`, `hub`; `plug --at` the root port or, behind a hub, `<hub port>.<its port>`, and `--props k=v,...` added to the device's properties, as `usb_version=1`), `move` (relative motion), `click`, `hmp`, `quit`. `serial`: the guest's lines and its logs split out by name. `readback`: the files on the stick image read on the host, each SHA-256 against `RAND.BIN`'s. |
| `guest/RDSNAP.BAT` | `RDSNAP drive name`: to COM1 under the name, the system's version, `HKLM\Enum\PCI`, `\USB`, `\USBSTOR` and `\HID`, the USB class's driver keys (`HKLM\System\CurrentControlSet\Services\Class\USB`), the configuration manager's devnodes with their status and problem (`HKEY_DYN_DATA\Config Manager\Enum`), the listing of `SYSTEM32\DRIVERS`, `INF\OTHER`, and the system's VxDs |
| `guest/RDSTICK.BAT` | `RDSTICK drive check name`: the drive whose root holds `TESTDATA.BIN`; `RAND.BIN` copied to it under the name and compared with `fc /b`; `TESTDATA.BIN` compared with the medium's copy; each result on COM1 |
| `guest/RDKBD.BAT` | `RDKBD token`: the token on COM1. Typed with the USB keyboard alone, its arriving is the reading of that keyboard |
| `guest/RDSEND.BAT` | A file on COM1 between `RD LOG-BEGIN` and `RD LOG-END` lines |

## The machine

`-machine pc -cpu pentium3 -m 256`, standard VGA, no network, the disk overlay on IDE 0 master, the medium (QEMU's `vvfat` over the folder, `snapshot=on`, so the guest's writes to it are discarded) on IDE 0 slave, the CD on IDE 1 master, `qemu-xhci` with four USB 2.0 root ports and no SuperSpeed port (`p2=4,p3=0`), `isa-debugcon` on port 0xE9, `-action reboot=shutdown` (a restart ends QEMU; the next start is cold). The keyboard is `usb-kbd` on root port 1 with `display=rdvga`, the mouse `usb-mouse` on port 2, the stick `usb-storage` on port 3. The exact command line of each start is in `cmdline-<tag>.txt`.

On these guests the medium is `D:`, the CD `E:` and the stick `F:`.

## A reading

```
python vm9x.py new --base IMAGE --dir WORK\98se --driver OUT\wdm\x86\qemu
python vm9x.py --port 48850 start --dir WORK\98se --tag b1 --cdrom CD.iso
```

1. **Install.** The Add New Hardware wizard for "PCI Universal Serial Bus" (the controller, which has no driver) is on the screen when the guest has started. 98 SE: Enter, Enter, then Alt+L ("Specify a location"), Tab, `D:\RDCU`, Enter; "The updated driver" (Alt+T if it is not chosen), Enter; Enter. ME: Alt+S ("Specify the location of the driver"), Enter, Alt+M (clears "Removable Media"), Alt+L, Tab, `D:\RDCU`, Enter; Enter; Enter. Where Windows asks for its CD, Enter, then `E:\WIN98` (98 SE) in "Copy files from", Enter. At the restart question answer No (Alt+N) and read: `run "D:\RDSNAP.BAT D installed"`; then restart: `run "rundll32.exe shell32.dll,SHExitWindowsEx 2"`, and `start` again with the next tag.
2. **The load.** `debugcon-<tag>.log` (the test build only), then `run "D:\RDSNAP.BAT D boot1"`, and Device Manager: `run "control sysdm.cpl,,1"`, Tab, End, Right; the controller's and root hub's Properties (Down, Alt+R).
3. **Devices.** `plug kbd`; on 98 SE the HID wizard (Enter, Enter, Alt+C for the CD-ROM drive and Alt+L to clear the location, Enter, Enter; the CD as above; Finish). Then with the USB keyboard alone: `ukeys meta_l-r`, `ukeys ctrl-a`, `utype "D:\RDKBD.BAT K123456"`, `ukeys ret`; the token on COM1 (`serial`). `plug mouse` (98 SE: the HID wizard again), `hmp "info mice"`, `shot`, `move 15 10`, `shot`. `plug stick --dir WORK\98se` (98 SE: the storage wizard; ME installs it alone), then `run "D:\RDSTICK.BAT D stick RAND1.BIN"`. Wait until Windows has finished with the device before the stick is read: a first install of the storage class takes over a minute under TCG.
4. **Shut down and start again.** `run "rundll32.exe shell32.dll,SHExitWindowsEx 1"`; once QEMU has ended, `readback --dir WORK\98se RAND1.BIN`, then `start` with the next tag and read 2 and 3 again (the devices are plugged again: a start is cold). The stick image read while the guest runs can lag the guest's write cache; read it back after the shut down.
5. **Removal.** Device Manager, the controller, Delete, Enter (OK); then Refresh (Alt+F) finds it again.

Not every key lands: a Run box opened while Windows is busy can open without the focus. Take a screendump after each step and repeat what did not arrive.
