# Older NT conversion observation on IDE

Design record [0106](../design/0106-older-nt-conversion-observation.md),
task 11.37-R. Single emulator readings passed on installed Windows NT
4.0 SP1 (build 1381) and NT 3.51 RTM (build 1057). Both ran under TCG
with `qemu-system-i386`. The NT 3.51 leg also used
`-icount shift=auto,sleep=on`. The [guest rig](../../tests/guests/winwdm/README.md)
disabled the machine's default USB controller and added one qemu-xhci
at PCI 00:05.0.

The rig used disposable copies of the FAT16 IDE system disks. It assumes
a writable FAT16 partition with an installed system and a readable
SYSTEM hive. Before boot it adds both driver images and edits the hive's
default control set to start WDMHOST at system start (Start=1) and bind
rdcuxhci to the xHCI controller. The IDE services are carried through
disk preparation. The package retained its BOOT WDMHOST pin.

| Binary | Build commit | SHA-256 |
|---|---|---|
| Hosted `RDCUXHCI.SYS` (x86) | rdc-usb-windows `e9b0ad520ba8095ea02e5dbe81867367a6e58d47` | `d4f3f441a238dc0878dabaa523b32ca0945b1bf681a0a1ef0987beee2fdc1c3b` |
| Package `BOOT/CONVERT/RDCUBOOT.EXE` (x86 launcher) | rdc-usb-windows `938b77a0ec81739503b22932fa2ac1115bdc0f8a` | `07ff676c36ede9b1c6932836a02f252fa6c6457ed215079cde9e6e077b54ba9c` |
| `BOOT/CONVERT/X86/RDCUBOOT.EXE` (x86 worker run by the rig) | rdc-usb-windows `938b77a0ec81739503b22932fa2ac1115bdc0f8a` | `2eaaffb84d07d4463d4c3c3793bb08b75510063ed1c8176d76185044e24dd6c3` |
| Observation `WDMHOST.SYS` | rdc-winwdm `f26463a0fcae8f021ff264687a133a4dc6df2a03` | `4833379c19c9c8b33ad8b1f2f8feead0874c097da2dbedfd87cc585df54936aa` |
| Observation `HOSTCTL.EXE` | rdc-winwdm `f26463a0fcae8f021ff264687a133a4dc6df2a03` | `3d3d2e48b871ef3b14cdde9589b1a66795ff5e18cb3cb6ad3507400520e1c8e9` |

| Guest | Queue leg | Disk signature | Offset (bytes) | Length (bytes) |
|---|---|---|---:|---:|
| NT 4.0 SP1 | `final.wininst.wcx4h-observe-nt40` | `0a6b6b32` | 32256 | 523805184 |
| NT 3.51 RTM | `final.wininst.wcx4h-observe-nt351` | `a86b6b46` | 32256 | 523289088 |

In each guest, `C:` mapped to `\Device\Harddisk0\Partition1` and
`PhysicalDrive0` mapped to `\Device\Harddisk0\Partition0`. The volume
partition and the drive layout agreed with the base MBR.

In each guest, `HOSTCTL controllers /machine` returned inventory version
1 with flags 0, one controller and zero ports. Its xHCI row was
`00:05.0`, PCI `1b36:000d`, class `0C/03/30`, kind 4, state 2
(started), node 0. `HOSTCTL tree` independently listed node 0 as a
started rdcuxhci PCI function with that vendor/device ID and listed the
root hub as node 1. Debugcon recorded a successful DriverEntry, start
device for node 0 and a completed PCI walk, with no startup failure
detected by the rig.

On both IDE disks `RDCUBOOT.EXE /convert /list` returned exit 5,
reason 4, item 0. It reported that the WDMHOST controller inventory
was skipped because the Windows disk was not identified as USB.
It emitted no conversion plan and ended with `No changes.`

The saved readings are under `WCX4h-stage/runs/<queue leg>/reading/`.
For each leg, `result.json` records the pass and decoded identity.
`convert-DISK.txt`, `convert-INV.txt`, `convert-TREE.txt`,
`convert-PLAN.txt`, `convert-STATE.txt`, `convert-END.txt` and
`debugcon-0.log` record the probes, refusal, batch completion and
startup. The offline replay uses the earlier NT 4.0 leg
`final.wininst.wcx4g-observe-nt40` for the NT 4.0 disk and converter
captures and for both paths' controller, tree, and debugcon captures.
The NT 3.51 disk and plan captures come from its leg above. Both replays
use the NT 4.0 state marker, which has the same bytes in both readings.

NT 3.1 and 3.5 disk identity observations remain owed. Dedicated USB
system disk, full conversion and alternate-path restore also remain
owed. Question 2030 is pending.
