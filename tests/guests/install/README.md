# Fresh release install gate

The install suite stages the signed release ZIP and boots fresh overlays
of the pinned guest images. Each record identifies the archive by its
original name and SHA-256, the Windows version and architecture, the
install path and the result.

| Leg | Guest | Placement | Install path | Selection |
| --- | --- | --- | --- | --- |
| me | Windows ME x86 | remote-tcg | Matrix, RDC installer and cold xHCI boot | Required |
| 2000sp4 | Windows 2000 SP4 x86 | remote-tcg | Installer and cold xHCI boot, guest signing policy Ignore (without it the rig loops on the Digital Signature Not Found box) | Required |
| xp-x64 | Windows XP Professional x64 Edition SP2 | remote-tcg | Native x64 installer and cold xHCI boot | Required |
| me-uas | Windows ME x86 | Follows me | Signed installer with /uas, cold xHCI boot and SuperSpeed copy | Required |
| 2000sp4-uas | Windows 2000 SP4 x86 | Follows 2000sp4 | Signed installer with /uas, cold xHCI boot and SuperSpeed copy | Required |
| xp-x64-uas | Windows XP Professional x64 Edition SP2 | Follows xp-x64 | Signed x64 installer with /uas, cold xHCI boot and SuperSpeed copy | Required |
| vista-x86 | Windows Vista x86 | local | Matrix, RDC installer and cold xHCI boot | Required |
| 7-x64 | Windows 7 x64 | local | Native x64 installer and cold xHCI boot | Required |
| 81-x64 | Windows 8.1 x64 | local | Matrix, RDCUIN64 /xhci and cold xHCI boot | Required |
| 10-x64 | Windows 10 x64 | local | Default installer, cold boot on inbox xHCI | Required |
| 7-x86 | Windows 7 x86 | local | Installer and cold xHCI boot | Diagnostic |
| 10-x86 | Windows 10 x86 | local | Default installer, cold boot on inbox xHCI | Diagnostic |
| 98se-uas | Windows 98 SE x86 | remote-tcg | TreeFreeze, RDCUINST /allclass and guarded UAS wizard | Diagnostic |
| me-ctl | Windows ME x86 | remote-tcg | Matrix with the xHCI98 control installer | Explicit diagnostic |
| 2000sp4-ign | Windows 2000 SP4 x86 | remote-tcg | Installer with the guest signing policy Ignore | Explicit diagnostic |

Stress supplies the standard fresh Windows 98 SE and XP x86 coverage.
The local legs use WHPX. Use, for example, `--place 7-x64=box2` to
move a WHPX leg. The shared engine can also fall back to box2 under TCG
for TCG-only guests when the site omits remote-tcg. The default selection
includes the required and diagnostic rows. Use `--legs` for the explicit
controls or a subset. A subset missing required legs leaves the suite
incomplete unless a required leg fails. Each UAS copy variant inherits
its base leg's placement, including a base leg's `--place` override.
An explicit override for the variant takes precedence.

## Site settings

Follow the [shared gate site settings](../gate/README.md#site-settings).
Set `python`, `qemu` (directory containing both QEMU executables) and
`bases` on each selected machine. The base names and SHA-256 pins are in
[suite.json](suite.json). The ME and Windows 98 SE ISO paths default to
the pinned names in the bases directory. Use `isos.me` or `isos.98se` for
an ISO stored elsewhere. Its bytes still have to match the pin.

| Site tools key | Value |
| --- | --- |
| install-e0cm | E0CM.EXE for the matrix legs |
| install-rdcudev | Directory with x86/RDCUDEV.EXE and amd64/RDCUDEV.EXE |
| install-e0help | Optional pinned E0HELP.EXE for the matrix logon helper |
| install-xhci98 | Control distribution directory with INSTALL.BAT for me-ctl |
| install-uas-assets | Directory with E0HELP.EXE, GUIEJ.EXE and fixtures/uas.img for the 98 SE UAS leg |

Use site machine paths or stage local assets using `--stage-tool`.
TreeFreeze checks its existing helper and GUIEJ pins, and the fresh
adapter checks the UAS fixture pin. Supply the QEMU build the TreeFreeze
rig expects when running that diagnostic. The three required UAS copy
variants use the base leg's QEMU with the `usb-uas` and `scsi-hd` models.
The rig builds a private FAT32 disk for each run.

## Run and rejudge

Use the suite entry point with the common gate modes.

```text
python -B -I tests/guests/install/gate.py plan --candidate <signed-release.zip> --out <out>
python -B -I tests/guests/install/gate.py submit --candidate <signed-release.zip> --candidate-commit <commit> --unsigned-payload <unsigned-base-download> --out <out> --site <site.json> --queue <queue> --round <round> --release-blocking
python -B -I tests/guests/install/gate.py collect --out <out> --queue <queue>
python -B -I tests/guests/install/gate.py judge --out <judge-out> --evidence <out>/evidence
```

`gate.ps1` forwards the same arguments. Use `run` in place of `submit`
to wait and collect in one command. In a stage, invoke
`suite/leg.ps1 <leg> -DryRun` with the assigned guestq environment to
print the command. The wrapper reads the placement and paths from the
staged site and verifies the staged ZIP before preparing a package for
the legacy rigs. This preparation adds the root certificate copy and
writes PACKAGE.TXT. TreeFreeze opens the staged ZIP directly.

Keep `gate-inputs.json` and each collected leg directory, including
`result.json`, the wrapper log and the underlying rig record and serial
logs. The judge reads the installer exit and the cold boot binding from
COM1, then checks keyboard receipts and host FAT readback hashes for the
workload legs. The UAS variants attach the FAT32 disk at 5000 Mb/s on
the cold boot. Each guest copies 64 MiB to it, copies the file back and
compares the bytes. After shutdown the host compares the source SHA-256
with the copy read directly from the FAT32 image. Windows 10 reads the default install exit and healthy
inbox binding before and after install. The UAS diagnostic uses the
TreeFreeze fresh wizard and mount result. Missing evidence leaves a leg
INCOMPLETE and a failed product check makes it FAIL. The install record
uses PASS or FAIL with a reason. The gate verdict retains the normal
INCOMPLETE distinction. This suite declares no allowed flakes.

Run its host tests with
`python -B -I tests/guests/install/test_install.py`.
