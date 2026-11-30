# 0021 - WINUSB 1.4-pre studied for improvements to this repository, and its output format compared

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. A study: it changes no code and no package; the bound of section 2 is built after it, on question 640's answer. Questions 640, 642 and 643 were put to the maintainers and are answered (sections 2 and 8 and "Questions"): 640 (maintainers: "Refuse above 20,416 (Recommended)"); its earlier decision, taken under the standing instruction with an independent review pending, is withdrawn. Question 641 is decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice, an independent review agreeing; it follows 640. 642 (maintainers: "All four (Recommended)"), 643 (maintainers: "My statement covers it").

**Roadmap tasks:** 1.6 (the reading), 24.5 and 24.8 (`rdcuehci.sys`), 13.5 (the downloads).

**Its number.** 0021 and questions 640 to 643 are used by no other branch or worktree of this repository.

**Written from:** this repository at `8e2a026`, whose line numbers it cites; rdc-usb-core at `81593b1` (the base of its record 0053, whose section 6 sends the items here; that record is on its branch `wt/wu14core`) and at `e5884ef`, the pin of `src/wdm/ehci/core.commit`; WINUSB 1.4-pre, the copy of `references/README.md`, "Source copies", each file by its SHA-256 in section 8; WINUSB 1.4 (its NT line, as it stood at 1.3) at `bf571d2`, compared; xHCI98 3.6.0.0 at `044021d`, its `releases/3.6.0.0` and the file list of its base download; the EHCI specification 1.0 (`references/README.md`); Microsoft's page "USB Bandwidth Allocation", "Maximum transfer size" (https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/usb-bandwidth-allocation). No text of WINUSB is copied; what is described is behaviour. Nothing was run, and no figure here is a reading.

**What is not repeated.** The roadmap, "Read again: WINUSB 1.4-pre", compares `usbdi.c` hunk by hunk (rows 1 to 21), the installer's EHCI rule, the controller's sleep and the split drivers. This record gives the rows a verdict, adds what that reading does not say (E1, E3, E8, E9 and sections 2 to 4) and takes up the files it did not read: `ntos.c`, `ntcli.c`, `usbmsc.c`, `wdmbus.c`, `wdmtree.c`, `wdmflt.c` and `ntinput.c`, each compared with its NT line's as it stood at 1.3, and the named parts of the 98 and ME bridge (`src/core/usbwdm.c`, `src/vxd/pnpusb.c`) and of `src/vxd/platvxd.c`.

## 1. The entries

Verdicts: **patch now**, **needs a design record**, **already here**, **not wanted**, **belongs elsewhere**. "Waiting" marks a change in `src/wdm/ehci`, which open branches change (`wt/q580`, `wt/hback6`). "EHCI systems": Windows 98 SE, ME, 32-bit 2000 and XP, the systems of `rdcuehci.sys`.

