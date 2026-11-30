# The executor's move, third step begun: the events and the I/O, staging and device layers' fields

What was run and read for the first part of the third step of the move of xHCI98's controller engine out of `src/wdm` into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-executor-move.md`, sections 12 and 13): the design written first; the three kernel events of the controller made the contract's `RDCU_EVENT` storage in the core's state, with rdc-usb-core's `src/include/rdcuhost.h` staged into the WDM build; then the fields of `HCD_CONTROLLER` that `rdcu_hcd_io.c`, `rdcu_hcd_stage.c` and `rdcu_hcd_dev.c` name and that hold no Windows object, in three groups. No function moved in this part. The guest readings are emulator readings, in QEMU. Nothing here was read on a real machine.

## The commits

| Step | rdc-usb-core (branch `wt/move-2`) | This repository (branch `wt/move-2`) |
|---|---|---|
| Before | `49f4716` (the end of the reset step) | `e8a83c2` |
| The design (the note's section 12) | - | `d05cf3f` |
| The events | `c33280e44f4a1aabab87b87689ae2a29ec0d16c1` | `7408b71` |
| Group 5, the I/O layer's words | `814cbc508052d43ee86d4b805d67015e927e87d4` | `a383f38` |
| Group 6, the staging layer's words | `23bb8c8fd769beea7b90d8d5fd61ff459350dfed` | `c827d0e` |
| Group 7, the device layer's words | `e9b02ff481584f3024e7835256caa045061eb63e` | `beea84f` |
| `dev` merged in | `0103e2c` (its `candidate/xhci98` and `rdcuhost.h` those of `e9b02ff`) | `951c8a7` (`src/wdm/core.commit` kept at `e9b02ff`) |
| The records (no file built changes) | the commit of rdc-usb-core's records | the commit of this record |

Each commit here sets `src/wdm/core.commit` to the rdc-usb-core commit of its step. The source is xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## The checks, after each step

| Check | Events | 5 | 6 | 7 |
|---|---|---|---|---|
| rdc-usb-core `ranges.py check --map scripts/arrival/hcd-ranges.json` | 0 failures | 0 | 0 | 0 |
| rdc-usb-core `strip_compare.py` (121 files, 619,324 code tokens) | 0 differences | 0 | 0 | 0 |
| `find_citations.py` over `xhci_core.h` | 0 citations | 0 | 0 | 0 |
| `xhci_core.c` and `xhci_reset.c` compiled alone, MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST` with rdc-usb-core's `src/include` on the include path, plain, with `DBG=1` and `XHCI_DBG_LIVE`, and with `XHCI_FLAVOUR_QEMU` | no warning, no error | the same | the same | the same |
| This repository's `arrival.py check` | 0 differences (165 regions) | 0 | 0 (166) | 0 |
| Its field-path rule (`field_moves`): entries, fields, sites | 4, 150, 2,857 | 5, 161, 2,901 | 6, 205, 3,140 | 7, 217, 3,176 |
| `arrival.py --self-test` | 0 failures | 0 | 0 | 0 |
| The four images, `scripts\build-wdm.ps1` with the core's worktree | built | built | built | built |
| Each image's imports, by `scripts\check-imports.ps1 -Report`, against the images built before the state step | the same | the same | the same | the same |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass | pass | pass | pass |

After the last step and the merge of `dev`: the four images built again, the check 0 differences, the self-tests 0 failures, the imports the same; rdc-usb-core's host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1), "Host tests PASSED", 40 suite runs, 2,338 checks, 0 failures; `scripts\check-text.ps1` pass (478 files); `scripts\check-settings.ps1 -CoreDir` exit 0, 104 settings; `tests\test-checks.ps1` 171 cases passed. The full `scripts\build.ps1 -CoreDir` with the core's worktree ran the self-tests, the text and settings checks, `src\wdm` and `src\vxd` (`RDCUHCD.VXD` 37,717 bytes, which the merge of `dev` brought) and stopped at `src\nt`, which reads rdc-usb-core beside `-CoreDir` and found it at this branch's commit, whose `src\include`, `src\common` and controller folders differ from those of `src\nt\core.commit`'s `3daf9d1` (rdc-usb-core's `dev`, merged in, has moved past the commit this repository's `dev` pins; `src\nt` is unchanged by this work). The rest was run by hand: `scripts\build-nt.ps1 -CoreDir` with a detached checkout at `3daf9d1` (`rdcuusb.sys` 148,400 bytes, no warning), `scripts\build-installer.ps1` and `scripts\build-tree.ps1` (every program built), then the import check of both flavours over everything built, 14 binaries within their lists each.

Two things the checks did not catch at first and the build did: `HCD_STAGE_HOLD_COPIES` reaches `StageHoldPoint` and `StageHoldPhase` through its parameter, which the field-path rule does not take, so the first build of group 6 failed in the test build only (the macro is in its `XHCI_FLAVOUR_QEMU` code); it is a region now. And the scan that listed group 7's fields read a two-dimensional array's name wrongly, so the trace ring `Trace` and its capture `TraceCap` were left out of the group's first form; the scan was corrected, group 6 made again from it byte for byte, and group 7 made with them (twelve fields, not the ten section 12.9 first gave).

## The images

Bytes:

| Image | Before | Events | 5 | 6 | 7 |
|---|---|---|---|---|---|
| x86 release | 439,804 | 439,916 | 440,012 | 440,396 | 440,492 |
| x86 qemu | 534,958 | 535,070 | 535,166 | 535,742 | 535,838 |
| amd64 release | 500,736 | 500,736 | 500,736 | 501,760 | 501,760 |
| amd64 qemu | 991,232 | 991,744 | 991,744 | 992,768 | 993,280 |

The code section's virtual size:

| Image | Before | Events | 5 | 6 | 7 | Growth |
|---|---|---|---|---|---|---|
| x86 release | 386,180 | 386,288 | 386,378 | 386,774 | 386,860 | +680 (0.18%) |
| x86 qemu | 472,790 | 472,888 | 472,990 | 473,548 | 473,642 | +852 (0.18%) |
| amd64 release | 467,218 | 467,282 | 467,362 | 468,098 | 468,242 | +1,024 (0.22%) |
| amd64 qemu | 946,964 | 947,316 | 947,508 | 948,660 | 948,820 | +1,856 (0.20%) |

Why: the events' four services are new functions (`RdcuSvcEventInit`, `RdcuSvcEventSet`, `RdcuSvcEventReset`, `RdcuSvcEventWait`), and each moved field's access loads the controller's pointer to the core's state first, as in the state step; group 6, the staging words with 239 sites, gave most of it. The other sections: x86 `.reloc` 20 bytes (qemu) and 18 (release) smaller at the events' step: the 26 sites call the host's own services by a relative call where they called the kernel's through its import address, which took a relocation each; amd64 `.pdata` 36 bytes larger at the events' step in the test build (the new functions' unwind entries) and 24 larger at group 6 in the release, `.rdata` 16 smaller at group 6 in the release (the linker's layout); `.data` and `INIT` did not change.

## What changed in behaviour, and what did not

- **The events.** Each is a `KEVENT` in an `RDCU_EVENT`'s storage inside the core's state, made with the kind it had (the command's synchronization, the EP0 transfer's and the detach's notification); the detach event is set right after it is made, as it began signalled. Set and clear go through the host's services, which call `KeSetEvent` with no increment and `KeClearEvent` as the sites did; the waits are the kernel's as before, on the same `KEVENT`. `RdcuSvcEventWait` is defined and not yet called.
- **The fields.** Moved under their names and types; every host access goes through the pointer. No value, order or lock changed.
- **The build.** `scripts\build-wdm.ps1` stages `rdcuhost.h` from the core checkout beside `-CoreDir` and refuses a checkout whose `rdcuhost.h` differs from that of the pinned commit, as it does for the folder it builds from.

## The guest readings

The test build (`qemu`) of group 7, `x86\rdcuxhci.sys` SHA-256 `52b78a48936d3e18785469eb0a17eb54ba4b7c20df9973dd53c6f8dfdef3615d`, 535,838 bytes; `amd64\rdcuxhci.sys` as built `26f383a78bcb9c33b00a6a0bbe2e38a8d86d48ca75d6943f0337b2eca31b9659`, and as signed in the package `f60c38505d83a182609237983558999b7fe4b03ac04a1560bd2a7a5aa8364efd`, 994,744 bytes. QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG. Each guest ran on a qcow2 overlay of its base; the bases were only read (their sizes and times unchanged after). Each system was read twice, on fresh overlays.

The scripts are this repository's guest scripts, run from copies in a scratch folder with these changes in the copies, none tracked:

- `tests/guests/rdcu-nt/` (Windows 2000 and 7): phase 2 of `guest\RLEG.CMD`, after the SuperSpeed stick's 1 MiB check, (a) a 64 MiB file of random bytes on the medium copied to the stick as `BIG1.BIN` and compared with `fc /b`, then copied back to `C:` and compared; (b) the cancel in flight: a copy of four times that file to the stick (256 MiB) started in the background and the stick unplugged by the host 3 s into it, then plugged again 20 s later and a 1 MiB file written and compared as `RAND4.BIN`; (c) the injected failure of the previous step's reading (`RdcUsbQemuInject` set to `0x011C0004` under `HKLM\System\CurrentControlSet\Services\RdcUsb`, through `reg.exe` on 7 and `regedit /s` on 2000; one Host Controller Event with completion code 4 handed to the event drain), 60 s, the stick written and compared as `RAND3.BIN`, the value deleted; then `BIG1.BIN` read through the device again; phase 3 (High Speed, no USB 3 ports) the 64 MiB copy both ways as `BIG3.BIN`. A wait of 30 s after each write that is read back on the host (Windows 2000 writes a copied file's directory entry 8 to 13 s after the copy returns). `run_rdcu.py` stages the 64 MiB file and reads every file back from the stick's FAT after the switch-off. A first set of the four runs used a 64 MiB background copy, which Windows 2000 finished in about 2 s, before the unplug; the copy was made four times longer and the four runs made again. The runs recorded are the second set.
- `tests/guests/rdcu-9x/` (Windows 98 SE): `vm9x.py` unchanged; guest batch files added for the 64 MiB copies, the background copy (four times the file) and the trigger (`regedit /s` under the same key, which the driver reads first on 98 SE as well), the rest by hand as its README gives it.

### Windows 7 SP1 x64

xHCI98's `vm/t28pre/win7-x64-base.qcow2`, the profile `764` of `run_rdcu.py`.

| Item | Reading 1 | Reading 2 |
|---|---|---|
| Install | `rdcudev update` exit 0 | the same |
| The driver loads, the controller and root hub start | problem 0 at every start, service `rdcuxhci` running | the same |
| Keyboard | token `K131327` arrived | `K686535` |
| Mouse, tablet | `info mice` named each as active; 288 pixels changed each | the same |
| Stick at SuperSpeed (5 Gbit/s) | 1 MiB written and compared, the stick's own file compared: pass | pass |
| 64 MiB both ways | to the stick 5 to 8 s, `fc /b` pass; back to `C:` pass | pass |
| Cancel in flight | unplugged 3.1 to 3.3 s into the copy; the copy ended "0 file(s) copied", exit 1; the trace's cancelled-transfer count up by one; after the replug the drive back in 5 s, `RAND4.BIN` written and compared: pass | the same |
| Injected failure | the trace: `event: HOST CONTROLLER EVENT, completion code=00000004`, `hcd: controller reset requested, calls=00000001`, `qemu inject: fired=011C0004`, the controller's whole sequence again with the No Op self-test matched, `hcd: slots invalidated, dropping every device`, the departed PDOs reported, every port reset and enumerated again; 60 s later the stick there at once, `RAND3.BIN` pass, `BIG1.BIN` read again pass | the same |
| Stick at High Speed (after the restart) | `RAND2.BIN` pass, `BIG1.BIN` read through the device pass, `BIG3.BIN` both ways pass | the same |
| Read back on the host after the switch-off | `RAND1` to `RAND4`, `BIG1` and `BIG3` SHA-256 equal to their sources'; `BIG2.BIN` (the cancelled copy) 59,562,496 bytes, every byte present the source's | the same; `BIG2.BIN` 62,423,552 bytes |
| Trace (port 0xE9) | 234, 1,014 and 419 lines over the three starts after the set-up start; every line naming a failure, refusal or time-out a counter at zero, but the injected failure's own | 234, 1,011, 419; the same |
| Restart, uninstall | the restart ended QEMU, the next start cold; `uninstall` and `rescan` exit 0 | the same |
| Run | 1,745 s | 1,730 s |

### Windows 2000 SP4

xHCI98's `vm/t26/win2k-clean.qcow2`, the profile `2000`.

| Item | Reading 1 | Reading 2 |
|---|---|---|
| Install | `havedisk` exit 0 | the same |
| The driver loads, the controller and root hub start | problem 0 at every start, service running | the same |
| Keyboard | `K019345` | `K669649` |
| Mouse, tablet | active each; 620 pixels changed each | the same |
| Stick at SuperSpeed | pass | pass |
| 64 MiB both ways | pass (about 2 s to the stick, served by the cache; the host's read-back below covers it) | pass |
| Cancel in flight | unplugged about 3.2 s in; the copy ended "0 file(s) copied", exit 1; the cancelled count up by one; after the replug the drive back in 5 s, `RAND4.BIN` pass | the same |
| Injected failure | the same trace lines as on 7; the stick there 60 s later, `RAND3.BIN` pass, `BIG1.BIN` read again pass | the same trace lines; **the stick did not come back**: no drive in 300 s, its devnode `USB\VID_46F4&PID_0001\RDCUSTICK001` problem 31 (not started); the keyboard, mouse and tablet back at problem 0. In the trace the stick was enumerated again and its PDO created and queried, but it was never started or configured |
| Stick at High Speed (after the restart) | pass, `BIG1.BIN` read again and `BIG3.BIN` both ways pass | pass |
| Read back on the host | every file written equal to its source; `BIG2.BIN` 94,175,232 bytes, all present bytes the source's | the same, `RAND3.BIN` absent; `BIG2.BIN` 144,244,736 bytes |
| Trace | 217, 988 and 399 lines; failure lines counters at zero but the injection's own | 217, 962, 399; the same |
| Restart, uninstall | as on 7 | the same |
| Run | 1,142 s | 1,415 s |

**The stick after the injected failure on Windows 2000.** Reading 2's outcome is the usual one: over every Windows 2000 run of this work the stick came back after the injected recovery once in twelve (reading 1): this step's final images 1 of 7, the images from before this step 0 of 3, the images after the events and after group 5 0 of 1 each, after group 6 0 of 2, with and without the cancel in flight before it. In each failure the stick was enumerated again and its PDO created and queried, but Windows never started it (problem 31), while the keyboard, mouse and tablet came back. So it is not of this step: the previous step read the injected recovery on Windows 7 alone, where it came back in four of four here too. Whether it is the driver's removal order on Windows 2000 or that system's storage stack is not read; it is `docs/issues/0001-w2k-stick-not-restarted-after-recovery.md`.

**The cancel in flight on Windows 2000 goes two ways, with the same images.** In the two recorded readings the copy failed (exit 1) and the trace's cancelled-transfer count moved by one at the unplug: a write was on the ring when the stick went. With the images from before this step (three runs) the copy said "1 file(s) copied", exit 0, the count did not move, and the stick held about 194 MB of the 256 MB claimed (every byte present the source's): Windows 2000's cache had taken the copy and no write was on the ring. To see whether a commit pair of this step made the difference, the script was run once more on Windows 2000 with the images after each pair (the events, groups 5 and 6) and twice more with this step's final images: all five went the second way (exit 0, no cancel at the unplug, BIG2.BIN 188 to 200 MB). So the final images went each way twice; the outcome follows whether a write is in flight at the moment of the unplug, not the images. After every unplug the replug and the 1 MiB check passed.

### Windows 98 SE

xHCI98's `vm/t26/win98-clean.qcow2`, the machine of the README (`qemu-xhci` with four USB 2.0 ports and no SuperSpeed port), its CD read-only; driven by hand, each screen read from its screendump.

| Item | Reading 1 | Reading 2 |
|---|---|---|
| Install | the Add New Hardware wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys` (`E:\WIN98`); the first Run after the wizard did not open (Windows busy) and was sent again | the same |
| The driver loads, the controller and root hub start | `RDCUXHCI.SYS` 535,838 bytes; the controller's and the root hub's devnodes problem 0 | the same |
| Keyboard | the HID wizard with the CD; token `K482915` arrived | `K640318` |
| Mouse | the HID wizard; `info mice` named the USB mouse active; the pointer moved | the same |
| Stick at High Speed | the storage wizard; drive F:; 1 MiB written and compared, the stick's own file compared: pass | pass |
| 64 MiB both ways | to the stick about 2 minutes, `fc /b` pass; back to `C:` pass, and again after a cold start, uncached, pass | pass |
| Injected failure | the trigger under `HKLM\System\CurrentControlSet\Services\RdcUsb` (`regedit /s`; the key did not exist before and was removed after); the trace: the three injected lines, the controller's whole sequence, the No Op self-test matched, `slots invalidated`, `transfers cancelled=00000004`, every device enumerated again; then `RAND3.BIN` pass, a keyboard token, the mouse, every devnode problem 0 | the same |
| Shut down and cold start | the devices again with no wizard; token, mouse, a 1 MiB file pass | the same |
| Removal and Refresh | Device Manager: the controller removed with no restart asked (the trace: the root hub detached, the stop, the threads and the trigger reader gone, every resource released); Refresh found it again and took the INF from `INF\OTHER` with no CD, the storage and HID wizards again; after, token, mouse, a 1 MiB file pass, every devnode problem 0 | the same |
| Read back on the host after a shut down | every 1 MiB file and the 64 MiB file equal to their sources | the same |
| Cancel in flight | unplugged during the background copy (its third source): the driver saw the port change, `transfers cancelled=00000001`, and the PnP manager's relations dropped the stick; Windows showed "Disk Write Error"; dismissed, the screen went black and Windows hung; at the replug the driver enumerated the stick and created its PDO, and Windows asked no relations; no recovery in 16 min; stopped from the host (captures kept). A second try, after the removal and Refresh: "Error Reading Disk", then after the replug "Write protect error" and the 1 MiB write failing twice, then the next replug unanswered and the desktop frozen; stopped from the host | unplugged during the fourth source: the port change, one command completion, the relations dropping the stick, no cancelled transfer; "Disk Write Error"; at the second dismissal the same black screen and hang; at the replug the PDO created and no relations asked; stopped from the host after 6 min (captures kept); the next cold start served the stick, `BIG2.BIN` 0 bytes |
| Trace | 0, 471, 635 and 996 lines over the starts, all prefixed `rdcuxhci: `; no error line; beside the injection's own, the lines that name a failure or refusal are counters at zero, the information lines "hcd: stopped dequeue not read" at the shut down and the removal and "save: declined - the controller does not declare FSC" | 0, 653, 917, 438; the same |
| Reading | about 1 h 47 min | about 59 min |

**The cancel in flight on Windows 98 SE, with the images from before this step.** One more reading by hand with the images from before this step (`ab4ad9db...f39`), the same steps: two tries with the unplug during the copy, neither hung (in both Windows removed the stick's PDO after the first message and the 1 MiB check after the replug passed).

**The cancel in flight on Windows 98 SE, controlled.** Since the moment of the unplug decides what happens (Windows 2000, above), the two sets of images were then compared like for like: each installed once (the driver, the keyboard, the mouse and the stick, through their wizards) and every try a cold start of a fresh overlay of that installation with a fresh stick; the copy four times the 64 MiB file to the stick, started by a guest batch; the host unplugging the stick by QMP when the stick's written bytes (`query-blockstats`) had grown by 32 MiB (W32) or 192 MiB (W192) since the copy began, or once the copy had ended and nothing had been written for 10 s (idle); every message dismissed with the same keys at the same delays; a try counted hung when the stick's PDO had no remove request and the desktop did not answer within 5 minutes after the dismissals. One try made while the host's disk was full was set aside and made again.

| Images | W32 | W192 | Idle |
|---|---|---|---|
| Before this step | hung 1 of 4 | hung 3 of 4 | 0 of 4 |
| This step's | 0 of 4 | 2 of 4 | 0 of 4 |

Every hang had the same trace: the port status change, a command completion, the root hub's relations query dropping the stick (with a cancelled transfer counted in four of the six), and never a remove request for the stick's PDO; the desktop frozen while the MS-DOS session's copy went on. Every try that did not hang had the remove, and where the 1 MiB check after the replug was made, it passed; every idle unplug was served. So the hang is not of this step: the images before it hung four times in eight, this step's twice. It is `docs/issues/0002-w98se-hang-after-unplug-during-write.md`; a memory capture of the first hang of each set is kept for its diagnosis.

## Not read

- The release flavour on a guest; Windows 98 SE at SuperSpeed (its machine has no USB 3 port).
- The cause of Windows 2000's failure to start the stick after the injected recovery (issue 0001), and of Windows 98 SE's hang after a stick is unplugged during a write (issue 0002).
- The readings show that the images built after these steps load, serve devices, copy 64 MiB both ways and recover from one injected failure as before; they do not show that every moved path was taken. No code path of the move changed with this step: only where the fields and the events are kept.
