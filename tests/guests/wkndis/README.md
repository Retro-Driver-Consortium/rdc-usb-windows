# tests/guests/wkndis

Readings of rdc-winwdm's NDIS 5 host, `WKNDIS.SYS` (its design record 0030), with this project's USB stack on rdc-winwdm and a hosted USB network miniport: on Windows NT 4.0 the host loaded by `WDMHOST.SYS` as `ndis.sys`, the miniport started for its USB device, and the adapter given to the system's own NDIS and TCP/IP through the NT translator `WKNDIS3.SYS`, which the system's network setup installs from rdc-winwdm's `OEMSETUP.INF`. They serve rdc-winwdm's roadmap tasks 6.2-R, 6.4-R and 7.4-R (the network setup reading `OEMSETUP.INF`), and the round's legs `nt4-ndis` and, with a real Realtek RTL8157 and usb-wdm-free's `RTL815X.SYS`, the real-device reading of 6.2-R. Every run is an emulator reading (QEMU), the real device passed by QEMU's usb-host, and is recorded as one (`AGENTS.md`, "How work is done"). Nothing of rdc-winwdm, the class repository or usb-wdm-free is tracked here: their images are given to the rig as files.

## Files

| File | What it does |
|---|---|
| `run_wkndis.py` | One reading on one guest (`nt`, `w95`); `check nt|w95` evaluates a run folder again; `selftest` checks the made texts and the checks with no guest |
| `w95_wkndis.py` | The Windows 95 reading: its media, its keys and its checks |

It takes `tests/guests/nt/ntvm.py` (QMP, keys, screens) and `tests/guests/nt/floppy.py` (a FAT12 floppy) from the folder beside it, and starts QEMU as its own child with QMP on `--port` (else `GUESTQ_PORTBASE`).

## The NT 4.0 reading

`run_wkndis.py nt --system nt40 --dev usbnet|rtl8157 --base <installed NT 4.0 disk> --cdrom <NT 4.0 CD> --winwdm <rdc-winwdm build> --usb <this project's winwdm folder, qemu flavour> --miniport <SYS> --inf <INF> --service <name> --run <folder> --qemu <qemu-system-i386 or -x86_64>`, and for a real device `--ip`, `--mask` and `--peer`.

The machine is `ntvm.py`'s NT 4.0 machine with `qemu-xhci` at 00:05.0 (this project's `rdcuxhci.sys`; the UHCI path of `rdcuehci.sys` does not select a configuration other than the one the core chose, which QEMU's `usb-net` needs for its CDC-ECM configuration) and the leg's device on its port 1: QEMU's `usb-net` with user networking, whose DHCP server gives 10.0.2.15 and whose 10.0.2.2 answers pings, or the RTL8157 by usb-host on a SuperSpeed port. A copy-on-write overlay is made over the installed disk, which is only read. The floppy holds `WDMHOST.SYS`, `HOSTCTL.EXE`, `WKNDIS.SYS`, `WKNDIS3.SYS`, `WKNDIS31.SYS`, `OEMSETUP.INF` (rdc-winwdm's `NT3` folder), `rdcuxhci.sys` and `rdcuxhcw.inf`, the miniport and its INF, and the rig's `RUN.CMD`, `POST.CMD` and `TEST.CMD`. The steps, each with a screen:

