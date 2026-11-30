# Windows 9x S5 hand-back (18.6-R)

Run one scenario on one disposable overlay. The base and Windows media are
read only. The scratch stick stays attached through the transition. COM1
must show both the write and the byte comparison in Windows. For a completed
transition the runner also checks the copy on the stick after QEMU closes.

    python -B run_s5.py --guest 98se --controller xhci --scenario s5 --base DISK --cdrom CD --package PACKAGE --work WORK --port PORT --qemu QEMU

- Provide the 98 SE installation CD. With a clean 98 SE base, include
  RDCUMSC.INF, RDCUMSIO.INF, RDCUMSC.SYS and RDCUMSIO.PDR in the native
  package to stage the storage stack before the stick is attached. A base
  with a working storage stack can be used without those files. For ME use
  its stock base. The native package has the x86 QEMU controller INF and SYS
  in its 98-me folder. The xHCI image needs the capture fixture described
  below. For EHCI use the qemu-flavour rdcuehci and companion-free QEMU EHCI.
- For 95 OSR2 give the hosted xHCI INF and SYS, its Windows 95 copy sources
  (including rdcupg.dll), and the record 0038 WINWDM.386 in the package
  folder, an MS-DOS 7.1 setup floppy with
  --boot, and RDCUMSC.SYS, RDCUMSIO.PDR and RDCUMSPC.INF with --storage95.
  The existing 95 INF rig prepares the host's StaticVxD entry and installer
  floppy. The setup also stages the storage class and IOS binding for the
  scratch stick. Use a clean OSR2 base. The install boot allows the wizard
  to restart Windows with the INF floppy still attached. The default
  steps offer A:\\ and Enter every 40 seconds starting at 200 seconds.
  Use --wizard-keys SECONDS:KEY,... to set the steps for the base, with
  SECONDS:type:TEXT to type a path. Steps must cover the controller and
  root hub wizards. The controller and root hub must start on both boots.
  A fresh registry export on the reading boot verifies the hub's installed
  driver binding before the scratch stick is attached.
- The queue supplies consecutive QMP, VNC and qtest ports starting at PORT.
  Use a new work directory. The runner keeps the QEMU command, screenshots,
  COM1, debug console, trace, raw PCI configuration samples and result.json.

| Scenario | Evidence required |
|---|---|
| s5 | Guest-originated shutdown event and the ordered xHCI shut.handback and bios.return notes. Stock xHCI returns NO_CAPABILITY or NOT_ACQUIRED. Stock standalone EHCI returns SILENT because the firmware did not enable the ownership-change SMI. With --model either controller must return NOTIFIED and the x-legsup=bios trace must show OS Owned taken and returned, then BIOS Owned set. |
| dos | A real-mode DOS prompt responding on COM1 after the ordered hand-back. The 95 and 98 SE default uses the shell's Restart in MS-DOS mode. A custom guest Run command can be given with --dos-command. Windows ME same-boot native DOS exit is NOT APPLICABLE (see [the hand-back matrix](../../../docs/testing/rdcuxhci-s5-handback.md#native-dos-and-windows-s5-matrix)). The rig retains the ME DOS scenario for a custom --dos-command. Without that command the evaluator reports NOT READ for the missing fixture. For 98 SE and a custom ME DOS fixture, require D0 before, D3 after, and the D3 PCI configuration write after the hand-back note in the same trace. Use --controller ehci for the comparison. |
| busy | A held completion worker at the pool bar with a queued-work stimulus, the BUSY reason, and guest shutdown without a firmware return. |
| stuck | A held worker reached by the stop's join and no hand-back. For 98 SE and ME the join must still be running at the observation limit. For 95 OSR2 require the host's 10 s stack timeout, whole-pass bound and PCI fence read-back before shutdown. |

Stock QEMU and the current enhanced xHCI and standalone EHCI models lack
a PCI Power Management capability. They can show the hand-back and the
DOS prompt. A PM-capable controller is required for the PMCSR row, which
is NOT READ with those models. BIOS access to the stick needs firmware
that actually serves USB in DOS.

## Capture fixture

Check out the selected Windows revision in a disposable build tree. Run
make_fixture.py --source SOURCE/src/wdm --output BUILD/src/wdm --mode normal
on two copies of that revision and build the x86 qemu flavour in BUILD.
The generated sources mirror the hand-back decision and result as S5LIVE
records on port 0xE9 at the original note sites, before the D3 or shutdown
IRP goes on. The ring still records the same notes. The XP Renesas probe
uses the same build and reads the ring's flush through a separate port.

## Completion fixtures

Generate and build one x86 qemu package with --mode busy and another with
--mode stuck in separate build trees. Run each matching scenario with its
own package and --fault-build. The runner enables selective suspend in
those two fixture INFs.

Both builds wake an existing parked completion worker into a hold when
the shutdown reaches the pool bar. The busy build presents a synthetic
pending-list entry while the bar holds the lock and removes it in that
same hold. The worker is then released. The stuck build lets the bar
close and holds the worker at the stop's actual join. The join emits
periodic log notes while waiting. The fixtures exercise pool and stop
control flow. The synthetic pending entry stands in for a client's IRP.
Build these SYS files only for the matching test packages.

An external client fixture can instead be given with --fault-command.
It must signal S5FIX busy armed or S5FIX stuck armed on COM1 before S5.
The test instrumentation must then emit S5FIX busy queued at bar or
S5FIX stop entered and held on the debug console when the condition
is reached. A S5FIX stop released line invalidates a stuck verdict.

Exit 0 means every required row passed. Exit 1 means a checked result
failed. Exit 2 means required evidence was unavailable. Run the host
checks with python -B test_s5_eval.py.
