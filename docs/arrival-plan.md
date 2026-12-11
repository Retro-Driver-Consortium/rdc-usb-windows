# Where the code comes from and where it goes

Moved from README.md. The placement of the code of xHCI98 and of WINUSB in this project and its sister repositories, and the decisions on Windows 3.x and the second Windows 95 driver. The licence and provenance record is [legal-provenance.md](legal-provenance.md).

## What this repository holds, with the decisions on Windows 3.x

The host controller drivers for each operating system, with their installer and tools. Each driver is the operating-system side only: it supplies memory, locks, timers, PCI access and interrupts to the controller cores of rdc-usb-core, and presents the result to its operating system in that system's own driver model.

Windows 3.0 and 3.1x in 386 enhanced mode are served here as well, by the WDM drivers on WINWDM, which the user installs; this repository neither bundles nor installs it (maintainers). Real and standard mode are rdc-usb-dos's only. Dropped by roadmap question 141 (maintainers: "rdc-usb-dos only (Recommended)"): Windows 3.x in 386 enhanced mode is carried by rdc-usb-dos's Phase 7 and this repository has no driver for it; the text above stands as history.

Since roadmap question 82 (maintainers: "Own VxD host later (Recommended)"), that support is planned as a driver of this project's own for 386 enhanced mode, a VxD that needs nothing of WINWDM (`docs/roadmap.md`, Phase 23); the line above stands as written. Dropped by question 141: carried by rdc-usb-dos's Phase 7.

From 0.1.5.0 (planned for 0.1.4.0, whose download left the folders out), Windows 95 and Windows NT 3.1 to 4.0 run this package's WDM drivers on rdc-winwdm, which the user installs first. The two former host drivers, `RDCUHCD.VXD` and `rdcuusb.sys`, were retired and removed from the tree (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done."). See [Installing on Windows 95 and NT 3.1 to 4.0](using/install-winwdm.md).

Windows 95 and Windows 3.x in 386 enhanced mode each have a second driver, in rdc-usb-dos: for Windows 95 one monolithic Plug and Play VxD in WINusb's style, for 386 enhanced mode its monolithic enhanced mode driver. Each is kept side by side with this repository's drivers for the same system, and the two are not installed together on one system (maintainers). No longer applies since question 141: this repository has no Windows 3.x driver, so there is nothing here to keep apart from rdc-usb-dos's 386 enhanced mode driver. The Windows 95 rule stands.

## What is planned to come from xHCI98

This is the intended placement; where a row says arrived, the files are there.

| From xHCI98 | To |
|---|---|
| `src/hcd_*`: PnP, power, URBs, root hub, device objects, interrupts, DMA, services | `src/wdm` |
| `src/xhci98.inf`, `src/xhci98-amd64.inf`, `src/txtsetup*.oem`, `src/xhci98.rc` | `src/wdm` |
| `src/hlpr` (the helper driver), the operating-system side of `src/cm` | `src/wdm`: the helper in `src/wdm/hlpr`; the connection manager's driver half and tier B in `src/wdm/cm`, arrived (design record 0017), its tiers A and P in rdc-usb-core |
| USB4 networking, the Windows side: the NDIS 5 and NDIS 6 miniports (`src/net/ndis5`, `src/net/ndis6`), the link to the connection manager (`src/net/net_cmif.*`), the deferred upcalls' queues of 98 SE and ME (`src/net/net_upq.*`), the INFs, and the network device object in `src/cm/cm_net.*` | `src/wdm` (`cm_net.*` arrived with the connection manager in `src/wdm/cm`, off by default; roadmap question 283): it depends on the connection manager, so it stays with the TB/USB4 host side although it knows a device kind. The miniports, the link and the queues arrived in `src/wdm/net` (design record 0032; the queues by rdc-usb-core's question 398 and roadmap question 896) |
| USB4 networking, the operating-system-independent parts: `src/cm/cm_netr.*`, `src/net/net_frame.*` | rdc-usb-core, not here (its `src/usb4`) |
| `src/uas` (the UAS storage driver) | rdc-usb-function-drivers, not here: it knows a device kind |
| `src/vsd` (`S98VSD.VXD`) | Not coming (maintainers: "Not carried"): it serves only Stor98. The Stor98 interface header (`src/cm/stor98cm.h`) and the connection manager's link-state channel for Stor98 do not come either. Since question 5's answer those two come after all, as an option off by default (`src/wdm/cm`, `RdcUsbCmLinkState`; design record 0028). The NVMENT layer was removed by question 2020 and now ships with NVMENT (design record 0029). |
| `xhcimark` (the safe-removal mark service) | `src/wdm`, with the drivers it serves (maintainers); arrived in `src/wdm/mark` (`RDCUMARK.EXE`, `RDCUMK64.EXE`) |
| `src/pfw` (XHCIPFW) | `XHCIPFW.SYS` to `src/wdm`, `XHCIPFW.VXD` to `src/vxd`, with the drivers they serve (maintainers); arrived in `src/wdm/pfw` (`RDCUPFW.SYS`) and `src/vxd/pfw` (`RDCUPFW.VXD`) |
| `xhciqual` (XHCIQUAL) | rdc-usb-core, as RDCUQUAL, not here (maintainers) |
| `xhciinst`, `xhcicln` | `src/installer`: the graphical installer, with an unattended mode, and a separate script installer (`src/installer/README.md`, "Form"); arrived |
| `xhcitr` | `src/tree`, arrived (`src/tree/README.md`) |
| `docs/using`: tuning, release notes, controller names | `docs/using`, arrived |
| `docs/contributing`: the documents that concern the drivers, installer and tools | `docs` |

