# 0083 - Windows 7 x64 Setup stops on Welcome without a Thunderbolt host

**State.** Installer fix prepared for 0.1.3.0 in design record
[0239](../design/0239-setup-optional-connection-manager.md).

## What was seen

A user report on Windows 7 SP1 x64 with test-signing mode off and no
Thunderbolt or USB4 hardware showed Next greyed on Welcome in Setup
0.1.2.0. Another driver served all three AMD xHCI controllers and
Setup left the xHCI box unticked. The log recorded
`thunderbolt: chosen 1 (present 0)` and explained that the x64
connection manager required a test-signed package and confirmed test-signing mode.
The refusal was below the visible part of the Welcome status text.
Setup made no changes.

## Cause

With the RDC USB drivers out on Windows 7, Setup selected the
connection manager even without hardware evidence. Its boot-driver
gate refused the initial plan, which kept Welcome from advancing to
Components, where the user could have cleared the box.

## What changed

Setup leaves the connection manager out by default in this case.
If the user can clear a selected connection manager, Components shows
the boot-driver refusal and allows a change. A forced xHCI98 upgrade
keeps the connection manager selected and shows the refusal in the
visible Welcome status area.

## Follow-up readings

A user report on the same Windows 7 SP1 x64 machine showed xHCI98
3.6.0.0 installed after the 0.1.2.0 refusal. Test-signing was off.
SystemStartOptions was
`DISABLE_INTEGRITY_CHECKS NOEXECUTE=OPTIN HYPERVISORLAUNCHTYPE=OFF SOS`.
Windows 7 and 8 record DISABLE_INTEGRITY_CHECKS for the F8 choice
"Disable Driver Signature Enforcement" and for bcdedit nointegritychecks,
which those systems ignore. Signature enforcement may have been off for
that boot. The recorded boot options alone leave that uncertain.

- Two AMD Matisse xHCI controllers (1022:149C, SUBSYS 14861022 and
  148C1022) were bound to xhci98 from oem13.inf. Both showed Code 10
  and had no resources assigned. xhci98.sys 3.6.0.0 was present.
  xhciuas, xhcihlpr and xhcimsi were absent.
- SUBSYS FFFF1849 remained started on Microsoft's USBXHCI 6.2.9200.22453
  from oem4.inf. The Resources tab showed memory FC900000-FC9FFFFF,
  IRQ 0xFFFFFF7B (MSI), and no conflicts. That tab was a reading of the
  working controller only. It gives no resource information about the
  two controllers showing Code 10.
- Subsequent readings with interrupt modes 1 and 2 both showed SUBSYS
  14861022 still at Code 10 under xhci98. The other two controllers
  were on USBXHCI. The snapshot contained the device report only. There
  was no driver dump.

SetupAPI logged trust warnings (0x800b0109) and completed the xHCI98
install. It logged "Restarting device" and then CM_PROB_FAILED_START
62 ms later. xhci98.sys 3.6.0.0 imports only ntoskrnl and HAL, and all
its imports are present on Windows 7 SP1 x64. The driver loaded and
failed before producing its own log. The cause is unknown.

USBXHCI here is Microsoft's Windows 8 USB stack backported to Windows 7.
Setup 0.1.3.0 classifies a USBXHCI binding on Windows 7 with provider
Microsoft and version 6.2.9200 as Windows' own and leaves it outside
takeover. The upgrade reads the xhci98 bindings even at Code 10 and
leaves the connection manager unticked for this USB-only installation
without a Thunderbolt or USB4 host.

Setup shows the conditional signing note on Welcome and in the console
plan and log unless the package is test-signed and the boot options
indicate test-signing mode or disabled enforcement. The connection
manager's x64 boot-driver gate accepts either option, subject to Secure
Boot and package signing.

Maintainers: "Warning only". Setup keeps accepting the enforcement-off
tokens for the CM gate and warns that permanent bcdedit
nointegritychecks or loadoptions DISABLE_INTEGRITY_CHECKS settings
leave enforcement on in Windows 7 and 8. When relying on the startup
choice, select it at every boot (F8 on 7, Startup Settings on 8).

## Open question for RDC

Does RDC's xHCI driver, which shares xHCI98's lineage, start on AMD
Matisse 1022:149C under Windows 7 SP1 x64 with the Windows 8 USBXHCI
6.2.9200 backport present? This needs a reading on the reported
ASRock X570M Pro4 with Ryzen 9 5950X. QEMU cannot model this hardware.

### PCI readings of the three controllers

From the same user report, as readings only. HWiNFO64 and SIV64X pages:

