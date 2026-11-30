# tests/guests/w2k-stick

Readings of what reaches a `usb-storage` stick's image after Windows 2000 SP4 copies a file to it, in QEMU, by host controller driver (this project's `rdcuxhci.sys`, xHCI98 3.6.0.0's `xhci98.sys`, or Windows 2000's own EHCI driver on QEMU's `usb-ehci`), by speed (High Speed or SuperSpeed on `qemu-xhci`) and by the way the stick is taken out. Every run is an emulator reading. What was read with these scripts is in [`docs/testing/w2k-highspeed-stick-directory-loss.md`](../../../docs/testing/w2k-highspeed-stick-directory-loss.md).

`run_stick.py` imports `tests/guests/qemuguest.py` and `tests/guests/screens.py` (the E0 reading's). The device tool `RDCUDEV.EXE` is built from `tests/guests/rdcu-nt/guest/rdcudev.c` of branch `wt/guests-nt` (its `build-rdcudev.cmd`); only its x86 image is used, for the install as Have Disk does it, the device tree and the state of a device. Everything takes its paths as arguments; the guest image, the build, the kits and the work folder are the user's own and are never named here.

## Files

| File | What it does |
|---|---|
| `build-wstk.cmd` | Builds `guest\wstk.c` into `WSTK.EXE` with MSVC 6.0 |
| `guest\wstk.c` | The stick tool: `info` (drive type, file system, media type, storage descriptor, the disk's cache information, the volume's device characteristics, the stick's devnodes' capabilities), `flush` (`FlushFileBuffers` on `\\.\X:`), `eject` (`CM_Request_Device_Eject` on the stick's USB devnode), `off` (`ExitWindowsEx`, forced) |
| `guest\WSETUP.CMD`, `WPOLL.CMD`, `WRUN.VBS`, `WSET.REG` | The poller onto `C:\WSTK`, started at every logon (a Run value; 2000 has no `reg.exe`) |
| `guest\WLEG.CMD` | What each start does, by the medium's `MODE.TXT` (its header lists the modes) |
| `guest\RDCUQ.REG` | `RdcUsbQemuStageFault` = 8 in the machine-wide key `HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb`: the test build's per-request log on the 0xE9 port (`docs/using/settings.md`) |
| `run_stick.py` | `prep`: an overlay of the installed image, the poller, the driver installed, a first stick plugged and left in at the switch off. `session`: an overlay of a prep's disk, one start, a new stick, the copy, the way out, the read-back |
| `matrix.py` | Runs every cell the given number of times, several guests at once, and tabulates the results |

## What a session records

In `<work>/<name>/`: `serial-s1.log` (the guest's lines), `debugcon-s1.log` (the test build's trace), `qtrace-s1.log` (QEMU's `usb_msd_*` and `scsi_req_parsed*` trace events), `stick-1.pcap` (QEMU's `pcap` property of the `usb-storage` device: every packet of the stick, as usbmon records), `stick-1.qcow2` (the stick image), `host.log`, `result.json`. `result.json` holds the guest's lines, the host's events with their times, the stick node's block statistics sampled each second while it is plugged (`query-blockstats`), the SCSI commands decoded from the pcap with the region of the stick each write falls in (FAT, root directory, data) and its CSW, the stick image read back twice (just after the unplug, once QEMU's node of it is deleted with `blockdev-del`, which flushes and closes it; and after QEMU has exited), and the URBs of the test build's per-request log that went out with a status other than success or never went out.

The stick image is a qcow2 file opened by `blockdev-add` with QEMU's default cache mode (writeback through the host's cache); the host reads it only after `blockdev-del` or after QEMU's exit, each of which flushes it.

## Running it

```
tests\guests\w2k-stick\build-wstk.cmd <MSVC 6.0 folder> <tool folder>
python tests\guests\w2k-stick\run_stick.py prep --driver rdcu --base <image> --package <build>\out\wdm\x86\qemu --tool <RDCUDEV.EXE> --wstk <WSTK.EXE> --work <preps> --name rdcu --port 47100
python tests\guests\w2k-stick\run_stick.py prep --driver xhci98 --base <image> --package <xHCI98 release folder> --tool ... --wstk ... --work <preps> --name xhci98 --port 47103
python tests\guests\w2k-stick\run_stick.py prep --driver ehci --base <image> --tool ... --wstk ... --work <preps> --name ehci --port 47106
python tests\guests\w2k-stick\matrix.py run --preps <preps> --work <runs> --reps 3 --parallel 6
python tests\guests\w2k-stick\matrix.py table --work <runs>
```

The QMP port and the VNC port after it must lie outside the host's excluded port ranges (`netsh int ipv4 show excludedportrange protocol=tcp`). QEMU's processes are started by `run_stick.py` and ended by it; each run's `pids.txt` lists them.
