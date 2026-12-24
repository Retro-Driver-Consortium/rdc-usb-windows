# Release 0.2.1.0 install legs

Archive `rdc-usb-windows-0.2.1.0.zip`, SHA-256 `2d5a04aff19da561b5ea1873958719b2061878ac086a9c145063ec5e524d72ea`. Windows commit `bac588f91215486d120b1ce9c231df546e00a64f`. Each leg installed this signed archive in an emulator guest; the Result column is the gate verdict of the leg (roadmap task 13.15, 13.17). The raw captures stay with the gate evidence (first round `gates1`, reruns `gates2` and `gates3` with a letter).

The release cut stopped after signing because its report file was held open by a reader; the remaining steps were run with the same tool. The cut's step that records gates cannot judge this tree's suites (it calls their `judge` without the `--candidate` they require), so this record was written from the leg results.

| Suite | Leg | Guest Windows | Architecture | Install path | Result | Gate |
|---|---|---|---|---|---|---|
| stress | 98se-xhci | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | FAIL once, PASS in three further runs (see below) | required |
| stress | 98se-ehci | Windows 98 SE | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | 98se-load | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | 98se-load-clean | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | xp-xhci | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | xp-ehci | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | required |
| stress | xp-ehci-dump | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-verifier | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-ehci-inbox | Windows XP | x86 | Fresh Setup, ehci controller, stress rig | PASS | optional |
| stress | xp-load | Windows XP | x86 | Fresh Setup, xhci controller, stress rig | PASS | required |
| stress | me-uas-surprise | Windows ME | x86 | Fresh Setup, xhci controller, stress rig | PASS | optional |
| stress | xp-ehci-inbox-uas | Windows XP | x86 | Fresh Setup, Windows' own usbehci, stress rig | PASS on a rerun (see below) | optional |
| stress | 98se-uas-stall | Windows 98 SE | x86 | Fresh Setup, xhci controller, stress rig | PASS on a rerun (see below) | optional |
| upgrade | 98se-upg | Windows 98 SE | x86 | Candidate Setup over the previous release | PASS | required |
| upgrade | 98se-uas | Windows 98 SE | x86 | Candidate Setup over the previous release | PASS | required |
| upgrade | xp-upg | Windows XP | x86 | Candidate Setup over the previous release | PASS on a rerun (see below) | required |
| upgrade | 7x64-uas | Windows 7 | x64 | Candidate Setup over the previous release | PASS | required |
| upgrade | 10x64-restage | Windows 10 | x64 | Candidate Setup over the previous release | PASS | optional |
| upgrade | x98-98se-present | Windows 98 SE | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-98se-late | Windows 98 SE | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-98se-x98gone-late | Windows 98 SE | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-me-present | Windows ME | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-me-late | Windows ME | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-2000-present | Windows 2000 | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-2000-late | Windows 2000 | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-xp-present | Windows XP | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-xp-late | Windows XP | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-7x64-present | Windows 7 | x64 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-7x64-late | Windows 7 | x64 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-7x64-present-nostreams | Windows 7 | x64 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-7x64-present-rbfail | Windows 7 | x64 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-7x64-present-uasredo | Windows 7 | x64 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-10x64-present | Windows 10 | x64 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-10x64-late | Windows 10 | x64 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-2000-single | Windows 2000 | x86 | Upgrade over xHCI98, bridge leg | PASS on a rerun (see below) | required |
| upgrade | x98-2000-single-cut | Windows 2000 | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-2000-single-nologon | Windows 2000 | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-2000-single-setup | Windows 2000 | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-xp-single | Windows XP | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-xp-single-cut | Windows XP | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| upgrade | x98-xp-single-nologon | Windows XP | x86 | Upgrade over xHCI98, bridge leg | PASS on a rerun (see below) | required |
| upgrade | x98-xp-single-setup | Windows XP | x86 | Upgrade over xHCI98, bridge leg | PASS | required |
| install | me | Windows ME | x86 | Fresh Setup | PASS | required |
| install | me-uas | Windows ME | x86 | Fresh Setup | Not passed when the release was recorded, by maintainer decision; PASS in three runs that ended afterwards (see below) | required |
| install | 2000sp4 | Windows 2000 | x86 | Fresh Setup | PASS | required |
| install | 2000sp4-uas | Windows 2000 | x86 | Fresh Setup | PASS | required |
| install | xp-x64 | Windows XP | x64 | Fresh Setup | PASS | required |
| install | xp-x64-uas | Windows XP | x64 | Fresh Setup | PASS | required |
| install | vista-x86 | Windows Vista | x86 | Fresh Setup | PASS | required |
| install | 7-x64 | Windows 7 | x64 | Fresh Setup | PASS | required |
| install | 81-x64 | Windows 8.1 | x64 | Fresh Setup | PASS | required |
| install | 10-x64 | Windows 10 | x64 | Fresh Setup | PASS | required |
| install | 7-x86 | Windows 7 | x86 | Fresh Setup | PASS | optional |
| install | 10-x86 | Windows 10 | x86 | Fresh Setup | PASS | optional |
| install | 98se-uas | Windows 98 SE | x86 | Fresh Setup | PASS | optional |

