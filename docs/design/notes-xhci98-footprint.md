# Notes: what xHCI98 installs, release by release

Facts for the in-place upgrade of an installed xHCI98 (design record 0002, section 6; roadmap tasks 11.17 to 11.19 and 11.31 to 11.34). A record of facts, not a design: what the upgrade does with each item is in record 0002, section 6.4. Nothing here is a reading of a system; every row is read from xHCI98's sources and released packages, and a guest reading of each system is part of task 11.34.

**What it was read from.** The xHCI98 3.6.0.0 snapshot:

- the INFs: `src/xhci98.inf`, `src/xhci98-amd64.inf`, `src/uas/xhciuas.inf` and `-amd64.inf`, `src/cm/xhcicm.inf` and `-amd64.inf`, `src/cm/xhcicmf.inf` and `-amd64.inf`, `src/net/xhcinet.inf` and `-amd64.inf` (every section that adds a service, a file, a registry value or a filter);
- the installer: `xhciinst/inst_core.h` (the names of its records and objects, lines given below) and `xhciinst/inst_eng.c` (`instServices`, `cddbOwn`, `instFiles`, `instFiles2` at 17200-17374; the mark service at 17506-17555; the record keys at 581);
- the USB Tree: `xhcitr/xhcitr.c` 11455 (its per-user key) and `xhcitr/tr_diag.h` 52; the mark service: `xhcimark/xhcimark.c` 17 and 2386-2391;
- the drivers' reading of their settings: `src/xhci_regsrc.h` (the machine-wide key and its precedence);
- xHCI98's design records `docs/contributing/design/23-install-upgrade-tool.md` (sections 4.4, 5.10, 6.2, 9.2 to 9.6), `26-windowed-installer.md` (section 6.7.2 and 6.7.8) and `27-win9x-device-install.md` (sections 5.2, 5.3 and 9);
- every released package under `releases/` (`1.0.0.0` to `3.6.0.0`): the INFs of each `release-x86`, `release-x64` or family folder (their `AddService` lines and the device ids their models name), the `tools` folder's contents, and `releases/history.md`'s entries for `3.0.0.0` and `3.1.0.0`.

