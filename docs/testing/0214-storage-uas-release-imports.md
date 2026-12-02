# 0214. Storage and UAS import checks for the 98-up cut

[Design record 0214](../design/0214-storage-uas-release-imports.md)
describes the allowlist and system mapping.

## RC4 base binaries

The unpacked cut directory was absent. The checked input was
`rdcu-release.zip` from `E:/rdc-usb-scratch/relprep/rc/early-rc4/`,
with SHA-256
`2e4ed2d9490a0d8bb3898ff01b37b66ecf3ffbb9cbaa7f959c567dc1e7f8af71`.
After extraction, pass every file matching the checker's binary
extensions to `scripts/check-imports.ps1 -Path` with
`-ReleaseScope 98-up -Flavour release`. The checker reported
`57 binaries within their lists` and six lists in `systems-9x.list`
with every row registered on each named system. Both x86 rdcumsc.sys
copies had 61 imports each. The two x86 rdcuas.sys copies had 62 each,
and the amd64 copy had 50. The 98-up run skips the WINWDM driver export
matrix. The design record gives the full-scope follow-up.

## Windows 9x export registrations

Read `ntkern.vxd` from the retail 98 FE, 98 SE and ME CAB extracts in
`E:/rdc-usb-scratch/es1370/pkg/{98fe,98se,me}/`. Their SHA-256 hashes
match the three media entries in the [9x export study](../gap-analysis/README.md).
For each file, take the LE header from `le.modules(path)` and decode
the registrations with `scripts/gap/vxdexp.py`'s
`export_tables(path, header)`. The tables registered under ntoskrnl.exe
confirm ExQueueWorkItem, InterlockedExchange, IoAcquireCancelSpinLock
and IoReleaseCancelSpinLock on all three systems. NTKERN.VXD's
registrations omit RtlUnwind.

Read the setup-media VMM32.VXD files below. Their SHA-256 hashes match
the CAB-derived file inventory in the [9x export study](../gap-analysis/README.md).
The Windows ME file was extracted with
`7z e E:/rdc-usb-scratch/avs/me/win9x/BASE2.CAB vmm32.vxd -oE:/rdc-usb-scratch/relprep/allow2/me`.

| System | VMM32.VXD read | SHA-256 |
| --- | --- | --- |
| 98 FE | `E:/rdc-usb-scratch/ww-next5/fe/vxd/vmm32.vxd` | `c243a63ab3e4b4c2ac20a93a3f80715e1f0cdacc24b392d0707dfd39866f7eec` |
| 98 SE | `E:/rdc-usb-scratch/ww-next5/se/vxd/vmm32.vxd` | `c561abaf9510831a309bf587fc9973781277867f817ac4cc8a444450718486ad` |
| ME | `E:/rdc-usb-scratch/relprep/allow2/me/vmm32.vxd` | `f5720b38b4aa0eb18d107784242b8f284de00a172570927547ce145b9a4966af` |

From the repository root, run `python -I -B` with
`E:/rdc-usb-scratch/relprep/allow2/dump-vmm.py` and the three files
above in order. The script selects the VMM member from each W3 container
with `le.modules(path)` and passes that member's LE header offset to
`vxdexp.export_tables(path, header)`. The VXDLDR registration for
ntoskrnl.exe contains nine names. On each system the RtlUnwind name,
ordinal and address tables resolve to ordinal 5 and the target shown
below. This directly confirms [wdm9x.csv line 345](../gap-analysis/wdm9x.csv#L345).

The dump is `E:/rdc-usb-scratch/relprep/allow2/vmm-exports.txt`
(SHA-256 `5388459336c8612607758604b4df4fd824e77524f61d7c99079834f32c6834f4`).

| System | VMM LE header (file offset) | Registration site (object:offset) | RtlUnwind target (object:offset) | Dump lines (name, ordinal) |
| --- | --- | --- | --- | --- |
| 98 FE | `0x10400` | `5:0x2b83` | `1:0xbe4a` | 7, 12 |
| 98 SE | `0x10400` | `5:0x2b83` | `1:0xbe7a` | 19, 24 |
| ME | `0xd400` | `21:0x127ef` | `1:0x14dd3` | 31, 36 |

## Host fixtures

The 9x import group in `tests/test-checks.ps1` passed 24 cases
(`-Shard 10/64`). Its storage and UAS fixture uses the tracked
allowlists with synthetic x86 and amd64 images. It accepts all seven
imports and rejects the x86 UAS list when the fixture's ME export
cell for IoAcquireCancelSpinLock is missing.

## Candidate guest readings

The 98-up RC3 Windows 98 SE emulator candidate guest readings in
`E:/rdc-usb-scratch/relprep/rc/rc13/stress/verdict.txt` report
`98se-xhci`, `98se-ehci` and `98se-load-clean` as PASS. The
installation logs record rdcumsc.sys bound. The xHCI leg records
rdcuas.sys binding, and the clean load leg completed BOT and UAS
load checks. These readings used candidate SHA-256
`b1b4838a43d20b55725cfcb07bc04c6b279f099b1d6b3a1d8d9789029c4f0d60`.