1. `RUN.CMD`: `WKNDIS.SYS` copied into `System32\Drivers`, where the host loads it (record 0030, section 3.2); `HOSTCTL install` of `rdcuxhci` with its INF and of the miniport with its INF (section 3.3: a WDM function driver the host starts for its USB device); `HOSTCTL boot`; `HOSTCTL start`; 40 seconds; the tree and the log.
2. The system's network setup, by keys: Control Panel's Network ("Windows NT Networking is not installed"), wired, Select from list, Have Disk, `A:\`, the option "WINWDM network adapter (Windows NT 3.50, 3.51 and 4.0)", TCP/IP alone, the system's files from `D:\I386`, DHCP, the bindings, the network started, the workgroup, Finish, the restart declined.
3. `POST.CMD`: the keys the network setup made exported (the card list, `WKNDIS3`, the card's service `WkNdisA1`, TCP/IP's linkage); with `--ip`, the card's TCP/IP parameters written (no DHCP, the address).
4. A restart from the Start menu, a second logon, `TEST.CMD`: `ipconfig /all`; 100 pings of 32 bytes and 100 of 982 bytes (1024-byte frames); for a real device the host pings the guest instead (this machine's firewall answers no echo request on its adapter, and the rig changes none of its settings) and a bulk transfer both ways by FTP (`ftp.exe`, active mode, against the rig's own server on `--peer` port 2121: a 4 MiB file got and put back twice, each compared by the host with what it sent); the tree and the log; then `PLUGOUT.TXT`, on which the rig unplugs the device by QMP and plugs it again 15 seconds later, and after 75 seconds 100 pings more (record 0030, section 3.8: the NT instance waits for an adapter and claims it again).
5. A shutdown from the Start menu. A blue screen at any step ends the run (exit 3), its text kept in `stop-screen.txt`.

The checks, each tagged with the rdc-winwdm task it serves, over the debug console (port 0xE9), the floppy's texts and the host's own files: the controller started; the USB device given the miniport, its `AddDevice` and start through `WKNDIS.SYS`, no `ndis.sys` name unresolved, `wkndis: adapter ready`, no failed `InitializeHandler`; no blue screen; `OEMSETUP.INF`'s card (`ServiceName` `WkNdisA1`, `InfOption` `WKNDIS3`), the `WKNDIS3` service and image, the card's `Parameters` (`WaitSeconds` 30, `BusType` 0, `BusNumber` 0, no `AdapterNumber`), TCP/IP bound to the card; the card's address (and, on `usb-net`, the device's MAC); every ping answered; for a real device both 4 MiB transfers returned equal; after the unplug and plug, every ping answered.

`result.json` holds each check, its task, what was seen, the hashes of the files given and the exit code: 0 every check passed, 1 a check failed, 2 the run did not finish, 3 the guest stopped, 4 a file missing. The overlay is deleted at the end.

## The NT 3.x readings

`run_wkndis.py nt --system nt351 ...` and `--system nt31 ...` run the NT 4.0 reading's machine and floppy (`WDMHOST.SYS` hosting `rdcuxhci.sys` and the miniport, `WKNDIS.SYS` as `ndis.sys`; the machine options are `ntvm.py`'s for the system) with the differences those systems have: the desktop is Program Manager, so the keys are Ctrl+Alt+Del (once, then 10 seconds: NT 3.1 took more than 3 s to show the logon box, and a second press ends it), the user name typed at the first logon only (the second finds `Administrator` in the box and the password field active), File, Run, `cmd` for a command prompt, and File, Shutdown at the end; Control Panel's Network (`control ncpa.cpl`) offers to install networking (Yes), asks for the system's files (`D:\I386`), is told not to detect a card, takes `<Other> Requires disk from manufacturer` (the list's last row is `<None>`, the one before is `<Other>`) from `A:\`, offers `OEMSETUP.INF`'s two options (NT 3.1 first, NT 3.50 to 4.0 second; the second is the one selected at first, so NT 3.1 sends one Up), TCP/IP alone with `Enable Automatic DHCP Configuration` ticked, Network Settings OK, the workgroup OK, and `Restart Computer`, which restarts the system. There is no `regedit` to export keys, so there is no `POST.CMD` and the keys of 7.4-R are not read: the card is read from `ipconfig /all` (`Ethernet adapter WkNdisA1`, `WINWDM NDIS 5 adapter`). NT 3.51 reads its files from the CD as NT 4.0 does (`--cdrom`); NT 3.1 sees no ATAPI CD (no `D:` in the guest), so `--srcdir` gives a folder holding `I386` (the CD's folder) as a FAT16 disk (QEMU's `vvfat`, read only in effect) at IDE 1, which the guest sees as `D:`. NT 3.1 differs further: its setup offers no protocol page (NetBEUI is there), so after the card the keys are Network Settings, Add Software, `TCP/IP Protocol` (type-ahead `t`), the files again from `D:\I386`, Network Settings OK, and TCP/IP Configuration, which has no DHCP: the address 10.0.2.15, mask 255.255.255.0 (set after the address, which fills in a class mask) and gateway 10.0.2.2 of QEMU's user network, `ipconfig` does not exist there, and the keys of the checks are not read. NT 3.51 and NT 3.1 were read up to the network setup's end in held guests; a whole run of the rig is the leg's.

## The Windows 95 reading

`run_wkndis.py w95 --dev usbnet --base <installed 95 OSR2 disk> --boot <rdc-winwdm's BOOT98SE.IMG> --winwdm <dir> --usb <dir> --miniport rdcutnet.sys --service rdcutnet --run <folder> --qemu <qemu-system-i386>`. run_wwusbd.py's Windows 95 machine (`-icount shift=2`) with `qemu-xhci` and `usb-net` on its port 1. A set-up start from the MS-DOS floppy copies `WINWDM.386` and `WKNDIS.SYS` to `C:\WINDOWS\WINWDM`, `WKNDIS95.INF` and `WKNDIS95.SYS` to its `NDIS` folder, `rdcuxhci.sys` and the miniport to `SYSTEM32\DRIVERS`, and imports the devnodes of the controller, the root hub and the device (`USB\VID_0525&PID_A4A2\1-0000:00:05.0-1`, read on OSR2) with their hosted drivers. Windows then finds "WINWDM network adapter" (`WKNDIS\ADAPTER`); the keys drive the Update Device Driver wizard to the `NDIS` folder, the computer and workgroup names, TCP/IP added (OSR2 installs IPX/SPX and NetBEUI alone), the network setup's second request for the `NDIS` folder and its request for the system's files (`C:\WIN95`), and the restart. After the logon, `B:\TEST.BAT` (a floppy put in `B:`) exports the node's keys, pings 10.0.2.2 (100 x 32, 100 x 982, 500 x 1472, 100 x 8000 bytes), and signals the host to unplug. The host waits for native removal, plugs the device back in, and waits for the replacement adapter and devnode. Bounded probes check for a gateway reply and confirm the replacement's MSTCP binding in a fresh registry export. Then B:\POST.BAT sends the 100 x 32-byte acceptance burst. Each ping command sets a count and a 1000 ms reply timeout. The checks (task 6.3-R, and 6.2-R for the host): `WKNDIS.SYS` loaded by `WINWDM.386`, the device started, the adapter ready, the node made and installed with `*ndis` and `wkndis95.sys`, TCP/IP bound, every ping answered, the adapter back after the plug.

