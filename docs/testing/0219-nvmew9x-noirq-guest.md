# 0219. NVMEW9X.MPD and the no-interrupt start, emulator readings

[Design record 0219](../design/0219-cm-nvmew9x-noirq.md) lets the connection manager's 98 SE and ME no-interrupt start admit an NVMe function bound to `*IOS` and `NVMEW9X.MPD`, assumed polling-capable, with no version test. These are single emulator readings on usb4-emu's ASM4242 host model with the ASM2464 enclosure model; none is a real-hardware reading, and none stands for one.

## What was read

- `rdcucm.sys` of this branch, QEMU flavour, x86, SHA-256 `b5ca75f9ff1e2ea7ca0e2310ae203a21746e54f9242b8dc28e2fc7b85a8c5669` (the build of the code of branch head `f26bf5e31`; the driver sources are those of commit `0a6041fc9`, which removed the installed-file version read, and later commits change rig, tests and text only). The hot-plug and cold legs ran an earlier build of the same sources, `fc4dd8a25cf6adca0041084fe06bb4faefa3523ad404982d57f572595e8693b3`; the two differ only in the build's own bytes.
- `NVMEW9X.MPD` of rdc-nvmewin's driver build that was current (its file version still says 3.6.0.0; the maintainers renumbered the release 3.5, and with no version test the stamp does not matter here), SHA-256 `c59736b2405f9826ccc310ebba6b8af1da60090227be8d55757b56ef6366688d`; `NVMEWVSD.VXD` `003217020764530dc5175cb7756d92296a7e9b5b1264d6e486856d384841e8aa`. The older miniport of the 3.4 legs is rdc-nvmewin 3.4's `NVMEW9X.MPD` (92,672 bytes, SHA-256 `34d902efe5191add355b7851b5d2098d07ec9326259ce00c28e1991fe6828683`; `NVMEWVSD.VXD` `2b47e65368d8b240a1ef...`).
- usb4-emu's QEMU at its `x98simg4-usb4` head (`6535690`), `qemu-system-x86_64.exe` of a build with one added test knob, SHA-256 `e9f6e6caf0fb7ca7f53820cf5ec4d7968289bd3f15eba7cc92608a710ee4f534` (rebuilt for the final forced no-interrupt legs, same source and patch as the earlier `f8a59a4e9bd688f56804d77f6cdd976358a6f0ee4a622bb7b27e1e5ea61ff22e`; the hot-plug and cold legs ran on the unpatched build of that head, SHA-256 `9463e28f32ff198a...`, which gives the ports their pin): the environment variable `RDC_ASM_NO_INTX` makes `asm_intx_pin` leave every ASM switch port with no Interrupt Pin (as QEMU's XIO3130 ports have none). The numbering stage then finds no line of its own on the port (`XHCI_TBT_BRIRQ_PORT_NONE`), writes none to the NVMe function, and the function is the no-interrupt start's candidate. Without the knob the function is routed (line 0Bh) and the start refuses it by its header, as it did before this change.
- Guests: q35 bases of 98 SE (SHA-256 `da64f90d...83c8`, prepared by running the chipset redetection to its end) and ME (`258ad67e...4d77`), each read through an overlay; the NVMe disk is a FAT volume labelled `NV34DATA`.
- The rig: `tests/guests/cmrig` legs `nv98` (98 SE) and `nvme` (ME) of this branch, `CMLEG9.BAT <letter> nvchk`.

## The legs

Each leg installs the NVMe driver package and the connection manager by hand, hot-adds the enclosure after the desktop (cold legs: the guest is shut down and started again with the enclosure attached), then `nvchk` (the final rig runs it once, and again where it wrote no end marker, twice at most; a step with no end marker fails the leg; the hot-plug and cold legs below ran the earlier rig, which typed it three times, of which the guest ran the first): it lists the volumes, finds `NV34DATA`, copies `NVMEW9X.MPD` to it twice and compares the copies with `FC /B`.

