# Windows 95 OSR2 and PCI bridges' prefetchable windows above 4 GB: the fault, and `RDCUPFW.VXD` there

`RDCUPFW.VXD` (design record 0017, section 3.5; roadmap task 9.9) was introduced as a static VxD for Windows 98 SE and ME. This record reads whether Windows 95 OSR2 meets the fault it works round, and whether the VxD runs there. Emulator readings in QEMU under TCG, the board's firmware SeaBIOS; each a single reading unless it says otherwise. No real machine was read.

## Answer

**Windows 95 OSR2 meets the fault. It starts and does not hang, but the bridge whose window the firmware placed above 4 GB with low address bits that fall inside memory has no resources (problem 15), and nothing behind it is enumerated.** 98 SE, in the same setup, does the same with problem 12. With every window below 4 GB all the bridges are without a problem on both.

**`RDCUPFW.VXD` as it is built on branch `wt/pfwvxd` does not load on OSR2**: nothing of it ran, and Windows said nothing. Its SDK stamp is 4.10. **Built with the one value `PFW_DDK_VERSION` changed from `040Ah` to `0400h`, it loads on OSR2, closes all four windows before Windows reads a bridge, writes its log values, and the bridge has no problem.** The same image loads on 98 SE and does the same there. Stamped `0400h` and read as the release image on 98 SE, ME and OSR2 it did the same on each (the section after the table).

## The setup

QEMU 11.1.0 (commit e470268ff4), SeaBIOS 1.17.0, `-machine pc,usb=off`, standard VGA, no USB controller, the bridge chain below, `isa-debugcon` on port `E9h`, QEMU's trace of every configuration write (of every read too at the starts named b1 and b2 on 95, and low1, i3 and b4 on 98 SE). 95: `-cpu pentium -m 32 -icount shift=2`; 98 SE: `-cpu pentium3 -m 256`. Scripts: `tests/guests/rdcu-pfw` (`vmpfw.py mk` with `--vxd` for a build's two images, `start --os 95|98|me --layout high|low`; the guest's `DUMP.BAT`, `INSTQ.BAT` for the test image and `INSTR.BAT` for the release image; `dyn.py`; `ddb.py`). ME and 98 SE run on the same machine definition.

| Bridge (`pci-bridge`, `1B36:0001`) | Reservations configured in QEMU |
|---|---|
| `00:08.0`, root | non-prefetchable 4 MB; prefetchable 4 GB (`high`) or 8 MB (`low`) |
| `01:01.0`, upstream | 4 MB; 4 MB |
| `02:01.0` and `02:02.0` | 1 MB; 2 MB; an `e1000` behind each, whose BARs are 32-bit, in the non-prefetchable windows |

`high` is the shape of xHCI98's 4G-off layout (its design record 32, section 1). SeaBIOS places the root's window at 1_0000_0000 to 1_FFFF_FFFF on the 95 machine and F_0000_0000 to F_FFFF_FFFF on the 98 SE one, the upstream's and `02:02.0`'s from its start, and `02:01.0`'s 2 MB after it, 1_0020_0000 to 1_003F_FFFF (98 SE F_0020_0000 to F_003F_FFFF): low registers `0021h` and `0031h`, so inside memory in a 32-bit view.

The bases, read-only, each under an overlay: 95 OSR2 4.00.1111, the image of `rdcuhcd-first-image.md`, SHA-256 `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50`; 98 SE, the image of `ehci-base-images.md`, SHA-256 `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9`. The bridges' class drivers went into the overlays at the first start: by Windows itself on 95, by the Add New Hardware wizard on 98 SE, which restarted once. A wizard for an `e1000` was cancelled (at one 98 SE start taken to its end); a device whose wizard was cancelled is missing from the device list read after it.

The VxD: branch `wt/pfwvxd` at `3910382`, `scripts/build-pfw.ps1`; both images have the SHA-256 that `rdcupfw-vxd-arrival.md` on that branch records (release `f92a596768e254674cfff14e03f0487bd79ed4c5259098ba9e69346cf7b00473`, test `658e7d0dff051e36f7bd5e788354f9edea325220eda63d790fa958b4ff7616ee`). Then in a scratch copy with the one value changed, every check of the script passing: release `23f16d6088ffef98e83c5d4b8d8f662aae9c1c0d7474375ff1a41427d82918f4`, test `01d41243a85a9a83f1ad972fd4864bd0e4ada3651e806967f546dbfd4a033e43`; the two release images differ at offsets `182h` (the LE header's DDK version) and `1004h` (the DDB's SDK version) alone. The test build was loaded, from `HKLM\System\CurrentControlSet\Services\VxD\RDCUPFW`, `StaticVxD` and `Start` `00`; the release build was not.

## The readings

Device problems are `HKEY_DYN_DATA`'s `Problem` values. Every start reached the desktop.

