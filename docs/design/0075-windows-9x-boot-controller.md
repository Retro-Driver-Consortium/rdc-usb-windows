# 0075 - The controller drivers' part of Windows 95, 98, 98 SE and ME started from a USB disk: the link with RDCUMSBV.VXD, the take-over notice, the firmware's record, the boot controller's shutdown, and one controller chosen on 98 SE and ME

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the Windows 9x USB boot handoff.** Roadmap question 1998 requires this handoff for 98 SE and ME. Question 2035 assigns its integration and readings to release 2 (11.44 and 11.44-R). Roadmap questions 1835 to 1842 record independent agreement on this design.

**What asks for it.** rdc-usb-function-drivers's design record 0049 (task 5.6 there, release 1: maintainers, "Release 1"), section 13: on firmware whose INT 13h fails under Windows, that repository's static VxD `RDCUMSBV.VXD` (a name the maintainers accepted) takes this project's controllers at its `Device_Init` with its own polled build of rdc-usb-core's cores, serves the boot disk, and hands each controller to this repository's WDM controller driver at that driver's take-over notice (its questions 1140 to 1145); the driver's core is then started with the firmware's record the VxD passes on (rdc-usb-core's record 0073, contract 0.25, `RDCU_START.Firmware`); the boot disk is served over a link this repository's drivers give the VxD (its section 3, steps 3 and 4); the boot controller is kept running, polled, to `Sys_Critical_Exit` (its section 6 and 13.6); and on 98 SE and ME the user may choose this project's driver for one UHCI or OHCI controller, an EHCI with its companions as one group (its question 1137, (b), weighed with WINUSB 1.4-pre's way at the maintainers' request). This record is this repository's half: the controller drivers and the installer. Nothing of it knows a device kind: which devices are disks is the VxD's to choose (record 0049, question 1138).

**Roadmap:** rdc-usb-function-drivers's task 5.6; this repository's task is added by the code step (section 8).

## What it was written from

This repository at `f4884e07` (`dev`), its core pin at rdc-usb-core `84efca24` (contract 0.24; `src/wdm/core.commit`), its class pin at rdc-usb-function-drivers `6dd749aa` (`src/wdm/class.commit`). `rdcuxhci.sys`: the start (`rdcu_hcd_pnp.c` 132, `HcdStartController` in `rdcu_hcd_ctl.c` 5616, `hcdStartContract` around 5126-5177, `RDCU_START.PciCommand` 0 and not valid at 5174-5175; `RdcuCtlCreate` at AddDevice, `rdcu_hcd_entry.c` 257), the platform answer (`rdcuplat.c`, `RdcuPlatIsVmm`; record 0025), the shutdown (`hcdShutWhy` in `rdcu_hcd_power.c` around 135-176, `hcdSuspendSettled` around 421, `HcdCtlShutHandBack` 5679, `hcdStopBody` 5490, `hcdRelease` 4953, `hcdHandBack` 4922; `RdcuS5HandBackWhy`, `rdcu_s5hb.c`; record 0060, section 18), the delivery (`hcdSettleDelivery` 2897; `rdcu_hcd_poll.c`; no call of `RdcuCtlDelivery`). `rdcuehci.sys`: the start (`FdoPnp` 2518, `FdoStart` 2360, `CoreAdd` 843 with its first Command read `FirstCmd`, `RdcuCtlCreate` 911, `HcStart` 653 with `PciCommand` from `FirstCmd` and `RDCU_IRQ_NONE`, 701-702), `ShutStop` 1804, `HandBack` 783, `RdcuEhciHandBack` and `RdcuEhciHandBackHc` (`rdcu_ehci_pure.c` 842, 856), one image and one core instance for UHCI, OHCI and EHCI (record 0052, section 3), its INFs (`rdcuehci.inf`: `PCI\CC_0C0320` alone, 98 SE to XP; `rdcuehcw.inf`: UHCI, OHCI and EHCI, Windows 95 and NT). `rdcucm.sys`'s `int 20h` dynalink to CONFIGMG and VMM (`src/wdm/cm/rdcu_cm_cfgmg.c`, `rdcu_cm_cfgmg.h`), the only VMM service call of a WDM image here. The installer: `take_boot` (`rdcu_inst_eng.c` around 3980, -1 on 9x), the per-devnode helper (`src/installer/di/rdcudi.c`; record 0061, section 2, item 3, and section 6), the static VxD's registry key (`pfw_key_write`, `pfw_key_is_set`, `rdcu_inst_eng.c` around 23747-23853; `INST_PFW_VXD_KEY`), the class files' staging (`instPdr`, `rdcu_inst_cls.c` 303; `stor_front_install`, `rdcu_inst_eng.c` around 35875-35913). Records 0015, 0025, 0052, 0060 (sections 4 and 18), 0061 and 0067. `RDCUPFW.VXD` and `RDCUNVSD.VXD` have no service table and no WDM caller (`UNDEFINED_DEVICE_ID`).

## 1. Finding the VxD and the link's form (question 1835)

**(a) Recommended:** the VxD keeps `UNDEFINED_DEVICE_ID` (no registered device id is needed or asked for); a controller driver on a VMM system (`RdcuPlatIsVmm`) finds it by name, `Get_DDB` with `RDCUMSBV`, by an `int 20h` call made as `rdcucm.sys` makes its own (`rdcu_cm_cfgmg.h`, the same thunk form, a new small file of `src/wdm` for both images); not found, the driver goes on exactly as today. Found, the DDB's reference data word is the address of the VxD's `RDCU_MSBV_LINK`: a versioned table (`Version`, `Size`) of entries the drivers call directly, ring 0, in the same address space: the notice (section 2), the publication of devices and the first enumeration's end (section 3), the shutdown's hand-over and the stop-and-hand-back entry's registration (section 4). The table's declaration is the VxD's, in rdc-usb-function-drivers (`src/include`, a header with no system header); this repository builds against it at its class pin, as it builds the class images. **A VxD present but not understood is not an absent VxD:** where `Get_DDB` finds `RDCUMSBV` and its table's `Version` or `Size` is one this driver does not know, or its reference data is 0, the VxD may own the controller already (record 0049, section 13.3), so the driver refuses the controller's start (`STATUS_DEVICE_BUSY`, logged `RDCUMSBV present, its link not understood`), writing nothing; only where `Get_DDB` finds no `RDCUMSBV` does the driver go on as today. **(b)** A registered device id and a VxD service table, called by `int 20h` service number: a device id is a number Microsoft assigned, which the project has none of. **(c)** `Directed_Sys_Control` messages to the VxD's control procedure: every argument through registers, and nothing the VxD can call back.

## 2. The take-over notice and the firmware's record (questions 1836 and 1837)

**Question 1836, where the notice is sent.** **(a) Recommended:** before the driver's first write to the controller or to its configuration space, and after only reads:
- `rdcuxhci.sys`: in `HcdStartController`, before `hcdStartBody` writes anything (its first write is the core's start or the BAR's decode set-up, whichever comes first, read at the build); `RdcuCtlCreate` at AddDevice writes nothing and stays where it is.
- `rdcuehci.sys`: in `FdoStart`, after `CoreAdd`'s reads (`FirstCmd`, HCSPARAMS) and before its first write (`RdcuEhciLocate` and `CoreAdd` are read here to place it exactly), once per controller, an EHCI's companions each sending their own.
The notice names the controller by its PCI bus, device and function and its vendor and device id. Its answers: **accepted** with the firmware's record (`RDCU_BIOS_RECORD`, rdc-usb-core record 0073) and whether the controller carries a disk the VxD serves; **accepted, halt not proven** (record 0049, section 13.5), the same with that mark, logged; **refused** (the VxD keeps the controller for the session); **not ours** (the VxD never took it). **(b)** At AddDevice: the controller's resources are not yet assigned, and a refusal there has no device state to report it in. **(c)** At the core's `RDCU_STEP_BEFORE_RESET`: after the core's first writes.

**Question 1837, what each answer does.** **(a) Recommended:** accepted: the driver gives the record as `RDCU_START.Firmware` at that controller's starts until one has taken it (rdc-usb-core record 0073, section 4), and for `rdcuxhci.sys` gives a `PciCommand` of its own read as `rdcuehci.sys` does today (`FirstCmd`), the record's value taking its place inside the core; refused: the start fails with `STATUS_DEVICE_BUSY`, logged (`RDCUMSBV keeps this controller`), Device Manager showing the device not started, nothing written; not ours or no VxD: as today. A record's `Id` the driver checks against the controller before it gives it, as the core checks it again. **(b)** A refused notice retried at a later start: the VxD keeps the controller for the session (record 0049, section 13.5), so a retry cannot succeed. **(c)** The record ignored and the start made as today: the firmware never given its controller back (record 0073, section 1.1). This needs the core pin moved to a commit of contract 0.25 (record 0073's code), by this repository's usual pin move.

