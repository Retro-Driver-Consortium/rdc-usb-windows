# 0214. Check storage and UAS imports for the 98-up cut

The 98-up release checks the packaged function-driver images against
the Windows import allowlists. Update those lists to match the imports
in the RC4 base payload, built from function-driver source
5a13148787216cce93fb65cd269669cfbb1f6f77. The driver code,
payload and import checker stay as they are.

- x86 rdcumsc.sys imports RtlUnwind through the x86 structured
  exception handling helper for native NT DOS-link discovery
  (function-driver record 0029 section 11.9, b924ffb5).
- x86 rdcuas.sys imports ExQueueWorkItem to refill the IOS reserve
  at PASSIVE_LEVEL (function-driver record 0079, b58c20f1).
- Both rdcuas.sys architectures import IoAcquireCancelSpinLock and
  IoReleaseCancelSpinLock to serialize pass-through IRP cancellation
  (function-driver record 0083, 43dd47a0). The Windows 2000 DDK's x86
  IoSetCancelRoutine macro also emits a call to InterlockedExchange.
  The amd64 build uses an intrinsic for the exchange.

Map the whole x86 UAS list to Windows 98 SE and ME in
[systems-9x.list](../../scripts/imports/systems-9x.list). Keep the
existing 98 FE and 98 SE mapping for x86 rdcumsc.sys. The
[CAB-derived 9x table](../gap-analysis/wdm9x.csv) records NTKERN.VXD
for the four x86 UAS additions. A direct read of the VMM member of each
setup-media VMM32.VXD confirms that VMM registers ntoskrnl.exe!RtlUnwind
at ordinal 5 on 98 FE, 98 SE and ME. The hits are on lines 12, 24 and 36
of `E:/rdc-usb-scratch/relprep/allow2/vmm-exports.txt` (SHA-256
`5388459336c8612607758604b4df4fd824e77524f61d7c99079834f32c6834f4`).
The [verification record](../testing/0214-storage-uas-release-imports.md#windows-9x-export-registrations)
gives the input paths, hashes and registration offsets.

The 98-up scope skips the Windows 95 and NT 3.1 to 4.0 hosted
loader matrix. Its recorded RtlUnwind row has missing providers
for all three Windows 95 routes. Before a full-scope cut, verify
that the selected WINWDM.386 contains the stage-2 WkSehExports
binding of RtlUnwind to WkRtlUnwind. With that confirmed, add
WkSehExports from kernel/vxd_sehx.c to VXD_TABLES in
scripts/gap/winwdm.py and regenerate winwdm-names.csv from the
verified source and target function-driver pin. Check that the three Windows 95 routes
name the hosted provider, the four NT routes retain their native
provider and the full-scope import check passes. If the selected
WINWDM.386 lacks the binding, resolve that payload dependency
before accepting the full-scope cut.

Check the RC4 base release ZIP with check-imports.ps1 in 98-up
release scope. Use synthetic images with the seven imports to
exercise the tracked lists, and remove a provider from the fixture
table to verify the UAS mapping is enforced. See the
[verification record](../testing/0214-storage-uas-release-imports.md).
