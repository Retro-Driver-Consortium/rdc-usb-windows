# The installer's class INFs (change set 23): 98 SE, ME, 2000, XP and 7

Readings of design record 0012, section 11.11 (roadmap task 11.30): the six INF-only packages of rdc-usb-class-drivers read before any change and left out or copied to the install folder's `CLASS` folder, and removed by the uninstall. Every reading is an emulator reading, and each is single.

## Answer

1. **Each system gave the way design record 0012, section 11.3, has for it** (table below), and on each the copies were made to `C:\RDCUSB\CLASS` alone.
2. **Nothing was staged.** The copies are the only lines the runs' logs have of these INFs; on 98 SE and ME `DevicePath` after the install was `C:\WINDOWS\INF;C:\RDCUSB`, with no `CLASS` entry. Whether the hardware wizard of 98 SE or ME looks into a subfolder of a `DevicePath` entry was not read.
3. **The evidence is read.** On 7, `rndiscmp.inf` (service `usbrndis6`) and `wceisvista.inf` (service `usb_rndisx`) were found to name an id of `rdcurnds.inf`; on ME and on 98 SE with NUSB 3.3, `USBNTMAP.INF` was found to name `USBSTOR\GenSfloppy`. On 2000 and XP no INF was found that names an id of the six.
4. **The uninstall removed the copies and the folder** on each system where they were made: "C:\RDCUSB removed".
5. **The first reading was slow.** On XP the first build read every INF of `%windir%\INF` whole, three times over, and took 175 s before the plan (the log's `stack: xHCI box` line to the first `class:` line). An INF whose text holds neither `SubClass_` nor `GenSfloppy` is now not read further (`inst_cls_may`): 7 s on the same guest. The first reading was stopped after its install and is not in the table.

## Table

| System | Way of each INF that is for it | Copied | Uninstall |
|---|---|---|---|
| 98 SE, no NUSB, no USB stack (`/list` alone) | `rdcuflp9.inf` left out: no storage pack | `/list`: nothing | Not run |
| 98 SE with NUSB 3.3 | `rdcuflp9.inf` copied, no reading (pack 1, child 1, served 0) | `rdcuflp9.inf` | Exit 3, `CLASS` gone |
| ME | `rdcuflpm.inf`, `rdcuprnm.inf` copied, no reading | Both | Exit 3, `CLASS` gone |
| 2000 SP4 | `rdcuflpn.inf`, `rdcucdc.inf` copied, no reading; `rdcurnds.inf` not for it | Both | `CLASS` gone, nothing in `C:\RDCUSB` after the restart |
| XP SP3 | `rdcuflpn.inf`, `rdcucdc.inf`, `rdcurnds.inf` copied, no reading | The three | `CLASS` gone, nothing in `C:\RDCUSB` after the restart |
| 7 SP1 x86 | `rdcuflpn.inf`, `rdcucdc.inf` copied, no reading; `rdcurnds.inf` copied, "(rndiscmp.inf has a driver)" | The three | `CLASS` gone, nothing in `C:\RDCUSB` after the restart |

## What was read

| | |
|---|---|
| Source | This branch, `src/installer` as committed with this record; `src/wdm` built against rdc-usb-core `9940f4ba5f5deb0ffaadf1314b49ee73ba49e3c4`; the class INFs of rdc-usb-class-drivers at `427c03e71f57afc5d51a094e2e22e9dd9fffec97` |
| Package | `tests/guests/installer/make_pkg.py`, release flavour, no `nt-x64`. `RDCUINST.EXE` by SHA-256 `df7142cdda00bbe3fa779a761fcb8589de912d24290d5f1a2ac87548681d23b6` |
| Scripts | `inst_run.py --short --bare-setup` (2000, XP, 7); `guest/XRUN9.BAT` with `tests/guests/rdcu-9x/vm9x.py` driven by hand (98 SE, ME) |
| Emulator | QEMU 11.1.0, TCG |
| Guests | 98 SE with NUSB 3.3: xHCI98's `t26/win98-clean.qcow2`; 98 SE without a USB stack: this project's base of it; ME: `t37me/winme-stock-base.qcow2`; 2000 SP4: `t26/win2k-clean.qcow2`; XP SP3: `t28pre/winxp-base.qcow2`; 7 SP1 x86: `t28pre/win7-base.qcow2`. Each only read; a new overlay per reading, removed afterwards |

On 98 SE and ME the Add New Hardware wizard for the controller was cancelled first, so the runs (`/yes /notray`) found no controller and installed no driver on a device: exit 3, the package and the INFs copied. The 2000, XP and 7 runs installed the controller's driver (exit 3).

## Host checks

`tests/host/test_cls.c`: 85 checks, 0 failures; `test_stk`: 674, 0; the whole of `tests/run-host-tests.ps1`: 38 suites, each OK. The text, arrival manifest and settings checks passed, `arrival.py check` 0 differences, and `src/installer` (x86, amd64 and Win16), `src/tree` and `src/wdm` built; `check-imports.ps1` passed over what was built. Not run: `src/vxd`, `src/nt`, `src/wdm/ehci` and the whole of `scripts/build.ps1` (no file of theirs is changed; its self-tests likewise).

After an independent review's fixes (a move, reparse points, an unreadable folder, ids built from tokens): `test_cls` 99 checks, 0 failures; `test_stk` 674, 0; the 40 suites, the text, arrival manifest, settings and import checks and `arrival.py check` again passed; `src/installer` and `src/wdm` built (rdc-usb-core `6e13f166bf989fcb48ff3cdc243f4936be34135a`). On the host's own Windows, a one-off program of the engine's `cls_path`, `cls_put`, `cls_move`, `cls_install` and `cls_remove_in`, taken from the source, with the copy and the deletion replaced by plain ones: a move in a run without the USB drivers took the copies and then removed the old; one whose copy failed kept the old; with `CLASS` a junction the install was refused, nothing was written, deleted or taken through it; an error that is not "not found" was not taken for absence. 13 checks, 0 failures. Of the 845 INFs of that Windows, `inst_cls_may` keeps 21, the same 21 as by the two words alone.

The guest readings above are of the build before those fixes.

## With the fixes: a move, an update, a junction, 64-bit and the Summary

Emulator readings, each single, on new overlays removed afterwards: 7 SP1 x86 (`t28pre/win7-base.qcow2`) and XP x64 SP2 (`t27/winxp64-base.qcow2`) by `inst_run.py --short --move --bare-setup`, and XP SP3 (`t28pre/winxp-base.qcow2`) by `wiz_nt.py --next 4 --drive E`; QEMU 11.1.0, TCG. Source: `dev` with `wt/inst11` merged, this branch changing only `tests/guests/installer`; `src/wdm` against rdc-usb-core `6e13f166bf989fcb48ff3cdc243f4936be34135a`. `RDCUINST.EXE` `ac0f7ecbb57abfef0f91032e35c7556f30a85bd1c9c274a86ba6f77c3f583649`, `RDCUIN64.EXE` `6ec0e84af11c416a816124a079926cf4c4a6e9aff2779a14f6a1ee4cdbe5757b`, `RDCUWIZ.EXE` `938ce7a0477580b7e9c95146ff280efe4cab14f213c2e07603c1aa434143230e`. The XP x64 package's `nt-x64` was the build's own unsigned files with no catalog, put beside `make_pkg.py`'s package by hand.

| Step | 7 x86 | XP x64 |
|---|---|---|
| Install (`/notray`) | Exit 3; the three INFs in `C:\RDCUSB\CLASS` | The same; the INFs of `nt-x64` |
| `/notray /noxhci /to C:\RDC2`, a move in a run without the USB drivers | Exit 0; "Copied ... to C:\RDC2\CLASS." for each, `C:\RDCUSB` gone | The same |
| A line added to the copy of `rdcucdc.inf`, then `/notray` | Exit 3; `rdcucdc.inf` alone copied again, equal to the package's (`fc /b` 0) | The same |
| `/notray /to C:\RDC3`, a move with the USB drivers | Exit 3; the three in `C:\RDC3\CLASS`, `C:\RDC2` gone | The same |
| `CLASS` made a junction to `C:\RJ`, which holds a changed `rdcucdc.inf`; `/notray` | Exit 2; "C:\RDC3\CLASS cannot be used as a folder: ... is not copied." for each; the listing after it has one INF in `C:\RJ`, of 10,245 bytes as before the run, and no further file; its contents were not compared | Not read: XP has no `mklink` |
| `/uninstall` after a cold start | Exit 3; "C:\RDC3\CLASS is not the folder Setup made: it is left as it is." (said twice), the junction and the file in `C:\RJ` left | Exit 3; the three deleted, `C:\RDC3` gone |

The window's Summary on XP lists, under Components, "rdcuflpn.inf: copied, not installed", and the same for `rdcucdc.inf` and `rdcurnds.inf`; read by eye from the screen dump, nothing installed.

On 7 x86 the two further updates and the junction run were made before any restart after the first install (which asked for one).

## The test set, 98 SE, a failing move and the junction compared

Emulator readings, each single, on new overlays removed afterwards, QEMU 11.1.0, TCG. Source: `wt/inst13`, with `src/wdm/class.commit` at rdc-usb-class-drivers `334f1052b558c3ea802310201378b3e73f8e13ed`, whose `uac1` `scripts/build-class.ps1` built (`rdcuuac1.sys` `314c27fb5ab8d7eaf772e8c40ff27c46867c6fe6abcef2f0c9b3aa3a55aef27d`, `rdcuuac1.inf` `57bbb6bd92ccbc9263e1666031e4cdebec416f3fad0fc71b9579e9e489d27687`); `RDCUINST.EXE` `1f2cd190af9a7cef3d0d09664768a00a33c2efb2973db4b2eee06a8141138dd6`.

**98 SE with NUSB 3.3** (`t26/win98-clean.qcow2`), `guest/XRUN9.BAT` and `guest/MV9.BAT` typed into Start, Run by a host script, the controller's wizard cancelled first:

| Run | Exit | What the output and `dir` say |
|---|---|---|
| `/yes /notray` | 3 | `rdcuflp9.inf` to `C:\RDCUSB\CLASS`; `rdcuuac1.inf`, `rdcuuac1.sys`, `README.TXT` to `C:\RDCUSB\TEST\UAC1`; the plan's line "rdcuuac1.inf: copied for testing, not installed (TEST\UAC1)" |
| A line added to the copy of `rdcuflp9.inf` (1,336 bytes), then `/yes /notray` | 3 | `rdcuflp9.inf` alone copied again, 1,332 bytes as the package's |
| `/yes /notray /to C:\RDC2` | 3 | The four copied there, `C:\RDCUSB` removed |
| A folder `C:\RDC3\CLASS\RDCUFLP9.TMP` made, then `/yes /notray /to C:\RDC3` | 2 | "... could not be copied to C:\RDC3\CLASS\rdcuflp9.TMP"; the test set copied; `C:\RDC2` kept with its `CLASS` and `TEST` |
| That folder removed, the same run again | 3 | `rdcuflp9.inf` copied, `C:\RDC2` removed |
| `/yes /wdmfree:stage audio/uac1` | 1 | "Cannot continue: free:audio/uac1: this download does not have its set." before any change |
| `/uninstall /yes` | 3 | `C:\RDC3` removed; `dir` finds none of the four folders |

**7 SP1 x86**, `inst_run.py --short --move --bare-setup`, the steps of the earlier 7 reading and two more: `/noxhci /to C:\RDC4` with a folder in the way of `C:\RDC4\CLASS\rdcucdc.TMP`, exit 2, "C:\RDC3\CLASS\rdcucdc.inf could not be copied to C:\RDC4\CLASS\rdcucdc.TMP" and "C:\RDC3\CLASS\rdcucdc.inf is kept: it was not moved.", `C:\RDC3\CLASS` keeping its three; the folder removed and the same run again, exit 0, "Copied rdcucdc.inf to C:\RDC4\CLASS.", "C:\RDC3 removed.". With `C:\RDC4\CLASS` a junction to `C:\RJ`: the run exit 2, each INF refused, `C:\RJ\rdcucdc.inf` byte for byte as before it (`fc /b` 0); the uninstall exit 3, "C:\RDC4\CLASS is not the folder Setup made: it is left as it is." said once, and the file again equal (`fc /b` 0).

Checks of this source: `test_cls` 110 checks, 0 failures, the host suites, `tests/test-checks.ps1` with the packaging's new cases, the text, arrival manifest, platform, settings, path and import checks (`rdcuuac1.sys` held to rdc-usb-class-drivers' list) passed; `src/installer`, `src/tree`, `src/wdm`, `src/wdm/ehci` and `make-packages.ps1` built. Not run: the whole of `scripts/build.ps1` (`src/vxd`, `src/nt`).

## Not read

A move or an update on ME; a junction on XP x64; 64-bit Vista, 7, 8.1 and 10 (a signed package); Vista, 8, 8.1 and 10 x86; a device bound by hand to a copied INF, before and after the uninstall; a folder `CLASS` holding another file. Task 11.30 stays open.