| # | WINUSB 1.4-pre: file, function (line) | Here now | Value | Risk | Systems | Verdict |
|---|---|---|---|---|---|---|
| E1 | `src/core/ehci.c`, `start_xfer` (191 to 226) and `qtd_fill`: a control data stage of several qTDs. Its NT line's `hcehci.c` has one, as here | `src/wdm/ehci/usbdi.c`, `Control` (742) takes up to 65,472 bytes, `StartReq` (505 to 523) submits them as one transfer, and the core makes one qTD of it (`EhciSubmit`, `FillTd`; the same at the pin) | A fix (section 2) | Low in the driver; the core's control path | EHCI systems | The fix belongs to rdc-usb-core (its I1, now its record 0055 and task 3.35); question 640's bound meanwhile, taken out at the pin of record 0055 |
| E2 | `usbdi.c`, `PipeRoom` (365), `Pump`, `StartReq` (613): up to 32 requests of a pipe on the wire where `QueueOk`, one in pieces alone (rows 2, 4, 6, 10) | `Pump` (385): one at a time | The controller goes from one transfer to the next by itself | High, and nothing until the core's EHCI queues | EHCI systems | Needs a design record, after rdc-usb-core's I2; waiting |
| E3 | `usbdi.c`, `XferDone` (419 to 433): a request that ended aborted and was not cancelled itself goes back into its pipe's queue (rows 3, 5, 7, 11, 16, 17) | The wrong request can be aborted: `CancelIrp` (624) marks the pipe, and the worker (2929) cancels what is on the wire when it comes to it | A fix of a race in a path that runs today; a path for issue 0016, not a cause | Low in section 3's form; WINUSB's form can send data twice | EHCI systems | Needs a design record, in section 3's form; waiting. WINUSB's form not wanted |
| E4 | `usbdi.c`, `ZeroCopy` (849), `Transfer` (918): a buffer whose pages are all below 4 GB given to the controller as a page list, no copy (rows 8, 9, 12, 14, 15) | Every transfer copied through a buffer of 4, 64 or 256 KB, bulk and interrupt in 64 KB pieces; the core's EHCI takes lists already (`SgMax` 1 MB; `UsbXferPhys`) | No copy, and 1 MB a transfer instead of 64 KB, so fewer completions waited for at the poll (E8) | Medium (section 4) | EHCI systems | Needs a design record; waiting |
| E5 | `usbdi.c`, `CdcDataFollows` (2474), `Plan` (2541): a CDC communications interface and the CDC data interface numbered next given as one function where no association descriptor joins them (rows 19, 21) | `XhciFuncSplit` (rdc-usb-core, `candidate/xhci98/xhci_func.c`), shared with `rdcuxhci.sys`, joins by association and by the audio rule, as Microsoft's composite parent does | The driver of such a communications interface gets its data pipes | Medium: the ids change (`&MI_00` and `&MI_01` to one), so an installed device is a new one | Every WDM system, both bus drivers | Belongs to rdc-usb-core, and needs a design record there, first a reading of what Windows' own composite parent makes of such a device on each system. CDC names the pair by its union functional descriptor, which WINUSB does not read |
| E6 | `usbdi.c`, `Plan` (2522): on 2000 a device whose device descriptor names a class given whole (row 20) | `XhciFuncSplit` keeps it whole on every system | - | - | - | Already here |
| E7 | `wdmmain.c`, `HcConnectIrq` (228); `ntirq.c`, `NtIrqConnect`: the controller starts with its interrupts off, on only after the connect; the resource list walked by address arithmetic, because GCC takes `List[1]` as one element | `rdcuehci.sys` connects none (`rdcu_ehci_pnp.c`, `IntConnect`); `rdcuxhci.sys` walks `PartialDescriptors` by index (`rdcu_hcd_ctl.c`, from 2612) | For E8 | - | 2000, XP | The order already in design: rdc-usb-core's record 0052. The arithmetic not wanted: no driver here is built with GCC |
| E8 | `ntirq.c`, `NtIrqService`: from the worker, three looks with the status pending and no handler run, or more than 200,000 interrupts a second, and the controller goes back to polling; interrupts by default | `rdcuehci.sys` polls every 10 ms (`src/wdm/ehci/README.md`, "Polling"): a bulk pipe with one 64 KB transfer a poll moves at most 65,536 bytes in 10 ms, 6.5 MB/s by arithmetic, where no wait polls in between | The largest gain of this list on `rdcuehci.sys` | Medium: record 0052's | EHCI systems | Already in design: record 0015, section 5.6, on the core's record 0052. Two notes for its code: WINUSB's `NtIrqDisconnect` does not itself wait for the DPC its handler queued, which an unload here must; its watchdog looks by calling the interrupt routine, which takes the status it finds, so a look must be followed by a poll |
| E9 | `usbmsc.c`, `SynthSigPatch` (1208) and the slot's probe (1695 to 1716); `wdmflt.c`, `FltProbe` (189) and `FltSigPatch` (387): an MBR without a disk signature is shown with one as it goes up, never written, so that 2000 and XP mount a fixed disk's partitions | No driver of this repository reads or changes sectors; the storage core of rdc-usb-class-drivers (`src/basic/storage/rdcumsco.c`, 1689 to 1691) leaves such a medium removable, as WINUSB 1.4 (its NT line, as it stood at 1.3) did | Media partitioned elsewhere show all their partitions | Medium: an invented identity | 2000 and XP where this project's storage driver serves the disk | Belongs to rdc-usb-class-drivers. Two weak points for it: the two copies make the signature by different rules, so one medium has two; and once Windows writes sector 0 (a repartition), the shown signature is written |
| E10 | `wdmflt.c`: the disks of Microsoft's `usbstor` filtered | No filter of disks here | - | A filter of Windows' own stack | 2000, XP | Not wanted |
| E11 | `ntos.c`, `ReadOne` and `OsReadFile` (294 to 346): a whole file of up to 16 MB read at `PASSIVE_LEVEL` from `drivers\WINDRVFW`, then `drivers`; its one caller is USB audio firmware (`usbaudio.c`, 2530) | No driver here loads firmware | None here | - | - | Belongs to rdc-usb-class-drivers, if a class needs firmware; the folder's name would be the maintainers' |
| E12 | `ntcli.c`, `winusbcli.h`: interface versions 3 and 4 (queued asynchronous and isochronous transfers for another kernel driver), endpoints found in every interface, the buffer kept between transfers | WDM clients use URBs; `src/nt` is retired and `\Device\WinUsbDev` is not in it | None on 98 SE to 10: the URB interface is the system's own | - | NT 3.1 to 4.0 | Not worth work (retired, question 493); a fact for rdc-winwdm |
| E13 | `src/core/usbwdm.c`, `start_xfer` (429) and `pipe_release` (349): on 98 and ME, requests kept in order behind one in pieces; `src/vxd/pnpusb.c`, `wdm_pages` (488): the caller's locked buffer as physical pages from the VMM's page tables | Both bus drivers are WDM there, with no bridge. The order is kept (one request at a time, the next piece ahead of the queue); the page list is E4, by documented calls | The order rule is a check for E2's record | - | 98 SE, ME | Already here for the order; the rest not wanted |
| E14 | `src/core/usbwdm.c`: the bridge's table allocated when first used, to make the Windows 3.x VxD smaller | A WDM image has no such limit | - | - | - | Not wanted |
| E15 | `src/vxd/platvxd.c`, `calibrate_tsc` (648), `pit_tsc_10ms` (629): the waits for the VMM's clock bounded, PIT channel 2 the fallback | `src/vxd` calibrates no TSC | - | - | 95 | Not worth work (the host retired, question 493); section 7 |
| E16 | `platvxd.c`, `plat_kbd_leds` (2220): the PS/2 keyboard's LEDs no longer written behind VKD; a PCI device on an emulated card's line named in the log | `src/vxd` writes no PS/2 keyboard LED | - | - | 95, 3.x | Not worth work (retired); section 7 |
| E17 | `ntinput.c`, `NtOsVersion` and the flags (668 to 750): wheel and X-button flags never sent to the NT 3.x and 4.0 window manager, which does not know them and could hang its input thread | `src/nt/ntinput.c` (621) | A fix on a retired host | Low | NT 3.1 to 4.0 | Not worth work in `src/nt`; a fact for the HID mouse on rdc-winwdm |
| E18 | `wdmbus.c` (530 to 600), `wdmtree.c` (927 to 998): services by a table of names, a node of the other build moved to this one's service | Every devnode is bound by INF | - | - | - | Not wanted |
| E19 | `wdmmain.c`: on 2000, text-mode Setup loads the disk's driver and does not use its `[HardwareIds.scsi.*]`, so WINUSB takes the controllers itself (its NT line as it stood at 1.3 too) | `txtsetup.oem`'s `RDCUXW2K` (record 0012, section 4) | - | Undocumented detection calls | 2000 | Already here in another form |
| E20 | `usbdi.c`, `IfBusInfo`: the controller's name at level 1, `WINUSB` (row 13) | `USBNT` (1949) | Another project's name shown to a client | Low | EHCI systems | Record 0020's question 529 carries it; waiting |
| E21 | `src/nt/split/infcheck.py`: one program that checks INFs (model, install and service sections, decorations, `CopyFiles`, `DestinationDirs`, `%strings%`) | `make-packages.ps1` checks `[SourceDisksFiles]` and 8.3 names, `build-ehci.ps1` the EHCI INF's rules, `check-settings.ps1` the settings | The rest: a named section that is missing, an install section without its services, an undefined `%string%` | Low: read-only, run on the host | Every INF | Needs a design record: the rules written from the WDK's documentation, 98's forms included (the program covers NT only), as a check of its own. Not built here: `wt/inst11` changes INFs and the packaging it would judge |

