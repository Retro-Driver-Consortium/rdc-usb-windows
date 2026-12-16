# Release 0.1.8.0 install legs

Archive `rdc-usb-windows-0.1.8.0.zip`, SHA-256 `1ab5ce67aada0b2b74ea2c28550264906cc9b8c1b1ef38674fc6f2731f2340d1`. Windows commit `476da313b1a55e86b848e7c7d7bb656d24a57c83`. Each leg installed a signed download in an emulator guest, as the next paragraph says; the Result column is the gate verdict of the leg (roadmap task 13.15, 13.17). The raw captures stay with the gate evidence.

The guest legs ran on the first signed cut of this release (SHA-256 `bdeb9fc5f0b2947be04d2093e2061e6495c5f08f2663e7d602b56ad8e3b7ef6d`, Windows commit `e0c358d49`), not on the archive named above. The archive was cut again only to add one line to the readme, the Windows 98 first edition networking limit. Every file of the two cuts was compared: the drivers and executables differ only in their PE link timestamps, checksums and debug-directory timestamps, and in the new x64 signatures (the same certificate, thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`); readme.txt and SHA256.TXT differ as a result. The guest readings therefore stand for the archive above.

| Suite | Leg | Guest Windows | Architecture | Install path | Result | Gate |
|---|---|---|---|---|---|---|
| stress | 98se-xhci | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | 98se-ehci | Windows 98 SE | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | 98se-load | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | OWED | required |
| stress | 98se-load-clean | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | OWED | required |
| stress | xp-xhci | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | xp-ehci | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | xp-ehci-dump | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-verifier | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-inbox | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-load | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| upgrade | 98se-upg | Windows 98 SE | x86 | Candidate Setup over the previous release | OWED | required |
| upgrade | 98se-uas | Windows 98 SE | x86 | Candidate Setup over the previous release | PASS | required |
| upgrade | xp-upg | Windows XP | x86 | Candidate Setup over the previous release | OWED | required |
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
| install | 2000sp4-uas | Windows 2000 SP4 | x86 | RDCUINST, restart and cold boot on rdcuxhci, guest signing policy Ignore with /uas and a 64 MiB SuperSpeed FAT32 copy | OWED | required |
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

## Owed legs

These legs are owed, not passed: 98se-upg, xp-upg, 98se-load, 98se-load-clean. The maintainers approved recording the release with them owed.

- 98se-upg (required): Setup on Windows 98 and Me keeps the previous release's owned INF for the serial, MIDI and gamepad devices while it swaps the image. The devices work. The installer behaviour is unchanged since 0.1.7.0; the fix comes in the next release.
- xp-upg (required): rig premise defect. The previous release's MIDI bind recipe ends before shutdown, as in 0.1.7.0, so the leg does not establish the previous binding it is to replace.
- 98se-load (required): rig check gap. The forced-detach receipt (PULL.DON) is not read back and SDDIRTY.EXE is not staged. The load itself passed: after the pull, I/O failed as it should, with no verify mismatch and the guest alive.

- 98se-load-clean (required): rig defect with the 30-minute load. The Tree's Stop a USB device window does not appear within the rig's 480 s limit, and both 0.1.8.0 runs (the first and the rerun) ended INCOMPLETE at "RIG STORAGE UAS Safely Remove did not complete". The previous release fails identically on the same rig (job cmp0170-98se-load-clean). On a maintainer's real machine (ThinkPad P14s Gen 1, Windows 98 SE, UAS SSD), CrystalDiskMark ran for about 30 minutes and the SSD was then ejected cleanly. It is not a 0.1.8.0 change.

## Exception

- xp-x64-uas (install, required): PASS in the product, recorded as an exception. The guest wrote `R CHECK uas-copy PASS 67108864` as UTF-16, which the host parser does not read, so the rig scored the leg failed. All other checks passed in both runs.

## Known issue legs

- me and me-uas (install, required): the leg unplugs a USB stick during a large copy on purpose. After the "Disk Write Error" messages Windows Me stopped responding at its "Unsafe Removal of Device" message (the guest clock stood still for over an hour), and the legs were stopped. This is issue 0002, listed in the release notes' known limits ("Unplugging a USB disk while Windows is writing to it can ... leave Windows 98 SE or Windows Me not responding"); it also comes with xHCI98's own driver, and the 0.1.7.0 install gate's Windows Me legs met it. The maintainers chose not to run them again for this release.

- 2000sp4-uas (install, required): owed, rig defect. During the Found New Hardware wizard for the UAS device the rig's script raised a "No Disk" message for drive A: and the leg waited on it until it was stopped. The leg is new in this release cycle and its only earlier run also timed out.

## Other readings

| Reading | System | Result |
|---|---|---|
| USB4 and Thunderbolt networking, r84 (ndis3net-rel-nt31-r84, ndis3net-rel-nt35-r84, ndis3net-rel-nt351-r84, ndis3net-rel-nt40-r84), first signed cut, published rdc-winwdm v1.4 host | Windows NT 3.1, 3.5, 3.51, 4.0 | PASS |
| USB4 and Thunderbolt networking, r86 (ndis3net-rel-me-r86, ndis3net-rel-98se-r86), first signed cut | Windows Me, 98 SE | PASS |
| Failed controller start (failstart0180-xp-2, failstart0180-98se-2); a qemu-flavour build of the same source, not the archive | Windows XP, 98 SE | PASS |
| Real machine, by a maintainer: ThinkPad P14s Gen 1, MSSU UAS drive, about 147 MB/s read and write | Windows 98 SE | recorded |
