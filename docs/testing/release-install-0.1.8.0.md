# Release 0.1.8.0 install legs

Archive `rdc-usb-windows-0.1.8.0.zip`, SHA-256 `1ab5ce67aada0b2b74ea2c28550264906cc9b8c1b1ef38674fc6f2731f2340d1`. Windows commit `476da313b1a55e86b848e7c7d7bb656d24a57c83`. Each leg installed a signed download in an emulator guest, as the next paragraph says; the Result column is the gate verdict of the leg (roadmap task 13.15, 13.17). The raw captures stay with the gate evidence.

The guest legs ran on the first signed cut of this release (SHA-256 `bdeb9fc5f0b2947be04d2093e2061e6495c5f08f2663e7d602b56ad8e3b7ef6d`, Windows commit `e0c358d49`), not on the archive named above, except the legs under "Legs read again on the signed archive" below, which ran on the archive named above. The archive was cut again only to add one line to the readme, the Windows 98 first edition networking limit. Every file of the two cuts was compared: the drivers and executables differ only in their PE link timestamps, checksums and debug-directory timestamps, and in the new x64 signatures (the same certificate, thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`); readme.txt and SHA256.TXT differ as a result. The guest readings therefore stand for the archive above.

| Suite | Leg | Guest Windows | Architecture | Install path | Result | Gate |
|---|---|---|---|---|---|---|
| stress | 98se-xhci | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | 98se-ehci | Windows 98 SE | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | 98se-load | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | FAIL (issue 0002; also INCOMPLETE at issue 0103) | required |
| stress | 98se-load-clean | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | INCOMPLETE (issue 0103) | required |
| stress | xp-xhci | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | xp-ehci | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | xp-ehci-dump | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-verifier | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-inbox | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-load | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| upgrade | 98se-upg | Windows 98 SE | x86 | Candidate Setup over the previous release | FAIL, known gap (issue 0100) | required |
| upgrade | 98se-uas | Windows 98 SE | x86 | Candidate Setup over the previous release | PASS | required |
| upgrade | xp-upg | Windows XP | x86 | Candidate Setup over the previous release | FAIL (issue 0102) | required |
| upgrade | 7x64-uas | Windows 7 | x64 | Candidate Setup over the previous release | PASS | required |
| upgrade | 10x64-restage | Windows 10 | x64 | Candidate Setup over the previous release | PASS | optional |
| upgrade | x98-98se-present | Windows 98 SE | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-98se-late | Windows 98 SE | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-98se-x98gone-late | Windows 98 SE | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-me-present | Windows ME | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-me-late | Windows ME | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-2000-present | Windows 2000 | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-2000-late | Windows 2000 | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-xp-present | Windows XP | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-xp-late | Windows XP | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-7x64-present | Windows 7 | x64 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-7x64-late | Windows 7 | x64 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-7x64-present-nostreams | Windows 7 | x64 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-7x64-present-rbfail | Windows 7 | x64 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-7x64-present-uasredo | Windows 7 | x64 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-10x64-present | Windows 10 | x64 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-10x64-late | Windows 10 | x64 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-2000-single | Windows 2000 | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-2000-single-cut | Windows 2000 | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-2000-single-nologon | Windows 2000 | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-2000-single-setup | Windows 2000 | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-xp-single | Windows XP | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-xp-single-cut | Windows XP | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-xp-single-nologon | Windows XP | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| upgrade | x98-xp-single-setup | Windows XP | x86 | Upgrade over xHCI98 3.6.0.0, bridge leg | PASS | required |
| install | me | Windows ME | x86 | RDCUINST, restart and cold boot on rdcuxhci | KNOWN ISSUE 0002 | required |
| install | me-uas | Windows ME | x86 | RDCUINST, restart and cold boot on rdcuxhci with /uas and a 64 MiB SuperSpeed FAT32 copy | KNOWN ISSUE 0002 | required |
| install | 2000sp4 | Windows 2000 SP4 | x86 | RDCUINST, restart and cold boot on rdcuxhci, guest signing policy Ignore | PASS | required |
| install | 2000sp4-uas | Windows 2000 SP4 | x86 | RDCUINST, restart and cold boot on rdcuxhci, guest signing policy Ignore with /uas and a 64 MiB SuperSpeed FAT32 copy | PASS | required |
| install | xp-x64 | Windows XP Professional x64 Edition SP2 | x64 | RDCUIN64, restart and cold boot on rdcuxhci | PASS | required |
| install | xp-x64-uas | Windows XP Professional x64 Edition SP2 | x64 | RDCUIN64, restart and cold boot on rdcuxhci with /uas and a 64 MiB SuperSpeed FAT32 copy | PASS | required |
| install | vista-x86 | Windows Vista | x86 | RDCUINST, restart and cold boot on rdcuxhci | PASS | required |
| install | 7-x64 | Windows 7 | x64 | RDCUIN64, restart and cold boot on rdcuxhci | PASS | required |
| install | 81-x64 | Windows 8.1 | x64 | RDCUIN64 /xhci, restart and cold boot on rdcuxhci | PASS | required |
| install | 10-x64 | Windows 10 | x64 | RDCUIN64 default (inbox xHCI kept) | PASS | required |
| install | 7-x86 | Windows 7 | x86 | RDCUINST, restart and cold boot on rdcuxhci | PASS | optional |
| install | 10-x86 | Windows 10 | x86 | RDCUINST default (inbox xHCI kept) | PASS | optional |
| install | 98se-uas | Windows 98 SE | x86 | RDCUINST /allclass, cold boot and guarded UAS wizard | PASS | optional |

A leg that passed on a rerun is PASS. These passed on a rerun after the first run failed on the rig: xp-ehci, x98-me-present, x98-me-late, x98-2000-present (rerun).

## Legs read again on the signed archive

These six legs (98se-upg, xp-upg, 98se-load, 98se-load-clean, 2000sp4-uas, xp-x64-uas) were owed or recorded as an exception in the first round. The maintainers approved recording the release with the first four owed; that approval is unchanged, and their current results are recorded below beside it. All six were read again on the archive named at the top (SHA-256 `1ab5ce67aada0b2b74ea2c28550264906cc9b8c1b1ef38674fc6f2731f2340d1`), after the rig faults found in the first round were fixed. The rig ran on guest box 3 (TCG) except one xp-upg run, which ran on this machine with WHPX. Me and me-uas were not run again (known issue 0002, maintainers' decision).

- 98se-upg (upgrade, required): FAIL at `old-drivers-replaced`, the known gap of issue 0100. Setup on Windows 98 and Me keeps the previous release's owned INF for the serial, MIDI and gamepad devices while it swaps the image; the devices work. The installer behaviour is unchanged since 0.1.7.0; the fix comes in the next release.
- xp-upg (upgrade, required): FAIL at `candidate-setup-exit` on the fourth rerun, after three earlier INCOMPLETE rig runs (a local placement without its base, a guest box 3 TCG run whose previous Setup timed out at the probe's 420 s, and a WHPX run in which the previous Setup lost a race with the Found New Hardware wizard). The rig now establishes the previous release (0.1.7.0) and its hand-made MIDI, CDC and gamepad bindings, and Setup then ended with exit 4 where the leg accepts 0 or 3: the previous MIDI package is still used by its device and Setup keeps it and counts it as a step left undone (issue 0102, open for the maintainers). A single reading of the candidate Setup.
- 2000sp4-uas (install, required): PASS, a single reading. The "No Disk" prompt for drive A: no longer appears, because the script probes only ready drives.
- xp-x64-uas (install, required): PASS on a rerun. The first rerun on this archive ended INCOMPLETE because its local placement had no XP base; the rerun on guest box 3 passed with the UTF-16 receipt read (a single passing reading). The exception recorded for the first round no longer applies.
- 98se-load (stress, required): gate verdict FAIL (run 3), INCOMPLETE (runs 1 and 2). The forced-detach receipt is read back (`PULL RECEIPT interrupted`) and the Dirty Data probe SDDIRTY.EXE is staged. Run 1 passed the UAS step (forced removal, replug, post-replug copy) and then stopped at a "Hard Disk is Full" box on the replugged UAS volume, which the rig now answers and whose cause (the interrupted load's file) it now deletes. Run 2 passed the UAS step again and stopped in the Bulk-Only step at a flush with the system message "Error Reading Disk in Drive G:" (issue 0103). Run 3 froze after the forced pull and the judge gave FAIL ("UAS forced removal or recovery did not complete", `uas-load` and `no-freeze` False), the guest ring-0 freeze that issue 0002 describes for an unplug during a write. The leg has not passed.
- 98se-load-clean (stress, required): INCOMPLETE in three runs. In the first two the 30-minute load ended with a black text-mode screen for the whole 480 s that the Tree's Stop a USB device window was awaited, and both ended at "Safely Remove did not complete"; the monitor was blanked (the screenshots kept show it), so the rig was at fault. The third run, with the rig waking the screen by a pointer move, answered the window and Safely Remove completed. The leg then stopped in the Bulk-Only step at the same "Error Reading Disk in Drive G:" message as 98se-load (issue 0103). The earlier note that the previous release fails identically is likely explained by the blanked screen; the previous release was not read again. A real machine ejected cleanly after a 30-minute load.

## Known issue legs

- me and me-uas (install, required): the leg unplugs a USB stick during a large copy on purpose. After the "Disk Write Error" messages Windows Me stopped responding at its "Unsafe Removal of Device" message (the guest clock stood still for over an hour), and the legs were stopped. This is issue 0002, listed in the release notes' known limits ("Unplugging a USB disk while Windows is writing to it can ... leave Windows 98 SE or Windows Me not responding"); it also comes with xHCI98's own driver, and the 0.1.7.0 install gate's Windows Me legs met it. The maintainers chose not to run them again for this release.

## Other readings

| Reading | System | Result |
|---|---|---|
| USB4 and Thunderbolt networking, r84 (ndis3net-rel-nt31-r84, ndis3net-rel-nt35-r84, ndis3net-rel-nt351-r84, ndis3net-rel-nt40-r84), first signed cut, published rdc-winwdm v1.4 host | Windows NT 3.1, 3.5, 3.51, 4.0 | PASS |
| USB4 and Thunderbolt networking, r86 (ndis3net-rel-me-r86, ndis3net-rel-98se-r86), first signed cut | Windows Me, 98 SE | PASS |
| Failed controller start (failstart0180-xp-2, failstart0180-98se-2); a qemu-flavour build of the same source, not the archive | Windows XP, 98 SE | PASS |
| Real machine, by a maintainer: ThinkPad P14s Gen 1, MSSU UAS drive, about 147 MB/s read and write | Windows 98 SE | recorded |
