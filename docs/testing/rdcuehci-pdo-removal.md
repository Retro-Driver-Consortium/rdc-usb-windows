# EHCI PDO removal ordering

Verification of [design record 0147](../design/0147-ehci-pdo-deleted-once.md)
and [issue 0069](../issues/0069-xp-ehci-eject-unplug-stop.md).

All four QEMU guests pass for this branch: Windows XP, Windows 98 SE,
Windows 2000 SP4 and Windows NT 4.0.

## Host checks

The check logs are in `E:/rdc-usb-scratch/ehcirm/checks2/`. The full
host rebuild used a private temporary directory and wrote
`run-host-tests-isolated.log` in that folder.

| Check | Result |
|---|---|
| `tests/run-host-tests.ps1 -Rebuild`, MSVC 6.0 and WDK 7.1 | 160 legs passed, zero skipped and zero warning lines. |
| `test_ehci`, x86 and amd64 | 104,408,139 checks per leg, zero failures. |
| `scripts/check-text.ps1` and `scripts/check-lists.ps1` | 2056 ASCII/CRLF files, 176 ticked tasks and 236 roadmap task numbers checked. |
| `scripts/check-arrival-sha.ps1` and `scripts/check-arrival-evidence.py` | 307 hashes across 14 manifests agree. 397 Git objects checked, zero findings. |
| `scripts/check-suites.py` | 129 suite files and 137 runner rows agree with the staged sources. |
| `scripts/check-irql.py` | 1021 functions in the xHCI host files, zero gaps. The changed EHCI functions carry IRQL and lock statements at their definitions. |

The EHCI suite runs the tree's PnP, relations, worker and delete bodies
against host fixtures. It covers native NT's final REMOVE and the
rdc-winwdm NT 4.0 order without it, including the later answer releasing
the old node and function and waking the worker to retry replug. Device,
hub and composite queries hit the same gate limit and complete once.
Other cases cover plain unplug, an incoming relations list carrying the
PDO, failed allocation, a never-reported PDO, parent removal during a
busy dispatch, orphan removal and late IRPs. When a first REMOVE cannot
read the NT version, the PDO keeps its deferral even after another
REMOVE learns the version and a subsequent PDO uses native NT ordering. A direct call to NodeDelete
twice checks that deletion and function release each happen once.

A separate x86 host build with NodeDelete's guard removed failed the
direct repeated-delete assertion.

Commit `84d98a37e` adds the `NtMajor = 4` deferral matrix to
`tests/host/test_ehci_callers.h`. The six cases cover two removal
orders across device, hub and composite PDOs. In each case, deletion
waits for the later parent answer without a second REMOVE. MSVC 6.0,
WDK 7.1 and x86 GCC each ran 104,408,605 checks with zero failures.
The logs are in `E:/rdc-usb-scratch/ehcirm/checks3/` as
`primary-msvc6.log`, `primary-wdk71.log` and `gcc-x86-final.log`.

## Images

Both x86 images were rebuilt from Windows commit
`76fd3a37bc06a0e20c27936b50d4a50292a92bac` with the Windows 2000 DDK
and MSVC 6.0. The staged core came from a clean detached checkout of
`ed16e65fe6eb7b6ef5609963492d3d0a73ea6a1a`.
The build log is `E:/rdc-usb-scratch/ehcirm/checks2/build-ehci.log`.
Both DDK logs and kit summaries had zero warnings. Both images passed
`scripts/check-imports.ps1` with the existing allowlist and import counts.

The files are under
`E:/rdc-usb-scratch/ehcirm/build/76fd3a37bc06a0e20c27936b50d4a50292a92bac/`.

| File | Bytes | Imports | SHA-256 |
|---|---:|---:|---|
| `release/rdcuehci.sys` | 238765 | 74 | `1081f241dd6ab32fb1ad0cfcc9426f6810821c4b146ee667da2894fb857b6ae8` |
| `qemu/rdcuehci.sys` | 241389 | 75 | `adb2213818833b83473f7117c838f31447f29ba24456147f73dff9b4504dd87b` |
| `release/rdcuehci.pdb` | 680960 | | `ae2f6051a24fb4a23ef0bc8c2027c2a1e135a8f5259456657f1a97cda79092fb` |

The commit adding this record changes only documentation. All build
inputs, including `src/wdm/ehci` and the staged core, are unchanged, so
the recorded image and PDB hashes apply to the candidate with this record.

## Guest readings

The Windows XP and Windows 98 SE QEMU readings used the candidate ZIP
from Windows commit `a94ed43df5896a07bf318cee8dac0b50053803cb`. Their
result files identify the release image under `nt-x86` and `98-me`,
respectively.

