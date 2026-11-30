# Base guest images for the EHCI driver's readings

Tools that make the two base images design record 0015, section 9.2, lists as not yet available: Windows 98 Second Edition with no USB 2.0 stack (no NUSB), and Windows 2000 Professional with Service Pack 3. Each is made from the system's own install CD by its own unattended Setup (98 SE: Setup's batch file `MSBATCH.INF`; 2000: `WINNT.SIF` on a floppy), headless, in the machine the readings use. What was made with them, and how, is in [`docs/testing/ehci-base-images.md`](../../../docs/testing/ehci-base-images.md).

Every path is an argument; the media, the key file, the images and the work folders are the user's own and are never named here. Python 3 (standard library only) runs `baseimg.py`; QEMU's `qemu-system-i386` and `qemu-img` must be on `PATH`, or `RDCU_QEMU` names `qemu-system-i386`. `baseimg.py` imports `../nt/floppy.py` (the floppy images) and `../rdcu-9x/vm9x.py` (QMP); a guest started here is driven with `vm9x.py --port N` (`shot`, `keys`, `run`, `plug`, `ukeys`, `utype`, `serial`, `quit`).

## Files

| File | What it does |
|---|---|
| `baseimg.py` | `disk98`: a raw disk with one FAT16 partition holding the CD's `WIN98` folder as `C:\WIN98`, and no boot code (the setup floppy's `FDISK /MBR` writes it). `floppy98`: the setup floppy, from the CD's El Torito boot floppy (its `IO.SYS`, `MSDOS.SYS`, `COMMAND.COM`, `HIMEM.SYS`, `FDISK.EXE` and boot sector), with a `CONFIG.SYS`, an `AUTOEXEC.BAT` that runs `FDISK /MBR`, `SMARTDRV` and `C:\WIN98\SETUP.EXE A:\MSBATCH.INF /IS /IE /IM`, and the batch file. `floppy2k`: a floppy holding `WINNT.SIF`. `start`: QEMU detached, headless, QMP on a local TCP port and VNC on the next, COM1 to `serial-<tag>.log`, the machine of each system (`--system 98` or `2000`), `--ich9` the ICH9 EHCI with its three UHCI companions, `--medium` a folder as a FAT16 disk. `typekey`: the product key typed into Setup's key page (below). `keycheck`: how often the key appears in a disk image, the count only. `scrub`: every free cluster and every file's slack zeroed on a raw FAT16 or FAT32 disk. `finish`: the raw disk converted to a read-only qcow2 image, with its SHA-256 |

## The product key

Neither answer file carries a key. Setup stops at its key page, and `typekey --keys KEYS.CSV --image NAME --port N` reads the key from the row of the user's key file whose `image` column is `NAME`, inside its own process, and sends its letters and digits to the guest as key presses over QMP. The key is never printed, logged, written to a file or put on a command line, and no screendump is to be taken while the page shows it. `--clear` empties 2000's five boxes first (the focus in the first box) for a second try. After Setup, `scrub` removes every deleted copy from the disk; the key stays only where Windows itself keeps it, and `keycheck` counts what is left.

## Windows 98 SE

```
baseimg.py disk98 --src CD\win98 --out WORK\disk.raw
baseimg.py floppy98 --boot "CD\[BOOT]\Boot-1.44M.img" --out WORK\setup.img
baseimg.py start --disk WORK\disk.raw --dir WORK --port N --tag setup --system 98 --floppy WORK\setup.img --boot once=a
```

The CD's `win98` folder and its boot floppy image are extracted beforehand (7-Zip reads both). Setup runs alone to its first restart. At the first start from the disk it shows the user information page (Enter), the licence (Alt+A, Enter) and the key page (`typekey`, then Enter), then Finish (Enter). A restart made by the guest can stop at the Windows logo (after QEMU's warm reset the local APIC's LINT0 stayed masked and the BIOS timer never ticked): quit QEMU and `start` again, a cold start. At the logon box, Enter with no password (it is not asked again). Windows did not find the PCI bus (its Plug and Play BIOS node has a problem): Add New Hardware (`rundll32.exe shell32.dll,Control_RunDLL sysdm.cpl @1`), No, No, System devices, (Standard system devices), PCI bus, Finish; each PCI device's wizard with Enter, the floppy search cleared; No at each restart question; shut down and start cold until no wizard and no question is left. Shut down, then `scrub`, `keycheck` and `finish`.

