# The USB stacks a Windows system already runs: what detection can read

What Windows 98 SE, ME, 2000 SP4, XP SP3, XP x64, Vista SP2 and 7 SP1 (32-bit and x64), NT 4.0 and NT 3.51 show about the USB host controllers they serve, read in QEMU guests with a read-only probe: the facts the installer's detection (design record 0002, sections 7 and 8; roadmap tasks 11.21 to 11.28) is to be written against. Every reading here is an emulator reading, in QEMU 11.1.0 under TCG, on QEMU's emulated controllers; each cell was read once unless it says otherwise. Nothing was read on a real machine. No installer code was written; the probe and its drivers are in `tests/guests/detect/` (its `README.md`).

## Answer

1. **On 2000 to 7 the configuration manager answers the question for each controller, and the registry alone does not.** A controller is served when its device node is located as present (`CM_Locate_DevNode`, normal), its status has `DN_STARTED` (0x8) and its problem is 0, and its `Enum` key names a driver key and a service; the service and its image name the driver. Every other state showed as one of three distinct answers: present with a problem and a binding (bound, not working: problem 22 disabled, 32 service disabled), present with no binding (problem 1 or 28), and not present (a phantom: every key of its binding left in place). Read on 2000 SP4, XP SP3, XP x64 SP2, Vista SP2 x86 and x64, 7 SP1 x86 and x64, each the same way (table 1).
2. **On 98 SE and ME the same rule holds through the configuration manager, with the driver key's `NTMPDriver` naming the driver, and that file must be there.** Problem 22 (disabled, live or in the hardware profile), 2 (the driver key's file missing) and 28 (no driver) were read; a controller left behind keeps its `Enum` key and driver key and has no device node (table 2).
3. **Record 0002's statement that the configuration manager's answer "stops at the first id" on 98 SE does not hold as read.** `CM_Get_DevNode_Registry_Property` gave every hardware and compatible id, each ended by a zero, in a value typed `REG_SZ` with the returned length left at the caller's buffer size; a reader that takes the type at its word sees only the first id. Read on 98 SE and ME (section "The id lists").
4. **The exact class entry is in the compatible ids, never in the hardware ids, on every system read.** Hardware ids carry the class only qualified by vendor and device (`PCI\VEN_8086&DEV_24CD&CC_0C0320`); `PCI\CC_0C03xx` itself is the sixth of seven compatible ids (NT and 9x alike).
5. **Files and keys prove nothing alone, both ways.** A controller removed from the machine kept its `Driver` value, driver key, service and image on every NT-family system and its driver key and files on 9x; and on 98 SE, just after NUSB 3.3's own uninstall, both EHCI controllers still read started with problem 0 while `usbehci.sys` was already deleted; after the restart they read problem 2 with the driver key still naming `usbehci.sys` and `USB2.INF`.
6. **On NT 3.51 and 4.0 nothing in the registry or the configuration manager shows which driver holds a controller; WINUSB 1.4 (its NT line, as it stood at 1.3) itself can say.** NT 4.0 SP1 has `CFGMGR32.DLL`, but its tree holds only `ROOT\LEGACY_<service>` nodes (`ROOT\LEGACY_USBNT\0000`, started, where WINUSB 1.4 runs); NT 3.51 has no `CFGMGR32.DLL`. No `Enum\PCI`, no `RESOURCEMAP` entry of WINUSB 1.4's, `DESCRIPTION` names the PCI bus only. WINUSB 1.4's own report (`usbtree /dump`, its `\\.\UsbNt` device and `IOCTL_USBNT_QUERY_TREE`) listed all ten controllers by bus, device and function on both systems.
7. **NUSB 3.3, NUSB 3.6 and none differ on 98 SE in files the classifier can read** (section "NUSB on 98 SE"); the storage binding has the same shape under NUSB 3.3 and under ME's own drivers, and NUSB's uninstall leaves the storage binding and files in place.

## What was read

