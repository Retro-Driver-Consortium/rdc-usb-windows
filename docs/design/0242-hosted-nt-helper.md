# 0242 - Load the x86 helper under WDMHOST

**State.** Agreed by the maintainers' decision for rdcuhlpr on hosted
NT 3.1, 3.5, 3.51 and 4.0. Designed for all four; read in a guest on
NT 4.0 only (the load and the channel under WDMHOST). NT 3.1, 3.5 and 3.51
are not read: the helper's other imports (`SeExports`,
`ObOpenObjectByPointer`, `RtlCreateSecurityDescriptor`,
`RtlSetDaclSecurityDescriptor`, `RtlAddAccessAllowedAce`) are listed present
for those kernels in `docs/gap-analysis/calls.csv` (the helper's own rows),
and `RtlCreateAcl` has no row of the helper there (the framework tables list
it as an ntoskrnl export), so a load on them is expected but unread.

Create the named helper with IoCreateDevice and FILE_DEVICE_SECURE_OPEN.
Install its dispatch table before creating the device. The create accepts
only a kernel-mode request with an empty trailing name, and the internal
query checks requestor mode before touching its METHOD_NEITHER buffer.

Ask MmGetSystemRoutineAddress for ZwSetSecurityObject. On native NT 2000
and later that lookup resolves the kernel export. Under WDMHOST the helper's
`MmGetSystemRoutineAddress` is itself an import the host resolves
(`WhResolveImport`), and that resolver searches the native kernel and HAL
exports as well as the host's compatibility tables; in the `WDMHOST.SYS`
builds read (SHA-256 `107881e2...` and `d507f0d5...`, docs/testing/older-nt-0140-readings.md)
`ZwSetSecurityObject` is in neither on NT 3.1 to 4.0 (the export inventories
record no native export on these systems), so the lookup returns NULL
there (read on NT 4.0; expected on NT 3.1 to 3.51, not read). A later `WDMHOST.SYS` that supplies it (rdc-winwdm's legacy security
resolver) makes the helper take the DACL path hosted on those systems too;
that path is not read hosted. The HCD's helper
lookup uses the named helper itself. The host's own MSI helper devices can
reach its loader resolver, which can also return compatibility
implementations. The standalone helper needs neither a host security
emulation nor a PE export reader.

When the name lookup succeeds, set a DACL granting only Local System generic
all, the default previously selected by SDDL_DEVOBJ_SYS_ALL, marked protected
(PROTECTED_DACL_SECURITY_INFORMATION) under the same version rule as the
handle flag below, since that bit is also a Windows 2000 one.
Open the device with WRITE_DAC, as a kernel handle (OBJ_KERNEL_HANDLE)
only when the kernel is Windows 2000 or later: the flag is unknown below
2000, and the host is expected to supply `ZwSetSecurityObject` on NT 3.1 to
4.0 later (maintainers' decision for rdc-winwdm), so the helper asks
`PsGetVersion` through the same lookup (absent natively on NT 3.1 to 3.51,
where the answer NULL means no flag, or a host fallback that reports its own
major, below 5; present on NT 4.0, major 4, no flag) and passes the flag and
the protected bit only for a major of 5 or more. Close the handle after the
call. Delete the device and fail entry if setting up the DACL fails. When the
lookup returns NULL, retain the I/O manager's default security and rely on the
create and internal-query checks for access to the channel. Leave owner,
group and SACL as created by the I/O manager. Drop the helper class-key
overrides and the dependency on wdmsec.lib.

WDMHOST can create its own RdcuHelper before loading configured drivers.
When device creation reports a name collision, whatever the security
lookup returned (a later host may supply the routine), compare the existing RdcuHelper's driver with the driver
of the WdmHost control device. If they match, allow this image to load
and leave the host's channel in service. Otherwise return the collision.
The helper retains neither device references nor a pointer into the host.

The device name, channel format, and services of the standalone helper
stay the same. Check both x86 flavours against the import allowlist and
the NT export inventories. A later guest reading can check DriverEntry
and the channel on each hosted NT version, the create refusals, and the
Local System DACL on native NT.