## 3. The link: publishing devices (question 1838)

**(a) Recommended:** after an accepted notice for a controller the VxD said carries a served disk, the driver publishes to the VxD, through the link, every device its own enumeration addresses, whatever its kind, as it reports the device's PDO: the core's device handle, the address of the controller's core instance, and the entries of rdc-usb-core's host contract the VxD's class adapter calls (a table of function addresses of this image's own build of the core, with the contract version), then the first enumeration's end. The driver also answers an internal device control from a PDO's function driver, giving that PDO's core device handle, so that the storage image can name the device to the VxD (record 0049, section 3, step 4). **Two kinds of call, by the contract's contexts.** Transfers (`RdcuXferSubmit`, the cancels) and their completions are made from the contexts the contract allows for them, deferred context included, and the table gives their entries directly. The calls the contract binds to work context or to the controller's serialized work sequence (`RdcuPipeOpen`, `RdcuPipeClose`, `RdcuDevSelectConfig`, `RdcuDevSelectAlt`, `RdcuPipeReset`, `RdcuDevReset`) are never made from the VxD's contexts: the table gives a request entry instead, which queues the operation to the controller driver's own work thread, where it is made in order with the driver's own work, and signals the VxD when it is done (an event the VxD waits on by record 0049's hold, question 1130). Whether the VxD's context may wait for that while the driver's thread runs is record 0049's U3, read before this code is relied on. **Withdrawal, by the contract's ticket.** A published device's handle ends where the contract ends it: `RdcuSvcDevAbsent` (work context, the controller's work sequence, `rdcuhost.h`) returns 0 when nothing is left to wait for, or a ticket that stays meaningful until `RdcuSvcDevAbsentDone` reports it done. For a device published to the VxD, the driver's `RdcuSvcDevAbsent`: (1) completes every request of the VxD's still queued and not begun for that device with `RDCU_E_GONE`; a request executing on the work sequence at that moment (the absence may come from inside it, as a reset that fails) is not waited for: it ends as it ends, and its completion is reported to the VxD after it returns, as `RDCU_E_GONE`; (2) calls the link's withdrawal entry, a notice that never waits: the VxD marks the device gone, issues nothing more for it, leaves a held INT 13h caller waiting for the device's return under record 0049's question 1130 bound, and returns at once; (3) returns a ticket. The VxD's transfers on the device end through the core's own absence (their completions with `RDCU_E_GONE`, in the contexts the contract gives completions, never on the work sequence the absence holds); once the last has completed and the VxD's unit core for the device is closed without a call into the controller (its pipes are the core's to free with the device), the VxD acknowledges the ticket through the link, and `RdcuSvcDevAbsentDone` reports it done. Nothing in this waits on the work sequence that runs the absence. A device published again after a reset is a new publication. A device of `rdcuehci.sys` behind a hub the core serves and one of `rdcuxhci.sys` behind its hub FDO are published the same way (record 0049, question 1135). **(b)** Only mass storage interfaces published: the driver would choose by device kind, which this repository does not do. **(c)** No publication; the VxD waits for the storage image: the image is read from the boot disk after the take-over (record 0049, section 2.3).

## 4. The boot controller's shutdown (question 1839)

**(a) Recommended,** for a controller whose accepted notice said it carries a served disk, on a VMM system: at its shutdown's first notice (the S5 request, `hcdShutWhy` in `rdcuxhci.sys`, `ShutStop`'s caller in `rdcuehci.sys`):
1. nothing is settled, stopped, released or disconnected: `hcdSuspendSettled`, `HcdCtlShutHandBack`, `ShutStop`, `HcStop`, `IntDisconnect` and `HandBack` are not run for it; **and it keeps D0 and its routing:** the device power request to D3 is completed by the driver itself, success, and not passed to the lower driver (today `hcdShutFinish` passes it down, `rdcu_hcd_power.c` 247-258, and `rdcuehci.sys`'s `PowerSuspend` sets the lower state and passes it, `rdcu_ehci_pnp.c` 1855-1861), so the bus driver never powers the controller down; `rdcuxhci.sys`'s release of the ports' routing before `hcdShutWhy` is not made for it either, and is made in the stop-and-hand-back entry of step 3, before the hand-back;
2. `rdcuxhci.sys` moves the controller's delivery to polling, `RdcuCtlDelivery(ctl, RDCU_IRQ_NONE)`, on its own work sequence, where every other change of delivery is made (`rdcuehci.sys` polls already); the move failing, the controller is shut down as today, logged;
3. the driver tells the VxD through the link and registers its stop-and-hand-back entry: at the VxD's `Sys_Critical_Exit` the entry stops the controller, releases the core and makes `RdcuCtlBiosReturn` with the record taken at the start, polled, in the VxD's context, calling only the host services the poll path needs;
4. the system's S5 request is completed as today's shutdown completes it, the controller left running in D0, its routing kept, owned by this driver's core.
Which host services the poll path calls and whether each still works after `WINWDM.386`'s `System_Exit` (`WkStage2Exit`) on 95 and NTKERN's on 98 and ME is record 0049's U7; what does not is replaced in this shutdown path or asked of rdc-winwdm, by this record's next section then. Every other controller is shut down as today. **(b)** Today's shutdown with the hand-back moved: the stop before it ends the boot disk's last writes (record 0049, section 6). **(c)** No hand-back on a USB-started system: the firmware's keyboard lost in MS-DOS mode.

## 5. The UHCI or OHCI controller, or the EHCI group, chosen on 98 SE and ME (question 1840)

Record 0049, question 1137, (b): this project's driver on a UHCI or OHCI controller of 98 SE or ME only where the user chooses it for that controller, one controller instance at a time, an EHCI and its companions one routing group chosen together, ownership positively identified, the change staged for the next start. **(a) Recommended:**
- **The INF:** a new INF, `rdcuehcc.inf` (a draft name), installing `rdcuehci.sys` for UHCI and OHCI controllers on 98 SE and ME, never placed in the INF folder by this package and never naming a class code: the installer writes, for the group the user chose, a copy whose models name only that group's own hardware ids (`PCI\VEN_vvvv&DEV_dddd&SUBSYS_ssssssss&REV_rr` of each function, read from the devnodes), and installs it for each function through its per-devnode helper (`rdcudi.c`). SETUPX's `DIF_INSTALLDEVICE` copies an INF it installs from into `INF\OTHER`, where a later discovery finds it (this repository's readings of installed INFs there): the installer finds that copy after each install (by its own INF's name and contents) and deletes it with its precompiled form, so no copy is left for Windows to offer; were one left, its models would match only the chosen functions' own ids. `rdcuehci.inf` keeps its EHCI binding and gains the root hubs a UHCI or OHCI controller of this image reports, `USB\RDCUUHCI_ROOT_HUB` and `USB\RDCUOHCI_ROOT_HUB` (`rdcu_ehci_pure.c` 1267; `rdcuehcw.inf` binds them on 95 and NT), so the child of a controller the user chose is installed by Windows from the INF folder like the EHCI root hub's; ids only this image reports, so no other device matches them.
- **The group:** the installer lists the PCI functions of one device (an EHCI and the UHCI or OHCI functions beside it) as one entry; choosing it changes every function of the group, and no function alone. A machine with no EHCI offers each UHCI or OHCI controller alone.
- **Who offers it:** the boot option of section 6, ticked, and the user's choice of the entry; never ticked by itself. NUSB's EHCI rules (record 0061) stay a limit: where they leave a group's EHCI to NUSB, the group is not offered.
- **The way back:** record 0061, section 6's give-back for each function changed.
**(b)** `rdcuehci.inf` given the UHCI and OHCI class codes: Windows would offer this project's driver for every such controller at a device's install or an update, against the coexistence rule. **(c)** Not offered in release 1: a boot disk behind a UHCI or OHCI controller of 98 SE or ME not covered.

## 6. The installer (question 1841)

**(a) Recommended:**
- **The boot option:** on 95, 98 SE and ME, a box "this Windows starts from a USB disk" (roadmap questions 30 and 1841), unticked by default: the installer cannot tell a USB start on 9x (`take_boot` answers -1 there). Ticked: `RDCUMSBV.VXD` copied to `SYSTEM` and loaded at the next start as a static VxD by its key under `Services\VxD` (`StaticVxD`, `Start` 00), the way `RDCUPFW.VXD` is installed (`pfw_key_write`); record 0049 named `SYSTEM.INI`'s `device=` line, and the registry key is the same start for a static VxD, the form this installer already writes and removes; section 5's choice offered on 98 SE and ME; the limit of record 0049's question 1136 shown (inventoried installer wording approved in roadmap question 30).
- **Files:** `RDCUMSBV.VXD` and the new INF from the class pin, built and staged as the other class files are; the class pin moved to a commit carrying them.
- **Uninstall:** the key and the file removed, section 5's controllers given back.
**(b)** The box ticked by the installer's own guess: a wrong guess loads the VxD on every start of a machine started from IDE, where it takes this project's controllers at `Device_Init` for nothing. **(c)** The VxD always installed, deciding at its start: the VxD cannot tell, at `Device_Init`, whether the BIOS drive it would serve is the one Windows started from on every firmware (record 0049, U5 and U9).

## 7. How it is checked (question 1842)

**(a) Recommended:** host tests of the pure parts (the link table's version check, the notice's answers and what each does to the start, the record's `Id` check, the boot controller's shutdown decision beside `RdcuS5HandBackWhy`, the installer's group of PCI functions and its boot option's files and keys) with altered copies, as this repository's suites do; the guest readings are record 0049's (its R1 to R14) with both drivers, on 95 OSR2 under `WINWDM.386` and on 98 SE and ME, a reading that section 5's INF is never matched by Windows itself on 98 SE and ME (an unrelated UHCI controller discovered **after** a chosen group's install, with no copy of the INF left in `INF` or `INF\OTHER`), and readings that a chosen UHCI's and OHCI's root hubs are bound by `rdcuehci.inf`; host tests of the shutdown's power path (the D3 request completed, not passed down, for the boot controller alone), of the link's work requests run on the driver's thread, and of the withdrawal (a disconnect during the VxD's matching, during a queued request and during an executing reset or pipe operation whose failure brings the absence: queued requests completed `RDCU_E_GONE`, the executing one reported after it returns, the notice returning at once, the ticket done only after the VxD's acknowledgement, nothing waiting on the work sequence). **(b)** The guest readings alone.

