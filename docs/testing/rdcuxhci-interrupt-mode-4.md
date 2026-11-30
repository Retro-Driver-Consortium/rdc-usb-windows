# rdcuxhci.sys with interrupt mode 4 back: Windows 2000, XP, 7 x64 and 98 SE in QEMU

The test build of `rdcuxhci.sys` with interrupt mode 4 restored as xHCI98 3.6.0.0 has it (design record 0009): `RdcUsbInterruptMode` `0` (the default, as the INF writes it) and `4`, and `4` with `RdcUsbMsiStrategy` `1` beside a second device on the controller's line, on Windows 2000 SP4 and XP SP3; the default on Windows 7 SP1 x64 and 98 SE, where mode 4 does not apply. **Every reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG, on `qemu-xhci`; each row is a single reading unless a repeat is stated. Nothing here was read on a real machine.

## Answer

1. **XP SP3, mode 4, strategy 0: a message connected at every cold start after the install, and the devices worked on it.** The driver's start record (the test build's `M86 S` line on port 0xE9: mode 4, delivery 4, reason 21, `XHCI_POLL_R_FORCED_MSG4`, "4, connected", status 0) at the start after the install's restart and at the start after the next restart, in both readings (two readings, both alike). On it: the USB keyboard typed its token, the tablet moved the pointer, the stick at SuperSpeed and then at High Speed took a 1 MiB file, compared in the guest and read back on the host with the source's SHA-256; the restart; the uninstall (`remove`) left what the default leaves.
2. **XP SP3, mode 4: the start that follows the install is refused**, in both readings: reason 26, `XHCI_POLL_R_MSG4_REFUSED` (the connect), start status `C0000182`, the controller problem 10 until the restart; msi4nt's connect status 5, `MSGIRQ_STATUS_UNSUPPORTED`, in the refusal record `RdcUsbMode4Refusal` (read in full in the second reading). The next cold start connected (1) and rewrote the record as cleared. Why the library answers 5 at the start in the running system and not at boot was not separated.
3. **Windows 2000 SP4, mode 4: refused at every start, no fallback.** The start after the install as on XP (reason 26, connect status 5); every cold start after it reason 34, `XHCI_POLL_R_MSG4_CLAIM_REFUSED`, with the claim's status 3, `MSGIRQ_STATUS_HAL_UNSUPPORTED`: the base image runs the Standard PC HAL with the APIC off, and msi4nt needs an APIC-mode HAL (design record 0009, section 9). The controller stayed at problem 10, no device was served, the record held each refusal. Expected; a connection on 2000 needs an image with an APIC HAL, not read.
4. **XP SP3, mode 4 with strategy 1, a second device on the line: refused by the veto.** An RTL8139 network card (QEMU `rtl8139` at slot 7, the same PCI interrupt link as the controller at slot 3; Windows installed its own driver for it) beside the controller: the start after the install reason 26 as above; every cold start after it reason 25, `XHCI_POLL_R_MSG4_SHARED`, problem 10, the record holding the refusal with strategy 1. Which step of the veto found the card (the resource map or the walk of the PCI functions) was not read.
5. **The default is unchanged where read**: XP SP3 and 2000 SP4 with the line (delivery 1, reason 1), 7 SP1 x64 with a message by Windows (delivery 4, reason 10, `XHCI_POLL_R_AUTO_MESSAGE`), 98 SE with the line (delivery 1, reason 1); every device read worked on each, and no line of any start's trace named an error with a value other than zero.

## Again with msi4nt's later header (roadmap question 94)

After the maintainers chose msi4nt's `main` (question 94), `src/wdm/msi4nt.h` became msi4nt's header at its commit `31b6f7a65a69cc0de04620bef5ee33305bcdf368` (design record 0009, section 4), the calling code unchanged. The readings 1 to 4 above were made again with it, once each, with the same scripts, guests and variant INFs: XP SP3 strategy 0, XP SP3 strategy 1 beside the RTL8139, and 2000 SP4.

**Nothing read changed against the readings with xHCI98's copy.** XP SP3, strategy 0: the start after the install refused (reason 26, connect status 5), every cold start after it a message (delivery 4, reason 21, status 0) with the record rewritten as cleared; the keyboard's token, the mouse (8,728 pixels) and the tablet, the stick at SuperSpeed and High Speed with the files read back equal on the host; the restart; the uninstall. XP SP3, strategy 1 with the RTL8139 on the line: reason 26, then reason 25 at every cold start, problem 10. 2000 SP4: reason 26, then reason 34 with the claim's status 3 at every cold start, problem 10. No start's trace held a line naming an error with a value other than zero. The new status 15 (`MSGIRQ_STATUS_NO_THREAD`) did not appear in any record; the re-arm's new check of the route was not reached, since no reading resumed from D3 (hibernation is not read).

