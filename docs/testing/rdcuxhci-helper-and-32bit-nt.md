# rdcuxhci.sys with its helper on 32-bit Windows 2000 to 8.1 in QEMU

The second reading of the 32-bit package of `rdcuxhci.sys` on Windows 2000, XP, Vista, 7 and 8.1, now that the build makes the x86 helper `rdcuhlpr.sys` the 32-bit INF names (design record 0001, F5; `src/wdm/hlpr/README.md`). The first reading (`rdcuxhci-first-reading-nt-family.md`) found the package installed only on Windows 2000, because the helper was missing. Every reading here is an emulator reading, in QEMU, and each is single. Nothing here was read on a real machine. The scripts are `tests/guests/rdcu-nt/`, as committed with this record.

## Answer

**With the helper in the package, the 32-bit package installed, loaded and served every device read on Windows 2000 SP4, XP SP3, Vista SP2, 7 SP1 and 8.1, in both flavours where read; the helper ran as a boot driver from the first start after the install on each.**

1. **The install** took `[Xhci.Dev.NTx86]` on 2000, `[Xhci.Dev5.NTx86]` on XP and `[Xhci.Dev6.NTx86]` on Vista, 7 and 8.1, each copying `rdcuhlpr.sys` to `System32\drivers` and creating the service `rdcuhlpr` (kernel driver, boot start, error control 1, display name "USB 3 helper for 32-bit Windows 2000 to 10 (RDC)").
2. **`RdcUsbResumeKeepBot`** was written as `1` on 2000 and `0` on XP (and on Vista, 7 and 8.1), in both flavours: the split of 2000 from XP that `test-plan.md` lists as not yet read is read here on XP.
3. **The helper** was stopped in the session of the install (`SetupAPI` does not start a boot-start service it installs) and running (state 4) at every later start, on every system and flavour.
4. **The interrupt** on Vista, 7 and 8.1 x86 (test build): the driver bound the helper and connected a message-signalled interrupt, **MSI-X**, by its automatic choice; on 2000 and XP it ran on the interrupt line, the helper's message service not asked there (below).
5. **Windows 10 x86** was not read: the one other route to an elevated prompt tried failed (note 5).

## What was read

| | |
|---|---|
| Commit | `3ea30a2` of branch `wt/helper` of this repository (the helper's arrival, its build and its IRQL statements; the guest scripts' changes for the helper came in the commit after it and change no file built); rdc-usb-core at `65226052770f77882480275e2fb57e78aff3662f`, the commit `src/wdm/core.commit` names, in a separate worktree, its `candidate/xhci98` passed as `-CoreDir` |
| Build | `scripts/build-wdm.ps1`: `rdcuxhci.sys` x86 with MSVC 6.0 and the Windows 2000 DDK, `rdcuhlpr.sys` x86 with WDK 7.1 (`WXP`), both flavours, the helper held to its toolchain by `scripts/check-helper-build.ps1`; the full build (`scripts/build.ps1 -CoreDir ...`) of the same sources ended `BUILD PASSED` |
| Images, SHA-256 | `rdcuxhci.sys` x86 qemu `b5c0628ed19a0f4a56b2ea11595f08f5b4eed592565ce378c79c55895a59adaa`, release `61d291265419ef4f6b760a7d54e84feacea4e575ac60cc52c8f9c810e2de9b01`; `rdcuhlpr.sys` x86 qemu `ce053ac401075e30ec26c1e74a513e2a8d141c550593b31beb5c797571e243b5` (13,824 bytes), release `d76af5df1586d4640e866f39785cfd2334af45378e8915779047522dacb80e84` (13,568 bytes) |
| INF as built | x86 `c6074ca7870a507adfe65d6632299ff7d2cc81062b2629b573f9ad4e1e479221` (the build stamps `DriverVer`; version 0.1.0.0) |
| Package | `tests/guests/rdcu-nt/make-package.ps1`: the INF, `rdcuxhci.sys` and `rdcuhlpr.sys` as built, and a catalog over them; the x86 INF names no `CatalogFile`, so no system read the catalog and the package counted as unsigned (note 4) |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; `qemu-xhci`, `p2=4,p3=4`, and `p3=0` for the High-Speed stick, as the first reading |
| Guests | xHCI98's installed images of 2000 SP4, XP SP3, Vista SP2 x86, 7 SP1 x86 and its q35 bases of 8.1 x86 and 10 x86, each through a qcow2 overlay; the machines are the first reading's (its "Guests" table). The base files are read-only on the host and their sizes and modification times were the same after the readings as before |

The phases are the first reading's (`tests/guests/rdcu-nt/README.md`): install, then a cold start with a keyboard, mouse, tablet and a SuperSpeed stick, then a restart with a High-Speed stick and the uninstall. The guest now also reads the helper's service and file at each state. Ten readings ran at once on the host.

## Per system and check

"Yes" is read working; "-" not read. The stick's hash is the SHA-256 of the file the guest wrote, read back from the stick image on the host.