The converter's P3 guest reading (record 0002, section 9.8, task
11.37-R) checks the generated INF's leaf and install section against
the actual SetupX InfPath and InfSection on 98 SE and ME. Read the
published INF and the binding again after cleanup. The converter's
current identity check uses the draft RDCUEHCC.INF leaf and provisional
Ehci.Dev section until that reading settles the observed identity.

### 7.1 The converter's read-only FD preflight (task 11.37)

The file contract is rdc-usb-function-drivers record 0049 section 14.4
(FD questions 1336 to 1340) and its `src/include/rdcumsbl.h`,
SHA-256 `a879c4b36aa006f66f30c8814914a0d3b83b24769d6d4ec303c7ce99e53edd7b`,
Git blob `f7dd7213b77f680848d3070128182ab4c7e7793a` (maintainers: "Accept (Recommended)"). Find exactly
one ASCII RDCU9XFD marker in each installed image. The descriptor
occupies 28 bytes from that marker.
Its little-endian 32-bit fields are size at 8 (28), version at 12 (1),
role at 16 (1 for RDCUMSC.SYS, 2 for RDCUMSIO.PDR), bridge at 20 and
handoff at 24. The two claims must agree across the images and each is
0 or 1.

RDCUMSBT.TXT is ASCII, with one space between tokens and CRLF after
every line. The version 1 lines, in order, are:

    RDCU9XFD 1
    FD <40 lowercase hex digits>
    BRIDGE <0 or 1>
    HANDOFF <0 or 1>
    RDCUMSC.SYS <64 lowercase hex digits>
    RDCUMSIO.PDR <64 lowercase hex digits>
    RDCUMSC.INF <64 lowercase hex digits>
    RDCUMSIO.INF <64 lowercase hex digits>