| | |
|---|---|
| Source | `wt/mode4` at `6387ff2` (the header taken at msi4nt `31b6f7a`), rdc-usb-core at `fdc97bdcba3fe4500d354361dd5d56aad4db9045` |
| Images, SHA-256 | `rdcuxhci.sys` x86 qemu `32caf0f6a703b0e16a30278fa1a1190db2da8aac6ee92a77a393aa210863192f` (598,749 bytes); `rdcuhlpr.sys` x86 qemu `92d612e90211803e7a7ef9908f8b202e7e13cf9c77420f6b3f0e579fd5d76d05`; the INFs as above (`1c4bd8a5...` with `4`, `09872288...` with strategy `1` too) |

**After the merge of `dev` (rdc-usb-core pin `89881157a776eccbed19fb650da6a9d0164028a3`)**, XP SP3 strategy 0 was read once more on the merged image (`rdcuxhci.sys` x86 qemu `2e1b37892bda84027ecdf0b382e7c2d7a2a8aa5b96339cf37bed457d576e59ff`, 598,749 bytes): the same in every check: the start after the install refused (reason 26, connect status 5), the cold starts after it a message (delivery 4, reason 21), the keyboard's token, the mouse and tablet, both sticks with the files read back equal, the restart and the uninstall; no error line in any start's trace.

## With msi4nt 1.0.0 (roadmap question 270)

The current header, `src/wdm/msi4nt.h`, is pinned to published msi4nt 1.0.0 commit `9cf07c86a61efe3e4380369954021089bed6934b` (roadmap question 1890).

At question 270, the header was from commit `af85d62f088068d7243be8e2bae7c1c44f6a105e` (design record 0009, section 4, "Stepped to msi4nt 1.0.0"). The readings below were made with the earlier build of 1.0.0, commit `24882c918b34ec237cc89a49877bfd1f9bd716c6`, whose header differs from this one by the kernel-version floor (design record 0009, section 4) and its dates; they have not been made again with this header, and the floor is not visible on the Windows 2000 and XP guests the readings use, which answer 5 or more. With this driver's macros the code the earlier build compiles to is that of `31b6f7a` but for two declarations split from their first assignment, and the calling code is unchanged; the images differ (x86 qemu 606,161 bytes against 606,167 at the same source with the header at `31b6f7a`, amd64 qemu 1,100,800 against 1,100,288). The readings above were made again with it, as listed below, on the test build of the branch that carries the header, with the same scripts and guests (`tests/guests/rdcu-nt`, `run_rdcu.py`, the images of "What was read") and variant INFs made the same way (the build's INF with `RdcUsbInterruptMode` written `4` in both registry sections, and `RdcUsbMsiStrategy` `1` too for the strategy reading). **Every reading is an emulator reading, single unless stated; the readings of the header's two states (`31b6f7a` and 1.0.0) agree, none differs.**

| | |
|---|---|
| Source | `wt/msi4nt100` at `8b8ac5c`, rdc-usb-core at the commit `src/wdm/core.commit` names (`c79c482b7e62ec09f6f0bb772b1e138068ddba9d`), the build of `scripts/build-wdm.ps1` as it stood in `out\wdm` |
| Images, SHA-256 | `rdcuxhci.sys` x86 qemu `b29cde01f221ee23c073795a26e72094a300558fe8d5662dcd6bdec128244f0e` (606,161 bytes); `rdcuhlpr.sys` x86 qemu `e0bac6a1a12c14c5bb65c2ac4460aaf49d0ae7700207eea294cc5c2d70ec462b`; INFs `b5c5e78c09eb8ae548066acd82b1f578c25bb4ece96b70a6ef2c932ec769cad1` (as built, the default), `7f39d63e6fee56fdc6df6b7d1bed986b15f58cf383435f55f47608aa5bfd192c` (mode 4), `8b0ec6aecfb6ef27c201d902091b411db5434d1814b1bc49eb3b067fb6f75411` (mode 4, strategy 1) |
| Guests | The XP SP3 and 2000 SP4 images of "What was read", through qcow2 overlays; their sizes and modification times the same after the readings as before |