**Patches now: none.** Each entry was held to the task's three conditions: low risk, host-testable, and outside the files open branches change. E1's driver part, E3 and E20 are low risk and in `src/wdm/ehci`; E21 needs its record and meets the packaging; E5, E9 and E11 are other repositories'; the rest have nothing to patch. What waits is described in sections 2 to 4 for the branch that takes it.

## 2. E1: control transfers on `rdcuehci.sys`

**What happens now**, read from the source, not on a guest. The data begin 64 bytes into a block of `MmAllocateContiguousMemory` that starts on a page, so at offset 64 of a page.

- **Up to 20,416 bytes** (`5000h` less 64): one qTD within its five pages (EHCI 1.0, section 3.5.3).
- **20,417 to 32,767 bytes:** the qTD asks for more than its five pages hold, beyond what software may store. What a controller does then is not defined; QEMU's stopped (`testing/control-transfer-lengths.md`).
- **32,768 to 65,472 bytes:** Total Bytes to Transfer is 15 bits, so the length's bit 15 falls on the data toggle's bit, which is set already, and the controller is asked for 32,768 bytes less than the client wants (none at 32,768 itself). Above 53,184 bytes even that is more than five pages. Where it completes, `CheckQh` counts the whole length less what is left, 32,768 too many, and `XferDone` copies that many bytes to the client: inside the buffer and the client's length, but the last 32,768 of them not from the device, an earlier request's among them.
- **65,473 to 65,535 bytes** are refused by `Control`, as WINUSB 1.4 does, although `wLength` may hold them.

