# Release 0.2.2.0 install legs and release readings

Archive `rdc-usb-windows-0.2.2.0.zip`, SHA-256 `8d85911bd5400543992994f5f28c2b459d4be1810d68de456f05515e62221610`. Windows commit `aeb6a7a7ce624f3d202e82ac23244b1eadb6e4df`. Every reading below of 0.2.2.0 installed this signed archive in an emulator guest; the comparison readings named 0.2.1.0 installed that release's signed archive (SHA-256 `2d5a04aff19da561b5ea1873958719b2061878ac086a9c145063ec5e524d72ea`). The raw captures stay with the run records.

## Release gates

| Suite | Legs | Result |
|---|---|---|
| install | 13 | 13 PASS |
| upgrade over the previous release | 98se-upg, 98se-uas, xp-upg, 7x64-uas, 10x64-restage | 5 PASS |
| upgrade over xHCI98 | 24 | 24 PASS after reruns, see below |
| stress | 98se-ehci, 98se-load, 98se-load-clean, xp-xhci, xp-ehci, xp-ehci-dump, xp-ehci-verifier, xp-ehci-inbox, xp-ehci-inbox-uas, xp-load | PASS in the first round |
| stress | me-uas-surprise, 98se-uas-stall | PASS in the second round |
| stress | 98se-xhci | INCOMPLETE in the first round: the plug stall below. The further runs are in their own section |

Reruns of the legs over xHCI98: all 24 failed in the first round because the test fixtures had been deleted; with a restored copy 22 passed in the second. `x98-2000-single-nologon` passed in the third. `x98-me-present` failed once before Setup (the xHCI98 tool did not run), once at a shutdown that did not end (issue [0074](../issues/README.md)), and passed on the next run. The fixtures used have SHA-256 `e93495b2...` (uas.img), `850cb976...` (bot.img), `3bcaac3f...` (evidence.img) and `0118db14...` (win98/usbd.sys).

## The unexplained plug stall (Windows 98 SE, xHCI)

In one run of the first round the system stopped just after the first USB stick was plugged in: the screen and the clock stood still. No memory image was taken. The cause is not known. It was not seen again in the runs below. It and the stuck start of the USB Tree test are in issue [0120](../issues/0120-98se-stuck-tree-start-and-plug-freeze.md). The maintainer released 0.2.2.0 with the plug stall as a known limit.

## Further 98se-xhci runs

The full leg, run again and again on the signed downloads. A run counts as PASS only with all nine checks. No run froze.

| Result | 0.2.2.0 | 0.2.1.0 |
|---|---:|---:|
| PASS | 41 | 13 |
| Stuck at starting the USB Tree test | 3 | 1 |
| Shutdown did not finish | 3 | 2 |

- **Stuck at starting the USB Tree test.** The test's helper asked for the second USB Tree step, and the helper attempted to launch the test program and there was no output; the helper's heartbeat went on until the time limit. Cause not known. In the one case captured while stuck (0.2.2.0) the desktop was normal, the processor idle and the clock running. In three cases the screen was black at the time limit; why is not established.
- **Shutdown did not finish.** 0.2.2.0: three runs looping in Windows' own virtual machine manager, the known shutdown stall, with one register sample outside the band the rig accepts. 0.2.1.0: one of the same kind at the shutdown after the install, and one looping in BIOS code in virtual 8086 mode.

Earlier runs of the same leg, outside this count: 9 with 0.2.2.0 (8 PASS, 1 the known shutdown stall, which the rig accepts) and 3 with 0.2.1.0 (3 PASS).

## Windows 95

Windows 95 first release and OSR2 legs passed, with these exceptions. On OSR2 with rdc-winwdm 1.6, 2 of 8 runs of one leg hung at shutdown with 0.2.2.0 and none of 3 with 0.2.1.0; with rdc-winwdm 1.7, 1 of 2 runs hung. The memory of the 1.7 case shows rdc-winwdm's issue 0004 (a Windows 95 shutdown deadlock); the 1.6 cases have the same screen and log and are counted as that known issue, cause not established. With rdc-winwdm 1.8 both pairing runs passed.

A New Hardware box for the root hub that seemed not to come on the first release was the test rig's own window covering it; recorded screens show the box on the taskbar.

## Windows NT 3.1 to 4.0

The NT 3.51 run that followed the published guides alone passed on NTFS: Setup, a USB stick and USB audio with no `HOSTCTL` command. The pad pairing readings with rdc-winwdm 1.6 could not be taken (no logon with a USB keyboard in that rig); with 1.7 they passed except the control power-off, which the rig does not count.

## Read after the release files were signed

- Windows 95: `SETUP.EXE /uninstall` from the unzipped package removed the drivers, INF files and the port driver; Windows started normally after the restart.
- Windows NT 3.51: the same, with rdc-winwdm 1.8; no `rdcu*`, `usbd.sys` or `hidclass.sys` left in `System32\drivers`.
- Windows 95: `INSTALL.BAT /console` asks about Thunderbolt and USB4 and about USB audio and MIDI.

Package text found wrong or cut off is in issue [0119](../issues/0119-package-texts-0220.md).

## Emulator builds

The 98se-xhci legs used the `qhub2` QEMU build (SHA-256 starting `36b7c34d`); the Windows 95 legs QEMU 11.1.0 (`dbbf7242`); the guide and uninstall runs the `rdc-models2` build (`652620d0`).
