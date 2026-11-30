# 0053 - Windows NT 4.0 faults reading the boot provider's resources

**State:** observed on a Windows NT 4.0 emulator; fixed by
[design record 0101](../design/0101-ntboot-resource-lifetime.md) on
branch `wt/rsrckeep`. A single demand-configured NT 4.0 emulator run
confirmed the resource fix.

## Seen

In the `msc-boot` rig, an NT 4.0 Workstation emulator ran with an IDE
system disk, ICH9 EHCI and a USB stick. Both services were configured
with Start=3. The system stopped during boot, before the desktop demand
command. The saved `demand-nt40/text-boot.txt` and `02-STOP-boot.png`
show Stop 0x00000050 on a read at 0xFE422000, image base 0xFE41B000
plus RVA 0x7000. The provider for that run had SHA-256
`15a2cb402d5780424b02f1f3a0928dbe122197093b6da390ce8f3e4a7019f09a`.
The baseline EHCI provider at rdc-usb-windows commit
`74a1af468d090b7face83802e7c49dbce7f9751d` reproduced the stop and
address (`b-dev-nt40/settle.png`), as did the earlier provider from
`2f75064fb229ed40e1a044b05b1bcc706eace674` (`demand-control`).
In the isolated leg without the host image, the desktop command found
the provider already started. The saved
`demand-isolated/provider-memory.log` shows a late start.

## Diagnosis and fix

The baseline image has SHA-256
`bb58abaf1fe529917418b69b79ee930f2eaf5757562ac7ce819f76fac27f5150`.
`dumpbin /headers rdcuboot.sys` shows section and file alignment of
0x200, discardable INIT at RVA 0x6600 (virtual size 0x37a), .rsrc at
0x6a00 and .reloc at 0x7ba00. Both sections after INIT (.rsrc and .reloc)
have characteristics 0x42000040. The stop address matches the first page after the start of
INIT rounded up to RVA 0x7000. The likely explanation is that the I/O
manager's initialization cleanup left the resource directory in the
page shared with .data and discarded the subsequent page WDMHOST read
through the pointer returned by `Provide`.

The change appends a linker option that keeps .rsrc non-discardable;
the link also makes it nonpaged, which avoids depending on backing file
reads while the hosted USB disk is starting. The built-image and disk
checks enforce both attributes on the section holding the resource
directory. A second option for .reloc had no effect with any linker
tried, so .reloc stays discardable after .rsrc. The confirmation below
shows the host could read .rsrc with that layout. Design record 0101
gives the build and inspection commands.

The EHCI image built from this change (SHA-256
`81492c8392468a10d07d00a21ebb4038fd67941cb17fcd4a9076a8864ae29a3e`,
518060 bytes) has .rsrc at 0x48000040 and .reloc at 0x42000040, with
the same section layout as the baseline. A build with the .reloc option
added gave the same characteristics.

## Confirmation

A single installed NT 4.0 Workstation emulator run,
`final.wininst.wrk2-demand-nt40`, used the EHCI image above, an IDE
system disk, ICH9 EHCI and a USB stick, with both services configured
at Start=3. The guest reached the desktop without Stop 0x50 and
shut down. The saved `debugcon.log` and `result.json` show WDMHOST
mapped RDCUEHCI.SYS, RDCUHDU.SYS, HIDCLASS.SYS and RDCUMSC.SYS from
the provider. `floppy/DEMAND.TXT` reports the provider was already
started when the desktop command ran.

The rig reported `ST DRIVE none`, so the file read and write/readback
checks could not run. The disk class rescan and missing drive letter
after a late start are a separate known gap covered by the storage
WDM front end's design record 0029, section 11.3.

## Confirmation still open

Repeat these NT 4.0 emulator readings with the merged provider.

- With the host image omitted, reach the desktop and verify that the
  provider reports a late start and an absent host.
- With both services at Start=0 and the sole system disk on ICH9 EHCI,
  boot twice from USB and read back the data written on the first start.