rdc-usb-core's record 0053 says 16,384 bytes, safe at every offset; here the offset is known and the limit is 20,416.

**What Windows' own stack carries**, by Microsoft's page: 64 KB at high speed and 4 KB at full and low speed on XP, Vista and 7; on 2000 4 KB on the default endpoint (its column names OHCI alone). 98 SE and ME are not on it. That is documentation, not a reading of a binary. **Read since** (`testing/control-transfer-lengths.md`; emulator readings, single): 98 SE, ME, 2000 SP3 and SP4 and XP SP3 each carried 4,096 bytes on the default pipe and refused every longer length read, with `USBD_STATUS_INVALID_PARAMETER` (80000300h) and `STATUS_INVALID_PARAMETER`, at every speed read. The page's 64 KB on XP was not found at high speed; 4,096 was.

**Recommendation** (question 640). `AGENTS.md`'s rule is against a check stricter than the system's own, and by that page XP's stack carried at high speed what this driver cannot, which the reading above did not find. The answer stays to carry it: rdc-usb-core's I1 (its record 0053, section 4.1, replaced by its record 0055), built and pinned before `rdcuehci.sys` is in any release. Until then the request is not served either: its result is undefined, or a wrong count with another request's bytes in it. So, until the pin has I1, the driver ends exactly the request whose data stage one qTD cannot hold, worked from the buffer's own offset (`5000h - ((Pa + 64) & FFFh)`) and not from a constant, before anything reaches the controller, with the status `Control` gives above 65,472 bytes and one log line that names the length and the limit. It refuses nothing the systems' own stacks were found to accept, so it keeps `AGENTS.md`'s rule; nothing below it changes, at any speed. (This study first called it a limit of the host and not a check of the client, when XP's stack was taken to carry 64 KB; the maintainers answered on the reading instead.) Its words in the known limitations are the maintainers'. The commit that moves the pin to I1 takes it out and raises the cap to 65,535; that needs the 256 KB buffer, whose failed allocation must then end the request, where today the worker tries again at each pass.

**Built** (question 640, answered by the maintainers; "Questions"): `Control` in `src/wdm/ehci/usbdi.c`, by `RdcuEhciQtdHolds` in `rdcu_ehci_pure.c`, with a host test (offsets 0, 64 and FFFh, the length at the bound and one above). It is the last thing before the request is queued, so a request the driver answers itself, one for a gone device and one the sibling rule refuses have their answers of before. The offset given is 64, where the data of every such request start, since each block starts on a page. Read on guests: `testing/control-transfer-lengths.md`, "With question 640's bound". **Taken out since**, by the move of `core.commit` to rdc-usb-core `46435a5`, which has record 0055: the two pure functions and their test went with it. The cap is not raised to 65,535 with it: that needs the 256 KB buffer and an end for a request whose buffer cannot be had, which wait for a record of their own (question 746, decided under the maintainers' standing instruction, an independent review agreeing); the 63 lengths above 65,472 are refused as before.

## 3. E3: the request that was cancelled, and only it

`CancelIrp` cannot unlink, so it sets `CancelSeen` on the request and `Abort` on the pipe, and the worker cancels the pipe in its next pass. In between the request may end by itself, `XferDone` start the next one, and the worker then abort that.

**WINUSB's remedy is not taken.** It starts an aborted request again when no earlier piece of it is done. That is not "nothing sent": the core ends an aborted transfer with a count of 0 whatever moved (`UsbCancelPipe`, lines 410 and 422 at the pin; `EhciCancel` gives a count only where it finds the transfer complete). A bulk OUT of which the device had taken packets is sent again from its start; a bulk IN loses what had come. With one request a pipe that happens only in the race; with several (E2) at every cancel. A restart is sound only where the core says that no packet moved, or once the core cancels one transfer of several (its record 0053, I5).

**The remedy for one request a pipe**, which needs nothing of the core: the worker clears the mark and reads `CancelSeen` under `UdLock`, the lock it is written under (`CancelIrp`) and the lock `Pump` and `XferDone` change the pipe's requests under, and calls `UsbCancelPipe`, with no lock held, only where one of the pipe's requests on the wire has it. `OsLock` (the host's `GlobalLock`, not `UdLock`) is taken inside `UdLock` where the look walks the core's queue (`P.Cur` and what follows), since it is the core's queue that lock protects; the order is the one `Pump` has through `UsbSubmit`, and the reverse is never taken, since the core calls a completion with its lock released. The locks alone do not hold the state until the cancel: `UdLock` is let go before `UsbCancelPipe`, which takes `OsLock`. What keeps the request on the wire between them is `CoreMutex`: the core hands completions out in `UsbPollAll` alone (`UsbXferDone` only queues them), and the worker's pass holds that mutex, so if every caller of `UsbPollAll` holds it too, as the code's record must show (`rdcu_ehci_os.c`, the event wait; the core's own), no `XferDone` runs, so no next request starts, between the look and the cancel. A transfer the core has already ended but not yet handed out has left `P.Cur`; `UsbCancelPipe` then finds nothing and ends nothing. A cancel after the clear sets the mark again. On an isochronous pipe the whole pipe is cancelled when any has the mark, as now. `AbortPipe` and `ClosePipes` are unchanged.

Tests: the decision as a pure function over the pipe's list, with a host test: the request complete before the pass, none to cancel; the next one started, not aborted; the same one still on the wire, aborted; two marks in one pass; an isochronous pipe. Then issue 0016's next reading may run with it.

## 4. E4: what its record must answer

1. **The client's pages while a transfer is kept.** The core keeps a transfer whose unlink is not answered (its records 0015, 0016, 0036 and 0038); the driver then keeps its own buffers (`RdcuEhciDmaKept`). With the client's pages on the controller it is the IRP that must not be completed.
2. **How the pages are found on 98 SE and ME.** WINUSB reads the MDL's page array, whose form on 98 is the kernel's own and not read; `MmGetPhysicalAddress` over the system address this driver maps already (`ClientBuffer`) reads no array and is imported already. Whether it is right for every buffer 98 SE's class drivers send is a reading.
3. **No adapter object.** Physical addresses used as bus addresses, as the driver's own buffers are now; pages at or above 4 GB (PAE) copied as now.
4. **What stays copied:** an empty buffer, an MDL chain, a length beyond the MDL's, control and isochronous requests.

## 5. Retired folders: no work

- **`src/nt`** (question 493): E12, E17, and the NT halves of E7 and E8 (`ntmain.c`, interrupts on by default).
- **`src/ntwdm`** (question 491, stopped): nothing of WINUSB bears on it.
- **`src/vxd`, the Windows 95 host** (question 493): E15 and E16. `src/vxd/pfw` is not the host, and WINUSB has no counterpart.

Their systems go on through rdc-winwdm (section 7).

## 6. The output format compared

Read: WINUSB 1.4-pre's `bin` (134 files: `DOS` 14, `WIN3X` 14, `WIN9X` 24, `NT` 82; the images listed with 7-Zip), `README.md` ("Installation", "Repository layout"), `MANUAL.md` (section 3b), `MANUAL-NT.md` ("Windows 2000 and XP", "The split drivers", "Installation", "Installing Windows with WINUSB"), `src/bin-layout.txt`, `src/nt/build/mkdist.sh` and `mkoem.py`; xHCI98 3.6.0.0's `releases/3.6.0.0`, its `readme.txt`, `INTEGRATE.TXT` and `INSTALL.BAT`, the base download's file list (95 files), and its design record 36, section 2; here `scripts/make-packages.ps1`, `make-f6-floppy.ps1`, `sign-test.ps1`, design records 0002 and 0012, `using/integration.md`, `releases` (nothing published).

| Point | WINUSB 1.4-pre | xHCI98 3.6.0.0 | Here now |
|---|---|---|---|
| Top level | `bin\DOS`, `WIN3X`, `WIN9X`, `NT`, the manuals, `LICENSE` and the source in one tree; the `bin` tree must stay together, the installers take files from the folders beside them | `98-me`, `nt-x86`, `nt-x64`, `tools`, `USBDRV`; `SETUP.EXE`, `INSTALL.BAT`, `readme.txt`, `INTEGRATE.TXT`, `LICENSE` | `out\pkg\<flavour>\98-me`, `nt-x86`, `nt-x64`, `tools\rdcuinst`, the floppy images; no licence, readme, integration text or `SETUP.EXE` |
| What a folder holds | All of a family's drivers, tools and manual; shared files repeated in each | What that family installs and nothing else | As xHCI98 |
| Windows 3.x | `WIN3X`: two VxDs, 16-bit drivers and programs, `OEMSETUP.INF` (the mouse driver alone, for Windows Setup's "Other mouse") | None | None (question 141: rdc-usb-dos) |
| 95, 98, ME | `WIN9X`: three VxDs (`WINUSB.VXD`, `WIN4G.VXD`, `WINUCOM.VXD`), the IOS port driver, the WDM bridge, nine INFs, tools | `98-me`: 98 SE and ME; `cm`, `stor98` below it | `98-me`: 98 SE and ME |
| NT 3.1 to 4.0 | `NT`: one image, its tools | None | In no package (`src/nt` retired) |
| 2000 to 10 | `NT\2kxp`: one image per architecture under `i386` and `amd64`, four INFs; `NT\SPLIT`: 15 images per architecture, 12 INFs, a second way to install, never both at once | `nt-x86`, `nt-x64`, with `cm`, `cm\tbnet` and `stor98` | `nt-x86`, `nt-x64`, flat, the class drivers beside the controllers' |
| Class drivers | In the one image; in the split set an image and INF each | `USBDRV`, installed when ticked; free and non-free sets in larger downloads | In every family folder (record 0012, section 11) |
| 64-bit signature | None; the split INFs name catalogs that the release does not hold | Test-signed images and catalogs, the certificate beside them | Test-signed by `sign-test.ps1`, the certificate beside them |
| F6 floppies | Three finished 1.44 MB images (`WINUSBNT.IMG`, 4 files; `WINUSB2K.IMG` and `WINUSB64.IMG`, 8 files each), everything in the root, a `README.TXT` and a tag file on each; the same files in `OEMDISK\NT`, `2KXP`, `XP64` for nLite | No image: `txtsetup.oem` in each NT folder, the user copies the folder's root files | `rdcu-f6-x64.img` from the build; `rdcu-f6-x86.img` only with the user's CD (`-CdI386`); in the root; the tag is the driver's image; no text on it |
| Microsoft files on a floppy | None needed: WINUSB carries its own keyboard, mouse and disk drivers | Three from the user's CD for the USB keyboard entry | The same three, the default entry (question 128) |
| nLite, NTLite, DISM | nLite, from the flat `OEMDISK` folders; its manual says why a floppy with the driver in `\I386` stopped Setup | `INTEGRATE.TXT` in the download: which folder, Textmode or PnP, `/Recurse` | `using/integration.md`, in no package; the folders are flat |
| How a user installs | `INSTUSB` from DOS or a DOS box, then Device Manager and Have Disk for each controller on 95 to ME; `usbinst /install` on NT to XP, with `/all`, `/ehci`, `/noehci`, `/split` | `SETUP.EXE` on every Windows; by hand from Device Manager and the family folder; `INSTALL.BAT` for scripts | By hand from the family folder; `RDCUSCR.EXE`, `RDCUSC64.EXE`; the window and `SETUP.EXE` are in `src/installer`, not in the packages |
| Uninstall | `UNINUSB`, with the files it replaced kept as `*.WNU`; `usbinst /remove` | Add/Remove Programs | The same engine |
| Manuals | A 105 KB text for DOS and 9x and a 114 KB text for NT, in three folders | One `readme.txt` for the whole download, a short one per tool | None in the package |
| Reproducible, checked | Floppies by `mformat` and `mcopy`, dated by the build; the size checked; `infcheck.py` for the split INFs | A cut by script; a published version's folder never edited; `downloads.txt` pins the packs it carries | The floppy byte for byte the same from the same package; 8.3, duplicate names and every INF's file list checked |
| Size | 14.0 MB in `bin`, 11.4 MB of it `NT` | Base download 10.7 MB, 5.2 MB packed | Not measured |

**What each does better.** WINUSB: every floppy image finished and explained on the floppy itself, its own tag file, and the floppy's files also as a folder; one tree for every system. xHCI98: one installer window from 98 SE to 10, and everything a user needs to read in the download (readme, licence, integration); a folder never holds a file its Windows cannot use; published folders are never edited. Here: the floppy reproducible byte for byte; the class drivers always in the folder a user points Windows at; more of the package checked by the build.

**What is not wanted of WINUSB's.** Two exclusive sets of the same drivers; one `NT` folder for NT 3.1 to 7; unsigned 64-bit images with catalogs named and missing; the same manual in several folders; a controller handed back to Windows unasked (record 0015 asks; question 171).

**Recommendation** (question 642, answered (maintainers: "All four (Recommended)"); nothing is changed by this record). Keep the layout of record 0012, which is xHCI98's, and do not take WINUSB's. Add to it, each with its names and words the maintainers':

1. At the top of each download a readme, `LICENSE` and the integration guide as a text, as xHCI98's has, and `SETUP.EXE` once it builds.
2. On each F6 floppy a short `README.TXT`, as WINUSB's has: which Windows, which keys, which entry.
3. A tag file of its own per architecture on each floppy instead of the image's name: both floppies' tag is `\rdcuxhci.sys` now, so the disk of the wrong architecture is taken for the right one.
4. A list of the release's files with their SHA-256, made by the packaging script and kept in `releases/<version>`, and xHCI98's rule that a published version's folder is never edited.
   Release 1's file list is in `releases/README.md`, and its files are in `releases/0.1.1.0/`.

Not recommended: per-system folders with repeated files, an `OEMDISK` copy (the family folders are flat, so nLite takes them as they are), a 32-bit floppy without the CD's files as a second image (question 128 chose the entry that needs them, and 2000 always needs it by xHCI98's guide), one INF per class of controller. Points 2 to 4 meet the packaging, which `wt/inst11` changes: waiting in any case.

## 7. For other repositories

- **rdc-usb-core:** E1 (its I1), E2 (I2, I6), E5; for I5, that an aborted transfer's count is 0 whatever moved (section 3).
- **rdc-usb-class-drivers:** E9 with its two weak points, E11, E17.
- **rdc-winwdm:** E12, E17; for its Windows 95 backend E15 and E16.
- **rdc-usb-dos:** E13 for its own Windows 95 driver if it takes a bridge (a request in pieces holds its pipe; the pages of a buffer read from the page tables only while it is locked); E14; E15 and E16 for its VxDs; E9 and E17 as facts; the `WIN3X` folder's `OEMSETUP.INF`, the manuals as text files (`MANUAL.TXT`, `WINUSB.TXT`) and the rule that the `bin` tree stays together, for its own packaging.

## 8. Provenance

WINUSB 1.4-pre's `LICENSE` is the GPL version 3 text; the maintainers state GPL-2.0-or-later (`legal-provenance.md`, "The sources"). Both stand there; question 643 put it to the maintainers again (maintainers: "My statement covers it"). No text was copied; behaviour is described, and a change proposed here is to be written from the specifications and the kits' documentation. Nothing arrives; `legal-provenance.md` gains question 643's answer alone, in the WINUSB 1.4-pre row of "The sources".

| File of WINUSB 1.4-pre | SHA-256 |
|---|---|
| `src/core/ehci.c` | `8d71b68b82491a7781374a94b9e7587572051984fc51e77dac82711789ea95db` |
| `src/core/usbwdm.c` (in part) | `2eed3f050dbd671b47fb30a96bc420a5c0ea89ea3d76510230613de78ea4d6a4` |
| `src/vxd/pnpusb.c` (in part) | `40f96cd924be7f3a6fc9a52f8057248d3677dcee527fe35a79f9c40bf5a0ddc2` |
| `src/vxd/platvxd.c` (in part) | `afb3af6d186087f304cbdada994c013d70381ca426dfe39fa324df5ab69685df` |
| `src/nt/src/usbdi.c` | `f3a5fb43ebaee4361449ea809d1e299f3049785162a2fda62a875fd89a738043` |
| `src/nt/src/usbmsc.c` (in part) | `495758339f9777e0825abf49a2bb7420f41ad75b9246448b61517cc3c38ed799` |
| `src/nt/src/wdmflt.c` | `c61f25e1997f47ff3c33a14bc615c1d6d3037b586907505d3017b84702bcb63f` |
| `src/nt/src/wdmmain.c` | `fc513a4dd52abf9320f6dd15d6585c5be4867defa5729747ba0126e916281c6b` |
| `src/nt/src/wdmbus.c` (its differences) | `69646039d01ee40214768ce5eaf926cd9df060595cb46cfdd860c53683d96922` |
| `src/nt/src/wdmtree.c` (its differences) | `4d6131c70c096e686142cf1840760823e831e4988adb008fb8147250fe9dbaf7` |
| `src/nt/src/ntinput.c` (its differences) | `e6d9ffdf324110ebee6f7e8b45ea1a5fcf9ba44a7428210310276604ed73d50b` |
| `src/nt/src/ntirq.c` | `f37207646a5eec4a503e008e8f09fc99d2adbc9dcc97b836d9a50da4fb05f205` |
| `src/nt/src/ntos.c` (its differences) | `0a1d86b88564e52ea0982d616292ea9a25d8cf0f9835605b3487f0cddd2db714` |
| `src/nt/src/ntmain.c` (its differences) | `f1d9c7189356ac2e04f1692ebc1e7b4e9013a1e0782289b33584451621afa62e` |
| `src/nt/src/ntcli.c` (in part) | `f72b2af8b4ea0a122c4e4bee05e6929ddd1cc0cdba0265ad1adc8887783814f2` |
| `src/nt/src/winusbcli.h` (in part) | `bc8806707f0a4c5d3967d709e3eed41855565ecb215b671e5d3460d8d2d9f415` |
| `src/nt/src/usbaudio.c` (one call) | `8602cc4890096b1f8198ad589657dd03fa4b0c186adab2a9a615e0f440e1aab0` |
| `src/nt/split/infcheck.py` (its head) | `2adbc25430537fc980ce73b2f92695c673d4e5af16ebbb29689e8e98144ef679` |
| `src/nt/build/mkdist.sh` | `5c55c3ce869183a8188a35f11999226f3212d4672bc36133bb04e1fad353ba97` |
| `src/nt/build/mkoem.py` | `784a84e05ede163582bf512d92836eda94fd2ec99249dbc9e4f7b5e3ef36976f` |
| `src/bin-layout.txt` | `20c6ffb45127472648b3d995958d4b99595c4588bf69d1f4a0f892db306c2cc7` |
| `src/inf/OEMSETUP.INF` | `8ce455d3c5a76ee3cfeda22873291c868baa4c891cdf0c25d2b9e7b147af161b` |
| `bin/NT/WINUSBNT.IMG` | `99fd903082e7412b67ed9822db836ed2277d824bb9b11c2cf974a243532102e8` |
| `bin/NT/WINUSB2K.IMG` | `a6b0d938cd750d579f29ee853f21909691bc40a317ee5dd9231779c2e0d5681c` |
| `bin/NT/WINUSB64.IMG` | `85ddd07bfafdde567309f4d4d74bbf217d574f0c1f9778d95a97bf5843339f7d` |

The other files named are in `references/README.md`.

## 9. How it is tested

Nothing is built. This change is held by the text check and the arrival check; sections 2 and 3 name the tests of the changes that wait.

## 10. Questions

The roadmap's questions 640 to 643 carry them in full.

- **Q1 (640). Control transfers above one qTD on `rdcuehci.sys` until rdc-usb-core's I1** (section 2). (a) Exactly those ended in the driver, as a limit of the host, until the pin carries I1, I1 before any release. (b) Nothing changed until I1. (c) I1 at once, and `rdcuehci.sys` offered to nobody before it. Put to the maintainers again with the test, as: "Question 640 again, with the test. Windows' own USB stack on 98 SE, ME, 2000 SP3/SP4 and XP SP3 carried 4,096 bytes and refused every longer control transfer tried, in an emulator. Our EHCI driver carries up to 20,416, breaks QEMU's controller at 20,417, and from 32,768 fails the request after overwriting the caller's buffer with zeros or earlier requests' bytes. The core fix is built and in review. Until it is pinned, what should the driver do?" Answered (maintainers: "Refuse above 20,416 (Recommended)"), the option's description "Only what one descriptor cannot hold is ended, with the status those Windows stacks use and a log line. It refuses nothing they were found to accept, so it keeps the do-not-refuse rule. Removed when the fix is pinned." That is (a); the earlier decision under the standing instruction is withdrawn, and so are the words "as a limit of the host".
- **Q2 (641). The order of what waits for `rdcuehci.sys`**, following Q1. (a) E1's limit and E3 first, then E8, E4, and E2 after rdc-usb-core's I2. (b) E4 and E2 first, for throughput. Decided as (a), the recommended option, under the standing instruction.
- **Q3 (642). The packages and downloads after this comparison** (section 6). Answered (maintainers: "All four (Recommended)"), (a).
- **Q4 (643). The licence text of the copy** (section 8). Answered (maintainers: "My statement covers it").
