# Shared guest rig cold and snapshot shakedown

## Final-code readings

Round rigcore-shake1-r14 used the shared rig at
`ca8ffd56e8dd9453fb5f8fc80f87e957dd14c625` and the staged Windows
0.1.1.0 control ZIP. Each row is a single emulator reading. XP SP3
used local WHPX and Windows 98 SE used TCG on Box 3. The
[shakedown design](../design/0202-guest-rig-shakedown.md) describes the
cold install and the next leg's start from the resulting powered-off disk.

| Guest | Start | Verdict | Rig wall (s) | Queue wall (s) | Heartbeat transport and count | Max guest / host gap (s) |
|---|---|---|---:|---:|---|---|
| XP SP3 | Cold | PASS | 435.215 | 436 | COM1, 376 | 0.422 / 0.445 |
| XP SP3 | Snapshot | PASS | 245.690 | 248 | COM1, 376 | 0.422 / 0.617 |
| Windows 98 SE | Cold | PASS | 707.166 | 708 | E9, 562 | 0.493 / 0.494 |
| Windows 98 SE | Snapshot | PASS | 321.593 | 322 | E9, 563 | 0.448 / 0.572 |

Snapshot starts saved XP 189.525 s (43.5%) of rig time and 188 s
(43.1%) of queue time. On 98 SE they saved 385.573 s (54.5%) of rig
time and 386 s (54.5%) of queue time. Queue wall time includes the
wrapper. These light legs show the share saved by skipping install and
first boot. Legs with longer installs can save more time when they can
reuse a verified base.

All heartbeat gaps stayed in the fine band (under 5 s). The warning band
is 5 s to under 30 s and the stall band starts at 30 s. All four rows
had zero warnings and zero stall episodes. Each measured boot ended
with a QMP SHUTDOWN event naming guest-shutdown and exit 0. The queue
status and logs also recorded exit 0 for every job.

The schema 2 results, heartbeat archives, binding probes and shutdown
receipts were checked against the queue logs and staged inputs. The
45 Box 3 evidence files were fetched read-only and rehashed against
their source SHA-256 manifest. The remote payload hashes matched
the staged local files. All four results recorded the pinned hashes.
Both xHCI package members matched the checked-in 0.1.1.0 SHA-256
inventory. The staged ZIP differs from the checked-in release tree
in three UAS binaries and the corresponding inventory entries.

| Input | SHA-256 |
|---|---|
| Package ZIP | 9b4ad85536243f9b2abe830b37c899c77fd02a894f309f78d30370acf7a89713 |
| rdcuxhci.sys (98-me and nt-x86) | f3c856b676dad5c5157e843b2d894409d72005e17fbb164f17bdcd6f811da785 |
| E0HELP.EXE | 6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f |

For each guest the cold result recorded a built base and the snapshot
result recorded a hit. Each pair agreed on the cache key and the base
image's independently recomputed SHA-256.

| Guest | Cache key | Verified base image SHA-256 |
|---|---|---|
| XP SP3 | 9a785796b88f314dbf10ce8c3c9a3929d0569c2e22aa9e8573803bcbce28d10a | c7eba6184b99e278f7ae9a8188c31fbfec18e10d2d44d19f4a268fa8a379417e |
| Windows 98 SE | 17983f560270b952c9910ce4162ccdd4e0a66b88155cd5e800a0179c2a66460e | 1653244ec24cb1f85e3f4087efa469632f376d42b88edd7a3f611f5b89f6d5d3 |

The cache keys bind these QEMU executable SHA-256 values.

| Guest | QEMU executable SHA-256 |
|---|---|
| XP SP3 (11.1.2) | 5d6a4007f96250f7e67b12e535e79aca4efb2714fd206dd3dd4006557ebe95f0 |
| Windows 98 SE | 47d57a6072e0bb3bd98f87926eb129eb1736dfe818c67b3b81ef7ce4edd0b3cd |

## Earlier readings

These single emulator readings used the same control package and
accelerator placements. XP round rigcore-shake1-r4 used rig revision
`10c3e92403a46b3acc13f19bcf534a1a82e493f4`. Windows 98 SE round
rigcore-shake1-r12 used rig revision
`cea46a3de7f87d28b84e27f934d520050738a277`.

| Guest and queue round | Start | Verdict | Rig wall (s) | Queue wall (s) | Heartbeat transport and count | Max guest / host gap (s) |
|---|---|---|---:|---:|---|---|
| XP SP3, rigcore-shake1-r4 | Cold | PASS | 483.700 | 486 | COM1, 376 | 0.407 / 1.621 |
| XP SP3, rigcore-shake1-r4 | Snapshot | PASS | 259.542 | 263 | COM1, 376 | 0.407 / 3.770 |
| Windows 98 SE, rigcore-shake1-r12 | Cold | PASS | 660.874 | 662 | E9, 564 | 0.507 / 0.515 |
| Windows 98 SE, rigcore-shake1-r12 | Snapshot | PASS | 328.681 | 329 | E9, 564 | 0.483 / 0.537 |

All four earlier readings had zero warnings and stall episodes, a clean
guest shutdown and exit 0. The earlier cache pairs also recorded a
build and a hit with matching keys and independently verified hashes.

| Guest | Cache key | Verified base image SHA-256 |
|---|---|---|
| XP SP3 | a4997971adff5166f56b371fd8376e81f6f81f6c4796191ae4268ee0e3b02bcf | 4415a576765ef5ee9615c706d49299b202b3bfeddceb277c1cc758da2e3068aa |
| Windows 98 SE | c4c13626dcc8fb98258d3aead2d0f0b20823073f4cd6decc86d42674e410d452 | 692aa34d87384463a05d2e9c6387c501ef5276df0259f6acfda53346a9a2919d |