And of this repository: `src/installer/rdcu_inst_x98.c` (the guard's table, as it stands), `scripts/arrival-installer/renames-additions.json` and rdc-usb-core's `scripts/arrival/renames.json` (the rows of kind `setting`, `service`, `hardware-id` and the installer's names), `src/installer/rdcu_inst_core.h` (this project's own keys).

## 1. The systems

xHCI98 3.6.0.0 installs on Windows 98 SE and ME (folder `98-me`), 2000, XP, Vista, 7, 8, 8.1 and 10 in 32-bit form (`nt-x86`), and XP x64 to 10 in 64-bit form (`nt-x64`), as its package's three folders hold them. "NT" below is 2000 to 10; "9x" is 98 SE and ME.

## 2. Services and their keys

All under `HKLM\SYSTEM\CurrentControlSet\Services\<name>` on NT. On 9x none of the kernel drivers is a service: each is named by the device's driver key (`NTMPDriver`, with `DevLoader` `*NTKERN`), and the PCI-port filter is a static VxD.

| Service | Image (in `System32\Drivers` unless said) | Type, start, group | Systems | Made by |
|---|---|---|---|---|
| `xhci98` | `xhci98.sys` | kernel driver, demand (3), `Base` | NT; 9x by `NTMPDriver xhci98.sys` | `xhci98.inf` `[Xhci.AddService]` |
| `xhcihlpr` | `xhcihlpr.sys` | kernel driver, boot (0) | NT x86 alone | `xhci98.inf` and `xhcicm.inf` `[XhciHlpr.AddService]` |
| `xhcimsi` | `xhcimsi.sys` | kernel driver, boot (0) (2.3.1.0's `xhci98.inf` `[XhciMsi.AddService]`, lines 252-257 of its x86 INF) | NT, 2.3.0.0 and 2.3.1.0 | 2.3.x's INF; 3.6.0.0's `xhci98.inf` deletes it on Vista and later (`DelService=xhcimsi`, `[XhciMsi.DelFiles]` with flag `0x00010000`) |
| `xhciuas` | `xhciuas.sys` | kernel driver, demand, `Base` | NT; 9x by `NTMPDriver xhciuas.sys`, with the device's `upperfilters` `USBNTMAP.SYS` | `xhciuas.inf` |
| `xhcicm` | `xhcicm.sys` | kernel driver, demand, `Base` | NT; 9x by `NTMPDriver xhcicm.sys` | `xhcicm.inf` (the host interfaces' function driver) and `xhcicmf.inf` (an upper filter, section 3) |
| `xhcinet` | `xhcinet.sys`, or `xhcinet6.sys` from `NTx86.6.2`; on 9x `%windir%\SYSTEM\xhcinet.sys`, which the installer places itself since the INF's 9x section copies nothing (`inst_eng.c` 14990-14996, 15240-15243) | network miniport, demand | 9x (`DeviceVxDs xhcinet.sys`), NT where offered | `xhcinet.inf`; on 9x the file recorded under the installer's placement key |
| `xhcipfw` | `xhcipfw.sys` and `xhcipf2.sys`, alternated by an update (package file `XHCIPFW.SYS`) | kernel driver, group `System Reserved`; settings under its `Parameters` | 2000, XP, Vista and 7 x86, and 10 x86 before version 2004 | the installer (`inst_core.h` 3885-3889, 3139-3150); its record `HKLM\Software\xhci98\XhciPfw` (3877) |
| `xhcipff` | `xhcipff.sys` and `xhcipff2.sys`, alternated | kernel driver, group `PnP Filter` | 8, 8.1 and 10 from version 2004, x86 | the installer (`inst_core.h` 3894-3898); its record `HKLM\Software\xhci98\XhciPfwFilter` |
| XHCIPFW static VxD | `%windir%\SYSTEM\XHCIPFW.VXD` (`.TMP` during a replacement) | static VxD, key `HKLM\System\CurrentControlSet\Services\VxD\XHCIPFW` | 9x | the installer (`inst_core.h` 3877-3881) |
| `xhcimark` | `%SystemRoot%\system32\XHCIMARK.EXE` (x86) or `XHCIMK64.EXE` (x64, the 64-bit `system32`); `.TMP` and `.DEL` forms during a replacement | Win32 service, own process, automatic, `LocalSystem`; subkeys `Parameters`, `Marks`, `Stor98`; log folder `system32\LogFiles\xhci98\` (`XHCIMARK.LOG`) | 2000 to 8.1 where the Thunderbolt part is installed; never 9x | the installer (`inst_eng.c` 17506-17555; record 23 section 9.5) |

Named objects of the running programs, needed to close them, not installed: the Tree's window class `Xhci98TrTray` and quit event `Global\Xhci98TrQuit` (`Xhci98TrQuit` on 9x) (`inst_core.h` 2173-2175); the mark service's events `Global\Xhci98MarkHold`, `Global\Xhci98MarkIdle` (3448-3449) and its mutex `Global\Xhci98MarkWrite`; the installer's mutexes `Global\XhciinstMaint` and `Global\XhciinstTbAsk`.

## 3. Devices, filters and their keys

| What | Device ids | Bound to | Keys written |
|---|---|---|---|
| xHCI controllers | `PCI\CC_0C0330` and the controllers' `PCI\VEN_&DEV_` list of `[XhciModels]` | `xhci98` | the driver key (NT `Control\Class\{36FC9E60-C465-11CF-8056-444553540000}\NNNN`; 9x `Services\Class\USB\NNNN`): every `Xhci*` value of `[Xhci.AddReg]` / `[Xhci.AddReg.NT]` (61 on 9x, 62 on NT x86: `XhciIntelPortSwitchReady` on NT alone), `EnumPropPages` or `EnumPropPages32`, and on NT `Controller` 01; on Vista and later the device key's `Interrupt Management\MessageSignaledInterruptProperties` (`MSISupported` 1, `MessageNumberLimit` 1; `[Xhci.Msi.AddReg]`) |
| Its bus's children | `USB\XHCI98_ROOT_HUB`, `USB\XHCI98_HUB`, `USB\XHCI98_HUB30`, `USB\XHCI98_COMPOSITE` (and `USB\XHCI98_NOXPORT`, a row of the renames map), from 2.4.0.0; `XHCI98\ROOT_HUB`, `XHCI98\HUB`, `XHCI98\HUB30`, `XHCI98\COMPOSITE` in 2.0.0.0 to 2.3.1.0 (3.6.0.0's uninstall still names those old forms, record 23 section 9.2) | `xhci98` | driver keys as the INF's `RootHub`, `Hub` and `Comp` sections write them |
| Thunderbolt host interfaces | the `[CmModels]` list (Intel `PCI\VEN_8086&DEV_15BF` and others) | `xhcicm` | driver key (class `System`) |
| Thunderbolt bridges (filter hosts) | the `[CmFilterModels]` list (`PCI\VEN_8086&DEV_15C0&CC_0604` and others) | Windows' `pci` (`machine.inf` `PCI_DRV`), with `UpperFilters` `xhcicm` (`[CmFilter.HW.AddReg]`) | device key `UpperFilters` |
| Tunnel bridges | `PCI\XHCI98_TUNNEL`, from 3.4.0.0 | as xHCI98's connection manager gives them | |
| PCI root buses | `*PNP0A03`, `*PNP0A08` | Windows' own driver, with `UpperFilters` naming `xhcipfw` or `xhcipff` on 8, 8.1 and 10 | device key `UpperFilters`, every root bus devnode; taken out before any change to the filter's service or image, since a root bus naming a filter whose file is gone does not start (`inst_eng.c` 28138-28144, `pfw_rootbus_filters`; 28589-28604, `pfw_entries_out`) |
| Safe-removal marks | every PCI devnode the mark service marks | its own driver | `LowerFilters` naming `xhcicm`, and copies Windows makes in `Control\CriticalDeviceDatabase` entries (record 23 section 9.2 step 0) |
| UAS devices | `USB\Class_08&SubClass_06&Prot_62` | `xhciuas` | driver key; per-drive values the Tree alone writes (`inst_core.h` 646, `INST_LOC_DRIVE`) |
| Network adapters | `xhcinet.inf`'s models | `xhcinet` | driver key, NDIS values |
| Critical device entries | `Control\CriticalDeviceDatabase\<id>` whose `Service` names `xhci98`, `xhciuas`, `xhcicm`, `xhcihlpr`, `xhcimsi`, `xhcinet` (`cddbOwn`), written by Windows for a boot-critical install and by an F6 install | | |

On 9x the devices' entries are under `HKLM\Enum` (`Enum\PCI\...`, `Enum\USB\XHCI98_*`, `Enum\XHCI98\*` for 2.x).

Up to 1.2.0.0 the INF installs the controller alone (`xhci98`, models `PCI\CC_0C0330`; on 9x `NTMPDriver xhci98.sys`) and names no device of its own beneath it; whatever Windows put beneath it is bound to Windows' drivers, not xHCI98's.

## 4. The INFs and their copies

| INF (package) | Copies Windows makes | Copies xHCI98 makes |
|---|---|---|
| `xhci98.inf` (`xhci98-amd64.inf` in the 64-bit folder, installed as `xhci98.inf`) | NT: `%windir%\inf\oemNN.inf` and `.pnf` (`SetupCopyOEMInf`, record 23 section 5.6); Vista and later also the driver store's package under `System32\DriverStore\FileRepository`; 9x: the device installer's copy in `INF\OTHER`, named by the setup engine, with its `.PNF` | `[Inf.CopyFiles]` to directory id 17 (`%windir%\INF`) by `[DefaultInstall]` on 9x |
| `xhciuas.inf`, `xhcicm.inf` | the same | the same (`[Inf.CopyFiles]`) |
| `xhcicmf.inf` (the package carries `xhcicmf.inx`, the installer writes the INF) | NT alone, as above | |
| `xhcinet.inf` | as above, where offered | |

Each copy is found by its contents: `Provider` "Yeo Kheng Meng" and a service or device id of section 2 or 3 (record 23 section 9.2 step 4; this project's guard reads them so, `rdcu_inst_x98.c`). Windows' setup engine on 9x keeps a map of the copies' names under `HKLM\Software\Microsoft\Windows\CurrentVersion\Setup\SetupX\INF\OEM Name`, which xHCI98's engine reads.

## 5. Files

| File | Where | Systems, releases |
|---|---|---|
| `xhci98.sys`, `xhciuas.sys`, `xhcicm.sys`, `xhcihlpr.sys` (NT x86), `xhcimsi.sys` (2.3.x), `xhcinet.sys`, `xhcinet6.sys` | `%windir%\System32\Drivers` (9x: `%windir%\SYSTEM32\DRIVERS`, but `xhcinet.sys` in `%windir%\SYSTEM`, section 2) | as section 2 |
| `xhci98.tmp`, `xhcihlpr.tmp`, with a `WININIT.INI` `[rename]` line | `SYSTEM32\DRIVERS`, 9x, when the setup engine replaced a loaded driver (record 23 section 6.6) | 9x |
| `xhcipfw.sys`, `xhcipf2.sys`, `xhcipff.sys`, `xhcipff2.sys` | `System32\Drivers` | NT x86 |
| `XHCIPFW.VXD`, `XHCIPFW.TMP` | `%windir%\SYSTEM` | 9x |
| `XHCIMARK.EXE` or `XHCIMK64.EXE`, `.TMP`, `.DEL`; `LogFiles\xhci98\XHCIMARK.LOG` | `%SystemRoot%\system32` | 2000 to 8.1 |
| The tools: `XHCITR.EXE` or `XHCITR64.EXE` (with `.TMP`, `.BAK`, `.DEL` forms), the installer's own programs for the uninstall | the install folder: `C:\XHCI98` on the system's drive by default, or one the user named (`HKLM\Software\xhci98` `InstallDir`); `%windir%\XHCI98` in 3.0.0.0's layout (record 23 section 9.6) | from 3.0.0.0 |
| The local copy of the package: 9x the install folder itself, flat, listed by `XHCIINST.LST` (with `XHCIINST.NEW` and `XHCIINST.OLD` during an update) and named by `DevicePath`; NT the immutable copies `%windir%\XHCI98\<eight hex digits>\`, each with its `XHCIINST.LST`, which Windows 2000 and XP take later devices' files from (record 23 section 4.4) | as said | from 3.0.0.0 |
| The log `XHCIINST.LOG` | the root of the Windows drive, or `%TEMP%` on 9x when the root cannot be written (`inst_core.h` 2476) | from 3.0.0.0 |
| Windows' own `usbd.sys` and `usbui.dll`, copied from Windows' source with `COPYFLG_NO_OVERWRITE` (16) | `System32\Drivers`, `System32` (9x `SYSTEM`) | Windows' files; xHCI98's uninstall never removes them (record 23 section 9.3) |
| NUSB 3.3's seven storage files (`instStorFile`), from the download | as NUSB places them, recorded under `HKLM\Software\xhci98\Storage` | 98 SE, when the storage row was ticked (removed from this project, design record 0002, section 4.2) |
| Stor98: `stor98.sys` (NT) or `stor98.mpd` and `S98VSD.VXD` (9x), `stor98.inf` | as its INF places them; records `HKLM\Software\xhci98\Stor98` and `Stor98Vxd`, `Services\xhcimark\Stor98` | from 3.1.0.0, a project of its own that xHCI98 bundles |
| The other drivers' copies (usb-wdm-free, usb-wdm-nonfree): folders under a recorded `<Dir>`, their INFs staged (`oemNN.inf`) or on `DevicePath`, on 64-bit Vista and later usb-wdm-free's certificate added to the machine's `Root` and `TrustedPublisher` stores by its thumbprint | records under `HKLM\Software\xhci98\Other\<set>` (`inst_core.h` 3603; record 26 sections 6.7.2 and 6.7.8) | from 3.2.0.0 |

## 6. Settings and where they live

| Where | What | Who writes it |
|---|---|---|
| `HKLM\System\CurrentControlSet\Services\USB` (a key Windows also uses) | every `Xhci*` value of `xhci98.sys` and `XhciCm*` value of `xhcicm.sys`, read first, before the driver key; a value there wins over every controller's own (`src/xhci_regsrc.h`) | Setup and the Tree, from 3.1.0.0 (`inst_core.h` 637-650, `INST_LOC_MW`) |
| `Services\USB\SilentClasses` | the silent install's class list, shared with NUSB and Windows | xHCI98's `silent.reg`, with `XhciSilentInstall`; never anyone's to remove (task 11.18) |
| The controllers' and host interfaces' driver keys | the INF's defaults (section 3), and `XhciIntelPortSwitchReady` the Tree alone writes (`INST_LOC_CTRL`) | the INFs; the Tree |
| One drive's device key | the UAS driver's two per-drive values (`INST_LOC_DRIVE`) | the Tree alone |
| `Services\xhcimark\Parameters` | the mark service's own (`INST_LOC_MARK`) | Setup |
| `Services\VxD\XHCIPFW` (9x), `Services\xhcipfw\Parameters` (NT) | the PCI-port filter's values (`XhciPfwNhiLine` and others, `INST_LOC_PFW`) | Setup |
| `HKLM\Software\xhci98` | `InstallDir`, `MoveFrom`, `TrayFasterNotice` (the computer's choice of the Tree's notice), and the subkeys `XhciPfw`, `XhciPfwFilter`, `Other`, `Storage`, `Stor98`, `Stor98Vxd`, `Placed9x` (the files the 9x route placed itself, `inst_eng.c` 14998) and `Takeover` (section 7) | Setup |
| `HKCU\Software\xHCI98\XHCITR` | the Tree's per-user settings | the Tree, per user |
| `Services\USB` `DisableSelectiveSuspend` = 1 | Windows' own setting, not one of xHCI98's (the INF says so itself: "the only value here that is NOT ours"), written by 1.0.0.0 to 1.1.0.0's INFs (`[Xhci.AddReg.Global]`, lines 138-142 of 1.0.0.0's) | those releases' INFs |

The renames map holds every setting's new name: rdc-usb-core's `renames.json` 71 rows of kind `setting` (and 33 of `setting-test-build`), the installer's `renames-additions.json` the `XhciCm*`, `XhciPfw*` and the rest; the machine-wide key is `Services\RdcUsb` (`renames-additions.json`, registry-key row; `rdcu_inst_core.h` `INST_MW_KEY`).

## 7. The package's own records

| Record | Values |
|---|---|
| `HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\xhci98` (`inst_core.h` 2430) | `DisplayName` ("xHCI98 USB 3 drivers <version>", or the connection manager's name), `DisplayVersion` (the installer's version), `Publisher` "Yeo Kheng Meng", `InstallLocation`, `UninstallString` (the window in the install folder, `/uninstall`), `NoModify` 1, `NoRepair` 1 (`inst_eng.c` 39298-39321). From 3.1.0.0 |
| `HKLM\Software\Microsoft\Windows\CurrentVersion\Run`, value `xHCI98 USB Tree` | `"<path>" /tray` (`inst_core.h` 2176-2177). From 3.0.0.0 |
| `HKLM\Software\xhci98\Takeover` | one `REG_SZ` per controller xHCI98 took from another driver, named by its instance id: `<state>;<service>;<InfPath>`, the state `attempt` or `done`, the service and INF it ran before (record 23 section 5.4.2, its lines 1802-1810) |
| `HKLM\Software\xhci98\Placed9x` | the files the 9x route copied itself, among them `xhcinet.sys` in `SYSTEM` (`inst_eng.c` 14990-14998) |
| `HKLM\Software\Microsoft\Windows\CurrentVersion` `DevicePath` (9x) | an entry naming the install folder, and in 3.0.0.0's layout the `<hash>` copies under `%windir%\XHCI98` (record 23 section 6.2) |

## 8. The releases

| Releases | What changes in the footprint | How it was installed |
|---|---|---|
| 1.0.0.0 to 1.2.0.0 | `xhci98` alone, the controller alone | Device Manager, by its INF |
| 2.0.0.0 to 2.2.0.0 | `xhciuas`; the bus's children as `XHCI98\ROOT_HUB` (2.0.0.0), then `XHCI98\HUB`, `XHCI98\HUB30` | Device Manager |
| 2.3.0.0, 2.3.1.0 | `xhcimsi`; `XHCI98\COMPOSITE` | Device Manager |
| 2.4.0.0 | `xhcihlpr`; the children as `USB\XHCI98_*`; a `tools` folder (not installed) | Device Manager |
| 3.0.0.0 | the connection manager (`xhcicm`, `xhcicmf.inf`); `INSTALL.BAT`; the Tree with its Run value; everything under `%windir%\XHCI98` | `INSTALL.BAT`, or Device Manager |
| 3.1.0.0 | `SETUP.EXE`; the uninstall entry; the mark service; Stor98 bundled; the machine-wide key `Services\USB` | Setup, `INSTALL.BAT`, or Device Manager |
| 3.2.0.0 | the other drivers' downloads and their `Other` records | the same |
| 3.3.0.0 | the PCI-port filter (`XHCIPFW.SYS`, `XHCIPFW.VXD`) | the same |
| 3.4.0.0 to 3.6.0.0 | `xhcinet`; `PCI\XHCI98_TUNNEL` | the same |

From the packages: `xhcicmf.inf` is carried as `xhcicmf.inx` in 3.6.0.0's `nt-x86\cm` and `nt-x64\cm`; the 64-bit folder carries `xhci98-test.cer`, which xHCI98's installer does not add to any store (it reads the test-signing boot option and never runs `bcdedit`, record 23 section 5.10).

## 9. What the guard's table holds against this

`src/installer/rdcu_inst_x98.c`, as it stands, holds sections 2 and 7 and the INF names of section 4, the children's `USB\XHCI98_` and `PCI\XHCI98_` ids, and the tools. Not in it: the 2.x children's enumerator `XHCI98\` (section 3), the `xhcinet` INF's device ids, and the Tree's per-user key (which no installer reads). The upgrade's table (record 0002, section 6.2) adds the first two. Added since: `XHCI98\` and `XHCICM\TBNET`, the one id of `xhcinet.inf`'s models (record 0002, section 6.12).
