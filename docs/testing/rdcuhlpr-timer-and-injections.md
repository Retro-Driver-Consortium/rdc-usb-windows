# The x86 helper's finer timer and its injections: the rig, not read yet in a guest

Task 6.2 (`roadmap.md`): what is open after `rdcuxhci-helper-and-32bit-nt.md` and `rdcuxhci-nt-followup.md` is the helper's timer service (`RdcUsbPollFineTimer` 1), the test build's injections (`RdcUsbQemuHlprInject`) and the update legs. This record holds the rig made for the first two, xHCI98's legs N1 and N3 (xHCI98 3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, `docs/contributing/design/18-msi-helper-x86.md`, section 15.12), and what was run of it. **Nothing here was read in a guest yet**: no case below has a reading, and nothing is ticked by it.

## The rig

`tests/guests/hlpr` (its `README.md`): `tests/guests/rdcu-nt`'s install of the 32-bit package, then one case a Windows start, its values set before the start that reads it (`RdcUsbInterruptMode` and `RdcUsbPollFineTimer` in the machine-wide key `Services\RdcUsb`, `RdcUsbQemuHlprInject` in `Services\rdcuhlpr\Parameters`), a stick written and compared so a polled controller has transfers, and the USB Tree's `/report`, whose counters are held to what the source says each case gives (`hl_check.py`, the source lines named at its head). Three plans: `nt5` (2000 and XP: N1, and N3's 7 and 8), `nt6a` (7 x86: N3's 7, 8 and 9 in mode 0 and in mode 2 with the finer timer) and `nt6b` (7 x86: injections 1 to 6 and 10 in mode 0).

## What was run

| What | Run | Observed |
|---|---|---|
| The rig's host self-test | `python tests\guests\hlpr\selftest.py` | `hlpr selftest: 108 checks, 0 failures`: the report's counters read in both of the Tree's layouts, an unlisted counter read as 0, the start decision's record read from the port 0xE9 line of `rdcuxhci-helper-and-32bit-nt.md`, a start's record judged (a case with no `R CASE` line, no port 0xE9 log or no record fails; a mode or delivery not the case's is named), the timer's two test words, the plans' shape |
| The build the readings are to use | `scripts\build-wdm.ps1 -Arch x86 -Flavour qemu`, `scripts\build-tree.ps1`, `tests\guests\rdcu-nt\build-rdcudev.cmd`, at this branch's first commit (the drivers' sources those of `dev`), against rdc-usb-core `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a` | Each exit 0. x86 qemu `rdcuxhci.sys` 611,837 bytes, SHA-256 `dc8ef2ab11d1ea1ef8dc0ef31107ada8ece59fa5e903a55eb4ea17193cba7492`; `rdcuhlpr.sys` 13,952 bytes, `ab17a65454c91f703bc7404773d1735d1c02ac4e9a6210adad6f31c6a829bf62`; `rdcuxhci.inf` `72c0088fc09f8043862f4f742f77e48ca77126946bcf2ba1b4c414f360da5a11`; `RDCUTREE.EXE` x86 712,704 bytes, `43389222c8af400a048c6967d959519be5988deec0f33309a02ee28fd148162d`; `RDCUDEV.EXE` x86 `11c188660b5319af58631ae7fe3fd2c3135f76d7d06df5b82ce9c4c96ce85cca` |

No driver, helper, installer or Tree source is changed by this record; the host suites were not run for it. The whole build is left to the maintainers' batch.

## Not read yet in a guest

Every case of the three plans: N1 on 2000 SP4 and XP SP3, N3 on XP and on 7 SP1 x86. The rig itself has not run in a guest, so its guest side (`guest\HLEG.CMD`, `guest\HSET.VBS`) is unproven. Also not read: the update legs, N2 (Driver Verifier), F6 text-mode Setup, Vista x86 (offered by the rig, in no plan's job), the timer's effect on the clock, and a real machine.