| System | Flavour | Install, section | `RdcUsbResumeKeepBot` | `rdcuhlpr` at the install / later starts | Controller, root hub after the install's restart | Keyboard, mouse, tablet | Stick SuperSpeed | Stick High Speed | Interrupt (test build trace) | Restart | Uninstall |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 2000 SP4 | qemu | yes, Have Disk, `Xhci.Dev.NTx86` | 1 | stopped (1077) / running | started, code 0, both | yes | yes, E:, hash matches | written and compared in the guest; not on the image (note 2) | line, helper not consulted for MSI | yes | yes (note 3) |
| 2000 SP4 | release | yes, the same | 1 | stopped / running | started, code 0 | yes | yes, hash matches | the same as qemu (note 2) | - | yes | yes (note 3) |
| XP SP3 | qemu | yes, Have Disk, `Xhci.Dev5.NTx86` | 0 | stopped / running | started, code 0 | yes | yes, D:, hash matches | yes, D:, hash matches | line | yes | yes (note 3) |
| XP SP3 | release | yes, the same | 0 | stopped / running | started, code 0 | yes | yes, hash matches | yes, hash matches | - | yes | yes (note 3) |
| Vista SP2 x86 | qemu | yes, update, `Xhci.Dev6.NTx86`, restart asked (note 1) | 0 | stopped / running | started, code 0 | yes | yes, D:, hash matches | yes, D:, hash matches | **MSI-X**, helper bound | yes | yes (note 3) |
| Vista SP2 x86 | release | yes, the same | 0 | stopped / running | started, code 0 | yes | yes, hash matches | yes, hash matches | - | yes | yes (note 3) |
| 7 SP1 x86 | qemu | yes, update, `Xhci.Dev6.NTx86`, restart asked | 0 | stopped / running | started, code 0 | yes | yes, D:, hash matches | yes, D:, hash matches | **MSI-X**, helper bound | yes | yes (note 3) |
| 7 SP1 x86 | release | yes, the same | 0 | stopped / running | started, code 0 | yes | yes, hash matches | yes, hash matches | - | yes | yes (note 3) |
| 8.1 x86 | qemu | yes, update, `Xhci.Dev6.NTx86`, over Microsoft's `usbxhci`, restart asked | 0 | stopped / running | started, code 0 | yes | yes, E:, hash matches | yes, E:, hash matches | **MSI-X**, helper bound | yes | yes; Microsoft's driver back with code 10 (note 3) |
| 10 22H2 x86 | qemu | - (note 5) | - | - | - | - | - | - | - | - | - |

8.1 x86 was read in the test build only, and 10 x86 not at all. The names Windows showed were the first reading's: on 2000 and XP "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" (QEMU's ids, listed by the INF), on Vista, 7 and 8.1 "USB 3 Controller (RDC)" (the class code), the root hub "USB 3 Root Hub (RDC)", provider "Retro Driver Consortium", version 0.1.0.0, the service `rdcuxhci` running; the helper's file version 0.1.0.0.

**The keyboard** was read by a token typed through it alone and said back on COM1 (20 s after the plug on 2000, XP and 8.1, 80 to 90 s on Vista and 7 with ten guests running); **the mouse and tablet** by QEMU's `info mice` naming the USB device the active pointer and the screen changing where it moved.

## The interrupt on Vista, 7 and 8.1 x86

The test build writes one checksummed record of each start's interrupt decision to port 0xE9 (`rdcu_hcd_msi86.c`, `HcdMsiTraceStart`: `M86 S` followed by the controller, the filter's sequence, the record's number, then the mode, the grant, the helper's binding, the requirements' class, the filter's outcome, the delivery, its reason and the start's status). On Vista, 7 and 8.1 x86, at the cold start and the restart alike:

```
rdcuxhci: M86 S 0001 0001 000E 00000000 00000002 00000003 00000003 00000004 00000004 0000000A 00000000 c06
```

mode `0` (automatic, `RdcUsbInterruptMode` as the INF writes it), grant `2` (a message), helper `3` (`XHCI_HLPR_STATE_BOUND`), class `3` (`XHCI_MSI_CLASS_REPLACEABLE`: messages offered beside a line), outcome `4` (`XHCI_MSI_OUT_NOT_ASKED`: the message configuration kept, not stripped), delivery `4` (`XHCI_POLL_DELIVERY_MSIX`), reason `0xA` (`XHCI_POLL_R_AUTO_MESSAGE`), status 0. So the driver got `IoConnectInterruptEx` through the helper and connected an MSI-X message, and every device of the table then worked on that start. How many interrupts arrived was not read. On 2000 and XP:

```
rdcuxhci: M86 S 0001 0001 0002 00000000 00000001 00000000 00000002 0000000D 00000001 00000001 00000000 cEB
```

grant `1` (the line), helper `0` (not looked up for messages: below NT 6 the MSI service is not asked), class `2` (no message offered), delivery `1` (the line), reason `1` (automatic). The helper's timer service on 2000 and XP was not read: `RdcUsbPollFineTimer` is `0` by default and no reading set it.