| Reading | Start after install | Cold starts after | Devices, restart, uninstall |
|---|---|---|---|
| 1 and 2: XP SP3, mode 4, strategy 0 (two readings, a third with the refusal record read in full) | refused: delivery 4, reason 26, status `C0000182`, problem 10; the record `RdcUsbMode4Refusal` (read in full in the third reading): state refused, connect status 5 | message: delivery 4, reason 21, status 0, problem 0; the record cleared | keyboard token typed, mouse (8,728 pixels), tablet (591), stick at SuperSpeed and at High Speed: the files read back on the host equal to the source's SHA-256, in all three readings; the restart: message again; the uninstall: problem 28 after it |
| 3: 2000 SP4, Standard PC HAL, mode 4 | refused: reason 26 | refused: reason 34 (the claim refused), status `C0000182`, problem 10, at both cold starts | no controller: no stick written; the restart refused again; the uninstall |
| 4: XP SP3, mode 4, strategy 1, RTL8139 on the line (QEMU `-device rtl8139,addr=0x7`) | refused: reason 26 | refused: reason 25 (the veto), problem 10, at both cold starts | no controller: no device served, the keyboard's token not seen; the restart refused again; the uninstall |
| 5: XP SP3, default | line: delivery 1, reason 1, status 0 | the same at both | keyboard, mouse, tablet, stick at both speeds, the files read back equal; the restart; the uninstall |

No start's trace held a line naming an error, failure, refusal or loss with a value other than zero, in any reading. On 2000 the claim's status (3 in the earlier reading) was not read again: that run used a copy of the device tool that printed a binary value's type and length only, so the record's words were not shown; the reason, 34, is the claim's refusal as before. The same copy had no `svcdel` and `delfile`, so phase 4's removal of the service and the image did not happen in the first five runs (the default's included, which agree with each other); the third XP reading, with the tool as committed, read the image absent and the service not opened at the end. The mouse moved the screen by 8,728 pixels in every XP mode-4 reading, as in the second earlier reading (the first earlier one read 0).

What the header's change does not touch, as written before the readings: the library is initialised only at the first start in mode 4 (`rdcu_hcd_msgnt.c`, `hcdMsgNtLibrary`; `rdcu_hcd_entry.c`, before `HcdMsg4Init`), so no code of it runs under the default on any system; 7 SP1 x64 and 98 SE were not read again for the header. Which of msi4nt's paths delivered on XP (the claimed IRQ, MSI or MSI-X) and why the start after the install is refused were not read, as before.

The earlier list of readings to make, kept as what each reading is:

- Reading 1 and 2: XP SP3, mode 4, strategy 0: the start after the install (refused, reason 26, connect status 5, in the record), the cold starts after it (a message, delivery 4, reason 21, the record cleared), the devices with the files read back equal, the restart, the uninstall.
- Reading 3: Windows 2000 SP4, Standard PC HAL, mode 4: reason 26, then reason 34 with the claim's status 3 at every cold start.
- Reading 4: XP SP3, mode 4, strategy 1, the RTL8139 on the line: reason 26, then reason 25 at every cold start.
- Reading 5, the default, is not one the header changes: the library is initialised only at the first start in mode 4 (`rdcu_hcd_msgnt.c`, `hcdMsgNtLibrary`; `rdcu_hcd_entry.c`, before `HcdMsg4Init`), so no code of it runs under the default on any system. One reading of the default on XP SP3 is suggested all the same, as a look at the changed image; 2000 SP4, 7 SP1 x64 and 98 SE need none for the header.

## What was read

| | |
|---|---|
| Source | `wt/mode4` of this repository: `src/wdm` as committed in `b0066da` (unchanged since), against rdc-usb-core at `fdc97bdcba3fe4500d354361dd5d56aad4db9045` (its `candidate/xhci98`, the commit `src/wdm/core.commit` names), built by `scripts/build-wdm.ps1` (the whole `scripts\build.ps1` passed on the same source, self-tests included) |
| Images, SHA-256 | `rdcuxhci.sys` x86 qemu `19a1789449d9cca3fe62b613244688c13018221f4ad8eb75477e0eb8d596a79f` (595,997 bytes); amd64 qemu as test-signed in the package `2ecb47fb8c5625ab62549b532e8f4ffe479a64a9240e0b54c3644660c546a576` (1,083,832); `rdcuhlpr.sys` x86 qemu `3feed1b57663bf3d529be892798a61f1c9f8a9372d90686ec3d15a35ebd44741` |
| INFs | x86 as built `9e10397fdd16f725003e7543819fd6c6dfe572d993ea8b1d681db46df2a56c10` (the default and 98 SE); the same with `RdcUsbInterruptMode` written `4` in both registry sections, the only change, `1c4bd8a572fd0f147cd2603c21784c4e896b292b911e9584ace377a6f8554758`; with `RdcUsbMsiStrategy` written `1` too, `0987228889466521fb05c9fce3b6cabd248802b5381017945d05d928e4cc49a6`; amd64 as built `95993451de8fe52e14573132b0e1d9e13b5ebc988665e4cc950e003aba6d495c`. Each package made by `tests/guests/rdcu-nt/make-package.ps1` with a throwaway certificate, deleted with its key |
| Scripts | `tests/guests/rdcu-nt/` as committed with this record (`run_rdcu.py`'s `--device`, `rdcudev.c`'s binary values in full); the first XP mode-4 reading and the default XP reading ran with the tool before the binary values were added, so their records show only the value's type and length; `tests/guests/rdcu-9x/` for 98 SE, by hand as its `README.md` says |
| Guests | xHCI98's installed images through qcow2 overlays, the machines of `rdcuxhci-first-reading-nt-family.md` ("Guests"): 2000 SP4 Standard PC HAL (`pc,acpi=off`, `-cpu pentium3,-apic`), XP SP3 (`-smp 2`, i440FX; Windows reported "ACPI Multiprocessor PC"), 7 SP1 x64; 98 SE the image of `rdcuxhci-first-reading-9x.md`. The bases were only read: their sizes and modification times the same after the readings as before |

**How mode 4 was set:** by the package's INF (the variant INFs above), so the value was in the driver key from the install on; the driver key's values were read after each phase (`RDCUDEV`), and held `RdcUsbInterruptMode` `4` and the seven `RdcUsbMsi...` values as written.

**Where the outcome was read:** the test build's start record on port 0xE9 (`M86 S`, `rdcu_hcd_msi86.c`, `HcdMsiTraceStart`: the mode, the grant, the helper's state, the requirements filter's class and outcome, the delivery, the reason, the start's status), and the record `RdcUsbMode4Refusal` in the controller's driver key (`rdcu_hcd_msg4.c`, `HcdMsg4RecordStart`; its layout in `rdcu_msg4.h`). The driver's own log lines (`msg4.*`) go to its log in memory, which the USB Tree reads; the Tree was not run in the guests, so which of msi4nt's paths delivered on XP (the claimed IRQ's number, MSI or MSI-X) was not read.