| Start | 95 OSR2 | 98 SE |
|---|---|---|
| `high`, no VxD | `02:01.0` problem 15 (`0Fh`); `00:08.0`, `01:01.0` and `02:02.0` problem 0; one `e1000` wizard. The problem read at two starts (h1, i1) | `02:01.0` problem 12 (`0Ch`); the other three 0; one `e1000`, behind `02:02.0`; no configuration access by Windows to the one behind `02:01.0`. The problem read once (h2), the registers at two starts |
| Windows' writes there | `24h` `FFF0h` and `26h` `0000h` on `00:08.0`, `01:01.0` and `02:02.0`, never `28h` or `2Ch`; none on `02:01.0`. Left: those three at base 1_FFF0_0000 with limit 1_000F_FFFF, `02:01.0` 1_0020_0000 to 1_003F_FFFF | The same registers, `0Fh` in place of `1` in the upper halves |
| `low`, no VxD (the control) | all four bridges 0; two `e1000` wizards | all four 0; Windows' configuration writes reach the `e1000` behind `02:01.0` |
| `high`, the VxD stamped `040Ah` | **Not loaded** (b1): port `E9h` silent, no scan's configuration read in the trace, no value written; `02:01.0` 15 again. The next start with it (i2) also left `E9h` silent | Not read here; the same code loads there in xHCI98's own readings (its design record 32, section 5.1) |
| `high`, the VxD stamped `0400h` | Loaded (b2): `sys_critical_init order 16300000`; 11 functions; four bridges closed (`24h` `0001FFF1h`, `28h` and `2Ch` 0 after), none refused or parked; its writes come before any write of Windows to the windows; `Device_Init`'s registry write returned 0 and the values are there (`RdcUsbPfwResult` 1, `RdcUsbPfwClosed` 4, `RdcUsbPfwVersion` `RDCUPFW.VXD 0.1.0.0`); all four bridges 0 | Loaded (b4): the same log, four closed; all four bridges 0 |

On 98 SE the VGA adapter reads problem 12 at each start whose device list was read, `low` included, so it is this machine's and not the windows'. On 95 the PIIX4 power management function reads problem 15 at the `high` start h1, and that was not looked into.

## The stamped image, release, on 98 SE, ME and OSR2

Branch `wt/pfw95`: `RDCUPFW.VXD` stamped `0400h` (question 710), built by `scripts/build-pfw.ps1`: release `23f16d6088ffef98e83c5d4b8d8f662aae9c1c0d7474375ff1a41427d82918f4`, test `01d41243a85a9a83f1ad972fd4864bd0e4ada3651e806967f546dbfd4a033e43` (the hashes of the images in `out\vxd\x86`, checked before the 98 SE and OSR2 starts; for ME the same build was used, its hashes not re-checked at that start). Layout `high`, fresh overlays. The release image goes to `C:\WINDOWS\SYSTEM` with `guest\INSTR.BAT` and the registry key of `PFW.REG`, then Windows shuts down, then a cold start; `DUMP.BAT` writes the registry to COM1. The release image writes nothing to port `E9h` (its log was empty at the 98 SE and OSR2 starts), so what shows it ran is the registry values it writes at `Device_Init` and QEMU's trace of the configuration writes.

| System | No VxD | Release image, cold start |
|---|---|---|
| 98 SE (overlay of the base above) | not read in this pass: no registry export was taken at this overlay's control starts (the earlier control reading is in the table above) | The four bridges problem 0; `RdcUsbPfwResult` 1, `RdcUsbPfwClosed` 4, `RdcUsbPfwRefused` 0, `RdcUsbPfwParked` 0, `RdcUsbPfwFunctions` 11, `RdcUsbPfwVersion` `RDCUPFW.VXD 0.1.0.0`; the wizard for an `e1000` cancelled, no `e1000` in the device list |
| ME | `02:01.0` problem 12 at the second start, the other three 0 | The four bridges problem 0; `RdcUsbPfwResult` 1 and `RdcUsbPfwClosed` 4; both `e1000` listed with problem 28 (`1Ch`, no driver) |
| 95 OSR2 (the image above) | not read again here | The four bridges problem 0; `RdcUsbPfwResult` 1, `RdcUsbPfwClosed` 4, `RdcUsbPfwRefused` 0, `RdcUsbPfwVersion` `RDCUPFW.VXD 0.1.0.0`; two `e1000` wizards cancelled |

In QEMU's trace of each release start the VxD's window writes to the four bridges (`28h` `FFFFFFFFh`, `2Ch` 0, `24h` `FFF0h`, `28h` 0, once for each of `00:08.0`, `01:01.0`, `02:01.0` and `02:02.0`) are at trace lines 17691 to 17793 on 98 SE, ME and OSR2, and Windows' first write to a bridge's `24h` after them is at line 34737 on 98 SE, 34792 on ME and 34448 on OSR2. Which writes are the VxD's and which Windows' is read from their order and values (`24h` reads back `0001FFF1h` after the first group), not from a marker in the trace.

