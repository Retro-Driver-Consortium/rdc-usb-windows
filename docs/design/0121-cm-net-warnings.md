# 0121. Connection manager and USB4 networking build warnings

**Status: Agreed** under the maintainers' blanket decision and
instruction to require warning-free builds.

The warning-free instruction covers every built image, including the
helper, RDCUPFW.VXD, RDCUPFW.SYS, RDCUMARK and its amd64 image, RDCUEHCI,
and RDCUUSBD. Check the five USBD header-check logs as well as its image
log. Exercise publication gates with fake successful tool runs whose
logs contain warnings.

Before rebuilding EHCI, either mark-service image, or USBD, mark the
destination pending. Retry stale-file deletion as in record 0116.
Packaging refuses the pending outputs. Clear the marker only after
publication succeeds. Exercise a locked stale image and a subsequent
successful rebuild.

The kept-child lifetime is recorded beside cmKeptDestroy in
rdcu_cm_filt.c and the CmKeptOn gate in rdcu_cm_entry.c.
It runs only on the Windows 8.1 kept-child route, where DriverEntry clears
DriverUnload. Detach closes admission before releasing the attach reference.
The final outstanding release owns destruction and either destroys the child
inline at PASSIVE_LEVEL or queues the embedded item once. The child device
and its extension remain allocated until that owner calls IoDeleteDevice.
The callback makes no accesses after deletion. Keep the embedded item and
the existing allocation-free attach and destruction paths. WDK 7.1's
generic deprecation warnings do not account for those lifetime rules. Scope
the C4995 and C4996 exceptions to the individual amd64 initialization and
queue calls, respectively. The x86 code and imports stay as they are.

Use NdisAllocateMemoryWithTag for the three amd64 NDIS 5.1 allocations.
They use ordinary nonpaged memory and had no physical address restriction.
Use the existing NET_TAG and the same status checks and NdisFreeMemory
cleanup. For the receive pool, NdisAllocateBuffer describes driver-owned
nonpaged system memory. On amd64, take the original virtual address from
that MDL. Only descriptors from the receive pool reach this call. The send
path continues to use its existing safe mapping for caller-owned buffers.
Only the WDK 7.1 amd64 build emits the deprecation warnings addressed
here. The x86 build emits none of these warnings and keeps its allocation
and NdisQueryBuffer calls. One x86 image serves Windows 98 SE through Windows 7.

See WDK 7.1 inc/ddk/ndis.h for the NDIS declarations and buffer macros,
inc/ddk/wdm.h for MmGetMdlVirtualAddress, and Microsoft Learn's
NdisAllocateBuffer and ExInitializeWorkItem pages for the contracts:
https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ndis/nf-ndis-ndisallocatebuffer
https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-exinitializeworkitem

Build x86 and amd64, release and QEMU, for the connection manager and both
miniports. Apply the build-log gate before publication. Prove that it takes
a clean log and rejects a compiler or linker warning for these drivers.
Compare object instructions and relocations before and after, including
both x86 flavours used on Windows 98 SE. Check the resulting paths and
imports and run the related host suites.

Before a CM or USB4 networking build, clear the published image and PDB.
Retry each deletion as in record 0116 and try both even when one fails.
If either file cannot be cleared, invalidate the corresponding packaged
INFs and skip the build. Check both miniports before either can publish
their shared INF. Exercise locked images and PDBs, a lock that clears
during retry, and the packaged names affected by each cleanup.

The xHCI gate from record 0116 also checks linker diagnostics in each
flavour's DDK log before publishing the image. Exercise the gate with a
linker warning and a clean log, and build the amd64 QEMU flavour.
