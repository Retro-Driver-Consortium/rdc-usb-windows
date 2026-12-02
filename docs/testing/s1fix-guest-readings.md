# Audit S1 guest readings for failed xHCI Stop Endpoint

Audit S1 (HIGH) concerns a failed Stop Endpoint during `ABORT_PIPE`.
In the old-build XP control, `ABORT_PIPE` did not complete within
40000 ms, no device cycle followed, and the second stick got no drive.

The merged-head Windows 98 SE reading used Windows `2be98334a`, which
contains `bec9cd3c4` (S1 pairing, [design record 0139](../design/0139-xhci-abort-failed-stop-pairing.md))
and `c520027a9` (the bump of both core pins to `d474d10c`).
Windows `2be98334a` pins both drivers to core `16101467`, which contains
`ed16e65f` (record 0095) and `d474d10c` (Invalid Stream Type, code 10,
record 0098). The Windows [host reading](xhci-abort-failed-stop-pairing.md)
covers the Own VxD adapter. The guest readings below are for xHCI on QEMU.
Evidence paths are relative to `E:/rdc-usb-scratch/s1fix`.

## Windows XP Professional SP3 (WHPX)

- `s1fix-xp-s1`, single emulator reading on Windows `bec9cd3c4`, core
  `ed16e65f` and function drivers `0d0e3351`, with `pkg` (QEMU flavour).
  `FIXED`: the ring recorded `qemu.inj.stoprace` on DCI 5. `ABORT_PIPE`
  completed in 93 ms with `USBD_STATUS_INTERNAL_HC_ERROR` and the parked
  read ended after 93 ms. `SU AGAIN pipes=4` confirmed the UAS device
  returned. The second stick passed write and read.
  Evidence: `results/s1fix-xp-s1/s1-verdict.txt`, `hashes.txt` and `accel-b2.txt`.
- `s1fix-xp-s1-old-r4`, single old-build control on Windows `5abf627ad`
  and core `a11ef73e`, was `BLOCKED` as expected. `ABORT_PIPE` was still
  pending after 40000 ms. No device cycle followed and the second stick
  got no drive. Evidence: `results/s1fix-xp-s1-old-r4/s1-verdict.txt`.
  This supersedes the earlier old-build runs, including the false
  freeze verdict and the pre-abort UAS binding miss (`old-diag.md`, `judge-r3.md`).

## Windows 98 SE (QEMU TCG)

- `s1fix-98-s1-r7`, single emulator reading on Windows `2be98334a`, core
  `16101467` and function drivers `0d0e3351`, used `pkg-b4` (QEMU flavour)
  and `pkg-rel-b4` (release flavour). `FIXED`: `ABORT_PIPE` completed in
  85 ms with `USBD_STATUS_INTERNAL_HC_ERROR`. The parked stream read ended
  after 100 ms, `SU AGAIN pipes=4` confirmed recovery, and the second
  stick passed write and read. All four counted boots (setup, b1, b2 and
  b3) had empty `stall_forensics.episodes` and `heartbeat_liveness_ok` true.
  Evidence: `results-box3-r7/results/s1fix-98-s1-r7/s1-verdict.txt`,
  `s1-verdict.json`, `result.json` and `hashes.txt`.
- `s1fix-98-ctl011-r6` was the single released Windows 0.1.1.0 package
  control for the merged-head reading. It was `CTL-PASS`. The guest wrote
  and compared the control file, reached the final leg marker and powered
  off cleanly. Evidence:
  `results-box3-r6/results/s1fix-98-ctl011-r6/ctl-verdict.txt` and `result.json`.
- `s1fix-98-s1-r6` was `NOT-READ` after a setup-boot rig stall before
  package install. The r7 rerun supplied the reading. Evidence:
  `results-box3-r6/results/s1fix-98-s1-r6/s1-verdict.txt`.

## Package identities

