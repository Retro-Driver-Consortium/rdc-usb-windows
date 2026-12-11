# Release 0.1.7.0 install legs

Archive `rdc-usb-windows-0.1.7.0.zip`, SHA-256 `6699286970bfd72fdb74e604d097e97c54f25083e44cd76862e2bbb4c525804a`. Windows commit `68809ac192d7f340d9d5bd011fdef81fe1c7e35b`. Each leg installed this signed download in an emulator guest; the Result column is the gate verdict of the leg (roadmap task 13.15, 13.17). The raw captures stay with the gate evidence.

| Suite | Leg | Guest Windows | Architecture | Install path | Result | Gate |
|---|---|---|---|---|---|---|
| stress | 98se-xhci | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | 98se-ehci | Windows 98 SE | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | 98se-load-clean | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | xp-xhci | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | xp-ehci | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | xp-ehci-dump | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-verifier | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-inbox | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-load | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | optional |
| upgrade | 98se-upg | Windows 98 SE | x86 | Candidate Setup over the previous release | OWED | required |
| upgrade | 98se-uas | Windows 98 SE | x86 | Candidate Setup over the previous release | OWED | required |
| upgrade | xp-upg | Windows XP | x86 | Candidate Setup over the previous release | OWED | required |
| upgrade | 7x64-uas | Windows 7 | x64 | Candidate Setup over the previous release | OWED | required |
| upgrade | 10x64-restage | Windows 10 | x64 | Candidate Setup over the previous release | PASS | required |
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
| install | me | Windows ME | x86 | RDCUINST, restart and cold boot on rdcuxhci | PASS | required |
| install | 2000sp4 | Windows 2000 SP4 | x86 | RDCUINST, restart and cold boot on rdcuxhci, guest signing policy Ignore | PASS | required |
| install | xp-x64 | Windows XP Professional x64 Edition SP2 | x64 | RDCUIN64, restart and cold boot on rdcuxhci | PASS | required |
| install | vista-x86 | Windows Vista | x86 | RDCUINST, restart and cold boot on rdcuxhci | PASS | required |
| install | 7-x64 | Windows 7 | x64 | RDCUIN64, restart and cold boot on rdcuxhci | PASS | required |
| install | 81-x64 | Windows 8.1 | x64 | RDCUIN64 /xhci, restart and cold boot on rdcuxhci | PASS | required |
| install | 10-x64 | Windows 10 | x64 | RDCUIN64 default (inbox xHCI kept) | PASS | required |
| install | 7-x86 | Windows 7 | x86 | RDCUINST, restart and cold boot on rdcuxhci | PASS | optional |
| install | 10-x86 | Windows 10 | x86 | RDCUINST default (inbox xHCI kept) | PASS | optional |
| install | 98se-uas | Windows 98 SE | x86 | RDCUINST /allclass, cold boot and guarded UAS wizard | PASS | optional |

## Owed legs

These upgrade legs are owed, not passed: 98se-upg, 98se-uas, xp-upg, 7x64-uas. Each ended INCOMPLETE and none read the product. Reason: rig defect: the previous-release install premise and binding identity were not established by the rig (CAND.LOG missing or no previous binding identity); the legs did not read the product and are neither PASS nor FAIL. The maintainers approved recording the release with them owed (maintainers: "Record with these 4 owed").
