# Host controller start refusals: guest readings (record 0271)

Emulator readings on QEMU (TCG) of the drivers of design record 0271 and rdc-usb-core record 0113. Each row is a single reading.

## What was read

- The drivers: the qemu flavour of `rdcuxhci.sys` and `rdcuehci.sys` and the USB Tree (`RDCUTR32.EXE`), built from this branch's commit `bcb070623` with rdc-usb-core `3ce4b14f` for `rdcuxhci.sys` and `262c5fcf` for `rdcuehci.sys`. SHA-256: `rdcuxhci.sys` `d724f09f1d50c72be039b3c731a2072b1b2211c45ad8cfc1cb519570bca097db`, `rdcuhlpr.sys` `c7f2929c4c71d3913e07ae849548b0445b67df8e55382ad3b1061b18825b371c`, `rdcuehci.sys` `0ebf19faa4348b4e41c46f0cec19de142e3059fac6b53c68f59ccd75e1d4014d`, `RDCUTR32.EXE` `72e03b72e518f2f5261790a585600bb1bb2c56bfba4209868be975e54ee2d428`.
- The comparison drivers: the qemu flavour of `rdcuxhci.sys` and `rdcuehci.sys` of 0.1.9.0 (`ae30baa1e`, rdc-usb-core `e2e4f52f`), through the same rig legs.
- The rigs: `tests/guests/rig98/run_rig98.py` (Windows 98 SE), `tests/guests/rdcu-nt/run_rdcu.py` and `tests/guests/ehci/run_ehci.py` (Windows XP), at the commit each row names.

## Readings

| Reading | System, controller | Rig | Result |
|---|---|---|---|
| BME cleared before start (`--clear-bme`) | 98 SE, `qemu-xhci` | `41c79e399` | Pass. The hook read Command 0107h and left 0103h (Bus Master Enable clear); the core noted the grant, set the bit at its restore step and started the controller with 4 ports; keyboard token, the stick at high speed in `Enum\USB`, written and read back, the use start ended. |
| Normal start | 98 SE, `qemu-xhci` | `41c79e399` | Pass: every row, the stick at high speed. |
| Normal start | XP, `qemu-xhci` | `bcb070623` | Pass: keyboard, the stick written and read at SuperSpeed and at high speed, the reading ended. |
| Normal start | XP, ICH9 EHCI | `41c79e399` | Pass: keyboard, the stick written and read, the reading ended. |
| Forced core failure (`--fail-core`) | 98 SE, ICH9 EHCI | `2cedc4b81` | Pass. The start was deferred to the take-over; the core's creation failed by `RdcUsbQemuCoreFail`; `RdcUsbStartFailure` step 13, code -13; the devnode at problem 33, not started; the Tree listed it not started with the record and read the log through the door; `/report` whole. With the value cleared the controller started and the record read cleared. |
| Normal start | 98 SE, ICH9 EHCI | `bcb070623` | Not read: the use start stalled in an Add New Hardware driver search on the CD drive for the stick, the 0.1.9.0 driver alike; the rig was fixed (record 0273) and the start read again below. |

## Readings of the final images

Built from this branch's `346dcd402` with rdc-usb-core `b12ac5db` for `rdcuxhci.sys` and the USB Tree, and `262c5fcf` for `rdcuehci.sys`. SHA-256: `rdcuxhci.sys` `3a9f95d42768ba15c505695d9fc2a1ee13cbf28cda3cd1da9d9694e978a5c63c`, `rdcuhlpr.sys` `b8b41ead984f7306595df0c9d43231227929dd6a5a437f8f77df82f937e6d48b`, `rdcuehci.sys` `2ba5a3c6b27d326ea3b073116920d625e3a1aa4792dfcb622e6bc508b7e8f68d`, `RDCUTR32.EXE` `2533573a51b509679d48eef3fc48543df403d13ea654fdc86c2914c764f80314`. The commits after `346dcd402` change rigs and documents only.