| Inventory | Binary | SHA-256 |
|---|---|---|
| `build/PKG-SHA256.txt` | `pkg/nt-x86/rdcuxhci.sys` | `1120521517b7ddea2ca4bcca7fd0aa2e9fe9d0680c476922baba920f68f1d409` |
| `build/PKG-SHA256.txt` | `pkg/tools/rdcuinst/RDCUINST.EXE` | `39b999039d7b538c47b1e041fa8c24307653d9b76c53c899c50322d856a6505b` |
| `build/PKG-SHA256.txt` | `tools/s1uas/s1uas.sys` | `218af5d2c3a48458989c0a24b94249461cbf76570dddffe364b80b284b79aa0a` |
| `build-b4/PKG-SHA256.txt` | `pkg-b4/98-me/rdcuxhci.sys` | `bb48415568145dceef907a89095fe8d845bf13b89ae19b9f3bf37c2b441facbd` |
| `build-b4/PKG-SHA256.txt` | `pkg-rel-b4/98-me/rdcuxhci.sys` | `85a3fd95ef396ba56cb427f340790bce94d984541f86143d645804cbcd235c95` |
| `build-b4/PKG-SHA256.txt` | `pkg-rel-b4/tools/rdcuinst/RDCUINST.EXE` | `91f8f0819d1d8b4ffa4ed17b70ecb4c924905df81c0e86685b40ade07da46f30` |
| `build-b4/PKG-SHA256.txt` | `tools/s1uas/s1uas.sys` | `93e90e64ffe5989f3a6a1a923fdf93e26dc6986bf26d39fd461b25f9c4975165` |

The r7 `s1-verdict.json` records a match for the installed b2 SYS against
`pkg-rel-b4`. The installed INF hash differed from the package in b1
and b2, and the installed SYS hash was unavailable in b1.

## Windows 98 SE first-logon stall

Three of three earlier candidate runs stalled on the first boot after install
(r3 and r4 `pkg-rel`, r5 `pkg-rel-b2` from Windows `a345b7c40`). The
sampled EIPs `C02B2A56` and `C02B2A61` were in the DOS character-device
lookup in stock `IFSMGR.VXD` (base-image file offset `0x2656A` for the
first EIP). Evidence: `x98first.md` and
`results-box3-r5/results/s1fix-98-s1-r5/freeze-b2.txt`.

With only the installer's logon Run value `RDC USB disk check` removed,
the same r5 candidate booted and passed a single S1 emulator leg
(`results-box3-nochk/results/s1fix-98-s1-nochk/s1-verdict.txt`, `FIXED`).
The installer stopped writing the value in Windows merge `2be98334a`
(`HANDOFF.txt`, entries 86 and 88). The source change is shown by
`git diff 2be98334a^1 2be98334a -- src/installer/rdcu_inst_eng.c`.
[Design record 0126](../design/0126-windows-9x-storage-bindings.md) item 6
is deferred (maintainers), and the hardened sweep is parked at `dc5170525`
on `wt/s1fixfin`.

## Rig and verdicts

Rig rounds 1 to 12 covered helper startup, readiness, stall capture
and verdict checks (`rig/README.txt`, `HANDOFF.txt`). The adopted
`E0HELP.EXE` SHA-256 changed from
`7e17892c629111e71251bab59337fc267b9d314be89b4e80f8cc1cfa881735ff`
to `6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f`.
The R10-B1 rule was applied in the rig and checked by hand. A nonempty
stall episode list or a false heartbeat liveness result rejects the boot.
The earlier XP control's false freeze during the silent stick wait was
independently re-judged `BLOCKED`. The 98 SE r4 package control belonged
to the earlier candidate round. It was re-judged offline as `CTL-PASS`
after accepting b1 host quit with the guest power-off marker and
requiring guest power-off for the final boot
(`old-diag.md`, `judge-r3.md`, `ctl011-r4-rejudge.txt`).

## Residual risks and readings owed

- The DOS device chain root cause remains open. The chain dump was never
  captured. The `treefreeze` run saw the same wedge with a different
  lookup name (`HANDOFF.txt`, entries 85 to 87).
- The Windows XP SP3 emulator reading covers Windows `bec9cd3c4`. XP and
  Windows ME guest readings are still owed on merged Windows `2be98334a`.
- In the 98 SE r7 reading, the installed INF hash differed from the
  package in b1 and b2. The installed SYS identity remains unverified in
  b1. The b2 SYS hash matched `pkg-rel-b4`.
- Windows 98 SE with a UAS device attached at first logon remains unread.
  The logon disk check is withdrawn.
