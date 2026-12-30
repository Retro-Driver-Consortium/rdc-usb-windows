# Release 0.2.3.0: builds, host suites and guest rows

Function drivers rdc-usb-function-drivers 0.2.3.0 at `333708fca78d50da5364fedfbd5c6ad781c2ff07`, core rdc-usb-core 0.2.6.0 at `8695a4d6c54cc54c3123ed33fa9cf67ad5d99dfb`. QEMU guests, one run for each reading unless said otherwise.

## The builds

| Build | Function driver files | Suites of this repository | Full package build |
|---|---|---|---|
| candidate | built from `ef411211ae85c8fcbf9b3fea9ce6160bf835a4f5`, whose `src/` and `scripts/` are those of the release; x64 files unsigned | pass | pass |
| final | as released, x64 files signed | pass | pass |

The core's own host tests passed with the core at this commit in the unsigned rehearsal of the release cut; the two package builds left them out.

The download folder of the two builds, 175 files: 106 are equal byte for byte and 49 more differ only in link times and checksums. The other 20 are the signed x64 function drivers with their catalogs, the nine Setup programs (the digests of those four catalogs), `RDCUMSBT.TXT` (it names the function-driver commit), `RDCUQUAL.EXE` (its build time) and `SHA256.TXT`. So the readings of 32-bit systems with the candidate hold for the final build.

## Update over 0.2.2.0 with a USB CD drive plugged in

Candidate build. The drive was plugged in under 0.2.2.0, which gives it no drive letter; then Setup ran with the drive in, and Windows restarted.

| System | Before | After Setup and a restart | After a second restart |
|---|---|---|---|
| Windows 95 OSR2 | no drive letter | drive F:, a file on the disc read, equal byte for byte | the same |
| Windows 98 SE | no drive letter | drive F:, a file on the disc read, equal byte for byte | the same |

The drive is a new device with the hardware ids `RDCUMS\GenCdRom2` and `RDCUMS\GenCdRom`. The entry that 0.2.2.0 made stays in the registry.

## Release gates

QEMU legs of the gate, on the candidate; rows marked "final" on the final build. Runs that ended early for a rig reason are counted in the last column.

| Suite | Legs | Result | Runs repeated |
|---|---|---|---|
| upgrade over 0.2.2.0 | 98se-upg (candidate and final), 98se-uas, me-upg, xp-upg (final) | 4 PASS | xp-upg, see below |
| upgrade over xHCI98 | Windows 98 SE: 3 (x98-98se-present final), Me: 2, 2000: 7, XP: 6 (x98-xp-single-nologon final) | 18 PASS | x98-98se-present, x98-xp-single-nologon, see below |
| stress | 98se-xhci, 98se-ehci, 98se-load, 98se-load-clean, xp-xhci, xp-ehci, xp-ehci-dump, xp-ehci-verifier, xp-ehci-inbox, xp-load, 98se-uas-stall, me-uas-surprise (final) | 12 PASS | me-uas-surprise, see below |

- **xp-upg.** Three runs, one on the candidate and two on the final build, stopped before Setup changed anything: Windows' New Hardware wizard for the COM port of 0.2.2.0's serial driver was open under the test's own command window, the rig did not see it, and Setup refused to start while Windows was installing (exit 4). Release 0.2.2.0 over itself stopped in the same way. Two more runs on the final build passed: one with the rig unchanged, one with a rig that also looks for the wizard's visible edge.
- **x98-98se-present.** In the first run xHCI98's own tool did not run before Setup; every later check passed.
- **x98-xp-single-nologon.** The row removes the package and starts Windows with nobody logged on, which has to finish the removal. In the first run the start after that, where the test logs on and reads the result, stayed at the logon screen, so nothing could be read. The second run passed: the removal was finished with nobody logged on. Release 0.2.1.0's round had one such run too.
- **me-uas-surprise.** Two runs ended in Windows' known shutdown stall after the first install (issue [0074](../issues/0074-me-post-install-power-off-hang.md)); the copy passed and nothing froze in both.

## Devices with the core at 0.2.6.0

Read with a build of this repository at `96a1ec7e85e93888aff4fa571208b30f00eb23f1`, which has the same core and function-driver commit `6717354a146b3a97282e37b55910d39593b2ecbe`.

| System | Read | Result |
|---|---|---|
| Windows 95 OSR2 | stick on xHCI and EHCI, UAS disk on xHCI, keyboard on xHCI | pass |
| Windows 95 OSR2 | USB sound, played and recorded, plugged in again, after a restart: USB Audio 1.0 on xHCI and UHCI, 2.0 on EHCI | pass |
| Windows NT 4.0 | stick, UAS disk and keyboard on xHCI: found, used, pulled and put back, after a restart | pass; the UAS disk and keyboard rows in a second run, the first was typed before the logon box was there |
| Windows NT 4.0 | USB sound and MIDI, played and recorded, unplugged while playing, after a restart: USB Audio 1.0 on UHCI and xHCI, 2.0 on EHCI | pass; UHCI and xHCI in a second run, see below |
| Windows XP SP3 | standby with a stick on EHCI, UHCI and OHCI | pass |
| Windows 98 SE | copies to sticks on xHCI and EHCI, a stick pulled during a write | the copies pass; the pull ends in a blue screen (exception 0E at 0028:C003C316), the known limit of the release notes |

Windows NT 4.0, sound: in the first UHCI run the end mark of one start came back empty, and in the first xHCI run the host's recording had grown by less than the test asks for in the last tenth of a second before the unplug. Every play and record check passed in both runs. The longest hole in the sound was 0.02 s, on xHCI.

## Windows 98 SE, EHCI stress row, run again and again

One run with the core at 0.2.6.0 stood still for 40.6 s at the third time the stick was plugged in, then went on by itself. The PC under the emulator was very busy at that time. All runs:

| Build | Pass | Stood still and went on | Shutdown did not finish |
|---|---:|---:|---:|
| core 0.2.6.0 (`96a1ec7e` and the candidate) | 3 | 1 | 1 |
| core 0.2.3.0 (`4096036d`) | 2 | 0 | 1 |

The cause of the standstill is not known. It was not seen again.