| | |
|---|---|
| Probe | `tests/guests/detect/guest/rddet.c` at commit `9e906309d85f2ef5cc1f46d107d069c46063c48b` of branch `wt/detect-facts` for every reading but 98 SE's from boot 7 on, which ran the build of commit `b3221bd` (it adds the ids after the first zero, section "The id lists"). x86 image built with Visual C++ 6.0, amd64 with WDK 7.1 (`build-rddet.cmd`); x86 SHA-256 `e2f78442c5db0b7f68711ab0c3a9be862df9069c9cce36c69c0f608d6ef88dd5` (first) and `16924ec9a6edb664003acbe4125d9f206222a6a153d5176fd7f0a69ca3c0ff9b` (second) |
| Changes made in the guests | `RDCUDEV disable` and `enable` (`tests/guests/rdcu-nt/guest/rdcudev.c`, `DIF_PROPERTYCHANGE`) on 2000 to 7; `E0CM disable` and `enable` (`tests/guests/guest/e0cm.c`, `CM_Disable_DevNode`, `CM_Enable_DevNode`) on 98 SE and ME; the OHCI driver's service `Start` set to 4 and back to 3 with `regedit /s`; on 9x the hardware profile's `CSConfigFlags` set to 1 and back, the OHCI driver file renamed and back; NUSB's installer and its uninstall string; the host's taking away of three controllers. Nothing else |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG |
| Controllers | `piix3-usb-uhci` at 00:05.0, `pci-ohci` at 00:06.0 and 00:07.0, `usb-ehci` at 00:08.0, `ich9-usb-ehci1` at 00:09.7 with `ich9-usb-uhci1` to `-uhci3` at 00:09.0 to 00:09.2 as its companions, `qemu-xhci` at 00:0a.0, `nec-usb-xhci` at 00:0b.0: two of one type twice (two OHCI; two EHCI) and four UHCI. 9x guests had a `usb-storage` stick on the PIIX3 UHCI's port 1 from boot 1 on |

| Guest | Image (only read; a fresh qcow2 overlay per reading) | Machine | Readings |
|---|---|---|---|
| 98 SE | xHCI98's `t26/win98-clean.qcow2` (98 SE 4.10.2222 A with NUSB 3.3; `rdcuxhci-first-reading-9x.md` gives its SHA-256) | `-machine pc -cpu pentium3 -m 256` | 11 starts, 15 reports |
| ME | xHCI98's `t37me/winme-stock-base.qcow2` (4.90.3000; the same record) | the same | 6 starts, 6 reports |
| 2000 SP4 | xHCI98's `t26/win2k-clean.qcow2` (`rdcuxhci-first-reading-nt-family.md`) | its "Guests" table | 4 starts, 6 reports |
| XP SP3 | xHCI98's `t28pre/winxp-base.qcow2` | the same | the same |
| XP x64 SP2 (5.2.3790) | xHCI98's `t27/winxp64-base.qcow2`, SHA-256 `68a3c6049d0407e80db9e7e8f10b7a61d0e8f5ce6206d43be79fe1290a799f13` | `-machine pc -cpu qemu64 -smp 2 -m 2048`, VGA, IDE | the same |
| Vista SP2 x86, x64 | xHCI98's `t28pre/vista-base.qcow2`, `vista-x64-base.qcow2` | first reading's | the same, each |
| 7 SP1 x86, x64 | xHCI98's `t28pre/win7-base.qcow2`, `win7-x64-base.qcow2` | first reading's | the same, each |
| NT 4.0 SP1, NT 3.51 | the installed disks of `nt31-msvc6-nt4ddk-load.md`, without and with WINUSB 1.4 (its NT line, as it stood at 1.3) (the install layer of `usbnt-1.3-baseline.md`) | `tests/guests/nt/ntvm.py` | 1 start each, 4 in all |

The 2000, XP and Vista x86 readings ran with `detect_nt.py --bare-setup` (no USB controller at the set-up start). A first attempt on XP and Vista x86 with the controllers present at the set-up start never ran its set-up line (the Found New Hardware wizards took the focus from the Run box); a first attempt on 2000 wrote the OHCI setting under XP's service name `usbohci`, which 2000 does not have. All three were set aside and are not used. XP x64, Vista x64 and 7 x86 and x64 had the controllers at the set-up start. 98 SE and ME took their own USB files from a folder of the medium (the CD's cabinets extracted; `SourcePath` set to it): with the CD itself attached, Windows did not find `uhcd.sys` (98 SE) or `hotplug.dll` (ME) on it although `dir` listed the cabinets (read twice on each; why was not read).