## Per reading

| Reading | Value | Start after install | Cold starts after | Devices | Restart | Uninstall |
|---|---|---|---|---|---|---|
| XP SP3, default | `0` | line (1, 1), started | line (1, 1) | keyboard, mouse, tablet, stick at SuperSpeed and High Speed, files read back equal | yes | yes: device removed, services and images deleted at phase 4 |
| XP SP3, mode 4 (two readings) | `4`, strategy 0 | refused, 26, problem 10; record: connect status 5 | message (4, 21), status 0; record cleared | keyboard, tablet, both sticks, files read back equal; the mouse's motion changed the screen in the second reading (8,728 pixels) and not in the first (0) | yes, message again | as the default: device removed, problem 28 after, services and images deleted at phase 4 |
| 2000 SP4, default | `0` | line (1, 1) | line (1, 1) | keyboard, mouse, tablet, both sticks, files read back equal | yes | yes |
| 2000 SP4, mode 4 | `4`, strategy 0 | refused, 26, connect status 5 | refused, 34, claim status 3 (HAL unsupported), problem 10 | none (no controller) | refused again | yes |
| XP SP3, mode 4, strategy 1, RTL8139 on the line | `4`, strategy 1 | refused, 26 | refused, 25 (the veto), problem 10 | none (no controller) | refused again | yes |
| 7 SP1 x64, default | `0` | message by Windows (4, 10) | the same | keyboard, mouse, tablet, both sticks, files read back equal | yes | yes |
| 98 SE, default | `0` | (installed, restart asked) | line (1, 1), controller and root hub problem 0 | keyboard (its token typed), stick at High Speed: 1 MiB written, compared, read back equal after the shut down | - | - |

"(d, r)" is the start record's delivery and reason. Each start's 0xE9 trace was read for lines naming an error, failure, refusal or loss: every such line was a counter at zero.

## Not read

- **64 MiB written and read back**, **an unplug during a write**, and **hibernation** under mode 4: the guest scripts have no step for them; not read.
- **Which of msi4nt's paths delivered on XP** (above), and why the start in the running system after the install is refused where the cold start connects (2).
- **A connection on Windows 2000**: needs an image with an APIC-mode HAL.
- **XP x64** under mode 4: there is no XP x64 profile in `tests/guests/rdcu-nt`; not read.
- **Mode 4 on 98 SE, ME, Vista and later** (a `4` there runs as `0` on 98 SE and ME and fails the start with reason 22 on Vista and later, design record 0009, Q3): not read; 98 SE and 7 x64 were read with the default only.
- **The release build** under mode 4, and the installer's and the USB Tree's mode-4 rows on a guest.
- 98 SE: the mouse, the shut down's log, a second start and the removal were not read.