| Reading | System, controller | Rig | Result |
|---|---|---|---|
| BME cleared before start (`--clear-bme`) | 98 SE, `qemu-xhci` | `346dcd402` | Pass: Command 0107h to 0103h by the hook, the core's grant, 4 ports; keyboard, the stick at high speed, written and read back, the start ended. |
| Normal start | XP, `qemu-xhci` | `346dcd402` | Pass: keyboard; the stick written and read at SuperSpeed and at high speed; the reading ended. |
| Normal start | 98 SE, ICH9 EHCI | `efffe3296` | Pass: started with 6 ports, the companions with the system's driver, keyboard, the stick enumerated at high speed on EHCI port 3, the start ended. The stick's write is not required on 98 SE (no storage class driver). |
| Normal start, the 0.1.9.0 `rdcuehci.sys` | 98 SE, ICH9 EHCI | `efffe3296` | Pass, the same rows: the rig fix is confirmed on the base driver. |

## Behind a PCI-to-PCI bridge

Record 0271, section 4.1. QEMU 11.1.0 (TCG), `qemu-xhci` at 01:05.0 behind QEMU's `pci-bridge` at 00:06.0 (hot plug off), rdc-winwdm 1.5 (`WINWDM.386` SHA-256 `4c3552df0fa10667b9caa90ff046672e5e271b04493f9dbc9ab5f716bb530439`, `WDMHOST.SYS` `e3e0b49a9b5369b1f339ed768cf8268ca8cfd040b88466de2303e045f329dfbb`), a USB stick on the controller, the storage driver of the same package. QEMU does not enforce Bus Master Enable on a bridge, so no reading here says whether a real bridge passes DMA. The first table records the refusals before the repair, the second the repaired driver.

The driver before the repair, the qemu flavour of 0.1.9.0 at `1257a809e` (SHA-256 `a71078d98ca218ad0d02bd9a669e5cf16401f036bc9737367449c1bdf44b30d8`):

| Reading | System | Result |
|---|---|---|
| Control | Windows 95, first release | Refused, as expected: `START_DEVICE c0000182`, no root hub, no stick. |
| Control | Windows NT 4.0, one processor | Refused, as expected: `start device -> c0000182`, no stack started, no stick. |
| Control | Windows NT 4.0, two processors | Refused, as expected: the same. |

The repaired driver, the qemu flavour built from this branch's `486e039aa` with rdc-usb-core `c343f888` (SHA-256 `3cc2365428cfe121c0b1447a6edbd8604b5121c6195f8e39def6d4d6ee49a3f3`):

| Reading | System | Result |
|---|---|---|
| Behind the bridge | Windows 95, first release | Pass: `pci.bridge.master.fence=00000107`, `pci.bridge.master.set=00300103` (bridge 00:06.0, Command 0103h found), `bme.found=00000103` after the fence; the controller and its root hub `START_DEVICE 00000000`; the stick's drive found, its known file read, 256 KB written and compared on the host, pulled and plugged back. |
| On the root bus, the same rig | Windows 95, first release | Pass, the same rows; no bridge note. |
| Behind the bridge | Windows 98 SE | Pass: no bridge note (nothing written; `bme.found=00000107`), keyboard, the stick at high speed, written and read back. |
| Behind the bridge | Windows XP | Pass: keyboard, the stick written and read at SuperSpeed and at high speed. No bridge walk on XP. |
| Behind the bridge | Windows NT 4.0, one processor | The start: `pci.bridge.master.set=00300103`, the controller and its root hub started, the stick's device descriptor read. The stick's drive was not read: the rig's install of the storage driver under rdc-winwdm 1.5's `HOSTCTL.EXE` failed (`register WDMHOST failed, error 5`), a rig fault. |
| Behind the bridge | Windows NT 4.0, two processors (`nt40-mps2.img`, `-smp 2,sockets=2`) | The start went on with nothing written, as section 4.1 says where the bridge cannot be written: the host's `2 processors`, `pci.bridge.master.failed=00300001` (bridge 00:06.0, reason 1), `bme.found=00000107`, the controller and its root hub started, the stick's device descriptor read (QEMU passes the DMA). The drive was not read, the same rig fault. |
| Behind the bridge | Windows 95 OSR2 | The start: no bridge note (OSR2 had set the bit; `bme.found=00000107`), the controller `START_DEVICE 00000000` and its root hub made. The stick was not read within the rig's hour; the cause was not diagnosed, so the stick is not judged. |

## Findings on the rigs