| Item | SHA-256 |
|---|---|
| Candidate ZIP | `0bdb4b8eb5ab3da6fe5e27d6efc17a4799ee69ed599e64b5042a31d2c8881cc2` |
| Candidate payload | `f85b5ab4056ad4684df3e947f21cede59797303b1b8bc55f9f3eeed48a728429` |
| Release `rdcuehci.sys` | `1081f241dd6ab32fb1ad0cfcc9426f6810821c4b146ee667da2894fb857b6ae8` |
| QEMU build of `rdcuehci.sys` | `adb2213818833b83473f7117c838f31447f29ba24456147f73dff9b4504dd87b` |
| QEMU executable | `36b7c34df8b22cbc822d9a37eb9f5fad5a5684c4759697c6fc26aa36d728109d` |
| Windows XP base image | `533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d` |

| Run | Leg | Verdict | `verdict.json` SHA-256 | `result.json` SHA-256 |
|---|---|---|---|---|
| `ehcirm-xp-r4` | `xp-ehci-dump` | PASS | `f8aefd6b4cbc370b623aba252ed8a534b8050d154c0340f5173114b22998625c` | `fc56d568ac1d00a5dc00b865187894b4e6c870fbf89a4c57ecd86c43271ab3ce` |
| `ehcirm-xp-r5` | `xp-ehci-dump` | PASS | `1357dd5e645535336610c0473a68e1832d6054c35c0301f2b836df2264ca86c6` | `fc56d568ac1d00a5dc00b865187894b4e6c870fbf89a4c57ecd86c43271ab3ce` |
| `ehcirm-xp-r6` | `xp-ehci-dump` | PASS | `61222a48e54ae72dc77da074061267a8064a5359625da1f61907a34e3e6164fe` | `fc56d568ac1d00a5dc00b865187894b4e6c870fbf89a4c57ecd86c43271ab3ce` |
| `ehcirm-xp-v2` | `xp-ehci-verifier` (single) | PASS | `f3aa56d93f647033f906a6e8561069fa567c222b619a9bd9d25a66deb0bed8a8` | `28107e069408ee7723424ac97b1c618d150c982266f465ab790a59159ca12215` |
| `ehcirm-98-r1` | Windows 98 SE EHCI (single) | PASS | `1c75fc84782d409b4adb9c5676d069d6555da6bb984cc47f8a4838cc84c19f17` | `9e48272e15556767ab9dd0d66d1d9ccd4889b28900920e5b53e8a9ac9640df5b` |

All three XP dump legs passed `hotplug`, `bot-copy`, `safe-remove`,
`tree-report`, `no-bugcheck`, `no-freeze` and `clean-shutdown`.
`E0 SD RESULT 4 PASS` recorded Safely Remove of S1 with exit code 0
and the drive gone.

The XP Driver Verifier leg passed without `WDM DRIVER ERROR 240`.
The earlier verifier control on the old package hit that error. The XP
result files carry no `stall_forensics` or heartbeat fields. The
`no-freeze` check passed in all four XP legs.

Earlier attempts `ehcirm-xp-r1` through `ehcirm-xp-r3` and
`ehcirm-xp-v1` failed when the rig's key guard refused `send_text`.
They yielded no driver result.

### Windows NT 4.0

The NT 4.0 reading of record is `ehcirm-nt4-r4`, a single QEMU emulator
reading with rig `nt4rig2`, the rdc-winwdm release 1 host and tools,
and `rdcumsc.sys` built from rdc-usb-function-drivers 0.1.2.0 (`de43dd55`).

| Item | SHA-256 |
|---|---|
| Rig `SHA256SUMS` | `de5b7e9e0a3aa94e852796d0d0f58083affa98a6471b15e63c208117b85f20f6` |
| Package digest | `9c4150bf455606a1e67f524fb816eab55b9b9e1bc06dafcd168b227b49b770b4` |
| `WDMHOST.SYS` | `51a352ba99fd5089d07e360204afaaa49698a9afeb3f698484aeb4d1632ae2b2` |
| `HOSTCTL.EXE` | `61d120bbe864fdf1034ecb829cd2aed76a603c5056d6580d9bc0b00d056a7d8d` |
| QEMU build of `rdcuehci.sys` | `adb2213818833b83473f7117c838f31447f29ba24456147f73dff9b4504dd87b` |
| `rdcumsc.sys` | `8b5f082a6714a16c9abad9493e8000ed02c11ef1dd81a48e8d1502038e72f6b6` |
| Base image | `433b8135de12e9e717a23c75768c57a5adb09ab1049972fc24070d7cd7196010` |
| `result.json` | `815a3115a28a03d7ed33b8d4100e81215e80d76c97922245c18e72d085b9afbc` |

