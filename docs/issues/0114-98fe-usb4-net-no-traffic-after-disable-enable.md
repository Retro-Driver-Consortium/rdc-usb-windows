# 0114 - USB4 networking on Windows 98 first edition: no traffic after the adapter is disabled and enabled

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Changed in the source: the adapter is no longer removed when Windows enumerates the bus ([record 0267](../design/0267-native-ndis-usb4-networking.md), section 4.2.4). Traffic then passes after a disable and enable. Open: when both computers' adapters are disabled and enabled right after Windows has started, TCP/IP can stand still on both, with and without the change. Emulator readings only.

## What was observed

In emulator readings of two guests joined by the emulated cable, the second guest's network adapter is disabled and enabled after the main traffic, with nothing dropped by the model. Both operations return without an error and the driver's stop finishes. Afterwards no ping gets through.

- Windows 98 first edition: 12 of 12 runs (`xdpepoch-crit3-02`, `-03`, and `xdpepoch-crit4-01` to `-10`; in the last three the second machine was lightly loaded). In crit3 the version read after the enable still failed, so the adapter came back without the first edition mode; in crit4 it came back in that mode. Both fail alike.
- Windows 98 first edition, on the release candidate: 3 of 3 pairs. After one computer's adapter was disabled and enabled again, no traffic passed, and on the other computer, not touched, ping stopped responding within 2 to 4 minutes. That hang ended the run before its restart steps, so whether a restart brings the network back was not read.
- Windows 98 SE (`xdpepoch-plain-98se-1`, `-fixreg-98se-1`, `-reg4-98se-1`) and Me (`xdpepoch-reg4-me-1`): the network came back each time.

In `xdpepoch-crit4-02` the re-enabled side starts in the first edition mode (`net.fe.build 000007CE`, attributes 0), the service comes up on both sides (`cm.net.link.up`, `cm.net.up`), and the other side logs one dropped XDomain response (`cm.xdp.drop=01077301`). Sends are then dropped on both sides (`net.dp.tx.drop.state`) and no data passes.

## Cause of the adapter's removal

Read from a memory image of a guest whose adapter had just gone. When Windows enumerates the bus again, NTKERN asks the top of the adapter's device stack for its capabilities and its ID. On the first edition that is NDIS's device object, and NDIS there has no handler for these requests. The system's default handler fails both, and NTKERN then takes the adapter out. A disable and enable is followed by such an enumeration; the enumeration alone does the same. A restart brings the adapter back. 98 SE and ME are not affected: their NDIS has the handler.

## With the change

The network driver passes these two requests on to the bus driver, on the first edition alone. Pairs of emulated computers with fixed addresses, each adapter disabled and enabled once at the start:

| Step on the second computer | Network driver of 0.2.3.0, 1 pair | With the change, 2 pairs (release build, tracing build) |
|---|---|---|
| 40 pings and 1 MB each way | all pass | all pass |
| The bus enumerated again | the adapter's address is gone, 0 of 8 pings | 8 of 8 pings |
| Disabled and enabled again | the address does not come back, 0 of 18 pings | all pings answered |

In two earlier pairs with the change, without a fixed address, the adapter also stayed through three enumerations and came back after a disable and enable. On 98 SE, a pair with the same driver passed the pings and transfers both ways.

## Still open: TCP/IP stands still

Where both adapters were disabled and enabled right at the start of the desktop, TCP/IP stopped answering: `IPCONFIG` never returned on any of the computers while Windows itself went on running. It is the same without the change (2 of 2 pairs) and with it (2 of 2 pairs). All four pairs were ended by hand, 5 to 10 minutes into the standstill, after it had been recorded. With the disable 150 seconds later it was not seen (3 of 3 pairs). The cause is not known. The hang of the untouched computer described above may be the same fault; that was not shown.

## Not known

Whether restarting Windows on either computer ends the standstill. The fault differs from the lost-Logout case of core design record 0114, which also fails on 98 SE.

## What to read next

- The memory images taken during the standstill: what TCP/IP waits for, a request to the adapter, a packet or its own address search.
- Whether the re-enabled side's MAC address changes on the enable, leaving the other side's ARP entry stale (`cm.net.mac=` before and after, `arp -a` on both guests).
- The model's XDomain trace around the dropped response, and whether the service of both sides is really up on the same paths.