## Notes

1. **Vista, 7 and 8.1: the install's own session.** `UpdateDriverForPlugAndPlayDevices` succeeded and asked for a restart (the INF's `Reboot` in `[Xhci.Dev6.NTx86]`; the tool's exit 3). In that session the controller already carried the driver's key and name but the `rdcuxhci` service was not running: Vista showed problem 1 and 7 problem 28 on the controller; 8.1 showed the controller started under this driver's name with the `rdcuxhci` service not yet running (Microsoft's `usbxhci`, which ran it before, presumably still loaded; not separated). After the cold start that followed, the controller and root hub started. On 2000 and XP the controller started in the session of the install, as before.
2. **The High-Speed stick on 2000**, both flavours: the guest copied and compared the file, but the stick image read afterwards held no directory entry for it, as in the first reading (its note 10). On XP, Vista, 7 and 8.1 the same steps left the file on the image with a matching hash.
    **Corrected by later readings (the note above as first written is kept):** the loss is Windows 2000's own delayed write of the directory entry and FAT, 8 to 13 s after the copy returns, with the stick unplugged before it (`w2k-highspeed-stick-directory-loss.md`); it is not a fault of the High Speed path or of this driver. With `RLEG.CMD` flushing the stick's volume and waiting 20 s before the unplug, Windows 2000 SP4 was read again in both flavours, with this package's helper: the file was on the image with a matching hash in both, once each (`rdcuxhci-nt-followup.md`).
3. **Uninstall** (`rdcudev uninstall`, then a scan for hardware changes): the controller and root hub went, and the scan found the controller again with no driver on 2000 and Vista (problem 1), XP and 7 (problem 28), and on 8.1 with Microsoft's `usbxhci` bound but not started, problem 10, in the same start, as the first reading found on 8.1 x64 and 10 x64. Left behind on every system: the service `rdcuxhci` (stopped, exit 31, on XP and later; still running on 2000) and `System32\drivers\rdcuxhci.sys`; and now also the service `rdcuhlpr`, still running, and `System32\drivers\rdcuhlpr.sys`. Device Manager's uninstall of a device does not remove a boot-start service of the package; what this means for an uninstall the installer makes is for the installer's tasks, and nothing was changed here.
    **Added by later readings (the note above as first written is kept):** 8.1's code 10 came from phase 3's `qemu-xhci` with no USB 3 ports (`p3=0`), not from the uninstall: with nothing of this project installed, `usbxhci` gave code 10 on `p3=0` and started on `p3=4`, and after an uninstall it started again with the USB 3 ports; the helper's service, which takes no stop, can be deleted with its image in the same start and is gone after the next (`rdcuxhci-uninstall-nt-family.md`).
4. **Signatures.** The x86 INF names no `CatalogFile` (Vista's `setupapi.dev.log`: "Inf file does not contain CatalogFile directive for the specified processor architecture"), so the 32-bit package counted as unsigned: 2000 logged the unsigned driver and installed it; XP, its policy set to Ignore, installed it (`E360`) and logged the root hub's copy-only pass as blocked (`E358 ... blocked (server install)`), the root hub starting all the same; Vista, 7 and 8.1 installed it without a prompt from the tool's forced update. xHCI98's own `xhci98.inf` names no `CatalogFile` either; its 64-bit INF names `xhci98.cat`. Signing is the maintainers'; nothing was changed.
5. **Windows 10 x86.** The set-up start needs an elevated prompt. The route tried, once, in place of the first reading's PowerShell: the shell's own `runas` verb asked by a small script under `wscript` (`guest/RELEV.VBS`, `run_rdcu.py --elevate vbs`), typed into Run with the medium's drive letter guessed as D, E, F in turn. At D the script started and the shell then reported "Windows cannot find 'ETUP.CMD'": the program's path reached it without its first characters (whether keys typed into Run were lost under the load of ten guests, or the path was cut elsewhere, was not separated); no consent prompt was seen in the screens kept; E and F were not the medium. The set-up did not complete, and the route was left there, as asked.
6. **The 0xE9 trace** of the test build, 217 to 643 lines a start: every line naming a refusal or failure was a counter at zero; no URB was refused at dispatch on these systems.
7. **QEMU's processes**: every one the runs started was ended by them (`pids.txt` of each reading); none was left.

## Not read

- **Windows 10 x86** (note 5), and **8.1 x86 in the release build**.
- **The helper's timer service** (`RdcUsbPollFineTimer` 1) on any system, and **its injections** (`RdcUsbQemuHlprInject`): xHCI98's legs N1 to N3 in full.
- **An update** over an earlier install, a downgrade, F6 text-mode Setup, Driver Verifier.
- **The message's behaviour under load**: only its choice and the devices' working were read; no interrupt counts.
- **Repeats**: each row is a single reading.
- **Real machines**: none.
