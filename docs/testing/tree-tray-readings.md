# The USB Tree's notification-area icon read on guests: 2000 and XP

`RDCUTREE.EXE /tray` and `rdcuxhci.sys` (release) built from this branch, installed by `RDCUINST.EXE /yes` without `/notray` and read on Windows 2000 SP4 and XP SP3 in QEMU under TCG (roadmap task 12.6): the Run value `RDC USB Tree` the install writes, the removal of a value under xHCI98's name `xHCI98 USB Tree` that starts this install's Tree (design record 0002, section 6.2), the Tree started by its Run value at logon, the icon green with the stick on a root port, red with the "can run faster" balloon with the stick behind QEMU's full-speed hub, green again with the stick back, and the Run value after `/notray`, a run without it and `/uninstall`. Every reading here is an emulator reading, one full run on each system (single). The [release-candidate Tree guest readings](tree-guest-readings.md#release-candidate-readings-of-the-tree-on-more-systems-and-in-the-window) separately record the 98 SE tray pass with NUSB and the incomplete ME run. How a run works is in `tests/guests/tray/README.md`.

## Answer

No defect of the installer's or the Tree's was read. Every item of the rig's check passed on both systems, 14 of 14 each.

| | 2000 SP4 | XP SP3 |
|---|---|---|
| Before the install: `xHCI98 USB Tree` = `"C:\RDCUSB\RDCUTREE.EXE" /tray`, no `RDC USB Tree` | as set | as set |
| `RDCUINST.EXE /yes` | exit 3 | exit 3 |
| After it: `RDC USB Tree` = `"C:\RDCUSB\RDCUTREE.EXE" /tray`, `xHCI98 USB Tree` absent | yes | yes |
| At the next logon, `RDCUTREE.EXE` processes (WMI) | 1 | 1 |
| Stick on root port 3: the red mark, the green mark at the red mark's place (8 screens) | 0; 27 pixels each | 0; 27 pixels each |
| Stick behind the hub (port 2.3, Full Speed): written and read | PASS | PASS |
| The red mark (28 screens over 140 s) | 27 pixels each | 27 pixels each |
| The balloon's ground above the icon | in the first 2 screens (21500 pixels), then gone | in all 28 (20969 pixels) |
| Stick back on root port 3: the red mark, the green mark (12 screens) | 0; 27 each | 0; 27 each |
| `/notray`: exit, `RDC USB Tree`, Tree processes after | 3, absent, 1 | 3, absent, 1 |
| A run without `/notray`: exit, `RDC USB Tree` | 3, set as before | 3, set as before |
| `/uninstall`: exit, `RDC USB Tree`, Tree processes after | 3, absent, 0 | 3, absent, 0 |
| `xHCI98 USB Tree` after each of the three | absent | absent |

The stick, written and read at each place (root port, behind the hub, back), compared equal in the guest each time.

## Notes