## Table 1: 2000 to 7

Each cell is what the rule below gives, with the service. "Left behind": not located as present (a phantom on NT), its keys still there. One reading per cell.

| State (how made) | PIIX3 UHCI, ICH9 UHCI x3 | OHCI x2 | EHCI (`usb-ehci`) | ICH9 EHCI | `qemu-xhci` | NEC xHCI |
|---|---|---|---|---|---|---|
| The system's own drivers, as installed | served: `uhcd` (2000), `usbuhci` (XP to 7) | served: `openhci` (2000), `usbohci` | served: `usbehci` | served: `usbehci` | no driver: problem 28 (2000, 7, 7 x64), 1 (XP, XP x64, Vista, Vista x64) | no driver: problem 28 (2000, XP x64, 7, 7 x64), 1 (XP, Vista, Vista x64) |
| The EHCI disabled (`RDCUDEV disable`), the same start | as above | as above | problem 22, `ConfigFlags` 0x1, binding kept | served | as above | as above |
| After a cold start, still disabled | as above | as above | problem 22 | served | as above | as above |
| Enabled again (`RDCUDEV enable`) | as above | as above | served | served | as above | as above |
| OHCI service `Start` 4, after a cold start | as above | problem 32, binding kept; service state 1 (stopped), exit 1077 | served | served | as above | as above |
| Three controllers taken away by the host | as above | one served, one left behind (`Driver`, `Service`, driver key, service and image all present) | left behind, the same | served | as above | left behind, no binding |

XP and XP x64 also carry a `qemu-xhci` left behind at 00:03.0 from the images' earlier use; it read "not present" in every state. The problem codes on the xHCI: problem 1 where the Found New Hardware wizard was cancelled or not yet run, 28 with `ConfigFlags` 0x40 (`CONFIGFLAG_FAILEDINSTALL`) where it ran to its end; on XP the NEC xHCI, and on XP x64 the `qemu-xhci`, went from 1 to 28 between two starts.

## Table 2: 98 SE and ME

| State (how made) | PIIX3, ICH9 UHCI x3 | OHCI x2 | EHCI (`usb-ehci`) | ICH9 EHCI | `qemu-xhci`, NEC xHCI |
|---|---|---|---|---|---|
| 98 SE with NUSB 3.3, the UHCI and OHCI drivers installed from 98 SE's own files | served: `uhcd.sys` (`USB.INF`) | served: `openhci.sys` | served: `usbehci.sys` (`USB2.INF`, NUSB's) | served: `usbehci.sys` | no driver: problem 28, `ConfigFlags` 40,00,00,00 |
| 98 SE, OHCI at 00:07 disabled (`E0CM disable`) | as above | 00:07 problem 22, its root hub node still listed under it | served | served | as above |
| 98 SE, ICH9 UHCI3 disabled in the profile (`CSConfigFlags` 01,00,00,00) and `OPENHCI.SYS` renamed, after a cold start | UHCI3 problem 22, no child | problem 2, status without `DN_STARTED`, the driver key naming the missing file | served | served | as above |
| 98 SE, three controllers taken away | as above | one served, one left behind (driver key kept) | left behind (driver key kept) | served | `qemu-xhci` no driver; NEC left behind |
| ME, own drivers | served: `uhcd.sys` | served: `openhci.sys` | at first not enumerated at all; later no driver, problem 28 (below) | no driver: problem 28 | the same as `usb-ehci` |
| ME, OHCI at 00:07 disabled (`E0CM disable`) | as above | 00:07 problem 22 | as above | as above | as above |
| ME, UHCI3 disabled in the profile and `OPENHCI.SYS` renamed | UHCI3 problem 22 | served: `openhci.sys` was in place at the next start (whether the rename took effect or ME put the file back was not read) | as above | as above | as above |
| ME, three controllers taken away | as above | one served, one left behind | left behind | no driver | `qemu-xhci` no driver; NEC left behind |
| 98 SE, NUSB 3.3's uninstall, the same start | served | served | served: started, problem 0, `usbehci.sys` already deleted | the same | as above |
| 98 SE after that uninstall and a restart ("none") | served | served | problem 2, driver key still `usbehci.sys`, `USB2.INF` | problem 2 | as above |
| 98 SE, NUSB 3.6's installer, the same start | served (`uhcd.sys` now 4.90.3000.0 on disk) | served | problem 2 | problem 2 | as above |
| 98 SE with NUSB 3.6, after its restart and after a second start (two readings) | served: `uhcd.sys` 4.90.3000.0, the same driver key (`USB.INF`) as before | served: `openhci.sys` 4.90.3000.0 | served: `usbehci.sys` (`USB2.INF`), the same driver key as under 3.3 | served | as above |
| 98 SE, NUSB 3.6's uninstall, the same start | served | served | started, problem 0, `usbehci.sys` already deleted | the same | as above |
| 98 SE after that uninstall and a restart | served (3.6's 4.90 files stay) | served | problem 2, driver key still `usbehci.sys` | problem 2 | as above |

On ME, `usb-ehci`, `qemu-xhci` and the NEC xHCI had no `Enum\PCI` key and no configuration-manager node in the report of the second start with them (the first start ended in the restart Windows asked for, with no report); in the reports of the fourth and later starts they were there, without a driver (the third start made no report). In the same starts the configuration manager listed `PCI\IRQHOLDER\IRQ09`, `IRQ0A` and `IRQ0B` with problem 10. Read once; why was not read.

## The id lists

On every system read, the registry's lists were whole: on NT `HardwareID` and `CompatibleIDs` are `REG_MULTI_SZ` (4 and 7 items for QEMU's controllers), on 9x `REG_SZ` with the items between commas (5 and 7). The configuration manager on NT gave the same lists, `REG_MULTI_SZ`, the same lengths.

