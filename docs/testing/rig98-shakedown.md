# The scripted Windows 98 SE and ME readings: what the first runs showed

A short test note (light process) for `tests/guests/rig98` (its `README.md`). Every run is an emulator reading, single, on QEMU's TCG. This note says what each leg read and what was changed in the rig because of it; it does not say the legs are release readings. The rows are those of the rig's `summary.txt`.

## What was read

| Leg | Package | Result |
|---|---|---|
| 98 SE, ICH9 EHCI, qemu flavour | the EHCI build of the step 9 branch | Every required row passed: the wizard installed `rdcuehci.inf` ("USB 2.0 Enhanced Host Controller (RDC)"), the driver's log says "started, 6 ports", the devnode is problem 0 with DN_STARTED, the three companions kept Windows' driver, the token typed with the USB keyboard arrived, the stick was logged at high speed on EHCI port 3. The stick's drive was not read: the log says "no driver for this device (no class driver in this build)" and 98 SE has no mass storage driver of its own |
| 98 SE, ICH9 EHCI, release flavour | the same build, release | The same, the log row not read; the stick row from `Enum\USB` (presence) |
| ME, ICH9 EHCI, qemu flavour | the same build | Every row passed, the stick's drive included: written, read and equal on the host |
| 98 SE, UHCI alone | the xHCI package's `98-me` folder on the medium | The system's own driver on the controller ("Standard OpenHCI" on the OHCI leg), problem 0 and DN_STARTED, the keyboard's token arrived, the stick in `Enum\USB`; no drive (as above) |
| 98 SE, OHCI alone | as the UHCI leg | As the UHCI leg |
| 98 SE, xHCI | the xHCI package's `98-me` folder, release | "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" installed by the wizard, problem 0 and DN_STARTED, the keyboard's token arrived; no drive (as above) |

Each run was judged by the rig as it stood at the run. The UHCI, OHCI and xHCI runs, made before the stick row became information for 98 SE and before the xHCI description was read from a run, were judged again offline, from the same guest lines, with the evaluator as committed; the UHCI and OHCI rows above are from that second judging, and the xHCI run's own summary shows two failed rows (the description it then expected, and the stick's drive).

The 98 SE ICH9 EHCI leg (qemu flavour) and the 98 SE xHCI leg were run once more with the rig as committed at its last change to the guest-side answers; both ended with every required row passed (exit 0), the xHCI leg with its devices plugged after the desktop.

## The packages

SHA-256 of the driver files on the medium: `rdcuehci.sys` of the qemu flavour `0fb92a7aee97c1a2fe6b004d0ed597609b6e40baa28498ea011ae0d17b37ac19`, of the release flavour `096decf6838bf7660a4bddd7defb62f145a31204855cb20aaefb1d302b85d0ab` (both from the EHCI build of the step 9 branch, its `x86` output folder); `rdcuxhci.sys` of the release candidate's `98-me` folder `2ca5aa13fcce9d32238ab674fe0ab30f94b7fa43fa108a3a08c7a3a8f440e962`. The ICH9 runs and the ME run are the last of the runs of each leg made after the rig's guest-side answers settled; the evidence of each (host log, serial log, registry exports, the screens) was kept with the run and the run folders were then deleted. The display claim below rests on one kept screen, the other on a black screen kept from the clean-base reading.

## What the first runs changed in the rig

- The wizards cascade, so the first page of a wizard for a device that is not a companion controller is told apart by pixels measured from the title bar, not at a fixed place.
- The desktop of 98 SE is navy, as long a run as a wizard's title bar: a window's body must be grey. The guest's own batch window, in the top left corner, is not a dialog.
- The restart question is found by its title and answered the same each time: 98 SE asks it again after the first answer, and an Enter in place of the second No restarted the guest in the middle of the use start (the first ME run, made before this, did not finish the registry read of the use start in 420 s; the second passed).
- The CD's folder is offered twice at a copy prompt, because the Insert Disk box before the prompt takes one turn.
- All 98 SE legs use the base made with no USB 2.0 stack: on the clean base the wizard did not find `hidclass.sys` in the CD's `E:\WIN98` in two readings of the UHCI leg.
- On QEMU's xHCI with the keyboard and the stick on the command line, two readings did not get to a working desktop: on the no-USB-2.0 base the screen showed QEMU's "Guest has not initialized the display (yet)" for over a thousand seconds, and on the clean base the first reading's screen was black (a black screen alone does not say the display was never initialised); on the ICH9 set the same devices on the command line start. The xHCI leg plugs them once the desktop has been quiet. Whether the cause is the driver, the BIOS or QEMU's model is not read.

## Not read

98 FE, ME on UHCI, OHCI and xHCI (the matrix rig's `mleg.cmd` is the ME xHCI leg), a drive on 98 SE (no class driver), the EHCI legs on the release candidate's package (the candidate's `98-me` folder holds no `rdcuehci` files; the legs read the step 9 build), and a second reading of the ME EHCI leg, and of the UHCI and OHCI legs on the final rig. The 98 SE EHCI and xHCI legs were each read again on the final rig, as above.
