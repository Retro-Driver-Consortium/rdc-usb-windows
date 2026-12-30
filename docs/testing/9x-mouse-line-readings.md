# Windows 98, 98 SE and ME: SYSTEM.INI's mouse line, readings

[Design record 0292](../design/0292-9x-mouse-line-put-right.md). Emulator readings, each single.

## What was run

- **Setup:** the base download of `4096036dd`, its Setup programs replaced by those of `713a59a23`; `RDCUINST.EXE` SHA-256 `1affb4240e4141645e0288e9a28edff4d9824ad25b4d194ae080d14c4d70d7af`, run as `/yes /nopause /notray`, and `/uninstall /yes /nopause`. The window: `SETUP.EXE` of the same download.
- **rdc-winhid:** a test build of its Setup with its own repair of the line, `98-me\SETUP.EXE` SHA-256 `a49725339e6e82416e4ac06e29a777b9e131a8bf0a4ed2a52b8a73677574d267`, with its mouse driver.
- **Machines:** QEMU (TCG), 256 MB, one overlay per reading. A QEMU USB mouse on a PIIX3 UHCI controller with Windows' own drivers, or on `qemu-xhci` where said. The bases, by SHA-256: 98 SE `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9`, 98 first edition `8d4bef774220c5789c28903bd84758995ac13652283e6a8fe589c152c851f9e5`, ME `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2`.
- **The line** was written by an INF as WINUSB leaves it (`mouse=*vmd` in `[386Enh]`); WINUSB itself was not installed.
- **Checks:** the mouse by a program that logs the pointer, a click and the wheel; the VxDs from the guest's memory; `SYSTEM.INI` byte for byte from the disk image after each start.

## What was read

| Row | 98 SE | 98 first edition | ME |
|---|---|---|---|
| `*vmd` and a USB mouse, no Setup | blue screen at the start: `MOUHID` calls service 6 of `VMD` | blue screen at the start | Windows starts, no mouse VxD is loaded, the mouse does not move |
| Setup run with `*vmd` in place | exit 3; the value alone changed, 16 bytes longer | the same | the same |
| The next start | VMOUSE loaded, the mouse moves | the mouse moves | the mouse moves |
| Setup again | exit 0, no line about `SYSTEM.INI`, the file the same | the same | the same |
| Uninstall, and the start after | the line stays, the mouse moves | the same | the same |
| `SYSTEM.INI` replaced by 32 bytes, the whole text in `SYSTEM.IN$` and queued | the next start has the whole file, byte for byte, and no queue | the same | the same |

On 98 SE alone:

- **No `*vmd`:** `SYSTEM.INI` byte for byte the same after the install.
- **`mouse.drv=winmouse.drv` (a copy of Windows' own under that name) and `*vmd`:** the file unchanged, the log says that the line was left; two more starts, each a single one.
- **rdc-winhid's Setup first,** then this one, then rdc-winhid removed, then this package: the line right and the USB mouse moving after each.
- **This Setup first,** then rdc-winhid's, then this package removed, then rdc-winhid: the same.
- **The USB mouse on `qemu-xhci`,** plugged in while `*vmd` was loaded, before Setup: Setup installed the USB 3 driver and ended with exit 3, Windows did not stop during the run; at the next start VMOUSE was loaded and the mouse moved.
- **Setup's window** (`SETUP.EXE`): the Summary names the line, the run put it right, `SYSTEM.INI` in the guest had `mouse=*vmouse, msmouse.vxd` after it, and the last page says "Done. Please restart Windows now." The rig then ran into its own time limit, so the start after this run was not read.

In the row of the damaged file the damaged `SYSTEM.INI` was 212 bytes on the disk after Windows ended, since Windows adds sections as it ends; the rig's limit for it was too low and the rows ended as failed for that check alone.

Setup's own steps in a cut at every point were read by the host suite `test_vmdline` only.