The FD build's `scripts/build-msfe.ps1 -BootReceipt` produces this
receipt beside its x86 images and effective INFs. Neither storage INF
copies the receipt. For a receipt-capable pin, Windows boot packaging
must carry those five files together in `98-me/` and list each
in the root `SHA256.TXT`. Preserve the FD build's exact INF bytes,
including any DriverVer stamp. The class build stages all five files
through out/class/msc. Packaging checks the receipt against the staged
storage artifacts and pin, and retains the exact bytes in 98-me/.
Receipt packaging applies when the pinned FD tree contains
scripts/msboot-receipt.ps1, introduced in FD 09cf75a5. The Windows pin
39f5a0cf supplied the script and the storage boot descriptors. See
[the task 8.8 pin reading](../testing/function-driver-pin-770293e6.md).
If the receipt is absent on an otherwise verified route, the converter
refuses and leaves the bridge proof clear.
Keep the receipt on the extracted package when it carries one.

**Earlier release 1 pin.** Function-driver pin `770293e6` supplied
the receipt script and storage boot descriptors. The
[current pin](../testing/function-driver-pin-ed39bc44.md) keeps the
receipt format and generates the receipt from the published storage files
copied into the package.

For the installed route (FD question 1336, record 0049 section 14.1),
require one started RDC storage pair with the expected bindings. Read
both hardware Enum keys and require absent UpperFilters and LowerFilters
on each. This check is limited to the Enum keys. Filter values in
Services\Class software keys and class-wide filter locations are outside
the reading. Verify the CONFIGMG parent chain from the USB instance to
the selected controller's own devnode, including intervening hubs. A
full-speed disk enumerated under an EHCI controller's UHCI or OHCI
companion fails this check when the EHCI function is selected. A filter
on either checked key or a missing or unrelated chain keeps the bridge
proof clear and has its own refusal message. The separate boot-volume
IOS correlation must still identify the system volume's physical DCB
for that route.

Compare the receipt digests with the verified package inputs and with
the installed SYS, PDR and the two applied INF copies named by their
bindings. Require the receipt claims to match both descriptors. This
establishes the FD contribution for each claim of 1. The FD handoff
claim alone never sets the source handoff proof. Only the Windows
producer can clear RDCUB9X_WINDOWS_HANDOFF, with Windows controller and
Own VxD receipts for the exact images, FD pin, core ABI and chosen
route, including the complete companion group where applicable.
FD commit 09cf75a5 publishes both claims as 0. Readings of adoption,
both drains, late writes and firmware hand-back on 98 SE and ME remain due.

## 8. The task

No task is added by this record: rdc-usb-function-drivers's task 5.6 (release 1) tracks the work, and the code step of this record adds this repository's task, with its reading task, when it is begun.

## 9. Questions

Roadmap questions 1835 to 1842: 1835 (section 1), 1836 and 1837 (section 2), 1838 (section 3), 1839 (section 4), 1840 (section 5), 1841 (section 6), 1842 (section 7). The name `rdcuehcc.inf` is a draft. The maintainers approved the inventoried wording for the box (roadmap questions 30 and 1841).