ME was also started with the test image (`INSTQ.BAT`) and it loaded: the port `E9h` log has `sys_critical_init order 16300000`, four bridges closed, none refused or parked, `Device_Init`'s registry write returning 0, result 1 and closed 4. At the test image's ME start the device list holds three of the four bridges (`02:01.0`'s device is absent); the working notes of that start say the wizard for it was cancelled with Esc and that this removed its device, and the release start, where it was answered with Enter, lists all four. That is not otherwise shown here. The ME base image's identity was not recorded (its backing path was not kept), so it is not named.

Single readings, one start each. No USB controller was behind the bridges and no real machine was read.

## Static reading for 95

- **The Windows 95 DDK** was unavailable for the original readings. The 98 SE DDK's `VMM.H` (SHA-256 `1c8a6f7637ffa7ba97b095cc543c6bb89092bbc41fa32b5a980870e219fc6727`), its table counted from line 1324: `_RegOpenKey` 148h, `_RegCloseKey` 149h, `_RegCreateKey` 14Ah, `_RegQueryValueEx` 151h, `_RegSetValueEx` 152h, all inside its `WIN40SERVICES` block (lines 2073 to 2394, 0F6h to 191h), before `WIN403SERVICES` and `WIN41SERVICES`. The running OSR2's `VMM` device block has a service table of 196h entries, so it reaches them; the calls above agree (the key opened and the query's "not found", 2, at `Sys_Critical_Init`; the writes at `Device_Init`).
- **The stamp**: `DDK_VERSION` is `400h` under `WIN40COMPAT` and `40Ah` otherwise (`VMM.H` 5202 to 5206); it goes to the DDB's `DDB_SDK_Version` (line 5216), which the header calls reserved, and the linker puts it in the LE header too. OSR2's own device blocks found in its memory carry `0400h`, as `RDCUHCD.VXD` does; 98 SE's carry `040Ah`. Which of the two words Windows 95 refuses was not separated.
- **The init order**: the running OSR2's `CONFIGMG` has init order `1680FFFFh`, after `PCI` (`16800000h`) and `BIOS` (`16800001h`); 98 SE's has `16400000h`, before them, with `NTKERN` at `16200000h`. The VxD's `16300000h` is before `CONFIGMG` and `PCI` on both. No block named `NTKERN` was found on OSR2.

The Windows 95 DDK later became available. Its VMM.H was counted
against the rebuilt image's service allowlist. All five services
are part of the Windows 95 table at the same ordinals as on OSR2.
Design record 0077, section 2.9, gives the header hash, line numbers
and ordinals.

## Setup from the older-systems package

Single OSR2 4.00.1111 emulator installation in QEMU 11.1.0
(e470268ff4), using SeaBIOS 1.17.0. The overlay was based on the
Windows 95 OSR2 xHCI property-pages fixture with rdc-winwdm already
registered. Setup was built from 95184a97 plus the row 45 change
in record 0077, section 2.9. The x86 RDCUINST.EXE SHA-256 was
f86514c1e837b667da3b98473b204f757c12074acd97e9c51d10bbcc2a7b6c22.
The package-layout fixture used the new release VxD at
winwdm\RDCUPFW.VXD. Its SHA-256 was the same 23f16d60... image as in
the release reading above.

In winold-tick2-pfw95-r3, RDCUINST.EXE /yes /thunderbolt /rdcupfw
installed the VxD under WINDOWS\SYSTEM, registered StaticVxD and
Start=00, wrote RdcUsbPfwNhiLine=1, and returned 3, requesting
a restart. The Setup log and registry export were captured on COM1.
A concurrent retry was refused by Setup's guard. The harness matched
that retry's earlier end marker and returned 1. The saved serial
log (SHA-256
263989adcae9f5f2191cf2f52fd7eee4b195043d70eccca4b2819105f3ba98c6)
contains both runs and the successful original transaction.

In winold-tick2-pfw95-clean, Setup again returned 3 and a registry
export showed StaticVxD=RDCUPFW.VXD, Start=00 and RdcUsbPfwNhiLine=1.
The SYSTEM directory held the 11,989-byte release VxD. The guest was
restarted through the Windows shutdown dialog. The harness then
cold-started the same overlay with the four bridges of the high
layout, with the xHCI controller at 00:05.0. SeaBIOS assigned all
four windows above 4 GB. In trace-cold.log the close sequences at
lines 273-288 match the earlier release readings, once at each of
00:08.0, 01:01.0, 02:01.0 and 02:02.0. The first Windows write to
their 24h registers followed at line 302. Windows also wrote 02:01.0,
the bridge with problem 15 in the earlier no-VxD control. This is
one cold-start emulator reading of the image placed by Setup.
The COM1 registry export records RdcUsbPfwResult=1,
RdcUsbPfwClosed=4, RdcUsbPfwRefused=0 and RdcUsbPfwParked=0.
The queue run exited 0. The retained trace-cold.log SHA-256 is
85910053fd5455fc6f88ccf52c920add2ff646c2d12963aa79e3752a6927f415.
The serial-cold.log SHA-256 is
65c1b198e431c7113c55e832a63280da0a6fef27e0728554322ad231344aadaf.

## Not read

Windows 95 first release and OSR 2.5; a real board; the line pass with a Thunderbolt or USB4 controller (`RdcUsbPfwNhiLine` is 1 by default and it found none); standby. Whether a machine that runs Windows 95 has such a window is not shown. xHCI98's `XHCIPFW.VXD`, from which the VxD came, is stamped the same way.
