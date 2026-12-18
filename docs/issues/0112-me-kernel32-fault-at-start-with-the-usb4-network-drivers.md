# Windows Me: a fault at KERNEL32 addresses at a start with the USB4 network drivers installed

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open. Observed in Windows Me emulator guests.

## What was observed

The USB4 networking pair rig ran two Windows Me guests with the connection
manager (`rdcucm.sys`) and network driver (`rdcunet.sys`) installed. The
guests had no EHCI controller; their one USB controller was the xHCI controller
behind the modelled Thunderbolt switch. A faulting start stopped before
logon at the blue text screen "An error has occurred ... Error: 0E : 019F :
BFF62170", or showed 0197 or 019F with BFF7B018 on the same screen. After
power-off, the next start went to Safe mode, and the start after that was
normal unless another fault followed.

| Driver build | Emulator pair | Faults observed |
|---|---|---|
| 0.1.9.0 before the receive change | `xdpepoch-mectl-old-1` | None |
| 0.1.9.0 before the receive change | `xdpepoch-mectl-old-2` | Guest b, third start after install (`sw3`), BFF62170 |
| 0.1.9.0 before the receive change | `xdpepoch-mectl-old-3` | None |
| 0.1.9.0 before the receive change | `xdpepoch-restart-me-1` | None |
| With the receive change | `xdpepoch-fixreg-me-1` | Guest b, `sw2`, BFF7B018. `rdcunet.sys` had yet to enter. |
| With the receive change | `xdpepoch-mectl-fix-1` | None |
| With the receive change | `xdpepoch-mectl-fix-2` | Guest a, `s3`, BFF7B018. Guest b, `sw3`, BFF62170. |
| With the receive change | `xdpepoch-mectl-fix-3` | None |

No frame had been received in any faulting start. [Design record 0267,
section 4.2.2](../design/0267-native-ndis-usb4-networking.md#422-serialized-receive-ownership-at-halt)
describes the receive change. [Issue 0021](0021-me-kernel32-fault-at-start-with-ehci.md)
records the same fault signature with `rdcuehci.sys` and with a platform
driver that has no USB part.

The cause is unknown. Whether the fault requires the RDC drivers on this
rig is also unknown because every run used them. Too few runs were read
to tell whether the two builds have different fault rates.

## Evidence kept

On the second guest machine, one folder per pair under
`C:\remote-usage\vm\xdpepoch\`, with a folder `a\fe\fe` and `b\fe\fe` per guest:

| Pair, guest, start | Screen | Files of the start |
|---|---|---|
| `xdpepoch-fixreg-me-1`, b, sw2 | `screens\sw2-limit.png` | `debugcon-sw2.log`, `serial-sw2.log`, `trace-sw2.log`, `cmdline-sw2.txt` |
| `xdpepoch-mectl-fix-2`, a, s3 | `screens\s3-limit.png` | the same for `s3` |
| `xdpepoch-mectl-fix-2`, b, sw3 | `screens\sw3-limit.png` | the same for `sw3` |
| `xdpepoch-mectl-old-2`, b, sw3 | `screens\sw3-limit.png` | the same for `sw3` |

`disk.qcow2` there is an overlay on `prepared.qcow2` of the pair. Guests that
were started again after the fault have a disk that has since seen a Safe mode
start. No memory dump was taken.

`C:\remote-usage\vm\pfw95\pfw95-me-line-r2`, guest a, `s3`, shows the same
screen with `0E : 019F : BFF775B4`. Its package has another build of the network
driver, so it is not in the table above.

## What to read next time

- Run the same starts on the pair rig without the package.
- Take a memory dump at the fault.
- Check whether holding back the drivers' work until `SYSSTATE_KERNEL32INITED`
  removes the fault. [Record 0081](../design/0081-vmm-ehci-take-over.md)
  uses this threshold for `rdcuehci.sys`.

## Counted starts

In 100 later starts of a guest with the package installed and settled, and 100 starts without any RDC driver, no fault was seen ([the counts](../testing/me-start-counts-issue-0112.md)). The faults of the pair rig came in the starts right after the install; those are still to be repeated.
