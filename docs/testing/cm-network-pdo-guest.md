# CM network PDO lifetime guest readings

## Windows XP SP3 x86

The single plain XP guest run for [design record 0148](../design/0148-cm-network-pdo-lifetime.md#guest-proof)
is `ehcicm-netpdo-xp-r4`, an emulator reading on usb4-emu's Alpine
Ridge model on q35 under TCG (queue target `box3`). The staged rig was
`a42221121`. The queue log's SHA-256 lines give the following identities,
also reported by the two r5 logs. All three logs record that the staged
driver files matched the medium and that the installed drivers matched
the medium byte for byte.

| Item | SHA-256 |
| --- | --- |
| Package digest | `3f52ac6eb18d247a60d7bb561e101edd2c78db076804947f22cc437a77e51374` |
| `rdcucm.sys` | `cf70c92a245daf1fd14f7b4fc75a40a81d649ad08e3e680d4f823c1491b3bc6d` |
| `rdcunet.sys` | `497b11a697cc4dfb6066410626a9b0defe68df365075f23aca27e74a0fc9800e` |
| `rdcuhlpr.sys` | `ed3b7f6828862cd96813a15d52182ccbbfac0d351ef9b62ab6043f30685a5415` |

The r4 log records the NHI's installed Driver key and INF binding.

```text
NHI pci\ven_8086&dev_15bf&subsys_22b017aa&rev_01\6&1b2238ed&0&00000040 Driver {4d36e97d-e325-11ce-bfc1-08002be10318}\0038 service rdcucm InfPath oem0.inf (byte comparison identical) section cm.dev extension .ntx86 version 0.1.1.0 (staged 0.1.1.0) MatchingDeviceId pci\ven_8086&dev_15bf
```

The following r4 checks passed.

- `boot-a`, `boot-b`, `install`, `net-bind`, `staged-hashes`,
  `guest-sys-hash`, `guest-net-hash`, `guest-helper-hash`,
  `guest-inf-binding`, and `child-started`.
- `c1-policy-off`, `c1-policy-on`, `c1-remove`, `c1-rebind`, `c1-eject`,
  `c1-nhi-surprise`, and `c1-alive-nostop`.
- `c2-policy-off`, `c2-policy-on`, `c2-remove`, `c2-rebind`, `c2-eject`,
  and `c2-alive-nostop`.
- `c3-policy-off`, `c3-policy-on`, `c3-remove`, `c3-rebind`, `c3-eject`,
  and `c3-alive-nostop`.
- `c4-policy-off`, `c4-policy-on`, `c4-remove`, `c4-rebind`, `c4-eject`,
  and `c4-alive-nostop`.
- `c5-policy-off`, `c5-policy-on`, `c5-remove`, `c5-rebind`, `c5-eject`,
  and `c5-alive-nostop`.
- `cycles-complete`, `no-stop`, `liveness`, `stall-recovered`,
  `pdo-start-irp`, and `pdo-log`.

All five child cycles completed. Cycle 1 also read one NHI surprise
removal and re-add, with both devices absent on removal and started
after re-add. The longest heartbeat gap was 25.5 s. The sole NOT READ
check was `retire-path`, which made the rig verdict INCOMPLETE. The
stimuli did not produce a successful BusRelations answer from a living
NHI that omitted its previously reported PDO. The whole-stack removal
produced no `cm.net.pdo.retired` entry. Only the host suite exercises
that sequence. See [design record 0148's Guest proof](../design/0148-cm-network-pdo-lifetime.md#guest-proof).

`ehcicm-netpdo-xp-r5` repeated the five child cycles and one NHI
surprise removal and re-add. Only `liveness` and `stall-recovered`
failed. The longest heartbeat gap was 37.3 s, and the log reports
recovered gaps of 37 s at `TREE-BEGIN c2-policy-on` and 30 s at
`TREE-BEGIN c3-policy-on` under load on the shared TCG host. `retire-path`
remained NOT READ. This repeat does not count as proof.

## Windows XP SP3 x86 with Driver Verifier

The single emulator reading `ehcicm-netpdo-xpv-r5` confirmed Driver
Verifier `/standard` active on `rdcucm.sys`. Of the three configured
cycles, it completed the first cycle's five child checks
(`c1-policy-off`, `c1-policy-on`, `c1-remove`, `c1-rebind`, and
`c1-eject`) and passed `c1-alive-nostop` for those stimuli. It then
bugchecked STOP 0xE6 (0x11, 0, 0, 0) at the cycle 1 NHI surprise
removal stimulus. The run's longest reported heartbeat gap was
200.4 s. The fix's Verifier proof covers only the first child-level
cycle. NHI surprise removal under Verifier did not pass. The
pre-existing DMA adapter defect is recorded in
[issue 0070](../issues/0070-cm-nhi-removal-keeps-dma-adapter.md).

## Windows 98 SE and ME

No Windows 98 SE or ME guest reading of the fix exists. The 98 SE
image on q35 stopped before the desktop with fatal exception 06 on
both AHCI and PIIX3 IDE. The i440fx control boot reached the desktop
and is informational because i440fx has no USB4 host in this rig.
xHCI98 used a separately provisioned q35 98 SE image for its Alpine
Ridge reading (`docs/contributing/runs/run-49.md:6095-6118`).

The XP evidence is in the guest queue logs
`ehcicm-netpdo-xp-r4.log`, `ehcicm-netpdo-xp-r5.log`, and
`ehcicm-netpdo-xpv-r5.log`.

## CM amd64 release build warnings

The WDK BUILD summary of "8 Warnings" counted missing PATH entries
that BUILD removed. The compiler and linker reported zero warnings.
A controlled comparison of the candidate and the 0.1.2.0 base with
the same inherited PATH produced identical counts on both, ten PATH
removals and ten BUILD warnings. That environment had two additional
missing PATH entries. Both builds reported zero BUILD warnings with
the clean-PATH release command (`RDCU_RELEASE_BUILD=1`). Neither build
left a buildfre.wrn or buildfre.err file in either run.