The NT 3.50 profile uses the same Program Manager path. Give --srcdir a
folder holding I386, presented on the FAT IDE disk as D:\I386. The rig
selects the NT 3.50-and-later adapter with End. The reading checks the host
miniport and translator startup and TCP/IP traffic before and after replug.
It captures ipconfig for inspection.

With --release-replug-check, the USB-net rig adds 100 8000-byte echoes
after replug. On Windows 95 it also exports the adapter's registry keys
before a second restart, after that restart and after replug. The same
node and WkNdisAddress must be present in all three exports. Use
--accept-osr2-pre-loss only with the Windows 95 OSR2 base. It allows one
lost reply in the pre-replug 8000-byte burst. The post-replug burst and
the other tests still require every reply.

## Running it

```
python tests\guests\wkndis\run_wkndis.py selftest
python tests\guests\wkndis\test_wkndis.py
python tests\guests\wkndis\run_wkndis.py nt --system nt40 --dev usbnet --base <disk> --cdrom <iso> --winwdm <dir> --usb <dir> --miniport rdcutnet.sys --inf rdcutnet.inf --service rdcutnet --run <folder> --qemu <qemu-system-i386>
python tests\guests\wkndis\run_wkndis.py nt --system nt35 --dev usbnet --srcdir <folder containing I386> --release-replug-check ...
python tests\guests\wkndis\run_wkndis.py nt --system nt40 --dev rtl8157 ... --miniport RTL815X.SYS --inf RTL815X.INF --service rtl815x --ip 169.254.197.10 --mask 255.255.0.0 --peer <host address> --qemu <qemu-system-x86_64>
python tests\guests\wkndis\run_wkndis.py w95 --dev usbnet --base <disk> --boot BOOT98SE.IMG --winwdm <dir> --usb <dir> --miniport rdcutnet.sys --service rdcutnet --run <folder> --qemu <qemu-system-i386>
python tests\guests\wkndis\run_wkndis.py check nt|w95 <run folder>
```

## Known limits

- NT 3.50/3.51 real-LAN runs capture `ipconfig`, `route`, `net start` and twelve service keys (`REGDMP31.EXE`) on the test floppy; a missing or failed capture is reported as `INCOMPLETE` lines in the log and an `incomplete` list in `result.json`, and does not change the pass or fail verdict. The floppy is nearly full, so the key dumps can fail with a disk-full error.
- The NT 3.50 network-setup waits and the restart polling do not read QEMU's libusb lines, so a libusb error during the setup is seen only at the end of the run (the real-LAN verdict does check the log); the hard reset fallback can reset QEMU with the real device attached.
- One real-device run per host is enforced by a lock file in the temporary folder (`rdreal-<vid>-<pid>.lock`); a run that is killed outright leaves it behind and the next run refuses to start until it is deleted.
- The NT 3.50 automatic-logon branch after the setup's own restart is not verified by a reading; only the hard-reset path (Welcome box, Enter) is.
