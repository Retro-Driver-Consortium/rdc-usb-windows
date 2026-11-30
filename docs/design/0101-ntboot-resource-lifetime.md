# 0101 - Keep the NT boot provider's resources mapped after initialization

Status: Agreed.

This serves roadmap tasks 19.5 and 19.5-R. Design record 0068 defines the
NT Setup disk and provider interface. This record corrects section 3.1,
item 3 of [record 0068](0068-nt-text-setup-under-winwdm.md). The absence
of an unload routine keeps the provider loaded. NT can discard its
resource pages during initialization cleanup.

## What it was written from

- The rdc-usb-windows tree at
  `74a1af468d090b7face83802e7c49dbce7f9751d`
  (https://github.com/Retro-Driver-Consortium/rdc-usb-windows),
  `src/ntboot/rdcuboot.c`, functions `Provide` and `DriverEntry`, shows
  that the host borrows addresses of embedded images after initialization.
  Commit `4a7d60aff64fd067e23f8e7bb9fe5cf44fd15c64` first kept .rsrc
  resident at link time.
- [Issue 0053](../issues/0053-nt40-demand-provider-resource-discard.md)
  identifies the NT 4.0 emulator readings and the images used. The Stop
  address and PE layout support the diagnosis that the I/O manager's
  post-DriverEntry initialization cleanup released the pages the host read.
- ReactOS 0.4.16 (https://github.com/reactos/reactos), commit
  `822e8647792a2c43f033e3e00ed273d59f163c7b`,
  `ntoskrnl/io/iomgr/driver.c` and
  `ntoskrnl/mm/ARM3/sysldr.c`, supplies a comparison: the I/O manager
  calls `MmFreeDriverInitialization` after the driver entry point, and
  that routine stops at a non-discardable section when scanning back
  from the end. The NT 4.0 emulator reading establishes the fault
  address but leaves the exact cleanup scan open.
- Microsoft's [PE format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format),
  "Section Flags" and "The .reloc Section", defines the section
  attributes and the base relocation table.
- Build the baseline revision and this tree with the same hosted inputs
  and NT 4.0 DDK and MSVC 6.0 kits. From each tree run
  `powershell -File scripts/build-ntboot.ps1 -Winwdm <hosted-folder> -Out <build-folder> -Msvc <msvc6> -Ddk <nt4ddk> -ProviderSet Ehci`.
  Read the image with `dumpbin /headers <build-folder>/rdcuboot.sys` and
  identify it with `Get-FileHash <build-folder>/rdcuboot.sys -Algorithm SHA256`.
  The measured EHCI layouts and image hashes are recorded in issue 0053.

## Change

Append `-SECTION:.rsrc,!d` to the inherited `LINKER_FLAGS` in
`src/ntboot/SOURCES`, clearing IMAGE_SCN_MEM_DISCARDABLE in .rsrc and
leaving INIT and .reloc discardable. Keeping .rsrc prevents its release
when initialization cleanup frees only a run of discardable sections
that a non-discardable section ends, as in the comparison source above.

A second option, `-SECTION:.reloc,!d`, was tried as a hedge against a
cleanup that runs from INIT through the last discardable section
whatever lies between. Every linker tried accepted the option with no
diagnostic about it and still marked the linker-generated .reloc discardable
(0x42000040): MSVC 6.0's 6.00.8447, the NT 4.0 DDK's and the Windows 98
DDK's 5.12.8181, the Windows XP DDK's 7.00.9210 and WDK 7.1's 9.00.30729.
Changing the section after the link would patch a binary, which
`AGENTS.md` rules out, so the option is not carried and the hedge is
not part of this change. Nothing reads .reloc after the image is loaded
and relocated, so its release costs the provider nothing.

With the option, the NT 4.0 build also sets IMAGE_SCN_MEM_NOT_PAGED on
.rsrc (0x48000040). Keep and check that attribute. The host requests the bytes at
PASSIVE_LEVEL, but a provider page fault during a Start=0 boot could
require access to the USB system disk before the hosted stack is ready.
This retains the embedded images in nonpaged memory until the system
stops because the provider has no unload routine. The measured .rsrc
sizes are 0x74e78 bytes in Ehci, 0x17a2b0 in Full and
0x12c9a8 in Xhci, before page rounding. The corresponding .reloc sizes
are 0x7c8, 0x11a0 and 0xef8 bytes; .reloc stays discardable in all three.

The provider still lends bytes directly from its image. The payloads,
start modes, initialization section and provider interface follow
design record 0068.

## Order and checks

1. Record the stop and read the baseline's section headers to locate
   the fault relative to INIT and the embedded bytes.
2. Link .rsrc as specified above. Compare the section headers and
   hosted bytes with the baseline. `scripts/check-ntboot.py` checks that
   the section holding the resource directory is non-discardable and
   nonpaged, in built providers (`--built`) and Setup disk providers
   (`--disk`); its `--self-test` runs a provider with a full optional
   header, a discardable INIT before .rsrc and a discardable .reloc after
   it through both entry points, and fails if either entry point stops
   calling the section check.
3. With the checked EHCI provider, repeat the installed NT 4.0 emulator
   demand leg with WDMHOST, the isolated demand leg without WDMHOST and
   the installed EHCI USB Start=0 control, as specified in issue 0053.
   The demand-configured NT 4.0 run confirmed the resource change (issue
   0053). The isolated leg and a passing Start=0 control with the
   merged provider remain open under task 19.5-R.

## Open questions

The demand-configured emulator run confirms that .rsrc stays usable
with the following .reloc section still discardable. The exact NT 4.0
cleanup scan remains open, as do the start trigger for the
demand-configured services and the timing of initialization cleanup
for a Start=0 driver. The Start=0 control checks boot and readback
with resident resources.