## Windows 95 serial legs

| Windows 95 leg | RTM | OSR2 |
|---|---|---|
| abc: Fresh Setup, adapter plugged, replugged, Uninstall | PASS | PASS |
| d: Upgrade over 0.1.9.0 | PASS | PASS |
| ef: Upgrade with rdc-winwdm 1.5 then 1.6 | PASS | FAIL once, PASS in two further runs (issue 0115) |
| g: Fresh Setup with a USB stick | PASS | PASS |

## Exceptions and reruns

- **me-uas (install, required): not passed on this archive when 0.2.1.0 was recorded. The maintainers released it without a pass; three runs that ended afterwards all passed.** `gates1`: Windows ME stopped during shutdown while the rig prepared the guest, before this package's Setup ran. `gates2`: after Setup had ended with exit 3, the first start stopped at the desktop with a busy pointer and the guest clock stood still; the cause is not established (one register sample in the BIOS, no driver log). `gates3g`: Setup, the keyboard, mouse and stick checks, disable, enable, remove and rescan passed; after the stick was unplugged during the large copy and a series of disk error messages, Windows ME ended in a fatal exception 0E in `IOS(01) + 186E` ([issue 0076](../issues/0076-me-unsafe-removal-hang-pull-during-copy.md), by symptom). `gates3h` stayed at a black screen after the same stretch of the leg. The leg's required checks were passed by other legs of this round on Windows ME: `me` (Setup's exit, binding after a cold start, inventory, keyboard, stick read-back), the stress leg `me-uas-surprise` (the UAS copy, live detach, no freeze, clean shutdown) and `x98-me-present` and `-late` (UAS binding and read-write after an upgrade over xHCI98). When the release was recorded, not read in one passing run: a fresh install with a UAS disk attached through the later cold start and port move. `gates3m`, `gates3n` and `gates3o`, which ended after that record, ran the leg again on the same archive (SHA-256 above), and each passed its six checks: Setup's exit, binding after a cold start, inventory, keyboard, stick read-back and the UAS copy. In each, the stick was unplugged during the large copy and the run went on to its end. These are emulator readings. They do not remove the earlier runs or say why those did not pass, and issue 0076 stays open.
- **98se-uas-stall and me-uas-surprise (stress).** The first round did not run them to a verdict on the machine it chose; both passed on a rerun.
- **98se-xhci (stress).** In `gates1` Windows 98 SE hung during the shutdown after the install, in a start that showed no USB controller and loaded no driver of this package. Three further runs on this archive and two on 0.2.0.0 ran to the end.
- **xp-ehci-inbox-uas (stress, optional).** In `gates1` it failed in the way it did on 0.1.9.0, with Windows' own `usbehci.sys` and a disk pulled during a write; the rerun passed.
- **xp-upg (upgrade, required): PASS on a rerun.** `gates1` had no seed image (a rig input, since restored from an earlier stage with the recorded SHA-256). The runs after it failed on windows of Windows XP that the rig did not answer: in two, Setup found the Found New Hardware window still open, changed nothing and ended with exit 4, the wizard already there before 0.2.1.0's Setup ran; in others a signing prompt or the wizard stayed behind the command window or behind the Explorer window that AutoPlay opened for the USB stick, and the step ran out of time. For one of these (`gates3f`, in the step with this archive) Setup's log is not kept, and the cause is read from the screen. The rig now answers the wizard only when its Next button is drawn, brings a hidden or waiting window forward, and switches AutoPlay off in the guest (`tests/guests/upgrade/wizard.py`, `run_leg.py`). With these changes the leg passed all five checks: 0.2.0.0 installed, this archive's Setup exit, old drivers replaced, devices working after and no leftover bindings. The archive is unchanged.
- **x98-2000-single (upgrade).** In `gates1` the rig's helper in the guest failed before Setup ran; the rerun passed.
- **x98-xp-single-nologon (upgrade).** In `gates1` Windows XP came to the Welcome screen with nobody logged on, so the rig's helper never started and the journal was never read. The disk of that run is lost and the cause is not proven. The rerun passed all 11 checks.
- **Seed images.** Five upgrade seed images (98 FE, 98 SE, Windows ME, 2000 and XP) had gone missing from the staging source and were restored from an earlier stage, each matching its recorded SHA-256.

## Windows 95

Windows 95 OSR2 with a USB serial adapter plugged in can stop during start-up: [issue 0115](../issues/0115-w95-osr2-start-stops-serial-adapter-plugged.md). It happened in the `ef` leg of the release and in restart loops, with released 0.2.0.0 as well as with this archive. Some restart loops also stopped at shutdown, with rdc-winwdm before and after its fix; by symptom that is an rdc-winwdm issue of its own (its issue 0004), whose cause is not known.

## Other readings

- Windows ME, install with an unplug during a copy, on an earlier package of this release: of three later runs of that leg, two passed with no fault and one hung at the desktop of its first start, the guest clock stopped, before any unplug. Released 0.2.0.0 did the same in one of three runs ([function-driver-pin-db1a4ad4.md](function-driver-pin-db1a4ad4.md)).
