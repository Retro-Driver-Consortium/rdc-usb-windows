# The facts not yet checked, checked

Task 14.3 of the roadmap: each item of `architecture.md`, "Facts not yet checked", tied to a source a fresh clone can check, or withdrawn. One section per item, in the list's order: the statement, the source, what the source says, and the verdict. F12, after them, is read for roadmap task 24.2 in the same form: the facts design record 0015 leaves to the media.

Verdicts: **confirmed**; **corrected**, with the corrected statement; **still unchecked**, with where it must be read; or **belongs to task 14.1 or 14.4**, which check it. Every source here is a file read as data; nothing is a test, and no system was installed or run. Where a fact needs a running system, the verdict says so.

How the sources are named. No medium or kit is tracked (`AGENTS.md`, "Third-party material and provenance"). Each is named by file name and SHA-256 of the maintainers' copy, the file name as `docs/references/README.md`, "Install media", gives it (the maintainers' naming scheme; an image is identified by its SHA-256):

| Medium | SHA-256 |
|---|---|
| `win9x/win95-osr2-4.00.1111.iso` (Windows 95 OSR2, 4.00.1111) | `b4f39760e99b1f53d8de40bc1485463b91684a17265d89366fc5227cc1d99900` |
| `win9x/win95-osr2.1-usbsupp.exe` (the OSR 2.1 USB supplement) | `5da31d0b26a0fb73cacaaa14a3cef0e828b3110b1c67f7a447081c0237370e8d` |
| `win9x/win95-osr2.5-4.03.1216-en.iso` (Windows 95 OSR 2.5) | `493212b2a3cd391269e55a8fde5ee0a35e29ddece4b5910ec49df69ab62f5e26` |
| `win9x/win98fe-retail.iso` (Windows 98 first edition, retail) | `d8cc13d94cc749bb2ea55df9e612c4fa989cc132b9873293f498760c8ddbc69b` |
| `win9x/win98se-4.10.2222.iso` (Windows 98 Second Edition) | `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584` |
| `win9x/winme-4.90.3000-oem.iso` | `aa7b36e0249e3fe4f100a976a98d2e06f94635cbd6b247610001a4f37ccb67c4` |
| `win2k/win2k-pro-5.00.2195.1-retail-en.iso` (Windows 2000 Professional, first release) | `0d901b135b29826e34588e3a9facd33dbed299be38a773fe36c75a13ea2740c1` |
| `win2k/win2k-pro-sp1-5.00.2195.1620-oem-en.iso` (Windows 2000 Professional with Service Pack 1 integrated) | `eb949ee8f03eb23c311a80e59792cba79c2944d1f74fde4dec2c56f7f5fc20ba` |
| `win2k/win2k-pro-sp3-oem.iso` (Windows 2000 Professional with Service Pack 3 integrated) | `f6d880e6447933d224061897503055f5a6345ca3507f3b9f4c7ba2f6aa6fc2a5` |
| `win2k/win2k-pro-sp4.iso` (Windows 2000 with Service Pack 4 integrated) | `e3816f6e80b66ff686ead03eeafffe9daf020a5e4717b8bd4736b7c51733ba22` |
| `Win XP Pro SP3 OEM original.iso` (Windows XP with Service Pack 3 integrated) | `47e08ec0d987783411efe47dc3582824e4abd5b0931059d34c2f644bb4144f98` |
| `winxp/winxp-sp2-x86.iso` (Windows XP with Service Pack 2 and later updates) | `83d0a5e8eb62e919cb821ceb98c41255f49dc90341767ce1166bdbbfa4a033cb` |
| `EN_Microsoft_Windows_XP_PRO_RTM_CD_VL.iso` (Windows XP Professional, first release; F12) | `63763b1e0d3a15b1604ad5fca725d2c53cfecc766ee8272019adcf45663cf863` |
| `winxp/winxp-pro-sp3-vl-x86.iso` (Windows XP Professional with Service Pack 3 integrated; F12) | `fd8c8d42c1581e8767217fe800bfc0d5649c0ad20d754c927d6c763e446d1927` |
| `ddk/winnt40-ddk-4.00.1381.iso` (Windows NT 4.0 DDK) | `1a4cf124c834c0138da13e19b98838abe50f59079219d6c55f9371cdd2d7ee17` |
| `win98se_ddk.exe` (Windows 98 SE DDK installer, held with xHCI98's tools) | `08318354cbac0b17d2e976a70b901ceb336947e76e4af8c869efdc6327a6a5dc` |
| `microsoft.windows.wdk.x64.10.0.28000.2526.nupkg`, `microsoft.windows.sdk.cpp.10.0.28000.2526.nupkg` (the Windows 11 kit) | [streams.md](streams.md), "How to read the sources" |
| `wdksetup.exe` 10.1.22621.382 (the Windows 11 22H2 kit, 10.0.22621.0, for its x86 `usbdex.lib`) | [streams.md](streams.md), "How to read the sources" |
| `nusb33e.exe` (NUSB 3.3) | `f1f30a800cf6013eb6f18db775d88e777ddc3924622e6560edd2dcd7b53698d3` |
| `nusb36e.exe` (NUSB 3.6) | `42b13ce440cc6528600a7b085226050d855c50199ecde6cbd6f31cbf83a69621` |

Media were read as data with 7-Zip: `7z l <iso>`, `7z e <iso> <path>` for the CABs, then `7z l <cab>` on each; NUSB's packs and the USB supplement with `7z x`. File versions were read from the version resource of the extracted file. Nothing was executed. The Windows 9x CAB sets, their file versions and SHA-256 are as `scripts/gap/extract.py` and `analyze.py` read them ([README.md](README.md), "Sources" and "Class framework and USB files"; [frameworks.csv](frameworks.csv)); the Windows 2000 EHCI table below is the output of `scripts/gap/ehci.py`. The driver kits and the xHCI98 repository are named as in [streams.md](streams.md).

## F1. The OSR 2.1 USB supplement and NTKERN.VXD

**Statement.** "That the USB supplement of Windows 95 OSR 2.1 installed an early `NTKERN.VXD`, and what that file supplies."

**Sources.**

- Microsoft Knowledge Base article Q253756, "Availability of Universal Serial Bus Support in Windows 95" (applies to Windows 95 and OSR 2.0, 2.1 and 2.5), as archived at https://jeffpar.github.io/kbarchive/kb/253/Q253756/ .
- Microsoft Knowledge Base article Q193458, "Err Msg: A Previous Version of USB Supplement Has Been Found", as archived at https://jeffpar.github.io/kbarchive/kb/193/Q193458/ .
- `win9x/win95-osr2.1-usbsupp.exe` itself: `WDMUSB.EXE` inside it, its `DETROIT.INF` and its VxDs and drivers ([README.md](README.md), "Sources", the "95 + USB supplement" table, with every file's version and SHA-256).
- `win9x/win95-osr2.5-4.03.1216-en.iso`, `other\updates\usb`.

**What they say.** Q253756: to tell OSR 2.1, "check for 'USB Supplement to OSR2' in the list of installed programs ... and check for version 4.03.1212 of the Ntkern.vxd file in the Windows\System\Vmm32 folder". Q193458: `Usbsupp.exe` is in the `Other\Usb` folder of the OSR 2, 2.1 or 2.5 CD-ROM; its versions are 4.03.1212 and 4.03.1214. The supplement read: `NTKERN.VXD` 4.3.0.1212 (111662 bytes, SHA-256 `4e9dcbaf7c9d9ad1b46998a5ad2a6755ae0a6302260b65abc9ee932c4f3fe954`), with `VMM.VXD`, `VMCPD.VXD`, `VTD.VXD`, `VXDLDR.VXD`, `VPICD.VXD`, `VCOND.VXD`, `VWIN32.VXD`, `USBCAMD.SYS` and `IMAGECLS.SYS` at 4.3.0.1212 and `USBD.SYS`, `USBHUB.SYS`, `UHCD.SYS` and `OPENHCI.SYS` at 4.3.0.1214; `DETROIT.INF` sends the VxDs to LDID 22, the VMM32 folder, and its uninstall entry reads `"USB Supplement to OSR2"`. It carries no HID, kernel-streaming, port-class, stream-class, storage or NDIS file ([README.md](README.md), "Class framework and USB files"). OSR 2.5's CD carries the same `usbsupp.exe` (same SHA-256) in `other\updates\usb`, not in `other\usb`, with `usbupd2.exe`, which its `usb.txt` says to run after it; OSR 2.5's own CAB set has no `NTKERN.VXD` and no USB file.

What the file supplies, by the method of [README.md](README.md) ("How the Windows 9x export tables are read", item 5), read on top of OSR2's CAB set: `NTKERN.VXD` registers 231 names under `ntoskrnl.exe`, 12 under `ntpnp.sys` and 32 under `hal.dll`; with the supplement's other VxDs and OSR2's `NDIS.VXD`, the system has 253 names under `ntoskrnl.exe` and 36 under `hal.dll`, and its `USBD.SYS` exports 23. Of the 112 calls the 98-loading binaries of xHCI98 import, 95 resolve; 16 kernel calls do not (`_except_handler3`, `IoBuildPartialMdl`, `IoGetDeviceProperty`, `IoGetDmaAdapter`, `IoInvalidateDeviceRelations`, `IoIsWdmVersionAvailable`, `IoOpenDeviceRegistryKey`, `IoRegisterDeviceInterface`, `IoSetDeviceInterfaceState`, `KeTickCount`, `PoCallDriver`, `PoRequestPowerIrp`, `PoSetPowerState`, `PoStartNextPowerIrp`, `PsCreateSystemThread`, `PsTerminateSystemThread`) and one NDIS call (`NdisMGetDeviceProperty`) ([calls.md](calls.md)). Of the 386 names 98 first edition has under `ntoskrnl.exe`, 238 are in the supplement's set; 15 of the supplement's are in neither edition of 98 (`KeAcquireSpinLock`, `KeReleaseSpinLock`, `IoMapTransfer` and others, [wdm9x.csv](wdm9x.csv)). `USBUPD2.EXE`'s `VMM.VXD` 4.3.0.1216 registers the same names as the supplement's.

**Verdict.** **Confirmed** and made exact: the supplement installs `NTKERN.VXD` 4.03.1212 (version resource 4.3.0.1212) in the VMM32 folder, and what it supplies to WDM drivers is the table above: an early, smaller WDM export set, 95 of the 112 calls, without the Plug and Play, power and device-interface calls the drivers here import. That this is what the system registers when the supplement is installed is read from the files and the supplement's own INF, not from an installed system.

## F2. EHCI on Windows 2000 and XP

**Statement.** "Which service packs and updates of Windows 2000 and Windows XP brought high-speed (EHCI) support."

**Sources.**

- Microsoft, "USB in Windows - FAQ", question "Do I need to install drivers for my enhanced (USB 2.0) host controller?", https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/usb-faq--introductory-level
- The four Windows 2000 images above and `Win XP Pro SP3 OEM original.iso`: `I386\DRIVER.CAB` (the CAB of the first release, which an integrated medium keeps), the service pack's CAB (`I386\SP<n>.CAB`), and the compressed files in `I386`. For the Windows 2000 images, the output of `python -I scripts/gap/ehci.py` (each 7-Zip call checked; a failed read prints "not read").

**What they say.** Microsoft: the EHCI controller is supported by "Windows Vista and later, Windows Server 2003 and later, Windows XP Service Pack 1, Windows 2000 Service Pack 4", and "Because Windows 2000 and Windows XP were released before USB 2.0 hardware was available, the drivers were released for those operating systems in the service packs." The media:

| Medium | Kernel (`I386\NTOSKRNL.EX_`) | `usbehci.sys`, `usbport.sys`, `usbhub20.sys` in `I386` | In `DRIVER.CAB` | In the service pack's CAB |
|---|---|---|---|---|
| `win2k/win2k-pro-5.00.2195.1-retail-en.iso` | 5.0.2195.1 | Absent | Absent | No service pack CAB |
| `win2k/win2k-pro-sp1-5.00.2195.1620-oem-en.iso` | 5.0.2195.1620 | Absent | Absent | `SP1.CAB`: absent |
| `win2k/win2k-pro-sp3-oem.iso` | 5.0.2195.5438 | Absent | Absent | `SP3.CAB`: absent |
| `win2k/win2k-pro-sp4.iso` | 5.0.2195.6717 | `USBEHCI.SY_` 5.0.2195.6709, 19728 bytes, SHA-256 `0f3980fa26dcb46a8f7da1618c3385734346043edb261ba77fa87d488de1707e`; `usbport.sys` 5.0.2195.6681, 138288 bytes, SHA-256 `22388c0e5ecb8840027559b1b1fbe0d7af9f1c87741a222b3d55772ada91b53f`; `usbhub20.sys` 5.0.2195.6655, 49776 bytes, SHA-256 `bb6a9f1a7f120439d86296c44daeaab09e66f8c2d8bd7154bd1ad813f2cd7581` | Absent | `SP4.CAB`: the same three files (same SHA-256) |
| `Win XP Pro SP3 OEM original.iso` | 5.1.2600.5512 | `USBEHCI.SY_` 5.1.2600.5512, 30,208 bytes, SHA-256 `90eba8baf45932b453d905edf2bdddf3a432bfd50b9f7df58cdeae98d11c2e2f` | Absent (the CAB's files are dated as XP's first release) | `SP3.CAB`: `usbehci.sys` and `usbport.sys` present |

`winxp/winxp-sp2-x86.iso` carries `usbehci.sys` 5.1.2600.3358 (`xpsp_sp2_qfe`), a later update's file, so it does not show what Service Pack 2 itself shipped and is not used here.

**Verdict.** Windows XP: **confirmed**, Service Pack 1 (Microsoft), and the first release's driver CAB has no EHCI driver. Windows 2000: **corrected** and now settled from the media as far as they go: "high-speed (EHCI) support came with Service Pack 4". The first release, the image with Service Pack 1 integrated and the image with Service Pack 3 integrated carry no `usbehci.sys`, `usbport.sys` or `usbhub20.sys` in any of the places read; the image with Service Pack 4 integrated carries all three, in `I386` and in `SP4.CAB`. No Service Pack 2 image is held: SP2 is **not read**. Whether a separate update for an earlier Windows 2000 service pack (one not on a service pack medium) also carried it is **still unchecked**: it needs a Microsoft source naming such an update (a Knowledge Base article or its file list), which was not found.

## F3. USB mass storage on 98, 98 SE and ME, and what NUSB adds and replaces

**Statement.** "What Windows 98 first edition, Second Edition and ME each carry for USB mass storage, and exactly which system files NUSB adds and replaces."

**Sources.** The file lists of every CAB in `\win98` of `win9x/win98fe-retail.iso` and of `win9x/win98se-4.10.2222.iso`, and in `\win9x` of `win9x/winme-4.90.3000-oem.iso` ([README.md](README.md), "Class framework and USB files"; [frameworks.csv](frameworks.csv)); NUSB's own install INF, `_NUSB.INF` in `nusb33e.exe` and `_nusb.inf` in `nusb36e.exe`, its `CopyFiles` sections (`W98Upd.Copy.*`), set against the 98 SE list.

**What they say.**

- **Windows 98 first edition:** no `usbstor.sys`, no `usbstor.inf`, no `usbccgp.sys` and no other mass storage class driver; its USB drivers are `usbd.sys`, `usbhub.sys`, `uhcd.sys`, `openhci.sys`, `hidusb.sys`, `usbaudio.sys`, `usbcamd.sys` and `usbscan.sys` (all 4.10.0.1998), with `usb.inf`; no `usbser.sys`. 19 files of its CAB set have `usb` in their name (98 SE: 28). Outside the CAB set the image carries `drivers\storage\ftl\usbflash.sys` and `usbmtd.vxd`, as 98 SE does, which are not in the CAB set and not a USB mass storage class driver by their name; what they drive was not read.
- **Windows 98 SE:** no `usbstor.sys`, no `usbstor.inf` and no other mass storage class driver; its USB files are `usbd.sys`, `usbhub.sys`, `uhcd.sys`, `openhci.sys`, `hidusb.sys`, `usbaudio.sys`, `usbcamd.sys`, `usbscan.sys`, `usbser.sys` and `usb.inf` among others, and no `usbccgp.sys`.
- **Windows ME:** `usbstor.sys` and `usbstor.inf`, with `usbntmap.sys`, `usbntmap.inf` and `usbmphlp.pdr` beside them, and `usbccgp.sys`.
- **NUSB 3.3** adds `usbstor.sys`, `usbstor.inf`, `usbntmap.sys`, `usbntmap.inf`, `usbmphlp.pdr`, `usbauth.sys`, `usbport.sys`, `usbehci.sys`, `usbhub20.sys`, `usbu2a.sys`, `usb2.inf`, `_usb2un.inf`, `hotplug.dll`, `hardware.hlp`, `qfecheck.exe` and `qfecheck.hlp`, and replaces `ios.vxd`, `cdvsd.vxd`, `disktsd.vxd`, `ntmap.sys`, `ntmap.inf`, `ntmaphlp.pdr`, `1394bus.sys`, `ohci1394.sys`, `sbp2port.sys`, `1394.inf`, `nodriver.inf`, `explorer.exe`, `systray.exe`, `user.exe` and `user32.dll`. It replaces no USB driver of 98 SE.
- **NUSB 3.6** adds the same and `usbccgp.sys`, `wdmstub.sys` and `qv2kux.sys`, and replaces the same and `usbd.sys`, `usbhub.sys`, `uhcd.sys`, `openhci.sys`, `usb.inf` and `sysdm.cpl`.
- NUSB's INF labels its USB files' origins in comments: `usbstor.sys`, `usbntmap.sys`, `usbmphlp.pdr`, `usbauth.sys`, `openhci.sys`, `uhcd.sys` "WinMe", and `usbehci.sys`, `usbhub20.sys`, `usbport.sys` "Win2000"; the `usbehci.sys` of both packs is 5.00.2195.6882. Both packs' readmes say "Only for Windows 98SE English". Of the files NUSB 3.3 replaces, the first edition's CAB set has no `ntmap.sys` (98 SE has it, 4.10.0.2222).

**Verdict.** **Confirmed** for all three: neither edition of Windows 98 has a mass storage driver of its own; ME has `usbstor.sys`. NUSB's lists **confirmed and made exact** above, per version; "replaces system USB files" holds for 3.6 and not for 3.3, which replaces storage and system files but no USB driver. **NUSB 3.3 and 3.6 do not install on Windows 98 first edition.** Both pristine English installers refused Windows 4.10.1998, and the three checked USB driver files were absent after the second boot. [QEMU emulator readings for task 14.3-R](../testing/nusb-98-first-edition.md).

## F4. The driver object on NT 3.1 to 4.0

**Statement.** "The length of the request-kind table in the driver object, and the place of the `AddDevice` entry, on each of Windows NT 3.1, 3.5, 3.51 and 4.0."

**Verdict.** **Belongs to task 14.1**, the differences a supplied call cannot fix, checked there on the kernels themselves.

**Answered from the kits' headers since** ([layout-differences.md](layout-differences.md), "The driver object" and "Summary"; the offsets in [layout.csv](layout.csv)): `MajorFunction` has 22 entries on NT 3.1 (`IRP_MJ_MAXIMUM_FUNCTION` 0x15, `DRIVER_OBJECT` 144 bytes), 24 on NT 3.51 (0x17, 152 bytes) and 28 on NT 4.0 (0x1b, 168 bytes, as the WDM headers); NT 3.1 and 3.51 have no `DRIVER_EXTENSION` and so no place for `AddDevice`, offset 24 holding `ULONG Count`; NT 4.0 has the extension at offset 24 and `AddDevice` at its offset 4, as WDM. Still to be read: NT 3.5, whose kit is not on the maintainers' media, and whether each running kernel lays out its objects as its kit declares; both are guest readings, the second made by design record 0013's test driver (its section 13).

## F5. Class framework files on 98 first edition and Second Edition

**Statement.** "Which class framework files are present on Windows 98 first edition as against Second Edition."

**Sources.** The CAB lists of F3, with each file's version resource and SHA-256 ([frameworks.csv](frameworks.csv)).

**What they say.** Both editions carry `hidclass.sys`, `hidparse.sys`, `hidusb.sys`, `ks.sys`, `portcls.sys`, `stream.sys`, `usbcamd.sys`, `usbaudio.sys`, `wdmaud.sys`, `sysaudio.sys`, `usbd.sys`, `usbhub.sys`, `uhcd.sys`, `openhci.sys`, `usbscan.sys` and `ntkern.vxd`, and NDIS as `ndis.vxd` (no `ndis.sys`): 4.10.0.1998 on the first edition, 4.10.0.2222 on Second Edition, except `usbcamd.sys` and `usbscan.sys`, which are 4.10.0.1998 on both. Second Edition carries `ccport.sys`, `usbser.sys` and `ntmap.sys`, which the first edition does not. Neither carries `usbccgp.sys`, `usbstor.sys` or `usbprint.sys`. Windows ME carries every one of the Second Edition files, with `usbccgp.sys`, `usbstor.sys` and `usbprint.sys` besides. Windows 95 (first release, OSR2, OSR 2.5) carries none of the framework files; the OSR 2.1 USB supplement adds `ntkern.vxd`, the four USB drivers and `usbcamd.sys`, and no framework.

**Verdict.** **Confirmed** for both editions by the list above. What each framework exports, and NDIS's level, are tasks 14.1 and 14.4.

## F6. UAS and streams by speed

**Statement.** "That UAS over USB 2.0 uses no streams, and uses them at SuperSpeed: to be tied to the section of the USB Attached SCSI specification that says so."

**Source.** USB-IF, "USB Attached SCSI Protocol (UASP)" Revision 1.0, `UASP Rev 1.0.pdf` in `uasp_1_0.zip` from https://www.usb.org/document-library/usb-attached-scsi-protocol-uasp-v10-and-adopters-agreement (hashes in [streams.md](streams.md), section 3.4).

**What it says.** Section 5.3.1: "High-speed devices emulate a subset of the [USB3] Streams protocol." Section 5.4.1: "The Cmd pipe does not use [USB3] streams. The Data-in, Data-out, and Stat pipes require a stream ID for each transaction."

**Verdict.** **Corrected** in its wording, confirmed in what the bus driver gives: "UAS at High Speed uses no USB 3.0 streams, the device emulating a subset of the streams protocol with its own information units (UASP 1.0 section 5.3.1), so it needs only the ordinary bulk requests; at SuperSpeed its data-in, data-out and status pipes use streams and its command pipe does not (section 5.4.1)." The T10 UAS standard itself was not read; UASP is the USB-IF's specification of the USB side.

## F7. Windows 8 and the stream requests

**Statement.** "That Windows 8 is the first Windows whose USB driver interface defines stream requests, and their names: to be tied to the driver kit header that declares them, with the kit's version."

**Sources.** Microsoft Learn's reference pages for `_URB_OPEN_STATIC_STREAMS` and `_USBD_STREAM_INFORMATION`; the headers of the Windows 98 SE DDK, the Windows 2000 DDK, the Windows Server 2003 SP1 DDK (3790.1830), WDK 7.1 and the Windows 11 kit, 10.0.28000.2526 ([streams.md](streams.md), sections 1.2, 1.4 and 1.5).

**What they say.** Both pages: header `usb.h`, "Minimum supported client: Windows 8"; the names `URB_FUNCTION_OPEN_STATIC_STREAMS` and `URB_FUNCTION_CLOSE_STATIC_STREAMS`. The Windows 11 kit's `usb.h` declares them, `0x0035` and `0x0036` (lines 196 and 197), with `_URB_OPEN_STATIC_STREAMS` and `USBD_STREAM_INFORMATION` (lines 914 to 928), all behind `#if (NTDDI_VERSION >= NTDDI_WIN8)` (lines 194 and 910). No kit read from before Windows 8 has them: URB functions end at `0x0029` in the 98 SE DDK and the Windows 2000 DDK, at `0x0031` in the Server 2003 SP1 DDK, and at `0x0032` (with `0x0033` and `0x0034` reserved) in WDK 7.1.

**Verdict.** **Confirmed**: Microsoft's reference, the Windows 11 kit's header with its version, and their absence in the earlier kits agree. The header read is the Windows 11 kit's, not the Windows 8 kit's: that Windows 8 is the first rests on that header's `NTDDI_WIN8` guard and on Learn; no Windows 8, 8.1 or 10 kit was read.

## F8. What xHCI98 does

**Statement.** "That its UAS driver opens streams by a private request of its own bus driver and has none above another, and that its bus driver and UAS driver share written recovery rules and a flag for a controller that must not be sent a change of one stream's position. To be tied to the files of the xHCI98 repository that hold them (at this writing `src/xhci98_streams.h` and `src/uas/uas_streams.h`), with the commit read."

**Source.** The xHCI98 3.6.0.0 snapshot: `src/xhci98_streams.h`, `src/uas/uas_streams.h`, `src/hcd_urb.c`, `src/hcd_cfg.c`, `src/xhci_usbdx.c`, and design records 13 (section 6.13) and 17 (section 4.12.10). Detail in [streams.md](streams.md), section 2.

**What it says.** The private request and its written recovery rules are in `src/xhci98_streams.h`; `src/uas/uas_streams.h` says a bus that is not xHCI98 fails it, High Speed UAS then runs without streams and SuperSpeed UAS refuses to start. The controller "flag" is a handshake in the request's `Flags`: the client declares that it runs the stream recovery, and the bus acknowledges, per endpoint, on a controller its setting `XhciStreamDequeueAvoid` selects. And xHCI98's bus also answers the Windows 8 shape for Windows' own `uaspstor.sys` (`GUID_USBD_INTERFACE_V1`, the capability request `0x49104B`, URBs `0x35` and `0x36`), on every system it runs on. Set against the Windows 11 kit (streams.md, section 1.5): its URB codes, its open-streams layout and its capability GUIDs are the header's; the V1 GUID's value is the `GUID_USBD_INTERFACE` data of that kit's x64 `usbdex.lib` (the name differs, the value does not); the interface layout and `0x49104B` are in no header of the kit.

**Verdict.** **Corrected**: "xHCI98's UAS driver opens streams by a private request of its own bus driver (`src/xhci98_streams.h`) and has none above another bus (`src/uas/uas_streams.h`); the two share recovery rules written in that header, and a handshake in the request's `Flags` by which a client that runs the stream recovery itself learns, per endpoint, that the bus holds it to that recovery on a controller that must not be sent a change of one stream's position (xHCI98 record 17 section 4.12.10). xHCI98's bus driver also answers the Windows 8 stream requests, for Windows' own UAS driver (record 13 section 6.13)."

## F9. The Windows 8 shape for a WDM 1.0 client

**Statement.** "That the stream requests Windows 8 and later define for client drivers (`URB_FUNCTION_OPEN_STATIC_STREAMS` and what goes with it) can be offered by a bus driver to a client written at WDM 1.0 on Windows 98 to 7: which structures, request header sizes and interface versions they need, what a client asks the bus driver first, and how a UAS driver of those systems uses them."

**Source.** [streams.md](streams.md), task 14.2, with the Windows 11 kit's headers and x64 `usbdex.lib`, and the 10.0.22621.0 kit's x86 `usbdex.lib` (section 1.5).

**What it says.** The structures, codes and sizes are data a client can carry in its own headers, now as the Windows 11 kit's `usb.h` declares them; the requests are IRPs a WDM 1.0 client can build (`IRP_MN_QUERY_INTERFACE` is in the 98 SE DDK); the routines of the bus's interface are function pointers, not imports. The client asks `IRP_MN_QUERY_INTERFACE` for `GUID_USBD_INTERFACE_V1` at `0x602` first, then the capability request. The bus's half of the contract is not documented by Microsoft: no header of the Windows 11 kit declares the V1 interface or the capability IOCTL. `usbdex.lib`, which Windows 8 and later clients link, targets Vista and later; its x64 build in the Windows 11 kit imports 18 kernel calls, of which `DbgPrintEx`, `ExFreePoolWithTag`, `IoSetCompletionRoutineEx`, `MmGetSystemRoutineAddress`, `MmIsDriverVerifying` and `RtlGetVersion` are registered by neither edition of Windows 98; the x86 build of the 10.0.22621.0 kit imports 17, the same six among them, and its `USBD_CreateHandle` reaches all six.

**Verdict.** **Confirmed**, with two conditions: the client does not link `usbdex.lib` (neither the x64 library of the Windows 11 kit nor the x86 library of the 10.0.22621.0 kit can load on Windows 98 as it is, [streams.md](streams.md) section 1.5); and the bus's half rests on xHCI98's static reading of Windows 8's binaries, an undocumented interface to be recorded as `AGENTS.md` asks.

## F10. NDIS 5.0 and the WDM lower edge

**Statement.** "That NDIS 5.0 is the lowest NDIS level with a WDM lower edge."

**Sources.** The Windows 2000 DDK as installed, `inc\ddk\ndis.h` (289226 bytes, SHA-256 `085a281a519d69c4ca890b00f44379365ff15e0931a2d0a851365a19bb61f483`); the NT 4.0 DDK, `ddk\src\network\inc\NDIS.H` of `ddk/winnt40-ddk-4.00.1381.iso` (230893 bytes, SHA-256 `8e14e54e7e914662822a0f328fba349a09021a051107685a53be32aa8813c368`); the Windows 98 SE DDK, `inc\win98\ndis.h` (member `INC_WIN98_NDIS.H` of `INCS_DDK.CAB`, 109193 bytes, SHA-256 `0d70d917f48a48c4c7272fce342798e6fd98f18795b65c9fcf1e1fc841385296`); the tables of task 14.1 ([calls.md](calls.md), "NDIS 5.0 miniports with a WDM lower edge").

**What they say.** The Windows 2000 DDK's `ndis.h` declares the WDM build of a miniport (`#if !defined(NDIS_WDM)`, line 21, `#define NDIS_WDM 0` by default) and `NdisMGetDeviceProperty` (line 11090), the call by which a miniport gets its physical, functional and next-lower device objects, the lower edge it sends its USB requests to. The NT 4.0 DDK's `NDIS.H` has neither name. The 98 SE DDK's `inc\win98\ndis.h` is the VxD NDIS header (`#define NDIS_MAJOR_VERSION 0x03`, line 76), not the miniport header. In the files read, `NdisMGetDeviceProperty` is registered or exported by the NDIS of 98 first edition, 98 SE, ME and 2000, and not by that of 95 (first release, OSR2, OSR 2.5, with or without the supplement) or NT 4.0 SP1.

**Verdict.** **Belongs to task 14.4**, with what the files show: the WDM lower edge appears with the 2000 kit's `ndis.h` and not in the NT 4.0 kit's, consistent with the statement; but 98 first edition, which Microsoft's table lists at NDIS 4.1, already registers `NdisMGetDeviceProperty`. So whether the lower edge is "5.0 and later" or also "4.1 as 98 first edition has it" is not settled by files; the NDIS 4.1 kit headers and NT 4.0 Service Pack 3's `NDIS.SYS` are not read.

## F11. Windows 98 first edition's NDIS, and NT 3.1 and 3.51

**Statement.** "What Windows 98 first edition's NDIS gives a 5.0 miniport with a WDM lower edge, and the NDIS levels of Windows NT 3.1 and 3.51."

**Sources.** `win9x/win98fe-retail.iso`: `ndis.vxd` 4.10.0.1998 (157869 bytes, SHA-256 `01167350e00b94834137b9f3ca9782603516aa8b912b6f637f5dc9d23a5f9bd6`) and the tables of task 14.1; two NDIS 5.0 miniports with a WDM lower edge that load on 98, read only: xHCI98's `releases/3.6.0.0/98-me/cm/tbnet/xhcinet.sys` (3.6.0.0, SHA-256 `8b51f253ff409a46fc87bc30deadafc09d9a9d9c692139b370939e43816d9075`) and ASIX's `AX88772.SYS` 3.0.3.12 for 98 SE and ME (18349 bytes, SHA-256 `7a712d4600b02eed49de275ac2459de454b4ada467df61608cba09b50df04862`; a vendor package xHCI98's tools folder holds, not tracked there; its `Ax88772.inf` writes `MajorNdisVersion` 05 and `MinorNdisVersion` 00 and sets `DevLoader` to `*ndis,*ntkern,*ndis`) ([calls.md](calls.md), "NDIS 5.0 miniports with a WDM lower edge"; [ndis-samples.csv](ndis-samples.csv)).

**What they say.** The first edition's `NDIS.VXD` registers 261 names under `ndis.sys` (98 SE: 277; every first-edition name is in SE's set). Every import of both miniports resolves on the first edition: `xhcinet.sys`'s 27 `ndis.sys`, 15 kernel and 4 HAL imports, and `AX88772.SYS`'s 20 `ndis.sys`, 7 kernel, 5 HAL and 3 `usbd.sys` imports, `NdisMGetDeviceProperty` among them. The 16 `ndis.sys` names Second Edition has and the first edition lacks are `NdisAcquireReadWriteLock`, `NdisBufferLength`, `NdisCoAssignInstanceName`, `NdisCompletePnPEvent`, `NdisGetReceivedPacket`, `NdisIMAssociateMiniport`, `NdisInitializeReadWriteLock`, `NdisMDeregisterDevice`, `NdisMInitializeScatterGatherDma`, `NdisMPromoteMiniport`, `NdisMRegisterDevice`, `NdisMRemoveMiniport`, `NdisMSetMiniportSecondary`, `NdisReEnumerateProtocolBindings`, `NdisReleaseReadWriteLock` and `NdisSetProtocolFilter` ([calls.md](calls.md), "Windows 98 first edition against Second Edition, by name"). NT 3.1 and 3.51: their `NDIS.SYS` files are 3.10.497.1 (97 named exports) and 3.51.1037.1 (167) ([README.md](README.md), "Also read"); a file version is not an NDIS level.

**Verdict.** **Belongs to task 14.4**, now answered in part from files: by export names, the first edition's NDIS gives everything these two 5.0 miniports with a WDM lower edge import; a miniport that also calls one of the 16 names above would not load there. This is a reading of files, not of a guest: the NDIS version the first edition's NDIS reports, and whether it accepts a miniport that registers as 5.0, are still to be read in a first-edition guest, as task 14.4 asks. The NDIS levels of NT 3.1 and 3.51 are still unchecked: they need a reading of what each `NDIS.SYS` accepts or reports, in a guest or from the kits' headers; the headers are read since (below), and give the level each kit writes for, not what each `NDIS.SYS` accepts.

**The NT 3.1 and NT 3.51 kits' NDIS headers, read since.** Sources: `ddk/winnt31-sdk-ddk-msdn.iso` (SHA-256 `f9ffdd7854302d44170be17b8bf7b185fa9d3327a44225dbdab981b282a50849`), `DDK\SRC\NETWORK\INC\NDIS.H` (83713 bytes, SHA-256 `d00ab1f44e4e77a9b05458611eb6d78f692f02ded42661967e7d1e0239a54f1d`) and the sample `DDK\SRC\NETWORK\LANCE\LANCESFT.H` (SHA-256 `382a06b07bddcbfe09090f9a9537057ef90ef499ea4325e34027033f504276f0`) with `LANCE.C` (SHA-256 `7c56fcf3c6bac96eec6f3450f1b6b856842e8cf57bd2611c67637f0f418dcc88`); `ddk/winnt351-ddk-3.51.1057.1.iso` (SHA-256 `e7d1e90526cc431ab2dddbf8f211a2c9a2d7f9c1900d74e46cf842ed9981b530`), `DDK\SRC\NETWORK\INC\NDIS.H` (180185 bytes, SHA-256 `b2ef2f36ff4372e76045d99c941e7401f9e8c09b6f9a90cd23a743f149ae1630`) and the sample `DDK\SRC\NETWORK\NE2000\NE2000SW.H` (SHA-256 `140f5405cf85632a47f2e70044312015718ce6be97209a2c4f4609d660fb93e2`) with `NE2000.C` (SHA-256 `69e903474b0423a7e505d00005d7f5ada26537f1ba51b5e873c2826e29697d13`). Read with `7z e <iso> <path>` and a text search; nothing was run. Neither header defines an NDIS version constant; the level is the `MajorNdisVersion` and `MinorNdisVersion` a driver puts in its characteristics. The NT 3.1 header declares the protocol and MAC characteristics (`NDIS.H` 719 and 827) and `NdisRegisterMac` (3095), and no miniport interface: no `NDIS_MINIPORT_CHARACTERISTICS` and no `NdisMRegisterMiniport`; its MAC samples register at 3.0 (`LANCESFT.H` 54 and 55, used at `LANCE.C` 538 and 539 before `NdisRegisterMac` at 556). The NT 3.51 header declares the MAC and protocol characteristics (4623, 4691) and also the miniport interface, `NDIS_MINIPORT_CHARACTERISTICS` (5832: the version, a reserved field and fourteen handlers, none of NDIS 4.0's packet handlers) and `NdisMRegisterMiniport` (6625); its miniport sample registers at 3.0 (`NE2000SW.H` 33 and 34, used at `NE2000.C` 223 and 224 before `NdisMRegisterMiniport` at 239), as do its other network samples (each sample's `*_NDIS_MAJOR_VERSION` is 3 and its `*_NDIS_MINOR_VERSION` 0). So by the kits, NT 3.1 writes for NDIS 3.0 with MAC drivers only, and NT 3.51 for NDIS 3.0 with MAC drivers and miniports. Neither kit has the WDM lower edge (`NdisMGetDeviceProperty`, `NDIS_WDM`), and [calls.md](calls.md) finds `NdisMGetDeviceProperty` absent from both `NDIS.SYS` export tables. What each running `NDIS.SYS` accepts, a miniport registering as 4.0 or 5.0 among it, is still a guest reading (task 14.4), as is NT 3.5, whose kit is not on the maintainers' media.

## F12. The EHCI facts of design record 0015

**Statement.** Design record 0015 (`rdcuehci.sys`, Phase 24, task 24.2) leaves to be read from the media: whether Windows XP's first release and Windows 2000 SP4 run their companion UHCI and OHCI controllers on `usbport.sys`, and whether that `usbport.sys` waits for a USB 2.0 controller of its own beside them; `usbehci.sys` on each medium; the system INF that names `PCI\CC_0C0320`; and the USB lines of `txtsetup.sif` (record 0015, sections 2.2, 5.1, 5.7 and 7.4).

**Sources.** The four Windows 2000 images and `Win XP Pro SP3 OEM original.iso` of the table above; `winxp/winxp-pro-sp3-vl-x86.iso` (Windows XP Professional with Service Pack 3 integrated, volume licence; SHA-256 `fd8c8d42c1581e8767217fe800bfc0d5649c0ad20d754c927d6c763e446d1927`); `EN_Microsoft_Windows_XP_PRO_RTM_CD_VL.iso` (Windows XP Professional, first release, volume licence; SHA-256 `63763b1e0d3a15b1604ad5fca725d2c53cfecc766ee8272019adcf45663cf863`); `win9x/win98se-4.10.2222.iso` and `win9x/winme-4.90.3000-oem.iso` for the INF search alone. Read as data: `7z x -o<dir> <iso> I386\*.IN_ I386\*.INF I386\*.SY_ I386\*.SYS I386\TXTSETUP.SIF I386\DRIVER.CAB I386\SP?.CAB`; the compressed files expanded with `expand -r`; `7z x` of `DRIVER.CAB` and the service pack's CAB; each binary's version from its version resource (`VS_FIXEDFILEINFO`) and its imported modules from its import directory; the INFs searched for `CC_0C0320` (case-insensitive) after expansion, the CABs' INFs included; on 98 SE and ME, `7z x <iso> win98\*.cab` (ME: `win9x\*.cab`), then `7z x <cab> *.inf` and the same search. Nothing was run. Hashes below are of the expanded files.

**What they say.**

The host controller drivers, by medium (version, bytes, SHA-256; the modules each imports):

| Medium | UHCI and OHCI | `usbport.sys` | `usbehci.sys` | `usbhub20.sys` |
|---|---|---|---|---|
| 2000, first release | `uhcd.sys` 5.0.2143.1, 32144, `f0a383d00544597066e951703b882f3f6e11802abfadcec2706e4789140b19de`; `openhci.sys` 5.0.2164.1, 24688, `83a0d448246aeb0909fd0fbd54c391b079faf34dda02d0810f590cb552aa1510`; both import `ntoskrnl.exe`, `hal.dll` and `usbd.sys` (`usbd.sys` 5.0.2147.1) | Absent | Absent | Absent |
| 2000, SP1 integrated | As the first release (same SHA-256); only `usbhub.sys` updated (5.0.2195.1600) | Absent | Absent | Absent |
| 2000, SP3 integrated | `uhcd.sys` 5.0.2195.5371, 32560, `d3c881f8da1dea5c016edbd88b6ec9f49964529d3465fcb4cf75287b95338174`; `openhci.sys` 5.0.2195.3649, 24752, `b174e6454434d46cd04cb9950f9c1ced28c9b0e23b74de2d8ac41428b0ed9ec2`; both import `usbd.sys` (5.0.2195.4943); in `I386` and `SP3.CAB` | Absent | Absent | Absent |
| 2000, SP4 integrated | `uhcd.sys` 5.0.2195.6655, 32848, `42a33e45959b61523daae4fd3b1e1527b202beff760cd9ddd61525f53962d5cf`; `openhci.sys` 5.0.2195.6675, 24784, `dbfffa9d880f03d9b22590e3550a1535b35eaea0b76c3bb03294f95378ff8e7c`; both import `ntoskrnl.exe`, `hal.dll` and `usbd.sys` (5.0.2195.6658), not `usbport.sys` | 5.0.2195.6681, 138288, `22388c0e5ecb8840027559b1b1fbe0d7af9f1c87741a222b3d55772ada91b53f`; imports `ntoskrnl.exe`, `hal.dll` | 5.0.2195.6709, 19728, `0f3980fa26dcb46a8f7da1618c3385734346043edb261ba77fa87d488de1707e`, in `I386` and `SP4.CAB`, not `DRIVER.CAB`; imports `usbport.sys` | 5.0.2195.6655 (as F2) |
| XP, first release | `usbuhci.sys` 5.1.2600.0, 18944, `ae87e49a95f90ab7fb3aebfef520df9fa21723b3414da3d7ce1d2d3ad6d7a6ed`; `usbohci.sys` 5.1.2600.0, 15616, `e18736816c298257d2c27e743ea5e881f81fce619772a9377b8e5de55edf5154`; both import `ntoskrnl.exe`, `hal.dll` and `usbport.sys`; in `I386` and `DRIVER.CAB`; no `uhcd.sys` or `openhci.sys` | 5.1.2600.0, 123264, `3e9815fd928fac769e974f8dc029d08bf37dd7f4e03f95f1ef03dd27e0ab41c1`, in `I386` and `DRIVER.CAB`; imports `ntoskrnl.exe`, `hal.dll` | Absent | Absent |
| XP, SP3 integrated (both images, the same files) | `usbuhci.sys` 5.1.2600.5512, 20608, `8be7ff647470b9a951cbb478faf83d657a15cc78037f42348a6b738f21d523da`; `usbohci.sys` 5.1.2600.5512, 17152, `3c33ac2fc95e876933f2016cf0cda2745491679728684da8df95a515ce4804bd` | 5.1.2600.5512, 143872, `2b269372e5b39b03089f781cc69ae519d1c840a80adbe15ea3787fbcde97f1a8` | 5.1.2600.5512, 30208, `90eba8baf45932b453d905edf2bdddf3a432bfd50b9f7df58cdeae98d11c2e2f` (as F2), in `I386` and `SP3.CAB`; imports `usbport.sys` | Absent |

XP's first release, `usbport.sys` 5.1.2600.0: its version resource's file description reads "USB 1.1 & 2.0 Port Driver"; its strings (ASCII and UTF-16 runs of four characters or more) include `USB\ROOT_HUB20` and `USB\ROOT_HUB20&VIDnnnn` beside `USB\ROOT_HUB`, and no string `EHCI`, `usbehci`, `Companion`, `CC_0C0320`, `HighSpeed` or `Enhanced`; the strings `DisableCcDetect` (in the XP SP3 and 2000 SP4 builds) and `Usb2cc` (2000 SP4) are absent from it. Its `usbport.inf` (DriverVer 5.1.2600.0) has models lines for `PCI\CC_0C0300` (service `usbuhci`), `PCI\CC_0C0310` (service `usbohci`), `USB\ROOT_HUB` and `USB\ROOT_HUB20` (service `usbhub`), and no models line for `PCI\CC_0C0320`; it carries install sections `[EHCI.Dev]`, `[EHCI.Dev.NT]` and `[EHCI.Dev.NT.Services]` (`AddService = usbehci`, `%12%\usbehci.sys`) that no models line names. Its `usb.inf` names no PCI class code.

The system INFs that name `PCI\CC_0C0320`:

| Medium | INF | Models line | Install section, service |
|---|---|---|---|
| 2000, first release, SP1, SP3 | None | | |
| 2000, SP4 integrated | `usb.inf` (`I386\USB.IN_`, DriverVer 5.00.2195.6717) | `%PCI\CC_0C0320.DeviceDesc%=EHCI,PCI\CC_0C0320` in `[Generic.Section]` ("Standard Enhanced PCI to USB Host Controller") | `[EHCI.NT]`, copies `usbehci.sys` and `usbport.sys`; `AddService = usbehci, 0x00000002, EHCI.AddService`, `%12%\usbehci.sys`, demand start, group `Base`; `USB\ROOT_HUB20` to service `usbhub20` |
| XP, first release | None | | |
| XP, SP3 integrated (both) | `usbport.inf` | `%PCI\CC_0C0320.DeviceDesc%=EHCI.Dev,PCI\CC_0C0320` in `[Generic.Section]`, and `PCI\VEN_8086&DEV_24CD&CC_0C0320` in `[Intel.Section]` | `[EHCI.Dev.NT]`, copies `usbehci.sys`, `usbport.sys` and `hccoin.dll`, co-installer `hccoin.dll,HCCOIN_Entry`; `AddService = usbehci, 0x00000002, EHCI.AddService`, `%12%\usbehci.sys`, demand start, group `Base` |
| 98 SE, ME | None in any INF of the CAB sets (98 SE: `win98\*.cab`; ME: `win9x\*.cab`) | | |

The companions' service names, from the same INFs: 2000 SP4 `uhcd` and `openhci` (`usb.inf`), XP SP3 `usbuhci` and `usbohci` (`usbport.inf`), XP's first release `usbuhci` and `usbohci`.

`TXTSETUP.SIF`: on 2000's first release, SP1 and SP3 the USB lines name `usbd.sys`, `uhcd.sys`, `openhci.sys`, `usbhub.sys`, `hidusb.sys`, `kbdhid.sys` and `usbstor.sys` (`[SourceDisksFiles]`), `PCI\CC_0C0300 = "uhcd"` and `PCI\CC_0C0310 = "openhci"` (`[HardwareIdsDatabase]`), and `uhcd`, `openhci`, `usbhub`, `hidusb` and `usbstor` under `[InputDevicesSupport]` and its `.Load`, `kbdhid` under `[Keyboard]`: text-mode Setup loads the companion drivers and the USB keyboard. 2000 SP4 adds `usbehci.sys`, `usbhub20.sys` and `usbport.sys` to `[SourceDisksFiles]` only: no `PCI\CC_0C0320` in `[HardwareIdsDatabase]`, no `usbehci` under `[InputDevicesSupport]`. XP's first release names `usbuhci`, `usbohci`, `usbport.sys` (in `[files.usbuhci]` and `[files.usbohci]`), `usbhub`, `usbccgp`, `hidusb`, `usbstor` and `kbdhid` the same way, and no `usbehci` or `PCI\CC_0C0320`. XP SP3 adds `PCI\CC_0C0320 = "usbehci"` and `usbehci` under `[InputDevicesSupport.Load]`.

**Verdict.**

- **Windows 2000 SP4: its companions do not run on `usbport.sys`.** `uhcd.sys` and `openhci.sys` remain `usbd.sys` host controller drivers, as on the first release to SP3; only `usbehci.sys` is a `usbport.sys` miniport. Confirmed from the imports.
- **Windows XP's first release: its companions run on `usbport.sys`.** `usbuhci.sys` and `usbohci.sys` are `usbport.sys` miniports, and `uhcd.sys` and `openhci.sys` are not carried. Whether that `usbport.sys` waits for or looks for a USB 2.0 controller of its own beside them is **still unchecked**: the file shows a USB 2.0 root hub id and none of the companion detection strings its later builds carry, and its INF binds nothing to `PCI\CC_0C0320`; what it does at a companion's start beside an EHCI another driver serves is a guest reading (task 24.6), on XP's first release once a guest of it exists.
- **`usbehci.sys`:** present on 2000 SP4 and XP SP3 only of the media read; absent from 2000's first release, SP1 and SP3 and from XP's first release. Confirms F2, and adds XP's first release read from its own medium.
- **The INF that names `PCI\CC_0C0320`:** `usb.inf` on 2000 SP4, `usbport.inf` on XP SP3 (XP SP1 and SP2 not read from a medium of their own); none on 2000 before SP4, XP's first release, 98 SE or ME. Record 0015's section 2.2 reads these by name.
- **Text-mode Setup:** 2000 before SP4 and XP's first release load their companion drivers and the USB keyboard in text mode, and no EHCI driver; 2000 SP4 copies the EHCI files without loading them in text mode. As record 0015's question 172 assumed.

### F12, read since: the EHCI 1.0 text and the USBDI versions

The two reads F12 left (roadmap task 24.2): the EHCI 1.0 sections record 0015 cites, against the text, and the USBDI version each class driver asks for. F13 ([facts-ehci2.md](facts-ehci2.md)) read both before; this reading was made again from the documents and the media, independently, and corrects F13 where it differs (below, "What this corrects in F13"). Roadmap questions 460 to 464.

**Sources, the specification.** EHCI 1.0, in two copies whose text was compared: `ehci-r10.pdf` (1,108,693 bytes, SHA-256 `c58e21fc633794eaef2832e440ade26fbeaa79b33ca6d081ad28a54b53057f11`, the mirror copy `references/README.md` names; fetched again from that address, the same SHA-256), and Intel's own `ehci-specification-for-usb.pdf` (3,067,729 bytes, 155 pages, as `ehci-r10.pdf`, SHA-256 `dc76e77870930617dc0b2c8195aff6073f652d593f7b90a47dd0f22d3329c5e1`, Revision 1.0 by its cover; `references/README.md`). Each sentence quoted below is in both copies on the same printed page. Page numbers are the printed ones.

**Sources, the media.** The images of the table at the head of this file, by their SHA-256 (each image's SHA-256 checked again before the read): `win9x/win98se-4.10.2222.iso`, `win9x/winme-4.90.3000-oem.iso`, the four Windows 2000 images, `EN_Microsoft_Windows_XP_PRO_RTM_CD_VL.iso` (XP's first release; held, and read) and `winxp/winxp-pro-sp3-vl-x86.iso`. Read as data: `7z x <iso> win98\*.cab` (ME: `win9x\*.cab`) and then `7z e <cab> *.sys`; on 2000 and XP `7z x <iso> I386\*.SY_ I386\*.SYS I386\DRIVER.CAB I386\SP?.CAB`, each `.SY_` and each CAB expanded with `7z e`. Every `.sys` that imports from `usbd.sys` or carries the 16 bytes of `USB_BUS_INTERFACE_USBDI_GUID` (`{b1a96a13-3de0-4574-9b01-c08feab318d6}`, in memory order `13 6a a9 b1 e0 3d 74 45 9b 01 c0 8f ea b3 18 d6`) was listed with its version resource (`VS_FIXEDFILEINFO`), its size, its SHA-256 and its import directory; at each reference to the GUID, at each call through the import `USBD_GetUSBDIVersion`, and at the body of that export in each `usbd.sys`, the x86 instructions were disassembled and read. Nothing was run. Hashes are of the expanded files.

**How the code was read, to repeat it.** The disassembler is Capstone, the Python package from PyPI, `pip install capstone==5.0.9` (its module reports itself as 5.0.7). Each window below is disassembled from the expanded file with this command, `<offset>` and `<length>` the window in the file and `<va>` the address of its first byte (image base 0x10000 plus the RVA; in every file below the file offset of these code bytes equals their RVA):

```
python -c "import sys,capstone;d=open(sys.argv[1],'rb').read();o=int(sys.argv[2],16);n=int(sys.argv[3],16);v=int(sys.argv[4],16);[print('%08x %s %s'%(i.address,i.mnemonic,i.op_str)) for i in capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32).disasm(d[o:o+n],v)]" <file> <offset> <length> <va>
```

The files, each extracted by the command beside it and checked by its SHA-256 (in the tables of Part B): 98 SE `7z e win98\BASE4.CAB usbd.sys` (7-Zip opens the whole spanned CAB set from any member); ME `7z e win9x\BASE2.CAB usbd.sys usbprint.sys usbaudio.sys`; 2000 `7z e I386\USBD.SY_` on the first release, SP3 and SP4 images, `7z e I386\DRIVER.CAB usbprint.sys` on the first release, `7z e I386\SP3.CAB usbprint.sys` and `7z e I386\SP4.CAB usbprint.sys`; XP's first release `7z e I386\USBSTOR.SY_` and `7z e I386\DRIVER.CAB usbd.sys usbprint.sys usbaudio.sys`; XP SP3 `7z e I386\USBSTOR.SY_` and `7z e I386\SP3.CAB usbprint.sys usbaudio.sys usbvideo.sys`. Each CAB or `.SY_` first taken from its image by `7z x <iso> <path>`. The windows and what each conclusion rests on (addresses are VAs):

| File | Window: offset, length, VA | What the instructions show |
|---|---|---|
| `usbd.sys` 98 SE | 0x97c, 0x18, 0x1097c (the export `USBD_GetUSBDIVersion`) | 10984 `mov dword ptr [eax], 0x200`; 1098a `mov dword ptr [eax + 4], 0x100`; 10991 `ret 4`; no call |
| `usbd.sys` ME | 0x1540, 0x18, 0x11540 | 11548 stores 0x300, 1154e stores 0x100, 11555 `ret 4` |
| `usbd.sys` 2000 first release and SP1 (5.0.2147.1); SP3 (5.0.2195.4943) | 0xb96, 0x18, 0x10b96, in both | 10b9e stores 0x300, 10ba4 stores 0x100, 10bab `ret 4` |
| `usbd.sys` 2000 SP4 | 0xbaa, 0x18, 0x10baa | 10bb2 stores 0x300, 10bb8 stores 0x100, 10bbf `ret 4` |
| `usbd.sys` XP first release | 0x3c0, 0x18, 0x103c0 | 103c8 stores 0x300, 103ce stores 0x100, 103d5 `ret 4` |
| `usbprint.sys` ME | 0x18b6, 0x18, 0x118b6 | 118bb `lea ecx, [ebp - 8]`; 118be `push ecx`; 118bf `call dword ptr [0x148c8]` (the import `USBD_GetUSBDIVersion`); then 118c5 `mov eax, dword ptr [ebp - 0x20]`, `mov esp, ebp`, `pop ebp`, 118cb `ret 8`: the local at `ebp - 8` is not read again |
| `usbprint.sys` 2000 first release (5.0.2164.1), SP3 (5.0.2195.3649), SP4 (5.0.2195.6655) | 0x1801, 0x18, 0x11801, in all three | 11806 `lea eax, [ebp - 8]`; 1180a `call dword ptr [0x14688]` (SP3 and SP4: `[0x145a8]`); 11810 `mov eax, dword ptr [ebp - 0x20]` to 11816 `ret 8` |
| `usbprint.sys` XP first release | 0x1b2e, 0x18, 0x11b2e | 11b33 `lea edx, [ebp - 0x10]`; 11b37 `call dword ptr [0x14f0c]`; 11b3d `mov eax, dword ptr [ebp - 0x1c]` to 11b43 `ret 8` |
| `usbprint.sys` XP SP3 | 0x1bd0, 0x18, 0x11bd0 | 11bd5 `lea edx, [ebp - 0x10]`; 11bd9 `call dword ptr [0x1528c]`; 11bdf `mov eax, dword ptr [ebp - 0x1c]` to 11be5 `ret 8` |
| `usbaudio.sys` ME | 0x47a, 0x101, 0x1047a (the function, to its `ret 4` at 10578) | 10486 `xor ebx, ebx` and no later write to `ebx`; 104b1 `push 0x20` (the buffer's size); 10517 `mov byte ptr [eax - 0x24], 0x1b`; 1051e minor function 8; 1052b `mov dword ptr [eax + 4], 0x199d8` (the GUID); 10532 `mov word ptr [eax + 8], 0x20`; 10538 `mov word ptr [eax + 0xa], bx`: Size 0x20, Version 0. 10561 to 10568: a negative status clears the stored pointer (`mov dword ptr [eax + 0x1c], ebx`), and the status is returned |
| `usbaudio.sys` XP first release | 0x48e, 0xbb, 0x1048e | 104a7 `xor ebx, ebx`; 10526 0x1b, 10529 8; 10536 the GUID (0x1a7e4); 1053d Size 0x20; 10543 Version `bx`: 0 |
| `usbaudio.sys` XP SP3 | 0x5d4, 0xbb, 0x105d4 | 105ed `xor ebx, ebx`; 1066c 0x1b, 1066f 8; 1067c the GUID (0x1b3f4); 10683 Size 0x20; 10689 Version `bx`: 0 |
| `usbstor.sys` XP first release | 0x331e, 0x75, 0x1331e | 13358 `xor edi, edi`, 1335a `inc edi`; 13376 0x1b, 13379 8; 13380 the GUID (0x11e0c); 13387 Size 0x24; 1338d Version `di`: 1 |
| `usbstor.sys` XP SP3 | 0x3f8e, 0x75, 0x13f8e | 13fc8 `xor edi, edi`, 13fca `inc edi`; 13fe6 0x1b, 13fe9 8; 13ff0 the GUID (0x1271c); 13ff7 Size 0x24; 13ffd Version `di`: 1 |
| `usbvideo.sys` XP SP3 | 0x1f40, 0xc9, 0x11f40 | 11fe2 0x1b, 11fe5 8; 11ff6 the GUID (0x297e4); 11ffd Size 0x24; 12003 `mov word ptr [eax + 0xa], 1`: Version 1 |

Which files carry the GUID, and which import `USBD_GetUSBDIVersion`, was found by a search of every extracted `.sys` for the GUID's 16 bytes and a read of each import directory, as above; the windows were found from those hits (the GUID's address as a 32-bit operand in the code, and the import's address-table slot as the operand of an indirect call).

**Part A. The EHCI 1.0 citations of record 0015.** Record 0015's sections 2.2, 3.2 and 7.4 cite no EHCI section; section 5.7 and section 11, step 2, ask for "the EHCI 1.0 sections cited above", so the set read is every EHCI 1.0 citation in the record:

| Record 0015 | Cites | The text | Reading |
|---|---|---|---|
| "What it was written from" | 2.3.8, 2.3.9, 4.2.1, 4.2.2, 4.3; the document "to be recorded" in `references/README.md` | The sections are those named; the document is recorded | Corrected: the document is recorded, and the list names every section the record cites (question 463) |
| 5.2, the hand-off from the firmware | 5.1 | Pages 121 to 123: USBLEGSUP's BIOS Owned and OS Owned semaphores; "Note that these registers are not intended to support ownership exchange of the companion controllers" (page 121) | Carried |
| 5.2, `CONFIGFLAG` 1 routes every port to the EHCI | 2.3.8, 4.2.1 | Page 25: CF 1 "default-routes all ports to this host controller", set by host software "as the last action in its process of configuring the Host Controller"; page 55: on a 0 to 1 transition "the port routing unconditionally routes all of the port registers to the EHCI HC (all Port Owner bits go to zero)" | Carried |
| 5.2, each port's `PortOwner` goes to 0 | 2.3.9, page 27 | Page 27, Port Owner: "This bit unconditionally goes to a 0b when the Configured bit in the CONFIGFLAG register makes a 0b to 1b transition" | Carried, page right |
| 5.2, a companion's device "taken to be disconnected", an inference | 4.2.3.1 | Page 57: the CF transition entry says only that "all ports ... must default route to the EHCI controller"; a disconnect to the companion's port is stated for a device leaving a companion-owned port and for software writing 0 to `PortOwner` ("effectively signals a disconnect") | Carried as the record words it |
| 5.2, low-speed handed back before the reset, full-speed after it, by `PortOwner` | 4.2.2 | Page 56: "the LineStatus bits might indicate a low-speed device. Additionally, when the port reset process is complete, the PortEnable field may indicate that a full-speed device is attached. In either case the EHCI driver sets the PortOwner bit"; page 28, Line Status valid "only when the port enable bit is zero and the current connect status bit is set to a one", `01b` "Low-speed device, release ownership of port" | Carried |
| 5.2, a port returns to the EHCI when its device is unplugged | 4.2.2, page 56 | Page 56: "On the event, the port ownership is returned immediately to the EHCI controller ... Subsequent connects will be detected by the EHCI port register" | Carried, page right |
| 5.3 and 6.4, companions serve the ports where N_CC is above 0; none where it is 0 | 2.2.3, 4.2 | Page 14, N_CC: zero "no companion host controllers. Port-ownership hand-off is not supported. Only high-speed devices are supported"; above zero "High, Full- and Low-speed devices are supported". Page 54: "If the system does not include a driver for the EHCI host controller and the host controller includes Companion Controllers, then the ports will still work in Full- and Low-speed mode". Page 55: with N_CC 0 a full- or low-speed device "will always fail the high-speed chirp during reset and the ports will not be enabled" | Carried; page 54's sentence is the one that says the companions' drivers serve every port while the EHCI has no driver |
| 5.4.1, the suspend: schedules off, ports suspended, Run/Stop cleared, the halt awaited | 4.3, 4.14 | Page 59 (4.3): "selectively suspend all enabled ports, then shut off the host controller by setting the Run/Stop bit in the USBCMD register to a zero"; 4.3 says nothing of the schedules or of waiting for the halt. Page 114 (4.14) is **Port Test Modes**: its test sequence disables both schedules, suspends every enabled root port, clears Run/Stop "and wait[s] for the HCHalted bit in the USBSTS register, to transition to a one". The halt itself: page 20 (2.3.1, Run/Stop): "The Host Controller must halt within 16 micro-frames after software clears the Run bit"; page 21 (2.3.2, HCHalted): set "after it has stopped executing as a result of the Run/Stop bit being set to 0" | **Corrected**: 4.14 is the port test sequence, not a suspend section, and gives the order only by analogy. The record now cites 4.3 for the ports then Run/Stop, 2.3.1 and 2.3.2 for the halt, and names 4.14 as the test sequence whose order it follows (question 463) |
| 5.4.1, the resume: `CONFIGFLAG` survives a sleep unless auxiliary power is lost; 4.3 does not mention it | 2.3.8 | Page 25: "This register is in the auxiliary power well. It is only reset by hardware when the auxiliary power is initially applied or in response to a host controller reset"; 4.3 (pages 59 and 60) does not mention `CONFIGFLAG` | Carried |
| 5.5, a companion's reset touches only the ports it owns | 2.3.9 | Page 27 gives `PortOwner`; that a companion sees only the ports routed to it is page 54 (4.2): "when the EHCI owns the ports, the companion host controllers' port registers do not see a connect indication from the transceiver", the routing logic lying "between the transceiver and the port status and control registers" | Carried; 4.2 added beside 2.3.9 (question 463) |

**Part B. The USBDI version the class drivers ask for.** A client can ask in two ways: the `usbd.sys` export `USBD_GetUSBDIVersion`, and `IRP_MN_QUERY_INTERFACE` for `USB_BUS_INTERFACE_USBDI_GUID` sent to the device's PDO, whose `Version` and `Size` name the interface version (version 0 is 0x20 bytes, version 1 adds `IsDeviceHighSpeed`, 0x24; F13 and [streams.md](streams.md) for the layouts).

What `USBD_GetUSBDIVersion` answers, from its body in each `usbd.sys` (the routine fills the caller's `USBD_VERSION_INFORMATION` with two constants and returns; it sends nothing to a bus driver):

| Medium | `usbd.sys` (version, bytes, SHA-256) | `USBDI_Version` | `Supported_USB_Version` |
|---|---|---|---|
| 98 SE | 4.10.0.2222, 18912, `0118db141d3fd7a51c72ab71d575939794fe5985caf76d7570a352c00af6f56a` | 0x200 | 0x100 |
| ME | 4.90.3000.0, 22928, `9b3bffae3c2109b8629622a3e2080a728921cc311d2d74d443b5ee4140dbbea7` | 0x300 | 0x100 |
| 2000, first release and SP1 | 5.0.2147.1, 20592, `3b32bb259b8906fa2b7ce532bdbb3adc4dcaf5031975c4b0f670de468e28dcb0` (also the `DRIVER.CAB` file of SP3 and SP4) | 0x300 | 0x100 |
| 2000, SP3 | 5.0.2195.4943, 20624, `70424f23296c171149f4eba714b22b07edbb3cf6b30aba7034d5fbe165bcfc61` | 0x300 | 0x100 |
| 2000, SP4 | 5.0.2195.6658, 20688, `45ee7c3d552e31bd21512e7c1d0190512492a8adc9ee67b4a84d4a5d8eeb8927` | 0x300 | 0x100 |
| XP, first release | 5.1.2600.0, 4736, `efca2cfffb8467bac63f5174f125feeffa1f29491285c5bf99b3a2b2a6a25934` | 0x300 | 0x100 |

Who calls it, among the system's class drivers: `usbprint.sys` on ME (4.90.3000.0, SHA-256 `bcda36400ec5fe6b95cd33d73d63ad1712c24598506fbd410f469e48c0944975`), on 2000 (5.0.2164.1, `0d96d9fae59ba4267bcc4ed8766d83be426f90e93f2af8d8b94105e78909f69b`, the `DRIVER.CAB` file on all four; SP3's 5.0.2195.3649, `77da96e08aa4ab35c3185b9518b458edcf22744436351b1d1777f442ec6905c7`; SP4's 5.0.2195.6655, `cd966e590c6b0a58d3651375fe3814f8a9e22ac616a4b18d13b9a8a8ad94c276`), on XP's first release (5.1.2600.0, `6e504957d7af9e92c25b9993813bd6a95b99739f12bb86e86f86908fd6dcc6cf`) and on XP SP3 (5.1.2600.5512, `1530bbe832edbb0974ad89d723a03ff7a0094b368992d73c2c3e62a181df1e0a`). In each the call is the last act of one function, its answer left in a local the function does not read before it returns: the version is asked and not used. No other class driver of these systems imports it. Beside them, 98 SE's `usbloop.sys` (4.10.0.1998, a loopback test driver of its CAB set, SHA-256 `b7605079aa7b72c4f2e990e57a5bcdd67b397389f5fffe60ce5f3f791f10247e`), ME's `fxpass.sys` (2.0.2.0, another maker's driver in its CAB set), and in XP's first release's `DRIVER.CAB` `bcm42u.sys`, `brusbmdm.sys`, `brusbscn.sys`, `cpqdap01.sys`, `nikedrv.sys`, `rio8drv.sys`, `riodrv.sys`, `sccmusbm.sys` and `usb101et.sys` import it too; their use of it was not read.

Who sends `IRP_MN_QUERY_INTERFACE` for the USBDI GUID (a request built as `IRP_MJ_PNP` 0x1B, minor function 8, the GUID's address, then the `Size` and `Version` stores, each read at the instruction):

| Medium | Class driver (version, SHA-256) | `Size` | `Version` |
|---|---|---|---|
| 98 SE | None: the GUID is in no `.sys` of the CAB set | | |
| ME | `usbaudio.sys` 4.90.3000.0, `6b5ea52051ce1538f20e1f6394f5d13a9cf0aaa56a7390d0d7fcfe600367fb27` | 0x20 | 0 (a register cleared at the function's start, unchanged up to the store) |
| 2000, first release, SP1, SP3 and SP4 (SP2 not held, not read) | None: no class driver carries the GUID (`usbaudio.sys` 5.0.2150.1, `hidusb.sys`, `usbstor.sys`, `usbprint.sys`, `usbscan.sys`, `usbser.sys`, `usbcamd.sys` among those read); SP4's `usbhub20.sys` and `usbport.sys` carry it (F13) | | |
| XP, first release | `usbstor.sys` 5.1.2600.0, `d0a0d662890be9e31138412e1704cb576b91916c6e0ee45d97a755b689e6ba7b` | 0x24 | 1 |
| XP, first release | `usbaudio.sys` 5.1.2600.0, `cc81011f9fc72bf6e3d42de0842249c071d6871fa9613413f5a1e25b9610fec3` | 0x20 | 0 |
| XP, SP3 | `usbstor.sys` 5.1.2600.5512, `ed1dc52ee45f8ead3aec4b1f817bb25634141cf48295494c5947dce6cf7a9817` | 0x24 | 1 |
| XP, SP3 | `usbaudio.sys` 5.1.2600.5512, `226d032912d396117213fc29cd0bb5a8b2f872dd91d92f254f2f1fe392481b61` | 0x20 | 0 |
| XP, SP3 | `usbvideo.sys` 5.1.2600.5512, `aeb89cf43376709cdd715d844e8cbb8f2be24d39795f45f7c84f21962f3a52ab` (not on XP's first release) | 0x24 | 1 |

ME's `usbaudio.sys`, when the request fails, clears its pointer to the interface and returns the failure; what its caller then does was not read. On ME the GUID is also in `usbd.sys` (F13: compared there against an arriving query).

**Verdict.**

- **EHCI 1.0:** every citation of record 0015 is carried by the text but one: section 5.4.1's "4.14" is the Port Test Modes section. Corrected in the record (question 463), with the header's list of sections and its stale "to be recorded" note, and 4.2 added beside 2.3.9 in section 5.5. Nothing in the record rests on a sentence the text lacks; the one inference (a companion's device disconnected at the `CONFIGFLAG` write) is already worded as one.
- **`USBD_GetUSBDIVersion`:** answered by the system's own `usbd.sys` from two constants, without the bus: USBDI 0x200 on 98 SE, 0x300 on ME, 2000 and XP's first release; USB 0x100 on all. `rdcuehci.sys` keeps the system's `usbd.sys` (record 0015, section 3.2), so it owes nothing here; the one system class driver that calls it, `usbprint.sys` (ME, 2000, XP), does not use the answer.
- **The USBDI interface:** 98 SE and 2000 (first release, SP1, SP3 and SP4; SP2 not held, not read): no class driver asks. ME: `usbaudio.sys` asks for version 0 (0x20). XP's first release: `usbstor.sys` version 1 (0x24) and `usbaudio.sys` version 0 (0x20); XP SP3 adds `usbvideo.sys`, version 1. So the interface record 0015, section 3.2 plans must answer **version 0 and version 1**, each as its `Version` and `Size` ask, on ME as well as on 2000 and XP; a bus that answers version 1 alone meets `usbstor.sys` but not `usbaudio.sys` (question 462).
- **XP's first release** is held (`EN_Microsoft_Windows_XP_PRO_RTM_CD_VL.iso`) and read above (question 461). XP SP1 and SP2 are not read from media of their own.
- **Still to read:** what `usbaudio.sys` (ME, XP) and `usbstor.sys` (XP) do when the query is refused, a guest reading (task 24.5); the values `rdcuehci.sys`'s own interface returns from its `GetUSBDIVersion` routine, a choice for task 24.5 (Windows' own `usbd.sys` answers 0x300 and 0x100 on the systems above).

**What this corrects in F13** ([facts-ehci2.md](facts-ehci2.md), corrected there with a pointer here): Part 2 read three class drivers and found the GUID only in XP's `usbstor.sys`; it missed `usbaudio.sys` of ME and XP (version 0) and `usbvideo.sys` of XP SP3 (version 1), and its statement that no class driver calls `USBD_GetUSBDIVersion` holds for the three drivers it read and not for `usbprint.sys`. Its verdicts "98 SE, ME and 2000: no class driver asks for the USBDI interface" and "a driver that serves interface version 1 alone meets every class driver on the media read" are withdrawn for ME and XP: their `usbaudio.sys` asks for version 0. Its Part 1 readings stand, the page numbers among them.
