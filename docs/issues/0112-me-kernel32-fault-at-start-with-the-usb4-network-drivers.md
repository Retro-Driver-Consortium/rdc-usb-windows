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

The cause is unknown. Too few of these runs were read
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

- Read the memory images taken at the fault: which thread runs, and in which
  memory context.
- Count the same starts with the network driver held back or left out, with the
  connection manager unchanged.

## Counted starts

In 100 later starts of a guest with the package installed and settled, and 100 starts without any RDC driver, no fault was seen ([the counts](../testing/me-start-counts-issue-0112.md)). The faults of the pair rig came in the starts right after the install; those were repeated later, see the next section.

## Counted starts right after the install

Two guests of a pair start together, each on a new overlay of one disk saved right after the package's install. A start counts as good when the desktop has stood for 20 seconds (30 in the first row). Emulator, one virtual processor, under heavy shared load. Every screen was "Error: 0E", nearly all at BFF62170, about 10 to 18 seconds after power-on.

| Driver on the disk | Blue screens | Starts |
|---|---|---|
| Connection manager of 0.2.3.0, four saved disks | 25 | 208 |
| The same with tracing, one of these disks | 21 | 108 |
| The connection manager polls and probes only from SYSSTATE_KERNEL32INITED on; work given to it is still done at once | 12 | 160 |
| An earlier build of the same wait | 0 | 32 |
| The connection manager's start held back to that point as well; the network adapter then does not start | 1 | 32 |
| Windows alone, no RDC driver | 0 | 32 |

- The fault is met in the starts after the install in about one of eight to one of five, and not in the settled starts above.
- Four runs started disks with and without the wait: 17 blue screens in 76 starts without it, 12 in 160 with it. This suggests that the wait makes the fault rarer; it is no proof. It does not remove the fault, and the cause stays open. The wait was not taken into the driver.
- In one blue screen the connection manager had done no work of its own beyond listing the adapter. The network driver was loaded and had waited for its address.
- On another computer with little load the disk of the second row gave 1 blue screen in 102 starts. The load may matter; the computers differ in more than that.