The build and gate scripts are now in `scripts`, and XHCISNAP's reading arrived inside the Tree (`src/tree/rdcu_tr_snap.c`, `src/tree/README.md`); the files each folder's own README lists as held back are there, not in this table. Not coming: `src/stor98`, which is a project of its own; `src/vsd` and the other parts that serve only Stor98 (above); the developer tools `xhciperf` and `tbspeed` (maintainers); and anything from a third party.

## What is planned to come from WINUSB

The intended placement of WINUSB 1.2 (https://github.com/ages2001/WINUSB) and of WINUSB 1.4's NT line (https://github.com/ages2001/USBNT, as it stood at 1.3), as design record 0003 of this repository, rdc-usb-core's `README.md` and rdc-usb-dos's design record 0001 (its section 3.2) state it; where a row says arrived, the files are there and `docs/legal-provenance.md` has their rows. Paths are those of WINUSB 1.2 unless a row says otherwise.

| From WINUSB | To |
|---|---|
| `src/vxd/vxdent.asm` (the Windows 95 VxD's entry, DDB and service wrappers) | `src/vxd/rdcuent.asm`, adapted in part, arrived. `src/vxd/platvxd.c` and `vxd.h` were read for the host, which is written new: `rdcuos.c`, `rdcuvxd.c`, `rdcuhost.h` (design record 0003). The host was retired (roadmap question 493) and its files were removed from the tree (task 25.9); they are in this repository's history. Whether rdc-usb-dos also starts its own Windows 95 driver from the same files is roadmap question 6, still open; rdc-usb-dos's driver is kept beside this one and not installed with it (maintainers) |
| WINUSB 1.4's NT line: `src/ntos.c`, `ntmain.c`, `ntdrv.h`, `usbntioc.h`, `ntscsi.c`, `ntinput.c`, `usbnt.rc`, `version.rc`, `usbhid.c`'s scan code tables and `MapUsage` (as `ntkeys.c`; the rest of that file is the HID core of rdc-usb-function-drivers), and from `tools/` `usbmon.c`, `devmap.c`, `usbeject.c` | `src/nt`, arrived (design records 0004, 0006, 0007 and 0008); retired with the host above (roadmap question 493) and removed from the tree (task 25.9); the files are in this repository's history |
| WINUSB 1.4's `src/usbdi.c` (the Windows 2000 and XP URB layer) | `src/wdm/ehci/usbdi.c`, arrived (design record 0016) |
| `src/core/uhci.c`, `ohci.c`, `ehci.c`, `xhci.c`, `usb.c`, `hub.c`, `winlib.c` | rdc-usb-core, not here: the controller cores start from WINUSB 1.4's code and xHCI98's, the shared foundation from WINUSB 1.4's model, with WINUSB's BIOS hand-back and chipset quirks carried separately (rdc-usb-core's design records 0002 to 0006) |
| `src/core/nhi.c`, `tbt.c`, `icm.c`, `pcihp.c` (USB4, Thunderbolt, PCI Express hot plug done by the driver) | rdc-usb-core, not here, and not the base of its `src/usb4`, which starts from xHCI98's connection manager; WINUSB's PCI Express hot plug done by the driver is carried beside it, with the older systems' phases (rdc-usb-dos's design record 0001, section 3.2) |
| `src/core/hid.c`, `ptp.c`, `msc.c`, `uaudio.c`, `uvc.c`, the engine of `aeng.c`, the command set half of `cdrom.c`, `synth.c` | rdc-usb-function-drivers, not here: they know a device kind |
| `src/dos` (the DOS driver), `src/core/blk.c`, `corent.c`, the DOS half of `cdrom.c`, `src/win/winmouse.asm`, `winsound.c`, `winbeep.c`, the Windows 3.x programs, `src/pdr` (the port driver), `src/tools` (the DOS programs) | rdc-usb-dos (`AGENTS.md`, "Purpose"), not here |
| `src/vxd/pnp.c`, `pnpusb.c`, `pnpblk.c`, `pnpint.h`, `dsvxd.c` (the Windows 95 Plug and Play form and DirectSound hook) | rdc-usb-dos's `src/win95`, for its own Windows 95 driver, not here. This repository's former static VxD host was retired and removed (roadmap question 493, task 25.9; design record 0003 stays as history) |
| `src/wdm/usbd.c`, `winusbw.c`, `wbsvc.asm`, `src/core/usbwdm.c`, `src/inc/wdmbr.h` (the Windows 98 and ME bridge and its `USBD.SYS`) | Not carried. `src/wdm/usbd` is written new from Microsoft's headers and documents, WINUSB's `usbd.c` read and nothing taken (design records 0024 and 0053) |
| `src/win/usbtree.c`, `src/tools/winsetup.c`, `src/inf/*.INF` (the tree tool, the installer, the INF files) | Not carried: `src/tree` and `src/installer` come from xHCI98's `xhcitr`, `xhciinst` and `xhcicln`, and this repository's INF files are written for its own drivers. WINUSB's settings were mapped to the retired hosts' values in a page of `docs/using/` that was removed with them (roadmap question 493) |
| `src/core/ps2tp.c`, `smbtp.c`, `kbc.c`, `i2c.c`, `dwi2c.c`, `gpio.c`, `acpi.c`, `nvme.c`, `vxd/ps2.c`, `vxd/win4g.asm`, and the other parts for devices that are not USB | Left out ("Decided for every RDC repository") |
| `src/build.sh`, `src/buildtools/fixvxd.py`, `genserv.py` | The Windows 95 host's build helpers arrived in `scripts` as `fixvxd.py` and `vxdsvc.py`; both were removed with that host (roadmap question 493, task 25.9) and remain in this repository's history |