## Windows 2000

```
baseimg.py floppy2k --out WORK\sif.img
qemu-img create -f raw WORK\disk.raw 4G
baseimg.py start --disk WORK\disk.raw --dir WORK --port N --tag setup --system 2000 --floppy WORK\sif.img --cdrom CD.iso --boot once=d
```

Text-mode Setup reads `WINNT.SIF` (no licence page) but asks for the partition (Enter on the unpartitioned space) and its file system (Down, Enter: FAT; Enter: FAT32 on this size). GUI-mode Setup stops at the key page after a message that a parameter is missing (Enter); `typekey`, then Enter, with the five boxes empty and the focus in the first. Setup restarts by itself; the first start from the disk can show "The Logon User Interface DLL msgina.dll failed to load": click Restart. At the logon box, Enter with no password; clear "Show this screen at startup" on Getting Started (Alt+S), close it, Shut Down (Alt+F4 on the desktop, Enter). Then `scrub`, `keycheck` and `finish`.

## Smoke start

On a qcow2 overlay of the base: `start --ich9`, with the system's CD (`--cdrom`) and a medium of `../rdcu-9x/guest` (98 SE) or `../rdcu-nt/guest` (2000). Windows' own UHCI driver is installed on the companions and the EHCI has none; the readings are `RDSNAP.BAT` (98 SE) or `RINFO.VBS pnp` (2000) on COM1, and a token typed on a USB keyboard.

The keyboard has to be a full-speed one present at the cold start: `vm9x.py plug kbd` makes a high-speed keyboard, which no companion can serve, and a hot plug of even a full-speed one was not seen. `start` has no option for it, so start QEMU by hand, with the arguments `start --ich9` gives (the file `cmdline-TAG.txt` in `--dir` holds them) and one more device on the EHCI's bus:

```
-device usb-kbd,id=kbd1,bus=xh.0,port=1,usb_version=1
```

The command line of the reading is then, with the paths of its overlay, medium, CD and serial log filled in and `PORT`, `QMPPORT` numbers of free ports:

```
qemu-system-i386 -machine pc -cpu pentium3 -m 256 -vga none -device VGA,id=rdvga,addr=0x2 -name NAME -nic none -display none -vnc 127.0.0.1:PORT -qmp tcp:127.0.0.1:QMPPORT,server=on,wait=off -monitor none -parallel none -serial file:SERIAL.log -drive if=none,id=hd0,format=qcow2,file=OVERLAY.qcow2 -device ide-hd,drive=hd0,bus=ide.0,unit=0 -drive if=none,id=md0,format=raw,snapshot=on,file=fat:16:MEDIUM -device ide-hd,drive=md0,bus=ide.0,unit=1 -drive if=none,id=cd0,media=cdrom,readonly=on,file=CD.iso -device ide-cd,drive=cd0,bus=ide.1,unit=0 -device ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on -device ich9-usb-uhci1,masterbus=xh.0,firstport=0,addr=1d.0,multifunction=on -device ich9-usb-uhci2,masterbus=xh.0,firstport=2,addr=1d.1,multifunction=on -device ich9-usb-uhci3,masterbus=xh.0,firstport=4,addr=1d.2,multifunction=on -device usb-kbd,id=kbd1,bus=xh.0,port=1,usb_version=1 -boot order=c
```

Windows then finds the keyboard at once (the HID wizard: `HIDDEV.INF`, installed with the CD-ROM drive ticked) and the keyboard alone (`ukeys`, `utype`) types the token.