On 98 SE and ME, `CM_Get_DevNode_Registry_PropertyA` for `CM_DRP_HARDWAREID` and `CM_DRP_COMPATIBLEIDS` returned:

- the size it needs, asked with no buffer: the registry string's length plus one (183 for a 182-byte comma list);
- with a 16,382-byte buffer: success, type 1 (`REG_SZ`), the length left at 16,382, and the ids written one after another, each ended by a zero: `PCI\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10`, then after the zero `PCI\VEN_8086&DEV_24CD&SUBSYS_11001AF4`, `PCI\VEN_8086&DEV_24CD&REV_10&CC_0C03`, `PCI\VEN_8086&DEV_24CD&CC_0C0320`, `PCI\VEN_8086&DEV_24CD&CC_0C03` (98 SE; the compatible list the same way, its `PCI\CC_0C0320` sixth).

Read on 98 SE in every report from boot 7 (the probe that prints past the zero) and, by the type the first probe found in the compatible list, in every 9x report. So the answer is complete when it is read as a list of zero-ended items up to the size asked for; it stops at the first id only for a reader that trusts `REG_SZ`.

## The rule, per family

Each rule is per PCI function. Its inputs are those `RDDET` reads; the fixtures in `tests/guests/detect/fixtures/` are cut from the reports, one controller each, and `condense.py`'s `verdict()` gives the answers below for them.

**Which functions.** Every instance under `Enum\PCI` (9x: `HKLM\Enum\PCI`; NT: `HKLM\SYSTEM\CurrentControlSet\Enum\PCI`) whose `CompatibleIDs` (or `HardwareID`) holds an item exactly `PCI\CC_0C0300`, `_0C0310`, `_0C0320` or `_0C0330`; the type from that item. Read the list whole: on 9x split the registry string at commas; from the configuration manager on 9x, split at zeros up to the size it said it needs.

**Windows 2000 to 7 (and x64):**

| Answer | Decided by |
|---|---|
| Not present | `CM_Locate_DevNode(..., CM_LOCATE_DEVNODE_NORMAL)` fails with `CR_NO_SUCH_DEVINST` (13). Its keys say nothing: ignore them |
| Served by `<service>` | Located; `CM_Get_DevNode_Status` succeeds with `DN_STARTED` and problem 0; `Enum` key's `Driver` and `Service` set and its driver key open. The service and its `ImagePath` (file version) say whose driver; the driver key's `InfPath` and `ProviderName` say from which package. A root hub child was present in every such case |
| Bound, not working (problem n) | Located; not `DN_STARTED`, `DN_HAS_PROBLEM`; `Driver` and `Service` set. Problem 22 with `ConfigFlags` bit 0x1: disabled by the user (a choice, not a fault); 32: the service's `Start` is 4 |
| Not served | Located; no `Driver` or `Service` value; problem 1 or 28 |
| Cannot be read | Any other `CR_` code, or the `Enum` key or a list unreadable (not met in these readings) |