The run verified the first-plug baseline and passed all criteria across
three cycles (rig verdict `pass`, exit 0) without a bugcheck. After each
replug, the drive letter returned, hashed read-back passed, and
`HOSTCTL` listed exactly one stick.

#### Earlier NT 4.0 attempts

`ehcirm-nt4-r2` was a single QEMU emulator reading on rdc-winwdm
release 1. The rig exited with code 1 and returned verdict FAIL.

| Item | SHA-256 |
|---|---|
| `WDMHOST.SYS` | `51a352ba99fd5089d07e360204afaaa49698a9afeb3f698484aeb4d1632ae2b2` |
| `HOSTCTL.EXE` | `61d120bbe864fdf1034ecb829cd2aed76a603c5056d6580d9bc0b00d056a7d8d` |
| QEMU build of `rdcuehci.sys` | `adb2213818833b83473f7117c838f31447f29ba24456147f73dff9b4504dd87b` |
| `rdcumsc.sys` | `67b5c318e8c26b10c0b406ac1fdd6edf261f6e2f370f6ecb4a5ff8fe22e391d0` |
| Package digest | `d7a3aa104f2fe5b7e8410d63184713a0d8338d7ee19282387291676b0ec5f383` |
| Base image | `433b8135de12e9e717a23c75768c57a5adb09ab1049972fc24070d7cd7196010` |
| Rig `SHA256SUMS` | `1259eb4835a7e035c871b704192a97ab42bc9ea73d3d12f3deda560dfb92c2f7` |

The rdcuehci fix is counted as passing on NT 4.0 on these outcomes
(maintainers). No bugcheck occurred. One PDO was removed once (node 8
removed, `tree PDO PnP: NT major 4, final REMOVE 0`, device 0 removed).
A new PDO (node 9) was created and started after the replug.

`ehcirm-nt4-r2` failed criterion 2 with the older hosted storage driver
built from rdc-usb-function-drivers commit `559f79a6`. After replug the
storage stack logged `disk rescan issued for SCSI port 2, status c000000e`
and `Harddisk1 has no recognized partition`. No drive letter appeared
(guest record `ST C1 DRIVE fail`). The older rdcumsc build predates the
placeholder and partition refresh changes already in
rdc-usb-function-drivers 0.1.2.0 (`de43dd55a19ea4b39a8cbdd49ade17fcf60ffa9e`).
No code change was needed.

The earlier attempt `ehcirm-nt4-r1` was INCONCLUSIVE because of a rig
parser fault that was fixed before the second run. `ehcirm-nt4-r3` was
also INCONCLUSIVE because of a rig parser fault.

### Windows 2000 SP4

`ehcirm-w2k-r6` was a single QEMU emulator reading on a clean base
Windows 2000 SP4 image on the remote rig host. The run reported `PASSED`
and exited 0. In each of three cycles, Safely Remove via
`CM_Request_Device_Eject` returned `CR 0`, followed by unplug, replug
and read-back `PASS`. The session reported `OK` and the guest powered
off cleanly.

| Item | SHA-256 |
|---|---|
| Package folder digest | `1c8a30e3cc1cfe6de9a70882b07afc9c3206e34bceacd003ee823ffe41d0c487` |
| QEMU build of `rdcuehci.sys` | `adb2213818833b83473f7117c838f31447f29ba24456147f73dff9b4504dd87b` |
| `rdcuehci.inf` | `e7169b91ce596a0917b97d862c3bc2eb069a82c006ad31f39688a6f29fc177d0` |
| `RDCUDEV.EXE` | `3ab0f5682a04e5ce240bc89841564baa77473de386c2b08002c8bf781a60bb19` |
| `WSTK.EXE` | `ab63b2f5026ea1769eb723983f7b8376ff6609c654d4339588f9f80f5ae100a5` |
| `result.json` | `e5bcedaa6942829d49fd4f5fc75335ee53a6a5ae6ebd701fc4f154411ed8daaa` |
| Rig manifest `SHA256SUMS` | `8133f89dc76945777b063ed3c736dd18be93588b5cfa38baa628a674602f6bfd` |

Earlier attempts `ehcirm-w2k-r1` through `ehcirm-w2k-r5` yielded no
driver result because of rig faults involving startup dialogs, shutdown
handling and an eject handle veto from the rig's own tool.

### Pending readings

Windows ME and Windows 95 and NT 3.1 to 3.51 under rdc-winwdm still
owe eject-then-unplug readings.

## Open items

MED3, MED4, MED6, MED7, LOW8 and LOW13 in design record 0147 remain
open (maintainers).
