# CM DMA teardown guest readings

The single emulator run `ehcicm-netpdo-xpv-r8` ran Windows XP SP3 x86
on usb4-emu's Alpine Ridge model on q35 under TCG (queue target
`box3`). In boot b, `verifier /query` and `verifier /querysettings`
both listed `rdcucm.sys` as active. The rig configured Driver Verifier
with `/standard`.

The candidate was the x86 QEMU flavour of `rdcucm.sys`. The queue log's
SHA-256 lines and `rig/candidate.sha256` agree on the driver identities
below. The log supplies the package digest and records that the
installed drivers matched the medium byte for byte.

| Item | SHA-256 |
| --- | --- |
| Package digest | `e248348670bdbd44a33e8f4f0fda5dbeb543fcde89711fdb635d914bf4a1ad59` |
| `rdcucm.sys` | `d6937c07553c28cf96896ffca1da3d9bc0aa17f54ded56cb447b4f503d73e02e` |
| `rdcunet.sys` | `497b11a697cc4dfb6066410626a9b0defe68df365075f23aca27e74a0fc9800e` |
| `rdcuhlpr.sys` | `ed3b7f6828862cd96813a15d52182ccbbfac0d351ef9b62ab6043f30685a5415` |

The staged CM driver's executable code matches the final driver code at
`69777f165` on `wt/ehcidma`. The lane's `dma7/code-comparison.txt`
records identical mapped `.text` and `INIT` bytes and RVAs in the
staged dma6 image and the dma7 build. Later changes through
`69777f165` left CM executable code unchanged. The merge at
`69777f165` brought in only the function-driver pin update and its
associated records and checks.

All functional checks passed across three cycles. These included both
boots, install, network binding, staged and guest hashes, the guest
INF binding, child start, and Verifier active. Policy off, policy on,
remove, rebind, and eject passed in each cycle. The cycle 1
`c1-nhi-surprise` check saw the child and NHI both absent on removal
and both started after re-add. The NHI surprise IRP was seen. Every
stimulus had a screen clear of STOP, and the final screen was clear.
The previous driver bugchecked at the same stimulus in
`ehcicm-netpdo-xpv-r5` with STOP 0xE6 (0x11, 0, 0, 0).
See [issue 0070](../issues/0070-cm-nhi-removal-keeps-dma-adapter.md).

The rig marked `liveness` FAIL with a longest heartbeat gap of
485.9 s. It marked `stall-recovered` FAIL under its own bands, with
many gaps of 30 to 486 s in every cycle, including at stimuli and
tree reads. The gaps occurred across ordinary child operations as
well as the NHI removal and re-add sequence. The run took 12830 s.
No gap ended in a STOP, and the guest kept answering. Driver
Verifier slows XP, and this guest ran under TCG on `box3`. The cause
of the gaps was undetermined in this reading.

The rig marked `retire-path` NOT READ. That path is covered by the
host suite. See [design record 0148](../design/0148-cm-network-pdo-lifetime.md#guest-proof).
No kernel dump was kept because no bugcheck occurred, so dump
collection was not exercised.

The evidence is in the guest queue logs `ehcicm-netpdo-xpv-r8.log`
and `ehcicm-netpdo-xpv-r5.log`.

## XP Verifier r9 on box 2 (WHPX)

The single emulator run `ehcicm-netpdo-xpv-r9` ran Windows XP SP3 x86
on box 2, the first remote box. Rig revision `7cf97be6a` enabled box 2
by requesting WHPX and recording the accelerator. The queue log
recorded WHPX for both boots. The rig configured Driver Verifier with
`/standard` for `rdcucm.sys`. In boot b, `verifier /query` and
`verifier /querysettings` both listed it as active.

The `sha256 package_digest` line in `ehcicm-netpdo-xpv-r9.log` gives
`e248348670bdbd44a33e8f4f0fda5dbeb543fcde89711fdb635d914bf4a1ad59`.
The same log gives the following driver SHA-256 values, which match
r8's. Each installed driver matched the medium byte for byte.

| Item | SHA-256 |
| --- | --- |
| `rdcucm.sys` | `d6937c07553c28cf96896ffca1da3d9bc0aa17f54ded56cb447b4f503d73e02e` |
| `rdcunet.sys` | `497b11a697cc4dfb6066410626a9b0defe68df365075f23aca27e74a0fc9800e` |
| `rdcuhlpr.sys` | `ed3b7f6828862cd96813a15d52182ccbbfac0d351ef9b62ab6043f30685a5415` |

The run completed all 3 cycles in 967 s total. The verdict was
INCOMPLETE solely because `retire-path` was NOT READ. These stimuli
did not enter that path, which is covered by the host suite.
See [design record 0148](../design/0148-cm-network-pdo-lifetime.md#guest-proof).
Every other check passed.

- `boot-a`, `boot-b`, `install`, `net-bind`,
  `staged-hashes`, `guest-sys-hash`, `guest-net-hash`,
  `guest-helper-hash`, `guest-inf-binding`, `child-started`,
  `verifier-active-boot-b`, `verifier-active`.
- `c1-policy-off`, `c1-policy-on`, `c1-remove`, `c1-rebind`,
  `c1-eject`, `c1-nhi-surprise`, `c1-alive-nostop`.
- `c2-policy-off`, `c2-policy-on`, `c2-remove`, `c2-rebind`,
  `c2-eject`, `c2-alive-nostop`.
- `c3-policy-off`, `c3-policy-on`, `c3-remove`, `c3-rebind`,
  `c3-eject`, `c3-alive-nostop`.
- `cycles-complete`, `no-stop`, `liveness`,
  `stall-recovered`, `pdo-start-irp`, `pdo-log`.

The `c1-nhi-surprise` stimulus had caused STOP 0xE6 on the earlier
driver in [issue 0070](../issues/0070-cm-nhi-removal-keeps-dma-adapter.md).
No kernel dump was kept because no bugcheck occurred. The longest
heartbeat gap was 11.3 s, with 11 warnings in the 5 to 30 s band.
The `stall-recovered` check found no gap of 30 s or more.

Across these two single runs, the same driver bytes under the same
Verifier leg showed no heartbeat gaps of 30 s or more on box 2 under
WHPX and many on box3 under TCG. This points to box3's TCG emulation
speed as the cause of r8's liveness failures. The r8 `liveness` and
`stall-recovered` results remain recorded as FAIL.