| Leg | Result | Read |
|---|---|---|
| 98 SE hot-plug, 3.6-file MPD | PASS | `cm.hw.profile` 5, the MPD in IOSUBSYS, the data drive compares 2 of 2 equal |
| 98 SE cold, enclosure attached at power-on | PASS | as above, read on the second boot's own logs |
| ME hot-plug | PASS | as above |
| ME cold | PASS | as above |
| 98 SE, no Interrupt Pin | PASS | `cm.reenum.9x.noirq.after` for the NVMe function (state DONE, record `05000500`): admitted by its binding, with no file read; the data drive compares equal |
| ME, no Interrupt Pin | PASS | as above, the record `05000300` (state ACTIVE at the capture) |
| 98 SE, no Interrupt Pin, 3.4 MPD | PASS | admitted as the 3.6-file one was (`05000500`), no refusal; the older miniport then polled in this model: the data drive appeared and compared equal; the step ended, no hang or blue screen |
| ME, no Interrupt Pin, 3.4 MPD | PASS | as the 98 SE leg (`05000300`, state ACTIVE; the drive appeared and compared equal; no hang) |

The 3.4 legs replace the earlier "refused" legs of the version-gated build. The expectation is now "admitted; Code 10 or no drive is allowed, and so is a working drive; no hang and no blue screen" (`nvchk-old-outcome`, which records which it was). In this emulator model the 3.4 miniport started with no interrupt and the drive worked, so Code 10 was not read; whether a real machine without an interrupt gives Code 10 with an older miniport is not read (owed, below). The release notes tell users that 3.5 or later is needed.

The four forced no-interrupt legs were read again with the final evaluator (jobs `cmnv130b-noirq98-r3`, `cmnv130b-noirqme-r3`, `cmnv130b-noirq98old-r3`, `cmnv130b-noirqmeold-r3`); their verdicts above are those live runs, and their raw serial, debug-console and QEMU logs are kept. The evaluator ties the admission to the NVMe function's own BDF, read from the emulator after the numbering (`0500`, the record's high half); any refusal or failed record of that function, a header one too, fails the leg, and so does a refusal before or after the admission. The hot-plug and cold legs have no such check, passed as run under an earlier build of the evaluator, and their raw logs are not kept.

## The evaluator mismatch of the nvme36 lane

The lane saw FAIL on `usb4-profile`, `chain-numbered`, `chain-windows`, `chain-irq`, `chain-irq-set` and `accepted-stop` with `cm.profile` 0 where 5 was wanted. The causes:

- On 98 SE and ME the driver does not read the controller's ids at AddDevice (`cmAddDevice`, `RdcuPlatIsVmm`), so `cm.profile` is 0 (`CM_PROFILE_UNKNOWN`) by design; the profile the live configuration read chose is `cm.hw.profile` (`cmNhiU4Probe`), 5 on the ASM4242. The evaluator now reads `cm.hw.profile` on 9x, from the last start only, and `cm.profile` on NT. The 9x fixtures had `cm.profile` 5, which no 9x run ever wrote; they now carry the real pair.
- The chain checks read a ring snapshot taken before a re-plug; the NVMe legs take none, so those checks came back unread (None) and the leg's verdict was not PASS. The NVMe legs no longer ask them, nor the accepted stop (which is unread on 98 SE by design), and ask `nvchk-mpd` and `nvchk-data` instead.

## Host

`tests/host/test_cm_noirq.c`: 544 checks, 0 failures (NVMEW9X admitted from its binding with no version evidence, in any case; its classification; another MPD or another DevLoader refused; the routed-line refusal; Stor98's record and window unchanged; an unread Stor98 record does not hold NVMEW9X). The complete `tests/run-host-tests.ps1 -Msvc6` run with `RDCU_WDK71` set exited 0, 177 suites OK. The rig's own tests (`tests/guests/cmrig/test_*.py`): 183 tests OK. `build-wdm.ps1 -Target Cm` linked `rdcucm.sys` for x86 and amd64 in release and qemu flavours with 0 warnings, and `check-imports.ps1 -ReleaseScope 98-up` passed.

## Owed

- A real NVMe drive in a real Thunderbolt or USB4 enclosure on a real 98 SE or ME machine behind a controller whose port has no interrupt line.
- The no-interrupt start with a drive whose function is not a Thunderbolt-tunnelled one (the candidate rules are unchanged; not read).
- An older (3.4) miniport on a machine where the tunnel gives no interrupt: the emulator's no-pin model polled and worked, so the Code 10 the release notes warn of has not been read.