1. **The balloon's words** (kept screens `tray-hub-1.png`): 2000: "A USB device can run faster" / "QEMU QEMU HARDDISK USB Device (F:) runs at Full Speed (12 Mbit/s) behind a Full Speed hub; it can run at High Speed (480 Mbit/s). Click the icon for what to try." XP: the same title and text, ending "Click here for what to try." The Tree's icon sits beside the Safely Remove Hardware icon (2000: to its left; XP: to its right).
2. **XP's balloon stays up.** On XP the balloon for the stick was still up in every screen with the stick back on the root port (`tray-back-1` to `12`, 60 s), the icon already green: XP times a balloon out only while the user is using the machine, and nothing was typed or moved in the guest (inferred from the shell's documented behaviour, not read further). The Tree sends no removal of its "can run faster" balloon when the device leaves the condition (`src/tree/rdcutree.c`: `tray_balloon_clear` is called before a new balloon only). On 2000 it went within 10 s. Whether the Tree should take it away is an open item, not a defect read.
3. **QEMU's mouse can run faster too.** In the first XP run the mouse stood behind the hub in phase 3, as the Tree's own leg has it: the icon was red from the start and the balloon read "QEMU USB Mouse runs at Full Speed (12 Mbit/s) behind a Full Speed hub; it can run at High Speed (480 Mbit/s)." The Tree reports a device behind a full-speed hub that answers a device qualifier (`src/tree/rdcu_tr_core.c`, `tr_fast_check`, `TR_FW_HUBFS`), and QEMU's `usb-mouse` is read here as answering one. The legs now plug the mouse in phase 2 only.
4. **The rig's changes after the first XP run.** That run found two faults of the rig, not of the Tree: the mouse of note 3, and XP's screen saver, which covered the screen about ten minutes into the logon (`tray-back-2` to `12` showed no taskbar). Phase 1 now turns the screen saver off (`YSAVER.VBS`). 2000 shows the green mark as 0,130,0, and the Safely Remove Hardware icon has greens beside it on both systems, so the green items count only the columns of the red mark (2000: 922 to 927; XP: 950 to 955). The guest check of the 2000 run, by the rig of that run, counted no green (2 items FAIL); the kept screens counted again by the rig as it now stands give the table above.
5. **2000's boxes.** Three times, each within 8 s of the stick pulled without an eject (the rig's moves), the host answered the box the rig knows by its picture ("Digital Signature Not Found, or Unsafe Removal of Device") with Enter.

## Not covered

This record covers 2000 and XP. See the [release-candidate Tree guest readings](tree-guest-readings.md#release-candidate-readings-of-the-tree-on-more-systems-and-in-the-window) for the 98 SE pop-up and the incomplete ME run. The icon's tooltip text: the host suite's alone (`test_trred`). The notice of a port on hold: no reading here put a port on hold, so it is not read. 98 SE's pop-up in the balloon's place has its host suite (`test_trpop`). The balloon's click and the window it opens. Vista and later, and every amd64 system. A real machine.

## What was read

This repository at `27655cc6` for the package, built with `scripts\build-wdm.ps1 -Arch x86 -Flavour release`, `scripts\build-installer.ps1`, `scripts\build-tree.ps1 -Arch x86` and `scripts\build-class.ps1` against rdc-usb-core `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a` and rdc-usb-class-drivers `334f1052b558c3ea802310201378b3e73f8e13ed`, the commits `src/wdm/core.commit` and `src/wdm/class.commit` name, and packed with `tests\guests\installer\make_pkg.py`; the rig at `04117b9d` for the runs, and its check counted again at `fa64f871` (the later commits of this branch change no build input; the dev merged in after them changes the Tree's command line, `/devices`, and the installer's removal of what xHCI98 left, not the tray's code or the Run value's, as its diff reads; not read in a guest).

| File | SHA-256 |
|---|---|
| `rdcuxhci.sys` (x86, release) | `b6b0cf295c4b5353625da76bc17f4fe95c206e48bc4708bfaf158e10d84921a9` |
| `rdcuxhci.inf` | `72c0088fc09f8043862f4f742f77e48ca77126946bcf2ba1b4c414f360da5a11` |
| `RDCUTREE.EXE` | `d2cbe7534ede898df520afdc0682b6bdc8c932fd267811cc882d3cddb59496d7` |
| `RDCUINST.EXE` | `5c06950f954856e0ce8ea912ae386c874e6ea1e2a92c45517118a415107442eb` |

QEMU 11.1.0, each guest the machine of `tests/guests/run_e0.py` for its system, `-device qemu-xhci,p2=4,p3=0`, the disk a qcow2 overlay. The images, only read:

| System | Image | SHA-256 |
|---|---|---|
| 2000 Professional 5.0.2195 SP4 | `win2k-clean.qcow2` | `6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df` |
| XP Professional 5.1.2600 SP3 | `winxp-base.qcow2` | `533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d` |

Runs not counted above: the first XP run (note 4; its Run values, processes and installer exits were as in the table, 12 items PASS), and one 2000 run stopped by hand at its setup start when the rig was changed.