- **The 98 SE xHCI stick row** had never passed with either driver: it looked for a log line naming the device, which only `rdcuehci.sys` writes. It now takes the stick's `Enum\USB` instance and `rdcuxhci.sys`'s addressed and speed counters (record 0272). The 0.1.9.0 driver failed the old row the same way.
- **The 98 SE ICH9 use start** stalled in a driver search for the stick's storage function with either driver. The keyboard now starts alone, the stick is plugged after the token and its wizard closed at the welcome page (record 0273).
- **The XP EHCI runner** failed when the guest finished its script and powered off while the runner was still walking a wizard (QMP refused the screen capture). The guest's serial output showed its script complete. The runner now ends the boot normally in that case (record 0272). The 0.1.9.0 driver passed the old runner only because its wizard walk ended first.
- **Code 33 on 98 SE.** A core failure after a deferred take-over is reported failed after the start succeeded, and Windows 98 SE then shows problem 33; a failure inside the start itself is Code 10 (record 0271, section 5). The rig accepts 33 only with the deferred take-over in the driver's log.

## Owed

- ME, NT 3.1, 3.5 and 3.51 were not read here, and Windows 95 and NT 4.0 only behind a bridge, as above.
- Guest readings for paths covered by host tests only:
  - xHCI mode 0 polling fallback when a granted line cannot be connected on VMM, NT 4 and Vista and later.
  - xHCI refusal before mapping a BAR above 4 GB on VMM.
  - xHCI upstream bridge refusal at start and at resume.
  - rdcuehci synchronous start failure showing Code 10.
  - rdcuehci mode 1 failure on a granted line that cannot be connected and failure without a polling retry after the core fails to start on the line.

## Registers above 4 GB on NT

Record 0271, section 3.1. QEMU (TCG), `qemu-xhci` on the i440FX board. The controller's base address register was written while the firmware waited at its boot menu, and read again during each start. Drivers: the release build of 0.2.4.0 on the 64-bit systems, the qemu flavour of the same source with the filter below. The processor model keeps 40 address bits (46 for 2 TB); on XP it has the no-execute bit, so XP runs its PAE kernel.

**What Windows does by itself.** In no guest did Windows give the driver an address it could not reach.

| System | Firmware announces room above 4 GB | Firmware announces none |
|---|---|---|
| XP | Stops at start, 0xA5, also with 8 GB of room and with no driver of this project installed | Leaves the controller at 1016 GB until it has a driver, then moves it below 4 GB; the driver works |
| XP x64 | Restarts at start, before any driver of this project is installed | Moves the controller below 4 GB, from 2 TB as well |
| Vista, 7, 10 (32-bit) | Restarts at start, before any driver of this project is installed; 7 and 10 end in their repair | 7 and 10: leave it at 1016 GB until it has a driver, then move it below 4 GB; the driver works. Vista: not read |
| 7 x64, 8.1 x64, 10 x64 | Starts and leaves the controller at 1016 GB | Not read |

**The 64-bit systems with the controller at FE_01100000h (1016 GB)**, installed by Setup, no filter: pass on 7 x64, 8.1 x64 and 10 x64. The keyboard typed and the stick was written and read back after the install, after an update and after a restart, with the controller at that address each time; then Setup uninstalled the driver.

**With a test filter.** An upper filter driver of the controller, for these readings alone, put a high address into both resource lists of `IRP_MN_START_DEVICE`; Windows' PCI driver then programs the controller with it.

| System | Address in the resource list | Driver of 0.2.4.0 | Driver before section 3.1 |
|---|---|---|---|
| XP, PAE | 6_FEBF0000h (24 GB) | Pass: keyboard, the stick at SuperSpeed and at high speed | Pass, the same rows |
| XP, PAE | 40_FEBF0000h (256 GB) | Code 10, `C0000182h`, no register touched | Code 10, `C0000182h`, after reading at the wrong address |
| XP x64 | FE_FEBF0000h (1016 GB) | Pass: keyboard, the stick at SuperSpeed and at high speed | Not read |
| XP x64 | 200_FEBF0000h (2 TB) | Code 10, `C0000182h`, no register touched | Not read |

On XP with PAE at 256 GB the USB Tree then showed section 3.1's sentence, status `C0000182h` and the address 40_FEBF0000h from the start-failure record.

The driver before section 3.1 reads one word at the wrong address and checks it as an xHCI capability register, so it writes there only when another xHCI controller answers. The connection manager before section 3.1 checks one word of another kind, less strictly, before it goes on; that was read in the source, not in a guest.