Misleading there: the service's state from the service controller (one `usbehci` running serves some controllers and not others; it was stopped with exit 1077 when its `Start` was 4), the service key and its image (present for removed controllers), `oem*.inf` and the driver key (kept for removed controllers), and the service name as a mark of "own" (2000 names its UHCI and OHCI drivers `uhcd` and `openhci`, XP and later `usbuhci` and `usbohci`).

**Windows 98 SE and ME:**

| Answer | Decided by |
|---|---|
| Not present | `CM_Locate_DevNode` fails (13); no entry under `HKEY_DYN_DATA\Config Manager\Enum` names its key |
| Served by `<file>` | Located; status with `DN_STARTED` (0x8) and problem 0; `Driver` set; its driver key (`System\CurrentControlSet\Services\Class\<Driver>`) has `DevLoader` `*NTKERN` and `NTMPDriver` naming the driver file, and that file is in `SYSTEM32\DRIVERS` (98 SE just after NUSB's uninstall read started with the file gone: the file check is needed) |
| Bound, not working | Located; problem 22 (`E0CM`'s live disable, or `CSConfigFlags` 1 under `HKLM\Config\<profile>\Enum`), 2 (the `NTMPDriver` file missing) |
| Not served | Located; no `Driver`; problem 28 (`ConfigFlags` 40,00,00,00 once the wizard has run) |
| Cannot be read | Not met |

Which driver: `NTMPDriver` and the file's version (98 SE's own `uhcd.sys` 4.10.0.2222; NUSB 3.6's 4.90.3000.0, the same version as ME's own), the driver key's `InfPath` (`USB.INF`, `USB2.INF`), and the classifier's reading of the files for NUSB (below). `ProviderName` is "Microsoft" for NUSB's `USB2.INF` and `USBSTOR.INF` as for the system's own, and does not tell them apart.

**Windows NT 3.51 and 4.0:** no answer per controller from the system. With WINUSB 1.4 installed: served by WINUSB 1.4 for each controller its own report lists (its service `usbnt`, `Start` 0, running; NT 4.0 also `ROOT\LEGACY_USBNT\0000` started). Without a stack that can report, every controller is "cannot be read", and a user-mode program cannot list the controllers at all: there is no `Enum\PCI` and `DESCRIPTION` holds the bus, not its functions (record 0002, 8.3, item 4).

## Where record 0002 and what was read differ

| Record 0002 | What was read |
|---|---|
| 8.3, Identity: "the configuration manager's answer was read on 98 SE to stop at the first id (`inst_eng.c` 2266-2272 at `044021d01`)" | It gives every id, zero-separated, typed `REG_SZ`, the length not updated (section "The id lists"). The registry's comma list stays a sound authority; the configuration manager's is complete too when parsed as a list |
| 8.3: "A controller's type is set only by an exact `PCI\CC_0C0300` ... entry" | Holds; the exact entry was only ever among the compatible ids, so a reader that looks at hardware ids alone finds no type for any controller read |
| 8.3, Evidence 2: "Code 28 with a driver key" as a bound-but-failed case | Problem 28 was only read without a `Driver` value; the bound-but-failed problems read were 22, 32 (NT) and 2, 22 (9x). Problem 22 is the user's disable, a state of its own beside a failure |
| 8.3, Evidence 3: "Not bound: no driver key, or Code 28 with none" | Also problem 1 (`CM_PROB_NOT_CONFIGURED`) on 2000, XP, XP x64 and Vista, until the wizard has run to its end |
| 8.3, Evidence 5: files prove no ownership | Holds, and the converse too: on 98 SE a controller read served while its driver file had already been deleted (NUSB 3.3's uninstall, before the restart). Served needs the file as well as the status on 9x |
| 8.3, Evidence 4 and 8.2, NT 3.1 to 4.0: no Plug and Play; "unless that stack offers a way to prove which controllers it holds (... USBNT's first)" | NT 4.0 SP1 has `CFGMGR32.DLL` with legacy nodes only. WINUSB 1.4 (its NT line, as it stood at 1.3) offers that way: `\\.\UsbNt`, `IOCTL_USBNT_QUERY_TREE` (its `src/usbntioc.h`, WINUSB 1.4, commit `bf571d257a2d3527edfa154f171f9290072ec799`), which its `usbtree /dump` printed for all ten controllers with their PCI locations. WINUSB 1.4 reports no resources in `RESOURCEMAP`; it is named in `DEVICEMAP` only as `KeyboardPort0` and `PointerPort0` |
| 7.1, item 3: storage bindings "`NTMPDriver`, `PortDriver` naming `USBSTOR.SYS`, `USBMPHLP.PDR`" | Read as: the USB device's driver key `NTMPDriver` `USBSTOR.SYS` (`USBSTOR.INF`), its `Enum` key `upperfilters` (lower case) `USBNTMAP.SYS`; the `USBSTOR\DISK...` node's driver key under `Class\Storage` with `DevLoader` `*IOS`, `PortDriver` `USBMPHLP.PDR`, `InfPath` `USBNTMAP.INF`. ME's own storage install has exactly this shape |
| 7.2, Cleanly absent; 7.3 | After NUSB's own uninstall the storage files (`USBSTOR.SYS`, `USBNTMAP.SYS`, `USBSTOR.INF`, `USBNTMAP.INF`, the `.PDR`) and the stick's binding to them stay, and the EHCI controllers stay bound to the deleted `usbehci.sys`: "after uninstall" is not "cleanly absent" by 7.2's rule (it is "unknown or inconsistent") |
| 8.2: ME's EHCI "to be read" | ME 4.90.3000 has no EHCI driver of its own: both EHCI controllers read problem 28 |
| 8.2: 2000 SP4, XP SP3, XP x64, Vista, 7 UHCI, OHCI, xHCI "to be read" | Own UHCI, OHCI and EHCI drivers serving QEMU's controllers on each; no xHCI driver of its own on any of them (problem 1 or 28) |

## NUSB on 98 SE

The packages: `nusb33e.exe` (SHA-256 `f1f30a800cf6013eb6f18db775d88e777ddc3924622e6560edd2dcd7b53698d3`) and `nusb36e.exe` (`42b13ce440cc6528600a7b085226050d855c50199ecde6cbd6f31cbf83a69621`), both IExpress packages, held among xHCI98's tools, copied onto a guest's medium only. 3.6 was installed by running `nusb36e.exe` (its licence page answered Yes) on the 98 SE guest after NUSB 3.3's own uninstall and a restart, with the USB controllers in place (its readme asks for them to be removed first; that was not done). Its own uninstall is the same `_USB2UN.INF` as 3.3's.

What the probe read in the guest, per state (sizes in bytes and file versions):

| File | NUSB 3.3 | after 3.3's uninstall | NUSB 3.6 | ME's own, for comparison |
|---|---|---|---|---|
| `SYSTEM32\DRIVERS\usbd.sys` | 18,912, 4.10.0.2222 (98 SE's) | the same | 22,928, 4.90.3000.0 | 22,928, 4.90.3000.0 |
| `usbhub.sys` | 35,680, 4.10.0.2222 | the same | 41,840, 4.90.3002.0 | 41,904, 4.90.3000.0 |
| `uhcd.sys` | 30,448, 4.10.0.2222 | the same | 34,608, 4.90.3000.0 | 34,608, 4.90.3000.0 |
| `openhci.sys` | 23,632, 4.10.0.2222 | the same | 25,744, 4.90.3000.0 | 25,744, 4.90.3000.0 |
| `usbport.sys` | 135,920, 5.0.2195.5652 | absent | 135,920, 5.0.2195.5652 | absent |
| `usbehci.sys` | 19,792, 5.0.2195.6882 | absent | 19,792, 5.0.2195.6882 | absent |
| `usbhub20.sys` | 50,032, 5.0.2195.6891 | absent | 50,032, 5.0.2195.6891 | absent |
| `usbccgp.sys` | absent | absent | 32,384, 5.1.2600.5585 | 18,288, 4.90.3000.0 |
| `wdmstub.sys`, `qv2kux.sys` | absent | absent | 12,767, 5.0.0.6; 5,568, 1.0.0.2000 | absent |
| `usbstor.sys`, `usbntmap.sys` | 21,040, 4.90.3000.0; 7,136, 4.90.0.3000 | the same | the same | the same |
| `ntmap.sys`, `usbauth.sys`, `usbu2a.sys` | 8,816; 6,608; 5,183 | the same | the same | absent |
| `INF\usb.inf` | 24,922 (98 SE's) | the same | 31,279 | 26,669 |
| `INF\usb2.inf` | 7,738 | absent | 14,543 | absent |
| `INF\usbstor.inf` | 22,017 | the same | 27,321 | 7,476 |
| `INF\usbntmap.inf`, `ntmap.inf` | 1,339; 1,190 | the same | 1,406; 1,255 | 1,160; 1,164 |
| `INF\_usb2un.inf` | 571 | absent | 571 | absent |
| `SYSTEM\IOSUBSYS\usbmphlp.pdr` | 4,861, 4.90.0.3000 | the same | the same | the same |
| `OPTIONS\CABS` | 28 files: NUSB's copies of its files (its INF's `Win98.Copy.cab`) | the same | 36 files | empty |

The packages themselves (read on the host, not run): 3.6 carries every file of 3.3 byte for byte except the INFs (`_nusb.inf`, `usb2.inf`, `usbstor.inf`, `usbntmap.inf`, `ntmap.inf`) and 3.3's `csetup.exe`, and adds `usbd.sys`, `usbhub.sys`, `uhcd.sys`, `openhci.sys`, `usbccgp.sys`, `wdmstub.sys`, `qv2kux.sys`, `usb.inf` and `sysdm.cpl`. `usbport.sys`, `usbehci.sys`, `usbhub20.sys` and `usbstor.sys` are the same file in both (as xHCI98's own reading found).

So the facts that tell the profiles apart, as read: `usb2.inf` 7,738 bytes (3.3) or 14,543 (3.6); `usbstor.inf` 22,017 or 27,321; 3.6's 4.90 USB 1.1 files and `usbccgp.sys` 5.1.2600.5585 in `SYSTEM32\DRIVERS`; `wdmstub.sys` only with 3.6. Shared by both and not by 98 SE alone: `usbport.sys`, `usbehci.sys`, `usbhub20.sys`, the 4.90 `usbstor.sys`, `_usb2un.inf` (and, by their INFs, not read by the probe, the `USB20U` uninstall entry). After either uninstall: the three USB 2.0 files, `usb2.inf` and `_usb2un.inf` go; the storage files and INFs, NUSB's copies in `OPTIONS\CABS` and (3.6) the replaced USB 1.1 files, `usbccgp.sys`, `wdmstub.sys` and `qv2kux.sys` stay; the controllers' driver keys keep naming `usbehci.sys`. Read after each uninstall in the same start and after the restart.

The bindings under 3.3, after its uninstall and under 3.6 were the same, and the controllers' driver keys under 3.6 were those made under 3.3 (98 SE's `USB.INF` keys now running 3.6's 4.90 files): the stick's USB node on `USBSTOR.SYS` (driver key, `InfPath` `USBSTOR.INF`), `upperfilters` `USBNTMAP.SYS` on its `Enum` key, the disk node on `USBMPHLP.PDR` (`USBNTMAP.INF`), both started, problem 0.

## Not read

- **Windows 98 first edition.** No installed image exists; installing one needs a product key, which these readings may not use. Not read.
- **Windows 8, 8.1 and 10.** Their installed images are in a folder these readings were told not to touch; no other installed image exists. Not read.
- **Windows 2000 before SP4, XP first release and SP1, Server 2003 x64**: not read (images not held, or not installed).
- **Problem 10 on a USB controller** was not produced: no honest way to make a QEMU controller's start fail was found within these readings. 22, 32 (NT) and 2, 22 (9x) were.
- **A second language of NUSB, and NUSB installed after this project's drivers**: not read.
- **Each cell once.** No cell looked odd enough to be read twice except ME's missing functions (read in two starts) and the CD copy failures (two attempts each).
- **NT 3.1 and 3.5**: not read (NT 3.51 briefly, as asked).