| Controller | Driver | Command | Power | Message interrupts | Pin | BAR 0 |
|---|---|---|---|---|---|---|
| 16:0:3, SUBSYS FFFF1849 | Microsoft USBXHCI | 0x0406 (memory, bus master) | D0 | MSI-X on (8 vectors), MSI off | C, line 0 | FC900000 (1 MB) |
| 8:0:3, SUBSYS 148C | Microsoft USBXHCI | 0x0406 | D0 | MSI-X on (8 vectors), MSI off | C, line 0 | FC000000 (64 MB) |
| 8:0:1, SUBSYS 1486, Code 10 | xhci98 | 0x0400 (memory off, bus master off) | D3 fully off | no MSI-X capability; plain MSI off, address FEE0F00C left set | A, line 0 | FC100000 (1 MB) |

The failing controller is the X570 chipset's own xHCI, behind the CPU
GPP bridge, the chipset upstream switch and an internal GPP bridge (bus
8, with an SSP device and the second Matisse xHCI). Its link was up at
16 GT/s. It has no legacy line routed (Interrupt Line N/A): MSI only.
The Command value and D3 state are after the failed start.

## What the RDC source does for such a controller (read, not run)

The Windows host (src/wdm) connects message-signalled interrupts on
Vista and later through IoConnectInterruptEx (rdcu_hcd_ctl.c, the
message path; rdcu_hcd_msgnt.c), and has a path for a controller with
no line offered (HcdMsiNoLineOffered, rdcu_hcd_msi86.c; x86 only, on
x64 the native message path is used). The D0 and D3 transitions are
the driver's power IRPs (rdcu_hcd_power.c) after pci.sys; the driver
does not itself write the PCI Command register except the INTx-disable
bit (rdcu_hcd_ctl.c). Whether rdcuxhci starts on a single plain-MSI
controller with no MSI-X and no legacy line under Windows 7 x64, and
whether pci.sys brings that controller from D3 to D0 with memory
decoding and bus mastering on, has not been read on any machine and is
open for real hardware; QEMU does not model this chipset.

### Hypotheses from reading the start path (not run)

A read-only analysis of how rdcuxhci would start on the MSI-only
controller (8:0:1). None of this is a reading of a machine.

- rdcuxhci-amd64.inf (lines 82 and 129) writes MSISupported=1 and
  MessageNumberLimit=1 with NOCLOBBER, so an earlier MSISupported=0
  survives a live rebind.
- The driver makes one CONNECT_MESSAGE_BASED request with a line
  fallback and no FULLY_SPECIFIED retry (rdcu_hcd_ctl.c line 3344,
  xhci_poll.c line 154). Mode Auto falls back to polling. Mode 3
  refuses with start.refused.delivery (rdcu_hcd_ctl.c lines 3771 and
  5379). Mode 1 rejects a message grant (line 3101).
- Silent early failures before start logging are possible
  (rdcu_hcd_pnp.c line 145; rdcu_hcd_ctl.c lines 2727, 2795 and 5300;
  xhci_caps.c line 1093, an all-ones read if the BAR is unreadable
  after a lower driver's start).

The decisive real-hardware test is the rdc x64 driver on 8:0:1 alone,
with MSISupported=1 effective, RdcUsbInterruptMode=3 and
RdcUsbLogDebugView=1, and a DebugView capture.

Candidates for a later release, not this one: drop NOCLOBBER on
MSISupported for the x64 INF, and an explicit D0 and decode check with
a logged reason before the first register read.

### Linux readings of the same machine

A user report with lspci -vvnn, dmesg and lsusb -t from Linux 6.14 on
the same board. The three AMD Matisse xHCI controllers (1022:149C) are
all xHCI 1.10 with HCCPARAMS1 0x0278FFE5 (AC64 1, CSZ 1: 64-byte
contexts).

- The controller that fails under Windows (8:0:1, SUBSYS 1022:1486) is
  07:00.1 on Linux: MSI only (Count 1 of 1, not maskable), no MSI-X,
  NoSoftRst+, BAR 0 at fc200000 (64-bit, 1 MiB), in D0 with memory
  decoding and bus mastering on under Linux, and nothing attached to
  its ports.
- The other two (SUBSYS 1022:148C and 1849:FFFF) have MSI-X with 8
  vectors and MSI 1 of 8. The keyboard and the mouse hub are on
  0f:00.3.
- Linux xhci_hcd starts all three, with quirks 0x10 and a single MSI
  vector. The hardware therefore works with one MSI message.

The cause of the Windows failure stays open. The candidates above stand.
