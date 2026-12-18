# 0114 - USB4 networking on Windows 98 first edition: no traffic after the adapter is disabled and enabled

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open, for the next release. Emulator readings only. USB4 networking on Windows 98 first edition is supported in 0.1.9.0 with this known issue.

## What was observed

In emulator readings of two guests joined by the emulated cable, the second guest's network adapter is disabled and enabled after the main traffic, with nothing dropped by the model. Both operations return without an error and the driver's stop finishes. Afterwards no ping gets through.

- Windows 98 first edition: 12 of 12 runs (`xdpepoch-crit3-02`, `-03`, and `xdpepoch-crit4-01` to `-10`; in the last three the second machine was lightly loaded). In crit3 the version read after the enable still failed, so the adapter came back without the first edition mode; in crit4 it came back in that mode. Both fail alike.
- Windows 98 first edition, on the release candidate: 3 of 3 pairs. After one computer's adapter was disabled and enabled again, no traffic passed, and on the other computer, not touched, ping stopped responding within 2 to 4 minutes. That hang ended the run before its restart steps, so whether a restart brings the network back was not read.
- Windows 98 SE (`xdpepoch-plain-98se-1`, `-fixreg-98se-1`, `-reg4-98se-1`) and Me (`xdpepoch-reg4-me-1`): the network came back each time.

In `xdpepoch-crit4-02` the re-enabled side starts in the first edition mode (`net.fe.build 000007CE`, attributes 0), the service comes up on both sides (`cm.net.link.up`, `cm.net.up`), and the other side logs one dropped XDomain response (`cm.xdp.drop=01077301`). Sends are then dropped on both sides (`net.dp.tx.drop.state`) and no data passes.

## Not known

The cause. Whether restarting Windows on either computer brings the network back. The fault differs from the lost-Logout case of core design record 0114, which also fails on 98 SE.

## What to read next

- Whether the re-enabled side's MAC address changes on the enable, leaving the other side's ARP entry stale (`cm.net.mac=` before and after, `arp -a` on both guests).
- The model's XDomain trace around the dropped response, and whether the service of both sides is really up on the same paths.
