# Install media and kits

The install images, driver kits and tools this development needs, for rdc-usb-windows and for the work it shares with rdc-usb-core and rdc-usb-dos, and which of them the maintainers hold. It is a list to fetch from; none of these files is tracked (`AGENTS.md`, "Third-party material and provenance"). It is the one list for the RDC USB repositories, kept here; rdc-usb-core and rdc-usb-dos point to it rather than keep lists of their own (maintainers: "One list here, pointers elsewhere").

- The SHA-256 of each held file is in [references/README.md](references/README.md); the toolchain files are in [`tools/README.md`](../tools/README.md), with where each is fetched from.
- What each system is read on, and which editions and service packs, is the test plan's: [testing/test-plan.md](testing/test-plan.md).
- File names are the maintainers' own naming: the product, its version, its edition, its processor type and its language, as far as each is known.
- "Held" means the maintainers have the file. It does not mean anything was installed or read from it.

## Driver kits and build tools

| Item | Needed for | File | State |
|---|---|---|---|
| MSVC 6.0 | The 32-bit WDM drivers, the installer and the tools (xHCI98's toolchain); the NT 3.1 to 4.0 driver, with the NT 4.0 DDK (maintainers) | `MSVC600.zip` | Held |
| Windows 2000 DDK | The 32-bit WDM drivers | `WIN2KDDK.EXE` | Held |
| WDK 7.1 | The 64-bit drivers | `wdk-7.1-7600.16385.iso` | Held |
| Windows 95 DDK | The headers of the Windows 95 driver model; the VxD headers | `Microsoft Windows 95 DDK.7z` (SHA-256 `e205d797b961392f29e8985931bb8229d5479a04c34e70cef9b4f30af4a4e136`), holding one ISO, `Microsoft Windows 95 DDK.iso`, SHA-256 `fe7b728bf6d15116622cbb00e24452a0592fcc4a72132267234f1d00987b24fe` | Held |
| Windows 98 SE DDK | Headers and libraries of the Windows 98 driver model; the VxD headers; `LINK.EXE` 5.12, the linker of `RDCUPFW.VXD` (with Open Watcom 2's compiler; no MSVC) | `win98se_ddk.exe` | Held; extracted in either layout `tools/README.md` names, its cabinets flattened or its files placed by its INFs |
| Windows NT 4.0 DDK | The NT 3.1 to 4.0 driver; the layout of driver objects on NT 4.0 | `winnt40-ddk-4.00.1381.iso` | Held |
| Windows NT 3.51 DDK | The layout of driver objects on NT 3.51 | `winnt351-ddk-3.51.1057.1.iso` | Held |
| Windows NT 3.1 SDK and DDK | The layout of driver objects on NT 3.1 | `winnt31-sdk-ddk-msdn.iso` | Held |
| Windows NT 3.5 DDK | The layout of driver objects on NT 3.5, the one NT version whose headers are not read | | Not held; not needed: the layouts of NT 3.1 and NT 3.51 are read from their own kits, and a driver built for NT 3.1 to 4.0 is held to the oldest of them |
| Windows Server 2003 SP1 DDK | The USB headers of the last kit before Windows Vista's, to bound where the stream requests first appear | `ws2003sp1-ddk-3790.1830-en.iso` | Held |
| A current Windows driver kit, x64 | `usbdlib.h`, `usbbusif.h` and `usbdex.lib`: the stream requests of Windows 8 and later as the kit declares them (task 2.1) | `microsoft.windows.wdk.x64.10.0.28000.2526.nupkg` | Held |
| An x86 driver kit, the Windows 11 22H2 kit (10.0.22621.0) | The 32-bit `usbdex.lib`: whether a 32-bit client on Windows 98 could link it. The current kit (10.0.28000.2526) ships no x86 kernel library, so this one was fetched; read, it imports the same six calls neither edition of Windows 98 registers as the x64 library (`gap-analysis/facts.md`, F9; `gap-analysis/streams.md`, section 1.5) | `wdksetup.exe` 10.1.22621.382 | Held |
| WDK 8.1 (8.100.25984), headers, libraries, KMDF and Inf2Cat only | The Windows 8 stream requests as the Windows 8.1 kit declares them (task 14.2, task 2.1; `gap-analysis/streams.md`, section 1.6). Reference only: no compiler, no build uses it | `wdksetup.exe`, run with `/layout`; its payload MSI `Windows Driver Kit-x86_en-us.msi` expanded with `msiexec /a` (`tools/README.md`) | Held, unpacked at `tools/wdk81` on the build host, with a copy on the second build host |
| A current Windows SDK, the C and C++ headers | `usb.h`, `usbioctl.h` and `usbspec.h`, which the driver kit's headers include | `microsoft.windows.sdk.cpp.10.0.28000.2526.nupkg` | Held |
| Windows 3.1 DDK | The VxD service numbers and the Windows 3.x driver interfaces (rdc-usb-dos; Phase 23 here) | `win31-ddk.iso` | Held |
| Windows 3.0 DDK, 5.25-inch floppy images | The Windows 3.0 service subset and the facts of design record 0010 that rested on the 3.1 kit (its sections 5.10, 10.2 and 12; its question 22, roadmap question 117) | the folder `win30-ddk-1990-06-01-525-floppies` | Held; its include files read for record 0010 |
| Open Watcom 2, the build made from commit `384387dcd4e58e7ad0f447fc2d89678274f1e810` of open-watcom-v2 (`tools/README.md`) | The VxDs, the DOS driver and the cores' Open Watcom build | `open-watcom-2_0-c-win-x64.exe` | Held |
| NASM 3.02 | The assembly entry stubs of the WINusb-derived parts | the folder `nasm-3.02-win64` | Held |
| Python 3, QEMU, 7-Zip | The check and analysis scripts; the guests; reading the media | Installed programs | Installed |
| WINWDM | Read for roadmap question 82 only; under it the Windows 3.x host needs nothing of WINWDM (Phase 23) | | Not needed: not fetched, and no copy kept with the kits |

## Install media

| System | Needed for | File | State |
|---|---|---|---|
| MS-DOS 6.22 | rdc-usb-dos; the system under Windows 3.x | `msdos-6.22-plus-enhanced-tools-floppies` | Held |
| FreeDOS 1.4 | rdc-usb-dos | `freedos-1.4-livecd.iso` | Held |
| Windows 1.04 | rdc-usb-dos | `win1.04-floppies` | Held |
| Windows 2.03 | rdc-usb-dos | `win2.03-floppies` | Held |
| Windows 3.0 | rdc-usb-dos; Phase 23 here | `win3.0-floppies` | Held |
| Windows 3.0 with Multimedia Extensions | rdc-usb-dos, its sound driver | | Not held |
| Windows 3.1 | rdc-usb-dos; Phase 23 here | `win3.1-3.10.103-floppies` | Held |
| Windows 3.11 | rdc-usb-dos; Phase 23 here | `win3.11-retail-floppies` | Held |
| Windows for Workgroups 3.11 | rdc-usb-dos; Phase 23 here | `wfw3.11-oem-floppies` | Held |
| Windows 95, first release | Phases 16, 18 and 19: Windows 95 with no USB support of its own | `win95-rtm-oem.iso` | Held |
| Windows 95 OSR2 | The same phases | `win95-osr2-4.00.1111.iso`, `win95-osr2-4.00.1111-floppies` | Held |
| Windows 95 OSR 2.1 USB supplement | The with-supplement case and its early `NTKERN.VXD` (task 16.1) | `win95-osr2.1-usbsupp.exe` | Held |
| Windows 95 OSR 2.5 | The last Windows 95 release | `win95-osr2.5-4.03.1216-en.iso` | Held |
| Windows 98, first edition | Phase 20; the rule that the drivers import only what both editions export; the NDIS check (task 14.4) | `win98fe-retail.iso` | Held |
| Windows 98 Second Edition | A system of parity | `win98se-4.10.2222.iso` | Held |
| Windows ME | A system of parity | `winme-4.90.3000-oem.iso` | Held |
| Windows NT 3.1 Workstation | Phases 15, 17, 18 and 19 | `winnt31-wks-3.10.511.1.iso`, `winnt31-wks-3.10.511.1-floppies` | Held |
| Windows NT 3.5 Workstation | The same phases | `winnt35-wks-3.50.807.iso` | Held |
| Windows NT 3.51 Workstation | The same phases | `winnt351-wks-3.51.1057.1-en.iso` | Held |
| Windows NT 4.0 Workstation, Service Pack 1 | The same phases | `winnt40-wks-4.00.1381-sp1-en.iso` | Held |
| Windows NT 4.0 Service Pack 3 | The NDIS level Microsoft lists for it, 4.1 | the folder `winnt40-sp3` | Held |
| Windows NT 4.0 Service Pack 6a | The last service pack, as a machine in use would run | the folder `winnt40-sp6a` | Held |
| A USB support patch for Windows NT 4.0 | Not yet placed: what it is and whose it is are not read | the folder `winnt40-usb-support-patch` | Held |
| The service packs of Windows NT 3.1, 3.5 and 3.51 | Whether a service pack adds kernel calls; wanted, not required | the folders `winnt31-sp3`, `winnt35-sp3`, `winnt351-sp5` | Held |
| Windows 2000 Professional, first release | The service-pack cases of Windows 2000 | `win2k-pro-5.00.2195.1-retail-en.iso` | Held |
| Windows 2000 Professional, Service Pack 1 | The same | `win2k-pro-sp1-5.00.2195.1620-oem-en.iso` | Held |
| Windows 2000 Professional, Service Pack 2 | The same; whether Service Pack 2 carried EHCI support (`gap-analysis/facts.md`, F2) | | Not held |
| Windows 2000 Professional, Service Pack 3 | The same | `win2k-pro-sp3-oem.iso` | Held |
| Windows 2000 Professional, Service Pack 4 | A system of parity | `win2k-pro-sp4.iso` | Held |
| Windows XP, first release and Service Pack 1 | The service-pack cases of Windows XP | | Not held |
| Windows XP Service Pack 2, 32-bit | The same | `winxp-sp2-x86.iso` | Held, but not original media: XP Professional with Service Pack 2, volume-licence channel, customised with nLite with an unattended answer file (`references/README.md`); it does not serve as a clean reading of XP Service Pack 2. An original XP SP2 image is not held |
| Windows XP Professional Service Pack 3, 32-bit | A system of parity | `winxp-pro-sp3-vl-x86.iso` | Held |
| Windows XP Professional x64 Service Pack 2 | A system of parity | `winxp-pro-sp2-vl-x64.iso` | Held |
| Windows Server 2003 x64 | A system of parity | `ws2003-std-x64-en.iso` | Held: Standard x64 Edition, the first x64 release (5.2.3790.1830); its Service Pack 2 not held |
| Windows Vista Service Pack 2, 32-bit and x64 | Systems of parity | `winvista-sp2-x86-en.iso`, `winvista-sp2-x64-en.iso` | Held |
| Windows 7 Professional Service Pack 1, 32-bit and x64 | Systems of parity | `win7-pro-sp1-vl-x86-en.iso`, `win7-pro-sp1-vl-x64-en.iso` | Held |
| Windows 8, 32-bit and x64 | Systems of parity | `win8-pro-vl-x86-en.iso`, `win8-x64.iso` | Held; the x64 image is retail media, build 9200.16384, holding Windows 8 Pro and Windows 8 |
| Windows 8.1, 32-bit and x64 | Systems of parity | `win81-x86-en.iso`, `win81-update-x64-en.iso` | Held |
| Windows 10 22H2, 32-bit and x64 | Systems of parity | `win10-22h2-x86-en.iso`, `win10-22h2-x64-en.iso` | Held |
| Windows Server 2016 to 2022 | They count as Windows 10 (`roadmap.md`, "The systems of parity") | | Not held |

## Other packages

| Item | Needed for | State |
|---|---|---|
| xHCI98 3.6.0.0, its release package | The baseline readings of parity, xHCI98 read on the same guests as this project's driver (design record 0001, E0 and E5); and the reading of the installer on a machine with xHCI98 installed, which stops and asks for its uninstall (tasks 11.17 and 11.19), and since the upgrade from xHCI98 upgrades it in place (tasks 11.31 to 11.34). Not for readings side by side, which are dropped (maintainers: "Yes, side by side is dropped") | Held, in the maintainers' xHCI98 clone |
| xHCI98 2.3.1.0 and 3.0.0.0, their release packages | The upgrade from an earlier release (task 11.34; design record 0002, section 6.9): 2.3.1.0 installed through Device Manager, 3.0.0.0 through its `INSTALL.BAT`; and every release's INFs, whose service names and device ids (facts, never the files) are the fixtures of the upgrade's table (`design/notes-xhci98-footprint.md`, section 8) | Held, in the maintainers' xHCI98 clone (`releases/`) |
| NUSB 3.3 and 3.6 | The Windows 98 SE storage detection and its test matrix (tasks 11.21 to 11.27); never carried or redistributed | Held, among xHCI98's tools |
| NVMENT 3.3 | The [historical NVMENT guest readings](testing/nvment-connection-manager.md) | Held: https://github.com/ages2001/NVMENT, commit `3f33f5af552a161bb4d94051875aa0bd9ff05a9d`, `NVMENT-v3.3.zip` from its releases page, SHA-256 `9db60830761821744aade1327d2564e194ecb78e45c5a693af695a90bb0b782f`; never tracked |
| WINUSB 1.2 and WINUSB 1.4 (its NT line, as it stood at 1.3), their source | Provenance references for earlier arrivals | Snapshot and file hashes in `legal-provenance.md`; builds and checks use the Windows checkout for destination integrity |

## Not held: the list to fetch

1. Windows 2000 Professional, Service Pack 2.
2. Windows XP, first release and Service Pack 1; and an original Service Pack 2 image (the one held is customised).
3. Windows Server 2003 x64 Service Pack 2 (the image held is the first x64 release).
4. Windows 3.0 with Multimedia Extensions.
5. The other service packs of Windows NT 3.1, 3.5 and 3.51, if they are to be read (wanted, not required).
6. Windows Server 2016 to 2022 (wanted, not required: they count as Windows 10).

Not on the list: the Windows NT 3.5 DDK, which is not needed (above).
