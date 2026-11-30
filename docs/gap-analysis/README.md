# Gap analysis

The host part of task 14.1 of the roadmap (step 1 of "WDM shim: order of work"): for each kernel call the WDM drivers import, whether each system gives it to a WDM driver, read from the systems' own binaries. The missing set of a system is the first work list of its shim. Since roadmap question 491 no shim of this repository takes that list: it is the input of roadmap task 25.1, what rdc-winwdm must provide for this driver set. Pure analysis; no driver code.

- [calls.md](calls.md): the table of calls, one row per `module!name` that xHCI98's 32-bit binaries import, with a column for each system, and the missing set of each older system. The same data in [calls.csv](calls.csv).
- [wdm98se.csv](wdm98se.csv): every name Windows 98 SE gives WDM drivers from `ntoskrnl.exe` and `hal.dll`, the shim's end goal (`docs/architecture.md`, "Limits"), set against Windows NT 3.1 to 4.0 and the others; counts in calls.md.
- [wdm9x.csv](wdm9x.csv): every name each Windows 9x system read registers for a PE driver, per module, with the file that registers it; the pairs (98 first edition and Second Edition, the USB supplement and both editions, the Windows 95 releases) are counted in calls.md.
- [usbd.csv](usbd.csv): the `usbd.sys` exports of each system that has one.
- [frameworks.csv](frameworks.csv): the class framework and USB files of each Windows 9x system read, with version, size and SHA-256 ("Class framework and USB files", below).
- [framework-exports.csv](framework-exports.csv): every export, by ordinal and name, of the Windows 98 SE class framework files that export any ("What the class frameworks export", below).
- [framework-exports-systems.csv](framework-exports-systems.csv): the same for Windows 98 first edition, ME and Windows 2000 (first release and with Service Pack 4), with the file's SHA-256 and where it was read from (the same section).
- [framework-imports.csv](framework-imports.csv): the import table of each of 27 drivers of Windows 98 SE, module by module and name by name (the same section).
- [usbnt-exports.csv](usbnt-exports.csv) and [usbnt-w2k-lists.csv](usbnt-w2k-lists.csv): the export lists WINUSB 1.4 keeps, set against the kernels of NT 3.1 to 4.0 and against Windows 98 SE (the same section).
- [ndis-samples.csv](ndis-samples.csv): the imports of two NDIS 5.0 miniports with a WDM lower edge that load on Windows 98, against each system (task 14.4, as far as files answer it; calls.md).
- [layout-differences.md](layout-differences.md): the differences a supplied call cannot fix: the driver object, its extension, the device object, the request and its stack location, compared field by field across the driver kits. The offsets are in [layout.csv](layout.csv).
- Beside them, from the other tasks of Phase 14: [streams.md](streams.md) (task 14.2) and [facts.md](facts.md) (task 14.3).
- [facts-ehci2.md](facts-ehci2.md) (task 24.2, F13): the EHCI 1.0 sections design record 0015 cites read against the text, the USBDI versions the class drivers of 98 SE to XP ask for, and the USB 2.0 text on a high-speed device at full speed; the companion drivers, INFs and `txtsetup.sif` of task 24.2 are F12 in facts.md.
- [winwdm-study.md](winwdm-study.md) (task 25.1): what this driver set needs of rdc-winwdm set per system (Windows 95's three releases, NT 3.1 to 4.0, Windows 98 first edition) against what rdc-winwdm provides, each gap with its system; the names in [winwdm-names.csv](winwdm-names.csv), made by `scripts/gap/winwdm.py`.
- [winusb-95-install.md](winusb-95-install.md) (design record 0061, section 10, step 3; question 1434): what WINUSB 1.4-pre's installer writes on Windows 95, read from its `src/tools/winsetup.c`, `src/inf/WINUSB.INF` and manual by line and SHA-256: the files, `SYSTEM.INI`, `WIN.INI`, `IOS.INI`, the `/DOS` CONFIG.SYS line, the controller driver key's `DevLoader`, and what `UNINUSB` reverses. The fixtures cut from it are in `tests/host/fixtures/winusb95/`.
- [user-exports.csv](user-exports.csv) (task 11.15; design record 0057, section 8): the exports, by name and by ordinal, of the seven user-mode modules the installer's x86 programs import from, on NT 3.1, 3.5, 3.51, 4.0 SP1 and Windows 95's first release and OSR2, each system's own files read; the files, with version, size, SHA-256 and where each came from, in [user-exports-files.csv](user-exports-files.csv). Made by `scripts/gap/userexports.py`; held to the installer's lists by `scripts/check-imports.ps1` (`scripts/imports/systems-user.list`).
- The boot converter (task 11.37; design record 0002, section 9.8) extends the x86 user-export table with 98 SE, ME, Windows 2000, XP x86, Server 2003 x86 and the separate XP x64 and Server 2003 x64 SysWOW64 payloads. Native amd64 exports are in [user-exports-amd64.csv](user-exports-amd64.csv), with module provenance in [user-exports-amd64-files.csv](user-exports-amd64-files.csv).
- [win16-exports.csv](win16-exports.csv) (task 19.2; design record 0057, step 5): the ordinals Windows 95's first release and OSR2 define in `SETUPX.DLL`, `KRNL386.EXE` (module `KERNEL`) and `USER.EXE`, each with the name the file gives it; the copies found, with size, SHA-256, where each came from and whether it was read, in [win16-exports-files.csv](win16-exports-files.csv). Made by `scripts/gap/win16exports.py`; held to `RDCUDI.EXE`'s list by `scripts/check-imports.ps1` (`scripts/imports/systems-win16.list`).

calls.md, the CSV tables listed above and the generated parts of this file are generated by the scripts in `scripts/gap/` from the maintainers' media; the rest of this file and layout-differences.md are written from their output; `scripts/gap/README.md` gives the commands. A table between "generated" marker lines below is rewritten by `analyze.py`. Every source is named by file name and SHA-256, and its image by file name and SHA-256, so that a fresh clone with the same media regenerates and checks every table. No Windows binary, header or dump of one is tracked; the tables hold names, offsets and counts, as facts. Everything here is a reading of files: no system was installed or run, and nothing here is a test or a reading of a running system.

**A read that fails is not an absence.** `extract.py` checks every 7-Zip call it makes: a non-zero exit code, any text on standard error, or a listing with no file where files are expected stops that image, and the image is then "not read", with the reason, in every table (below, "Sources"). A file of a setup folder named `.cab` that is not a cabinet (no `MSCF` signature) is named in "Sources" and not read as one.

## Windows 9x NTDLL exports

[user-exports-9x-ntdll.csv](user-exports-9x-ntdll.csv) records the two
Windows 9x stubs from the sources below. To verify the table, read the
extracted files with scripts/gap/pe.py (Pe.exports() and Pe.version()).
Each file has 48 named exports. The NtClose row records the absence of
that name. See [design record 0115](../design/0115-release-1-installer-system-gate.md).

| System | Source and member | Source SHA-256 | File version | Bytes | File SHA-256 |
|---|---|---|---|---:|---|
| 98 SE | win98se-4.10.2222.iso, WIN98/WIN98_38.CAB, NTDLL.DLL | c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584 | 4.10.0.1998 | 20480 | ac9109cca4f50c8a7070efd48059f1ecfdab743ee79e98d0ba91cb653fc1a6d7 |
| Me | winme-stock-base.qcow2, C:\WINDOWS\SYSTEM\NTDLL.DLL on its FAT32 volume | 4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2 | 4.90.0.3000 | 20480 | 923a41092e69ffa6bddc83b6b2997c50ba3b3c89e5bbf8a93af991fe0716312d |

## Method

**User-mode Server 2003 x86 and x64 media.** The generator reads Server
2003 Standard RTM x86 modules from `I386`, native x64 modules from
`AMD64` and SysWOW64 modules from the matching x64 image's prefixed
`I386` members.

| Image | Bytes | SHA-256 |
|---|---:|---|
| `en_windows_server_2003_standard.iso` | 568276992 | `ee6db3c5085bc608ef4e673da4ac5a26a846d4357a420f612c943812771bcf32` |
| `winxp-pro-sp2-vl-x64.iso` | 628168704 | `ace108a116ed33ddbfd6b7e2c5f21bcef9b3ba777ca9a8052730138341a3d67d` |
| `ws2003-std-x64-en.iso` | 621092864 | `86d26ed95ec1278198076c0b564f3753d549cf8a3dfed41d14f4c2b321d79b48` |

**What the drivers import.** The xHCI98 3.6.0.0 snapshot is the code that becomes this project's WDM drivers. Its release binaries are tracked in that repository under `releases/3.6.0.0`; the 32-bit PE binaries under `nt-x86/` were read, their import tables parsed by `scripts/gap/pe.py` (standard library only). `98-me/` holds byte-identical copies of the four that load on Windows 98 SE and ME (same SHA-256, below) and `XHCIPFW.VXD`, an LE VxD that imports nothing through a PE import table and is not in the table. `stor98.sys` (the NVMe SCSI miniport bundled with xHCI98) was not counted: it is not among the drivers this project takes, and it imports from `scsiport.sys`.

<!-- generated: xhci98 -->
| Binary | Role | Version | Size | SHA-256 | Imports |
|---|---|---|---|---|---|
| `nt-x86/xhci98.sys` | bus driver | 3.6.0.0 | 490763 | `0e53a938f7777c81d7145c6666f0ac2b554f7ec96ae3b657fc96fe088a642b8f` | hal.dll 7, ntoskrnl.exe 67 |
| `nt-x86/xhciuas.sys` | UAS driver | 3.6.0.0 | 48480 | `ee54ef7a69f49e55be966f46ead12a7dafccdb1ab596565dabd3fa9a9d9af165` | hal.dll 3, ntoskrnl.exe 45 |
| `nt-x86/cm/xhcicm.sys` | Thunderbolt 3 / USB4 connection manager | 3.6.0.0 | 659182 | `4520d6582d2c2984e4416ce7f492db852998b44f378c69bd3c32703ec837e7c8` | hal.dll 7, ntoskrnl.exe 60 |
| `nt-x86/cm/tbnet/xhcinet.sys` | network miniport, NDIS 5 | 3.6.0.0 | 20390 | `8b51f253ff409a46fc87bc30deadafc09d9a9d9c692139b370939e43816d9075` | hal.dll 4, ndis.sys 27, ntoskrnl.exe 15 |
| `nt-x86/cm/tbnet/xhcinet6.sys` | network miniport, NDIS 6.20 | 3.6.0.0 | 17920 | `8ccf9ed97ed5a546e2f71da2862fc2f44255efae4fa1b3b557ea1d8c3c66fbe2` | hal.dll 2, ndis.sys 24, ntoskrnl.exe 10 |
| `nt-x86/xhcihlpr.sys` | helper | 3.6.0.0 | 13568 | `6a2a9e311c6cac9549dab10032d5679c25390d0c03859e7a8138115499a9d2dd` | ntoskrnl.exe 35 |
| `nt-x86/cm/XHCIPFW.SYS` | XHCIPFW, NT build | 3.6.0.0 | 13715 | `1dc82e77ad61cd23accc555d744136cf286b69d603f6f766fe41ab273642ddc9` | hal.dll 5, ntoskrnl.exe 25 |

Same SHA-256 under `98-me/` as under `nt-x86/`: `98-me/xhci98.sys` yes, `98-me/xhciuas.sys` yes, `98-me/cm/xhcicm.sys` yes, `98-me/cm/tbnet/xhcinet.sys` yes.
<!-- end generated: xhci98 -->

**Cross-check with xHCI98's own import gate.** xHCI98 keeps an allowlist per binary in `scripts/import-gate/` (`MODULE!SYMBOL FLAVORS REQUIREMENT evidence`, sections `[imports]` and `[deny]`). Each binary's imports set against the rows of its list whose flavour is `release` or `all`:

<!-- generated: gate -->
| xHCI98 binary | Allowlist | Imports | Allowed rows (release, all) | Imports not allowed | Imports denied | Allowed rows not imported |
|---|---|---|---|---|---|---|
| xhci98 | `xhci98-imports.allow` | 74 | 74 | none | none | 0 |
| xhciuas | `xhciuas-imports.allow` | 48 | 48 | none | none | 0 |
| xhcicm | `xhcicm-imports.allow` | 67 | 67 | none | none | 0 |
| xhcinet | `xhcinet-imports.allow` | 46 | 46 | none | none | 0 |
| xhcinet6 | `xhcinet6-imports.allow` | 36 | 36 | none | none | 0 |
| xhcihlpr | `xhcihlpr-imports.allow` | 35 | 37 | none | none | 2 |
| xhcipfw | `xhcipfw-imports.allow` | 30 | 30 | none | none | 0 |
<!-- end generated: gate -->

**What Windows NT gives a driver.** The PE export tables of `NTOSKRNL.EXE` (uniprocessor kernel), `NTKRNLMP.EXE` (multiprocessor kernel), every `HAL*.DLL`, `NDIS.SYS`, `SCSIPORT.SYS` and `USBD.SYS` found in `I386\` of each install image, expanded from their compressed form (SZDD on NT 3.1, a one-file CAB later) by 7-Zip. A name counts as present when `NTOSKRNL.EXE` or `HAL.DLL` (the standard PC HAL) exports it under the module the driver imports it from; calls.md notes where `NTKRNLMP.EXE` or another HAL of the same image differs. A forwarded export counts as present.

**How the Windows 9x export tables are read.** On Windows 98 and ME a WDM driver's imports of `ntoskrnl.exe` and `hal.dll` are not resolved against a PE file: there is none of that name in the CAB set. VxDs register export tables with the PE loader of VXDLDR instead. Found by structure in `NTKERN.VXD` of 98 SE, and then searched for in every LE module of each CAB set:

1. In `NTKERN.VXD` the export names are NUL-terminated strings in one data object, in order, and a run of 32-bit fixups in the same object points at them one by one: a name pointer array, as in a PE export directory. One fixup outside the run points at its start, from initialisation code: an instruction `push offset <names>` among nine pushes that end in `int 20h` with the service dword `0027000Ch` (device 0027h, service 000Ch).
2. The nine pushes read, last argument first: 0; a pointer to an array of dwords (addresses); a pointer to an array of words (name ordinals); the name pointer array; the immediate 1 (ordinal base); the count of names; the count of functions, equal to it; a pointer to a module name string (`ntoskrnl.exe`, `hal.dll`, `ntpnp.sys`); a pointer to a dword (where the table handle is kept). The counts equal the lengths of the arrays, and the module names say which import module each table serves.
3. `scripts/gap/vxdexp.py` finds every such call by its bytes (the `int 20h` form, and a near call to a routine that begins with the jump form `int 20h`, `dword 8027000Ch`), decodes the nine pushes, follows the LE fixups of the pointer arguments (`scripts/gap/le.py`) and reads the module name and every name. A call whose pushes do not decode, or whose name pointers do not all carry a fixup, is reported, not guessed at; the generated tables below list them. Module names are compared without regard to case: the VxDs of one CAB set register both `ntoskrnl.exe` and `NDIS.SYS`.
4. Every LE module of the CAB set is scanned, including the VMM inside `VMM32.VXD` (a W3 container in the CAB sets read here; `le.py` reads its directory). A system's set for a module is the union of every table registered for it.
5. **The OSR 2.1 USB supplement** (`win95-osr2.1-usbsupp.exe`) is not a CAB set: it is a cabinet self-extractor holding `WDMUSB.EXE`, itself a cabinet self-extractor, and `DETROIT.EXE`; 7-Zip opens both as archives (nothing in them is run). Its column, "95 + USB supplement", is the OSR2 CAB set of `win95-osr2-4.00.1111.iso` with the supplement's VxDs and drivers in place of the files of the same name, and its `VMM.VXD` in place of the VMM module inside OSR2's `VMM32.VXD`. That is where its own `DETROIT.INF` puts them: its section `[DetroitVmmCopy]` lists `ntkern.vxd`, `vmm.vxd`, `vmcpd.vxd`, `vtd.vxd`, `vxdldr.vxd`, `vpicd.vxd`, `vcond.vxd` and `vwin32.vxd`, and `[DestinationDirs]` sends that section to LDID 22, the VMM32 folder, whose files Windows 95 loads in place of the same-named modules of `VMM32.VXD`. The registering files of OSR2 it does not replace (`NDIS.VXD`, `SCSIPORT.PDR`) are read as there. The supplement as installed on a running system was not read.
6. LE page numbering: in all but one module read, the object page map is in file order. In 98 SE's `VXDLDR.VXD` it is not, and its fixups agree with its bytes only when the fixup page table is indexed by the page number the map gives (143 of 143 32-bit fixup sites then hold their target offset, `Le.fixup_self_check`); `le.py` reads every module that way.

Validation: every name xHCI98's binaries that load on Windows 98 import from `ntoskrnl.exe`, `hal.dll` and `ndis.sys` is in 98 SE's tables, under the module it is imported from, since those binaries are known to load there. The same check is then made against ME and 98 first edition, as a result rather than a validation:

<!-- generated: ntkern -->
Every name the 98-loading binaries import from `ntoskrnl.exe`, `hal.dll` and `ndis.sys` (112 pairs) checked against the 98 SE tables: all found, each under the module it is imported from.

The same check against the ME tables: all found.

The same check against the 98 FE tables: all found.

| System | Module | Names registered | Registered by |
|---|---|---|---|
| 95 RTM | `hal.dll` | 13 | `ndis.vxd` 13 |
| 95 RTM | `ndis.sys` | 188 | `ndis.vxd` 188 |
| 95 RTM | `ntoskrnl.exe` | 23 | `ndis.vxd` 23 |
| 95 RTM | `scsiport.sys` | 37 | `scsiport.pdr` 37 |
| 95 OSR2 | `hal.dll` | 13 | `ndis.vxd` 13 |
| 95 OSR2 | `ndis.sys` | 220 | `ndis.vxd` 220 |
| 95 OSR2 | `ntoskrnl.exe` | 23 | `ndis.vxd` 23 |
| 95 OSR2 | `scsiport.sys` | 45 | `scsiport.pdr` 45 |
| 95 + USB supplement | `hal.dll` | 36 | `ndis.vxd` 13, `ntkern.vxd` 19, `vmm.vxd` 3, `vtd.vxd` 1 |
| 95 + USB supplement | `ndis.sys` | 220 | `ndis.vxd` 220 |
| 95 + USB supplement | `ntoskrnl.exe` | 253 | `ndis.vxd` 23, `ntkern.vxd` 220, `vmm.vxd` 3, `vtd.vxd` 1, `vwin32.vxd` 4, `vxdldr.vxd` 2 |
| 95 + USB supplement | `ntpnp.sys` | 12 | `ntkern.vxd` 12 |
| 95 + USB supplement | `scsiport.sys` | 45 | `scsiport.pdr` 45 |
| 95 + USB supplement | `usbd.sys` | 23 | `usbd.sys` 23 |
| 95 OSR2.5 | `hal.dll` | 13 | `ndis.vxd` 13 |
| 95 OSR2.5 | `ndis.sys` | 220 | `ndis.vxd` 220 |
| 95 OSR2.5 | `ntoskrnl.exe` | 23 | `ndis.vxd` 23 |
| 95 OSR2.5 | `scsiport.sys` | 45 | `scsiport.pdr` 45 |
| 98 FE | `hal.dll` | 38 | `ntkern.vxd` 33, `vmm32.vxd(VMM)` 4, `vtd.vxd` 1 |
| 98 FE | `ndis.sys` | 261 | `ndis.vxd` 261 |
| 98 FE | `ntoskrnl.exe` | 386 | `ntkern.vxd` 361, `vmcpd.vxd` 2, `vmm32.vxd(VMM)` 9, `vtd.vxd` 4, `vwin32.vxd` 6, `vxdldr.vxd` 4 |
| 98 FE | `ntpnp.sys` | 15 | `ntkern.vxd` 15 |
| 98 FE | `pci.dll` | 8 | `pci.vxd` 8 |
| 98 FE | `scsiport.sys` | 45 | `scsiport.pdr` 45 |
| 98 FE | `tcpip.sys` | 2 | `ndis.vxd` 2 |
| 98 FE | `usbd.sys` | 29 | `usbd.sys` 29 |
| 98 SE | `hal.dll` | 39 | `ntkern.vxd` 34, `vmm32.vxd(VMM)` 4, `vtd.vxd` 1 |
| 98 SE | `ndis.sys` | 277 | `ndis.vxd` 277 |
| 98 SE | `ntoskrnl.exe` | 400 | `ntkern.vxd` 375, `vmcpd.vxd` 2, `vmm32.vxd(VMM)` 9, `vtd.vxd` 4, `vwin32.vxd` 6, `vxdldr.vxd` 4 |
| 98 SE | `ntpnp.sys` | 16 | `ntkern.vxd` 16 |
| 98 SE | `pci.dll` | 8 | `pci.vxd` 8 |
| 98 SE | `scsiport.sys` | 45 | `scsiport.pdr` 45 |
| 98 SE | `tcpip.sys` | 4 | `ndis.vxd` 4 |
| 98 SE | `usbd.sys` | 30 | `usbd.sys` 30 |
| ME | `hal.dll` | 39 | `ntkern.vxd` 34, `vmm32.vxd(VMM)` 4, `vtd.vxd` 1 |
| ME | `ndis.sys` | 272 | `ndis.vxd` 272 |
| ME | `ntoskrnl.exe` | 406 | `ntkern.vxd` 381, `vmcpd.vxd` 2, `vmm32.vxd(VMM)` 9, `vtd.vxd` 4, `vwin32.vxd` 6, `vxdldr.vxd` 4 |
| ME | `ntpnp.sys` | 16 | `ntkern.vxd` 16 |
| ME | `pci.dll` | 8 | `pci.vxd` 8 |
| ME | `scsiport.sys` | 45 | `scsiport.pdr` 45 |
| ME | `usbd.sys` | 33 | `usbd.sys` 33 |
<!-- end generated: ntkern -->

So 98 SE's `ntoskrnl.exe` is not `NTKERN.VXD` alone: VMM, `VMCPD.VXD`, `VTD.VXD`, `VWIN32.VXD` and `VXDLDR.VXD` register names under it too, and VMM and `VTD.VXD` under `hal.dll`. A reading of `NTKERN.VXD`'s strings alone misses those. `NTKERN.VXD` also registers a 16-name table twice, once as `ntpnp.sys` and once more under `ntoskrnl.exe`. `LMOUSE.VXD` carries a routine that calls the same service with its caller's arguments and that nothing in the file calls; it registers nothing. 98 first edition has the same structure, with fewer names (`NTKERN.VXD` 4.10.0.1998 registers 346 + 15 + 15 + 33). The supplement's `NTKERN.VXD` 4.3.0.1212 registers 231 names under `ntoskrnl.exe`, 12 under `ntpnp.sys` and 32 under `hal.dll`, and no second `ntoskrnl.exe` table; its `VMM.VXD`, `VTD.VXD`, `VWIN32.VXD` and `VXDLDR.VXD` register 3, 1, 4 and 2 names under `ntoskrnl.exe` and VMM and `VTD.VXD` 3 and 1 under `hal.dll`. Windows 95 first release, OSR2 and OSR 2.5 carry no `NTKERN.VXD`; only their `NDIS.VXD` registers kernel and HAL names (23 and 13, the same names in all three).

**The USB update beside the supplement.** `win95-osr2.5-4.03.1216-en.iso` carries in `other\updates\usb` the same `usbsupp.exe` (SHA-256 `5da31d0b26a0fb73cacaaa14a3cef0e828b3110b1c67f7a447081c0237370e8d`, the maintainers' file), an `oemusb.exe` (SHA-256 `675818a0e488fb67ff9740fe8321e817dd59aa56696614687d20f6098a6d69bf`) whose 30 files have the same SHA-256 as those of `WDMUSB.EXE`, a `usb.txt` that says to run `USBSUPP.EXE` and then `USBUPD2.EXE`, and `usbupd2.exe` (SHA-256 `ac018a76a00d587c490c01d268fd2ce978c04dc1ae0c9c1400adc6b893418c4b`). `USBUPD2.EXE`'s `PATCH.INF` puts `vmm.vxd` in LDID 22 and `openhci.sys`, `uhcd.sys`, `usbd.sys`, `usbhub.sys` and `vfwwdm.drv` in the system folder; its `VMM.VXD` is 4.3.0.1216 (427552 bytes, SHA-256 `0766e4af51c7e8849757d4e881b3bd9bb6e7459f19fdc175ce690785075b8c03`) and registers the same 3 + 3 names as the supplement's; its `USBD.SYS` is the supplement's file (same SHA-256); `UHCD.SYS` and `USBHUB.SYS` are 4.3.0.1215 and `OPENHCI.SYS` 4.3.0.1214 (SHA-256 `69b8ba5e4c0b73fa300954eb6642ac74395cd22d4e855e332eb0e2c9294a2ba3`, `861196a10020d84b4d21e36992751340d9610e12affaacd7b807b4f9bfb833d6`, `6a18829c4dec9904ed81cf5d7d551c486cfef844dd58d591fbfbdbf88f19a548`). So the "95 + USB supplement" column holds with `USBUPD2.EXE` over it too, as far as the registered names go. OSR 2.5's own CAB set carries no USB file and no `NTKERN.VXD`, and its registering files are OSR2's (same SHA-256): for every table here it is OSR2.

**The structure layouts.** `scripts/gap/layout.py` lays out the declarations of the driver kits' headers by the 32-bit x86 rules; method and results in [layout-differences.md](layout-differences.md).

## Sources

The files each table was read from. Versions are the file version of each file's version resource ("none": the file carries none). Sizes in bytes.

<!-- generated: sources -->
**NT 3.1**, from `winnt31-wks-3.10.511.1.iso` (SHA-256 `ee2a27153c0942b6b82f9b15145f3b7eaa34b331add1d077cc6f8d69b9223c0b`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `NTOSKRNL.EXE` | 3.10.5098.1 | 788964 | `3a73765d37b3254ae711a9043cdcd03ba1d22a3ca6b12737775224dbc99a305f` | kernel, uniprocessor |
| `HAL.DLL` | none | 48164 | `301e7d13fb7c120657be7d911996aeefe2ec4e6b944fbc6db163ecffb12d872c` | HAL, standard PC |
| `NTKRNLMP.EXE` | 3.10.5098.1 | 798724 | `7848c8e6dc7348ff1cb121b9f638fd9d0a5b5b0bc19c94ad618d9d6cd766dbaf` | kernel, multiprocessor |
| `HAL486C.DLL` | none | 46068 | `af833d49df1cc53a05ed00cf963b70f0f988ee23078fc199f8bd4c90da0f9423` | HAL, other |
| `HALAST.DLL` | none | 55796 | `62f8468cbac4dc3438f49c56d71eeb0acd595c585138d4c62b09f284ccd0b130` | HAL, other |
| `HALCBUS.DLL` | none | 62676 | `59351630fc75d8e0b4f64dcace04cc83e4bef6e5c86d3b1b5751a03c90d0a106` | HAL, other |
| `HALMCA.DLL` | none | 45556 | `ee91e9343ffd6c3dbba593859319c3e1e3b0dd95c49a83987756f4458b83d7df` | HAL, other |
| `HALNCR.DLL` | none | 58180 | `3adc5e5aa22513527c8305c873c79c877209e72e83476da057fb89e1c174085e` | HAL, other |
| `HALOLI.DLL` | none | 50516 | `f23e94ab29c7851f2975ff47049aa69d6ea51cd837bc5a387e86b97e47d129a8` | HAL, other |
| `HALSP.DLL` | none | 53636 | `1d80b32fa4b3c98bd1fe4dc576d80cce8344856b4bd6d062a0a950b0a9c5c2d4` | HAL, other |
| `HALWYSE7.DLL` | none | 49972 | `f73608e0abe2d5f2ed9e2924ded1eb21b55508c19a75f7d1459f0ed5b210dd9b` | HAL, other |
| `NDIS.SYS` | 3.10.497.1 | 50484 | `9f34331567762728ed67b25733583c248c635220d475b74014fda8f653556950` | export driver |
| `SCSIPORT.SYS` | 3.10.497.1 | 47028 | `49c657bd8fd2745c54e26d722ecf4940c992b51686a3f3af333bf765c475b60e` | export driver |

**NT 3.5**, from `winnt35-wks-3.50.807.iso` (SHA-256 `109d2c28e3d774e01987434b11c622fbf336e01f28eec2eafe40544f166852d1`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `NTOSKRNL.EXE` | 3.50.800.1 | 752944 | `53fbab64fc65db823540bb6987ffeac0b869b09744739c94eb5cdd1ecf3eea58` | kernel, uniprocessor |
| `HAL.DLL` | 3.50.800.1 | 49824 | `14204502601c03bbfffa24a7688926b80cf38b21b0bfafaced2614c7a2eb05f5` | HAL, standard PC |
| `NTKRNLMP.EXE` | 3.50.800.1 | 763840 | `7f14444861ff70d7998b351d3f570889d8b1425997398871a785e2b3a6c7a0be` | kernel, multiprocessor |
| `HAL486C.DLL` | 3.50.800.1 | 49232 | `a82d83b41ba959a28465092c6822774da110dc1a156aa47b61031db90a76870b` | HAL, other |
| `HALAST.DLL` | 3.50.800.1 | 50416 | `383f4e4dbcd20bbaea516b57cf219a8b604108ce2615b162e6589554bbb42f5f` | HAL, other |
| `HALCBUS.DLL` | 3.50.800.1 | 68544 | `04b99ba0e19ce4d895066fee9c8e8a7815c03ca505eaca6fe54f44ab3af478de` | HAL, other |
| `HALMCA.DLL` | 3.50.800.1 | 47712 | `f998bfd1013744859f09138075b6fcddaae1892fd5738be9a960275324131816` | HAL, other |
| `HALMPS.DLL` | 3.50.800.1 | 63520 | `8da33748fb7bc759dbcee24e5e96228308decb48c5adae420dc21f9902e305c1` | HAL, other |
| `HALNCR.DLL` | 3.50.800.1 | 73296 | `ad812f88dc751e2fb395d7b53d90558ab63e4d640d1068e175865a8f8053e8b4` | HAL, other |
| `HALOLI.DLL` | 3.50.800.1 | 45712 | `fa3465142386473c1fe78544b319e9a576cfc8802f4ff75ee8e48c945d9009ba` | HAL, other |
| `HALSP.DLL` | 3.50.800.1 | 48288 | `fc86755832f42393849e7f1dc8a497bba24c1a464ee9d791e7ca6ad444868408` | HAL, other |
| `HALWYSE7.DLL` | 3.50.800.1 | 46192 | `1901a41639c84a57fc1ac8f3ab312c4274fa4d030f97af0edd8fb6aadf837a2a` | HAL, other |
| `NDIS.SYS` | 3.50.800.1 | 89584 | `fa392210418f6a5977ea8117d49b4d6a0b4cfc7d4fcc436fca2e3defdd6a5543` | export driver |
| `SCSIPORT.SYS` | 3.50.800.1 | 32032 | `40e1daefa84392fb99074b34fc4a20730225cc4afd2ca6f163776789c50c36c8` | export driver |

**NT 3.51**, from `winnt351-wks-3.51.1057.1-en.iso` (SHA-256 `b9d0e8417c1f502d1de22c249401b593be2a7fe59524b27a624dfa8dedaa099c`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `NTOSKRNL.EXE` | 3.51.1025.1 | 804864 | `16a0f9e28f3e8fba93ff5383cb477667a0dc11b5726ca36805c5545836f20fe1` | kernel, uniprocessor |
| `HAL.DLL` | 3.51.1025.1 | 48416 | `29b9283b47a1a451e3143ee9d2aab2409215cdf81aa86b8b87b4c59e7a4e351c` | HAL, standard PC |
| `NTKRNLMP.EXE` | 3.51.1025.1 | 816592 | `4e8a5b5e3c61bf6cd04cf31a6b0df3a2da784bcaeaa2cfafc7aa72718c9bc4dd` | kernel, multiprocessor |
| `HAL486C.DLL` | 3.51.1025.1 | 47376 | `0c62dc35299c293f888d89951fbe1a9efadce8987cbfd6100d3ec823abe09b41` | HAL, other |
| `HALAPIC.DLL` | 3.51.1025.1 | 63616 | `84feba86ea452466e961b8dae54f3ac1f42f24a14aeba45e951e1f6a0e9fba79` | HAL, other |
| `HALAST.DLL` | 3.51.1025.1 | 46416 | `05b6f01bd0dd6af10a7c7947d000d89e360cfdbff3c5073b922e84b20659fe38` | HAL, other |
| `HALCBUS.DLL` | 3.51.1025.1 | 79776 | `0e6da4fbd1c12c86dcce76288e8c78ff2cbb03433b4914a46926af009cb57782` | HAL, other |
| `HALMCA.DLL` | 3.51.1025.1 | 45488 | `c3281d8562d2683ed0ccfaa07243993fae9f5d76ce417500b244f9027c09dbf3` | HAL, other |
| `HALMPS.DLL` | 3.51.1025.1 | 65696 | `8389731131025d0f6e12552c15091e6bc9c2daeb73a63b2e0465eeab93bde91b` | HAL, other |
| `HALNCR.DLL` | 3.51.1029.1 | 79392 | `2a24fc59e65a26817e274ccc971ae95716b9f031b24c6bf5bd66ae2b035ce651` | HAL, other |
| `HALOLI.DLL` | 3.51.1025.1 | 40048 | `c23d1eb4afc147a963ffff20828398102f460bb9851e4a2050573dcc865e1e65` | HAL, other |
| `HALSP.DLL` | 3.51.1025.1 | 52320 | `ac430a81acf158604749378c43213d26da914e509e2549818240c1c6a9305c32` | HAL, other |
| `HALWYSE7.DLL` | 3.51.1025.1 | 40848 | `247ce010c7588e47a24cbe563940353bccdbd13f171c8fcad6419e3fcabc22e8` | HAL, other |
| `NDIS.SYS` | 3.51.1037.1 | 89616 | `948d3c6feee3f80b98da5b40a254f7047b044a0bcc9be23739a460d7cfc5ab1b` | export driver |
| `SCSIPORT.SYS` | 3.51.1025.1 | 33104 | `f9b550d16c6cc05c0e5c456d5ee064a053816c9f7b5328bf720ad38f562c6b2d` | export driver |

**NT 4.0 SP1**, from `winnt40-wks-4.00.1381-sp1-en.iso` (SHA-256 `4b397a3d60cab870d0b27c4fe2fe1f2942343cda5494733dfd268ae0d3695f42`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `NTOSKRNL.EXE` | 4.0.1381.1 | 868288 | `50732823246e25e6165cc309aeb6291b062e3c7f2c5cffeb6ee7c21d3b5869af` | kernel, uniprocessor |
| `HAL.DLL` | 4.0.1372.1 | 51424 | `63de7f6ce3504f26519ca0ebec5de8ffe01a533020aedc6bcff3d4989aa452a5` | HAL, standard PC |
| `NTKRNLMP.EXE` | 4.0.1381.1 | 884928 | `5b68d9e7810d531a43b93af66729f7ff5abd19e0b1ae83fea5da353a440c9ca1` | kernel, multiprocessor |
| `HAL486C.DLL` | 4.0.1372.1 | 47840 | `41095a4ca7d12067234fe27a30be123374dd55e24356e8ff553e86ce87af42f3` | HAL, other |
| `HALAPIC.DLL` | 4.0.1378.1 | 65664 | `13a2cae7875d495eeaaa4555119981f4796490f794201272fc83f18d329d7dd3` | HAL, other |
| `HALAST.DLL` | 4.0.1372.1 | 45888 | `24c9fe31ec3fa45a66a8a39c80839dd9471a9d59369be2fd93ebef3c78a1a5a4` | HAL, other |
| `HALCBUS.DLL` | 4.0.1372.1 | 81728 | `666621e13b0c22701b2933ae6e2273b6ecdf202f49b121048effd1ddeb3e4420` | HAL, other |
| `HALCBUSM.DLL` | 4.0.1372.1 | 79872 | `3e4515d6d36a3a77d7e7cd7ffc3e27b716d5a179147f43f399954f1d7b3425fb` | HAL, other |
| `HALMCA.DLL` | 4.0.1372.1 | 45952 | `ff58374b7200d468d6f9f92c30ec4dd4a8ca96269275ce1f4c066cc83d542f3a` | HAL, other |
| `HALMPS.DLL` | 4.0.1378.1 | 67776 | `5a7ed9e392628d5c4c0beb2ae3b5c14eb43c7625d9d98366e9ad4f5842b6d369` | HAL, other |
| `HALMPSM.DLL` | 4.0.1378.1 | 66752 | `d1df8946ae5c3921b93459b469fa15c66a244e842cd3818486118bdc4b3a4af6` | HAL, other |
| `HALNCR.DLL` | 4.0.1374.1 | 78304 | `f78dd4247f51a227decc4ba683815656543b5b742b654a85037558c45b354095` | HAL, other |
| `HALOLI.DLL` | 4.0.1372.1 | 39904 | `5bd3bf6c88d48771577d7d7cfb3dced6f5d745d20a1a285743e1988a02f9f121` | HAL, other |
| `HALSP.DLL` | 4.0.1372.1 | 56064 | `ada61a2d8c335bc9c4405455208c2bb90d248f201ac57e52152fee051cef3f5c` | HAL, other |
| `HALWYSE7.DLL` | 4.0.1372.1 | 40512 | `8d0c57d845b41bae430a75cc76cbffbb3808a41759ecb446cd7aa7c979557be4` | HAL, other |
| `NDIS.SYS` | 4.0.1371.1 | 120976 | `a3bed6918984d77df962b30ecd3dfc47ade5f1d26f1618381fed3c98b5562497` | export driver |
| `SCSIPORT.SYS` | 4.0.1371.1 | 31824 | `7d2dcd29dd8e4431c97b09f96e1f2d7fcafebbe793532ecf17eeb99bfe7a2bdd` | export driver |

**95 RTM**, from `win95-rtm-oem.iso` (SHA-256 `4cf4dc217b52338482d4a50997ac107abe63156bfe00bc65998124d265bcbace`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `ndis.vxd` | 4.0.0.950 | 99084 | `f532d3c2869af149e21e842d19cc29f08918bc682959a938f1f74f5b9f66b874` | registers: NDIS.SYS 188, HAL.DLL 13, NTOSKRNL.EXE 23 |
| `scsiport.pdr` | 4.0.0.950 | 23133 | `d499e393d01c09ce28445f8b2c1dd15c1f158a62ad9828fdc050e5b3d37ef2f6` | registers: SCSIPORT.SYS 37 |

Files scanned: 191 LE modules of the CAB set. Registration sites not decoded: none.
`ntkern.vxd` in the CAB set: no.
`usbd.sys` in the CAB set: no.
Files of the CAB set whose name contains `usb`: 0. Files of the image outside it whose file name contains `usb` or `ntkern`: none.

**95 OSR2**, from `win95-osr2-4.00.1111.iso` (SHA-256 `b4f39760e99b1f53d8de40bc1485463b91684a17265d89366fc5227cc1d99900`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `ndis.vxd` | 4.0.0.1111 | 116301 | `fee533e48213d50adbec074c8ee75bb9784ac964cd1f5de0372b4d468dd347b2` | registers: NDIS.SYS 220, HAL.DLL 13, NTOSKRNL.EXE 23 |
| `scsiport.pdr` | 4.0.0.1111 | 23134 | `b05af91cbebcc2d5e239768a24fd8dbef3081c46b3f02aa99115b963cb90837a` | registers: SCSIPORT.SYS 45 |

Files scanned: 220 LE modules of the CAB set. Registration sites not decoded: none.
`ntkern.vxd` in the CAB set: no.
`usbd.sys` in the CAB set: no.
Files of the CAB set whose name contains `usb`: 0. Files of the image outside it whose file name contains `usb` or `ntkern`: none.

**95 + USB supplement**, from `win95-osr2.1-usbsupp.exe` (SHA-256 `5da31d0b26a0fb73cacaaa14a3cef0e828b3110b1c67f7a447081c0237370e8d`):

The supplement's files, read from `WDMUSB.EXE` inside it (the VxDs, drivers and INFs; 30 files in all):

| File | Version | Size | SHA-256 |
|---|---|---|---|
| `DETROIT.INF` | none | 8926 | `fdccfb54fd3e334b0a35efea4a620dd0ea066a76f0bc3f9c7fc4caf580924d4c` |
| `IMAGE.INF` | none | 3922 | `b10c2d6b280da70ff80b0cae269007fc8089651a71d12b8bcd4b989b7c8610ca` |
| `IMAGECLS.SYS` | 4.3.0.1212 | 9936 | `1fcd2ac03085e7d851d9119990fb58056f65dc9b43bfbcafed52226190cd2392` |
| `NODRIVER.INF` | none | 4603 | `ef95a269541cfa34049c2259d780a0b6122c12db277678651f27ead24224dd02` |
| `NTKERN.VXD` | 4.3.0.1212 | 111662 | `4e9dcbaf7c9d9ad1b46998a5ad2a6755ae0a6302260b65abc9ee932c4f3fe954` |
| `OPENHCI.SYS` | 4.3.0.1214 | 30720 | `ddd396c1709f6dca5b9d184a6fc1dd5b609a55697eaf4fff56c40547d39b6160` |
| `UHCD.SYS` | 4.3.0.1214 | 38496 | `e24392270deb1a912cf98d8410aec3ae481c66a834fcf35a3143d4e436dfb79d` |
| `USB.INF` | none | 4517 | `11421aecdf4720b832e8f3d4e6183ddb58fb2f404b94401fa48e3d1cf8f1f5ad` |
| `USBCAMD.SYS` | 4.3.0.1212 | 20560 | `6e82b82129282124f0063b9006815de52b2aadfdac4159551458e013949abc7f` |
| `USBD.SYS` | 4.3.0.1214 | 18240 | `6f44369a84e20b0db14b5433e29b50e068ee31fe0279a100e89b6d50f0601cdb` |
| `USBHUB.SYS` | 4.3.0.1214 | 28256 | `a7e2d5d5cf43057d11ea08c8b4947e2f3b8b34797cad8f9865b5ed0382af2e0d` |
| `VCOND.VXD` | 4.3.0.1212 | 53435 | `e9613061f57e1ebac73d2e36ad45344d284ddb970e55244b8a910d8412cc3bd3` |
| `VMCPD.VXD` | 4.3.0.1212 | 18578 | `e91b7297a332353b42e8d789e2aee38f58c13f3cce9771a805bc1b8bb3a88a33` |
| `VMM.VXD` | 4.3.0.1212 | 427528 | `09e80e8265d4f2e4869f93851a9daf075fdd7bdceb88ba586270e0e943c862e2` |
| `VPICD.VXD` | 4.3.0.1212 | 47252 | `9998ac7b56481f4b8ecba87d723419376c457cc5b11fa869fe24fce98ca76905` |
| `VTD.VXD` | 4.3.0.1212 | 12811 | `8a95d1c35406dc20d677cf7d467f2bfb32a63c2dd12227730c6d6a42709e3fe2` |
| `VWIN32.VXD` | 4.3.0.1212 | 52457 | `c86831a84c93688d57822ad61d9b4e906349d4dbe2f88fa6605c525953af70a4` |
| `VXDLDR.VXD` | 4.3.0.1212 | 39237 | `67eae912538d5283cf4ffca7fbd5d5a479ae8989bed70b6e00644dd57f0f97e0` |

Its VxDs and drivers are read on top of the OSR2 CAB set (`win95-osr2-4.00.1111.iso`): each takes the place of the file of the same name, and of the module of the same name inside `VMM32.VXD` (left out: `vmm32.vxd(VMM)`). The registering files of the OSR2 set it does not replace are read as there.

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `ndis.vxd` | 4.0.0.1111 | 116301 | `fee533e48213d50adbec074c8ee75bb9784ac964cd1f5de0372b4d468dd347b2` | registers: NDIS.SYS 220, HAL.DLL 13, NTOSKRNL.EXE 23 |
| `ntkern.vxd` | 4.3.0.1212 | 111662 | `4e9dcbaf7c9d9ad1b46998a5ad2a6755ae0a6302260b65abc9ee932c4f3fe954` | registers: ntoskrnl.exe 231, ntpnp.sys 12, hal.dll 32 |
| `scsiport.pdr` | 4.0.0.1111 | 23134 | `b05af91cbebcc2d5e239768a24fd8dbef3081c46b3f02aa99115b963cb90837a` | registers: SCSIPORT.SYS 45 |
| `vmm.vxd` | 4.3.0.1212 | 427528 | `09e80e8265d4f2e4869f93851a9daf075fdd7bdceb88ba586270e0e943c862e2` | registers: ntoskrnl.exe 3, hal.dll 3 |
| `vtd.vxd` | 4.3.0.1212 | 12811 | `8a95d1c35406dc20d677cf7d467f2bfb32a63c2dd12227730c6d6a42709e3fe2` | registers: ntoskrnl.exe 1, hal.dll 1 |
| `vwin32.vxd` | 4.3.0.1212 | 52457 | `c86831a84c93688d57822ad61d9b4e906349d4dbe2f88fa6605c525953af70a4` | registers: ntoskrnl.exe 4 |
| `vxdldr.vxd` | 4.3.0.1212 | 39237 | `67eae912538d5283cf4ffca7fbd5d5a479ae8989bed70b6e00644dd57f0f97e0` | registers: ntoskrnl.exe 2 |
| `usbd.sys` | 4.3.0.1214 | 18240 | `6f44369a84e20b0db14b5433e29b50e068ee31fe0279a100e89b6d50f0601cdb` | export driver (PE) |

Files scanned: 221 LE modules of the CAB set. Registration sites not decoded: none.
`ntkern.vxd` in the CAB set or the supplement: yes.
`usbd.sys` in the CAB set or the supplement: yes.
Files of the CAB set or the supplement whose name contains `usb`: 4. Files of the image outside it whose file name contains `usb` or `ntkern`: none.

**95 OSR2.5**, from `win95-osr2.5-4.03.1216-en.iso` (SHA-256 `493212b2a3cd391269e55a8fde5ee0a35e29ddece4b5910ec49df69ab62f5e26`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `ndis.vxd` | 4.0.0.1111 | 116301 | `fee533e48213d50adbec074c8ee75bb9784ac964cd1f5de0372b4d468dd347b2` | registers: NDIS.SYS 220, HAL.DLL 13, NTOSKRNL.EXE 23 |
| `scsiport.pdr` | 4.0.0.1111 | 23134 | `b05af91cbebcc2d5e239768a24fd8dbef3081c46b3f02aa99115b963cb90837a` | registers: SCSIPORT.SYS 45 |

Files scanned: 221 LE modules of the CAB set. Registration sites not decoded: none.
`ntkern.vxd` in the CAB set: no.
`usbd.sys` in the CAB set: no.
Files of the CAB set whose name contains `usb`: 0. Files of the image outside it whose file name contains `usb` or `ntkern`: `other\updates\cardbus\cbss\usbupd1.exe`, `other\updates\cardbus\cbss\usbupd2.exe`, `other\updates\usb\oemusb.exe`, `other\updates\usb\usb.txt`, `other\updates\usb\usbsupp.exe`, `other\updates\usb\usbupd2.exe`.

**98 FE**, from `win98fe-retail.iso` (SHA-256 `d8cc13d94cc749bb2ea55df9e612c4fa989cc132b9873293f498760c8ddbc69b`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `ndis.vxd` | 4.10.0.1998 | 157869 | `01167350e00b94834137b9f3ca9782603516aa8b912b6f637f5dc9d23a5f9bd6` | registers: NDIS.SYS 261, TCPIP.SYS 2 |
| `ntkern.vxd` | 4.10.0.1998 | 194494 | `2feadb0da9cca62dceb0d326e32e59c685d424f3b3488ace05f5314ea5f98f60` | registers: ntoskrnl.exe 346, ntpnp.sys 15, ntoskrnl.exe 15, hal.dll 33 |
| `pci.vxd` | 4.10.0.1998 | 65895 | `46082fcad1d3ce49c3cc24edb1790ea02a9a3bde8226376605595655faa9c697` | registers: PCI.DLL 8 |
| `scsiport.pdr` | 4.10.0.1998 | 23650 | `c3c5a65307428c9f2db903cf03ee7df4ea63fc9ec2a7d2f38c3bb4642c54c562` | registers: SCSIPORT.SYS 45 |
| `vmcpd.vxd` | 4.10.0.1998 | 22591 | `1da14f9ea7e56c36280d6a25ac90ab47d5f3b10c84754e61066e9986d8429553` | registers: ntoskrnl.exe 2 |
| `vmm32.vxd(VMM)` | none | 475084 | `c243a63ab3e4b4c2ac20a93a3f80715e1f0cdacc24b392d0707dfd39866f7eec` | registers: ntoskrnl.exe 9, hal.dll 4 |
| `vtd.vxd` | 4.10.0.1998 | 14355 | `2f832d8d34ca111994e0389520f3080fbf0f3dd2624a52ba60a38f791ba1b80c` | registers: ntoskrnl.exe 4, hal.dll 1 |
| `vwin32.vxd` | 4.10.0.1998 | 60641 | `8adac86c820ef449e00316a1601aafdb90f72e06ba83e214b277f62e0c550bfd` | registers: ntoskrnl.exe 6 |
| `vxdldr.vxd` | 4.10.0.1998 | 39277 | `3a474ecd8dff7342301a845b3c653f57123b46913a43b3b5c84203badb3cc484` | registers: ntoskrnl.exe 4 |
| `usbd.sys` | 4.10.0.1998 | 16960 | `25e843c95221cf5a6a464f2373e7f99f7164a1a451e2e1ee670ff81e1a4a9c59` | export driver (PE) |

Files scanned: 274 LE modules of the CAB set. Registration sites not decoded: none.
`ntkern.vxd` in the CAB set: yes.
`usbd.sys` in the CAB set: yes.
Files of the CAB set whose name contains `usb`: 19. Files of the image outside it whose file name contains `usb` or `ntkern`: `cdsample\images\imousbtn.bmp`, `drivers\storage\ftl\usbflash.sys`, `drivers\storage\ftl\usbmtd.vxd`, `tools\reskit\diagnose\usbview.exe`.

**98 SE**, from `win98se-4.10.2222.iso` (SHA-256 `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `ndis.vxd` | 4.10.0.2222 | 166029 | `71c52bc6aedd76aed7b6e3d87b413689c3c711a1d896da9fa36435ba1363ff94` | registers: NDIS.SYS 277, TCPIP.SYS 4 |
| `ntkern.vxd` | 4.10.0.2222 | 195238 | `fc635ee394f3bde5823c6b900e5ca4739a3f326b8fa611beb9122a0fc54e672e` | registers: ntoskrnl.exe 359, ntpnp.sys 16, ntoskrnl.exe 16, hal.dll 34 |
| `pci.vxd` | 4.10.0.2222 | 65895 | `a9268f51f5a486817f5484686398215b3600c8eb3608773195ea05ecfacb303d` | registers: PCI.DLL 8 |
| `scsiport.pdr` | 4.10.0.2222 | 23650 | `8a0712513067edb75e2146beef889845bf5d77bc293558b9c359af8ced0f4be7` | registers: SCSIPORT.SYS 45 |
| `vmcpd.vxd` | 4.10.0.2222 | 22591 | `6205d0ad8e8d893175ab6b68172bc12caa2944ee4855219ae6d5ebfe107dd553` | registers: ntoskrnl.exe 2 |
| `vmm32.vxd(VMM)` | none | 475084 | `c561abaf9510831a309bf587fc9973781277867f817ac4cc8a444450718486ad` | registers: ntoskrnl.exe 9, hal.dll 4 |
| `vtd.vxd` | 4.10.0.1998 | 14355 | `2f832d8d34ca111994e0389520f3080fbf0f3dd2624a52ba60a38f791ba1b80c` | registers: ntoskrnl.exe 4, hal.dll 1 |
| `vwin32.vxd` | 4.10.0.2222 | 60641 | `9391f418ac45a9ecc3b89384812c0c419ea28da0a1564d0e4f1ebaebf2eaaee7` | registers: ntoskrnl.exe 6 |
| `vxdldr.vxd` | 4.10.0.2222 | 39841 | `afced75d4cd710ae6e09840b53c26d81349caa2e52613d3062317ec5d1caf2fe` | registers: ntoskrnl.exe 4 |
| `usbd.sys` | 4.10.0.2222 | 18912 | `0118db141d3fd7a51c72ab71d575939794fe5985caf76d7570a352c00af6f56a` | export driver (PE) |

Files scanned: 283 LE modules of the CAB set. Registration sites not decoded: lmouse.vxd: object 1 offset 0x5c61 (int 20h): pushes not decoded.
`ntkern.vxd` in the CAB set: yes.
`usbd.sys` in the CAB set: yes.
Files of the CAB set whose name contains `usb`: 28. Files of the image outside it whose file name contains `usb` or `ntkern`: `drivers\storage\ftl\usbflash.sys`, `drivers\storage\ftl\usbmtd.vxd`, `tools\reskit\diagnose\usbview.exe`.

**ME**, from `winme-4.90.3000-oem.iso` (SHA-256 `aa7b36e0249e3fe4f100a976a98d2e06f94635cbd6b247610001a4f37ccb67c4`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `ndis.vxd` | 4.90.0.3000 | 157397 | `9e0f9ada90bdc93985858d14a451ab706584ffc4e6f49ba69f48c00c7a332db2` | registers: NDIS.SYS 272 |
| `ntkern.vxd` | 4.90.0.3000 | 203994 | `ab2d01dd05f9dbd3c09970c4b69702826701c166684a53b72f221ee19a66b950` | registers: ntoskrnl.exe 365, ntpnp.sys 16, ntoskrnl.exe 16, hal.dll 34 |
| `pci.vxd` | 4.90.0.3000 | 70539 | `5fcb833b90693617fc8003e3d84e48e7b24058cd579096a43e28effeae61cb58` | registers: PCI.DLL 8 |
| `scsiport.pdr` | 4.90.0.3000 | 26957 | `bfac66edd87be878be4f1965b53d712ad924b56c7ee1256d809e84980d6df74b` | registers: SCSIPORT.SYS 45 |
| `vmcpd.vxd` | 4.90.0.3000 | 21591 | `592fe6928b9e4ec19e138504d6a62d690549bfeb3ae02763ce06152f0250dbb3` | registers: ntoskrnl.exe 2 |
| `vmm32.vxd(VMM)` | none | 464878 | `f5720b38b4aa0eb18d107784242b8f284de00a172570927547ce145b9a4966af` | registers: ntoskrnl.exe 9, hal.dll 4 |
| `vtd.vxd` | 4.90.0.3000 | 46523 | `a408cce9b3e17d0538f15c8b73750af421ef3c6d724a98e7674424b0160edb9f` | registers: ntoskrnl.exe 4, hal.dll 1 |
| `vwin32.vxd` | 4.90.0.3000 | 56553 | `f7fb9d05fdde5607bf1c4d25a3b90f080504f97d0c2036826a025a4b7f032c82` | registers: ntoskrnl.exe 6 |
| `vxdldr.vxd` | 4.90.0.3000 | 42353 | `e111b99b4908c2b24a27af7bc2cec34e155749499dc8eb081a30cc31fd94268c` | registers: ntoskrnl.exe 4 |
| `usbd.sys` | 4.90.3000.0 | 22928 | `9b3bffae3c2109b8629622a3e2080a728921cc311d2d74d443b5ee4140dbbea7` | export driver (PE) |

Files scanned: 226 LE modules of the CAB set. Registration sites not decoded: lmouse.vxd: object 1 offset 0x62a9 (int 20h): pushes not decoded.
`CATALOG.CAB` of the setup folder is not a cabinet (first bytes 30831f08): it holds no file of the set and is not read as one.
`ntkern.vxd` in the CAB set: yes.
`usbd.sys` in the CAB set: yes.
Files of the CAB set whose name contains `usb`: 30. Files of the image outside it whose file name contains `usb` or `ntkern`: `drivers\isdn\eicon\divausb.sys`, `drivers\storage\flash\usbmtd.vxd`.

**2000**, from `win2k-pro-5.00.2195.1-retail-en.iso` (SHA-256 `0d901b135b29826e34588e3a9facd33dbed299be38a773fe36c75a13ea2740c1`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `NTOSKRNL.EXE` | 5.0.2195.1 | 1640976 | `a89254608f243574e99210afc103d0e3f272d91a1277f8e4599e47343a042769` | kernel, uniprocessor |
| `HAL.DLL` | 5.0.2168.1 | 95296 | `ad863d1b51d6d1f67c1b8150a097d4ee26aa2ae13e14c6121bbdb1e634df1501` | HAL, standard PC |
| `NTKRNLMP.EXE` | 5.0.2195.1 | 1611712 | `c03ff0de78408b1a8b58eb51822918a54d398f42359455c0f0ea59d0177f26c2` | kernel, multiprocessor |
| `HALAACPI.DLL` | 5.0.2171.1 | 81184 | `bb5f382f055bb9cfe09ed37d336e075c700370162a5d60e8575eda6cf8e9c670` | HAL, other |
| `HALACPI.DLL` | 5.0.2171.1 | 66080 | `bf00b4730e094ac4caa824e2feafd309559da724122c65a322d93d1f1a5928d4` | HAL, other |
| `HALAPIC.DLL` | 5.0.2168.1 | 91936 | `770386f1fa5a2b9b43b030a41287b464d8859fb8e4ac80a6306ebbcb086a5438` | HAL, other |
| `HALBORG.DLL` | 5.0.2168.1 | 148672 | `a51bb5188fa40b73c32928cea419f10e8f01a1851acdd3f380b6aea9806a2672` | HAL, other |
| `HALMACPI.DLL` | 5.0.2171.1 | 82048 | `bbb11182bb6f8283dd5320ee26d5120083a38da5a06b39cda2fd603f79792fcc` | HAL, other |
| `HALMPS.DLL` | 5.0.2168.1 | 93408 | `eaa4af868fa9f2faf98c7aeb44ef5cdaaca69347c9a8babfcfb451e3407e3470` | HAL, other |
| `HALSP.DLL` | 5.0.2168.1 | 69024 | `dda0ef2636ff8574cb68bbd9af5eb913968f4e1791206123f4ecfbe69fcae07b` | HAL, other |
| `NDIS.SYS` | 5.0.2167.1 | 167760 | `273cfc323cec064e1168209ac4a3ec17fa947c57271f39613eaca70cba764c58` | export driver |
| `SCSIPORT.SYS` | 5.0.2164.1 | 71984 | `39a1aae1205b70d443e1d720e18597d0a66bce34debda56978036c4c1bbaee53` | export driver |
| `USBD.SYS` | 5.0.2147.1 | 20592 | `3b32bb259b8906fa2b7ce532bdbb3adc4dcaf5031975c4b0f670de468e28dcb0` | export driver |

**2000 SP4**, from `win2k-pro-sp4.iso` (SHA-256 `e3816f6e80b66ff686ead03eeafffe9daf020a5e4717b8bd4736b7c51733ba22`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `NTOSKRNL.EXE` | 5.0.2195.6717 | 1719056 | `80a8ccf2aa9dfb05408ac35d97fdb227c29f81cb329417eb1c43451f33b6271e` | kernel, uniprocessor |
| `HAL.DLL` | 5.0.2195.6655 | 95456 | `7c040e3792dbbbccab173e845da9a86bb8e753f2de07f007efba625a18be0d1a` | HAL, standard PC |
| `NTKRNLMP.EXE` | 5.0.2195.6717 | 1694976 | `4b7dfd1c2ad3213eeab5d70edab865d0a9a4d60344aa15ce3d70c04eab2dd16f` | kernel, multiprocessor |
| `HALAACPI.DLL` | 5.0.2195.6691 | 82176 | `7e8653957708367e0ae3dc6b915ab334a8da28f3d9ff451b53d9e59081306d7b` | HAL, other |
| `HALACPI.DLL` | 5.0.2195.6691 | 66848 | `3cd165f3db9e5037cf33b059b7116e4e8a2e5b9f7c73cbe31c5ff809b1867538` | HAL, other |
| `HALAPIC.DLL` | 5.0.2195.6691 | 92224 | `48ea42c382cad8c4a8e5ed887f8280a902875aade1fd317f6b76e9e075381c27` | HAL, other |
| `HALBORG.DLL` | 5.0.2195.6655 | 148960 | `213b3d97696203788328a0e0374e7978d4bcac6ed02ed309c113177e7318b524` | HAL, other |
| `HALMACPI.DLL` | 5.0.2195.6691 | 83040 | `869542caf5780041f2f14d621c335d016155819d191440acc028bfe51eda8ca5` | HAL, other |
| `HALMPS.DLL` | 5.0.2195.6691 | 93696 | `1a5d0ad6fc56a029980a634a6b3b275ce07afc0fd7816f517bf6258f6a0ca817` | HAL, other |
| `HALSP.DLL` | 5.0.2195.6655 | 69088 | `553c2f6f9833aaf565a81bea0e70f7381d5dbb9eae71c7e32b9f0b11e27840d9` | HAL, other |
| `NDIS.SYS` | 5.0.2195.6655 | 170928 | `4e530757985dfdbe62519b6127e65eb2a8d760965e2a4e142a2c21c52fee9577` | export driver |
| `SCSIPORT.SYS` | 5.0.2195.6713 | 74192 | `19fb4e82ada1e3efabfa72545d3141ddfc23d47c40480c63ed5bf85c35455aa3` | export driver |
| `USBD.SYS` | 5.0.2195.6658 | 20688 | `45ee7c3d552e31bd21512e7c1d0190512492a8adc9ee67b4a84d4a5d8eeb8927` | export driver |

**XP SP3**, from `Win XP Pro SP3 OEM original.iso` (SHA-256 `47e08ec0d987783411efe47dc3582824e4abd5b0931059d34c2f644bb4144f98`):

| File | Version | Size | SHA-256 | Role |
|---|---|---|---|---|
| `NTOSKRNL.EXE` | 5.1.2600.5512 | 2188928 | `6005a1a1db35481612ef76856a609954990f058bfc42dfa7b0d43402bf3f3dcf` | kernel, uniprocessor |
| `HAL.DLL` | 5.1.2600.5512 | 105344 | `77263ad2c7b56ca964f6055a21a303bf7f031794a8ab27d251d9d2888fe5cfba` | HAL, standard PC |
| `NTKRNLMP.EXE` | 5.1.2600.5512 | 2145280 | `f086434f85441b9c0245d9f17e2d41718fac810310e244839436554e852a70b8` | kernel, multiprocessor |
| `HALAACPI.DLL` | 5.1.2600.5512 | 131840 | `feba3100fedbd5197c0a67512ff11153c21adad356092bf8b8e197e66152bfcb` | HAL, other |
| `HALACPI.DLL` | 5.1.2600.5512 | 81152 | `a42d3849073b8c17b06122fbbcd91c9c81bda086bb60b7965a79de3a0896ed39` | HAL, other |
| `HALAPIC.DLL` | 5.1.2600.5512 | 150528 | `e97ee5347f46842e3bbb7f662fcb0ef9e799eccfa72633c0f73c323e1364cd20` | HAL, other |
| `HALMACPI.DLL` | 5.1.2600.5512 | 134400 | `034f6e289d979189553f44b7cf92e4f5c7a761248d50e22c9dcde8313654b279` | HAL, other |
| `HALMPS.DLL` | 5.1.2600.5512 | 152576 | `e5a6b1fcd1a82161e4c9915ce2489112dacce985dbb3bd20b934ce253f7db143` | HAL, other |
| `HALSP.DLL` | 5.1.2600.5512 | 77696 | `979ad1195127da404ca446ead73bb3d571e7711aad61c328733005eff1aae767` | HAL, other |
| `NDIS.SYS` | 5.1.2600.5512 | 182656 | `fe0dcb728471465b39a42a7511f4133021fba5df88f88bcb5fe2ff34cfd713f9` | export driver |
| `SCSIPORT.SYS` | 5.1.2600.5512 | 96384 | `6c19806c00ce1178044845c1dd02562ff2fa0552aaa284115d7f151676ba52fc` | export driver |
| `USBD.SYS` | 5.1.2600.0 | 4736 | `efca2cfffb8467bac63f5174f125feeffa1f29491285c5bf99b3a2b2a6a25934` | export driver |
<!-- end generated: sources -->

The driver kit headers ([layout-differences.md](layout-differences.md)):

| Kit | Image | Image SHA-256 | Header | Size | SHA-256 |
|---|---|---|---|---|---|
| NT 3.1 DDK | `winnt31-sdk-ddk-msdn.iso` | `f9ffdd7854302d44170be17b8bf7b185fa9d3327a44225dbdab981b282a50849` | `DDK\INC\NTDDK.H` | 228669 | `c6ef092f9ef1f715a06754479ef4387ac4f41c6db33247c1a7e6f4c80972ee37` |
| | | | `DDK\INC\NTDEF.H` | 29742 | `311d1e35e3204b3fc4261f9a065d17b088735ba16c78415e68900007cacb5b65` |
| NT 3.51 DDK | `winnt351-ddk-3.51.1057.1.iso` | `e7d1e90526cc431ab2dddbf8f211a2c9a2d7f9c1900d74e46cf842ed9981b530` | `DDK\INC\NTDDK.H` | 331322 | `a855b00180ab8e5c75cefdb0130f9f7dcc20a9dc4327f7318ff9036540b7bede` |
| | | | `DDK\INC\NTDEF.H` | 28343 | `4d5e25d6eab37a1ff1de8862bf4a1bf7df77adf0f0a7b535acdfef35199b3109` |
| NT 4.0 DDK | `winnt40-ddk-4.00.1381.iso` | `1a4cf124c834c0138da13e19b98838abe50f59079219d6c55f9371cdd2d7ee17` | `ddk\inc\NTDDK.H` | 382444 | `b05518d5d2009dccebe4b5523cba342687c1e8f6d6cdd4f78fe4a42ed816b799` |
| | | | `ddk\inc\NTDEF.H` | 33434 | `9d2d3bf2bf62c52c6fbc5d94d20d2dafb28d8b878d268330df57ddf6063afda6` |
| | | | `win9x\usb\ntddk\inc\wdm.h` | 318258 | `158f990162b57895b02c0176aaf0e6401d528cc8aa8f76f0761d8fb7b3ef9d56` |
| | | | `win9x\usb\ntddk\inc\ntpoapi.h` | 3947 | `7efdb5b805c6b66e5d7b7ec682bbdf4ead5fa126fe224b01f5052534e59ada5e` |
| Windows 98 SE DDK, its installer read as an archive | `win98se_ddk.exe` | `08318354cbac0b17d2e976a70b901ceb336947e76e4af8c869efdc6327a6a5dc` | `inc\win98\wdm.h` (member `INC_WIN98_WDM.H` of `INCS_DDK.CAB`) | 276938 | `f6f768f802190b32066cb55acd1483aadcc498e5c7d9f2f03fc932f1bae28703` |
| | | | `inc\win98\ntdef.h` (member `INC_WIN98_NTDEF.H`) | 41755 | `c6bd8bacc870f741d0bdf1390dad10a49e1f84f0332551c4fe9d3e2b38ae0a29` |
| Windows 2000 DDK (build 2195), as installed | none | | `inc\wdm.h` | 297244 | `abd023148d741609f266f7f15f8fdb855ac54c9a17b62e9cda8a893d9f739e85` |
| | | | `inc\ntdef.h` | 46995 | `132ce29f4250bc1f3e02b985ea9e0032a84753d004f247f33d6fcee2afbcac60` |

## Class framework and USB files

Task 14.1's second part and facts F3 and F5, as far as file presence answers them: each file of the Windows 9x systems read, by its version resource where it carries one; "present": in the CAB set's listing but not extracted (an INF); "absent": in no CAB of the set (and, for the supplement column, not in the supplement either). Size and SHA-256 of every copy are in [frameworks.csv](frameworks.csv). What each framework exports is in "What the class frameworks export", below.

<!-- generated: frameworks -->
| File | 95 RTM | 95 OSR2 | 95 + USB supplement | 95 OSR2.5 | 98 FE | 98 SE | ME |
|---|---|---|---|---|---|---|---|
| `ntkern.vxd` | absent | absent | 4.3.0.1212 | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.0.3000 |
| `usbd.sys` | absent | absent | 4.3.0.1214 | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `usbhub.sys` | absent | absent | 4.3.0.1214 | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `uhcd.sys` | absent | absent | 4.3.0.1214 | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `openhci.sys` | absent | absent | 4.3.0.1214 | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `usbccgp.sys` | absent | absent | absent | absent | absent | absent | 4.90.3000.0 |
| `usbstor.sys` | absent | absent | absent | absent | absent | absent | 4.90.3000.0 |
| `usbstor.inf` | absent | absent | absent | absent | absent | absent | present |
| `usbntmap.sys` | absent | absent | absent | absent | absent | absent | 4.90.0.3000 |
| `usbmphlp.pdr` | absent | absent | absent | absent | absent | absent | 4.90.0.3000 |
| `hidclass.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `hidparse.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `hidusb.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `ks.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `portcls.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `stream.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `usbcamd.sys` | absent | absent | 4.3.0.1212 | absent | 4.10.0.1998 | 4.10.0.1998 | 4.10.0.1998 |
| `usbaudio.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `wdmaud.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.0.3000 |
| `sysaudio.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.2222 | 4.90.3000.0 |
| `ccport.sys` | absent | absent | absent | absent | absent | 4.10.0.2222 | 4.90.0.3000 |
| `usbprint.sys` | absent | absent | absent | absent | absent | absent | 4.90.3000.0 |
| `usbscan.sys` | absent | absent | absent | absent | 4.10.0.1998 | 4.10.0.1998 | 4.90.3000.0 |
| `usbser.sys` | absent | absent | absent | absent | absent | 4.10.0.2222 | 4.90.0.3000 |
| `usb.inf` | absent | absent | present | absent | present | present | present |
| `ndis.vxd` | 4.0.0.950 | 4.0.0.1111 | 4.0.0.1111 | 4.0.0.1111 | 4.10.0.1998 | 4.10.0.2222 | 4.90.0.3000 |
| `ndis.sys` | absent | absent | absent | absent | absent | absent | absent |
| `ntmap.sys` | absent | absent | absent | absent | absent | 4.10.0.2222 | 4.90.0.3000 |
| `scsiport.pdr` | 4.0.0.950 | 4.0.0.1111 | 4.0.0.1111 | 4.0.0.1111 | 4.10.0.1998 | 4.10.0.2222 | 4.90.0.3000 |
| `pci.vxd` | 4.0.0.950 | 4.0.0.1111 | 4.0.0.1111 | 4.0.0.1111 | 4.10.0.1998 | 4.10.0.2222 | 4.90.0.3000 |
<!-- end generated: frameworks -->

## What the class frameworks export

Task 14.1's remainder that files answer: what the class framework files of Windows 98 SE export, what WINUSB 1.4's export lists say, and the import tables of a sample of drivers. Each row of the CSV files carries the source file name, its version and its size. The SHA-256 of each Windows 98 SE file that is also in [frameworks.csv](frameworks.csv) is there; the other files of the sample are named by version and size in the rows. Only names and ordinals are tracked; no Windows binary is. The files are those of the 98 SE CAB set, read as data with `scripts/gap/pe.py`; the NT kernels are the files of "Sources".

**Windows 98 SE exports** ([framework-exports.csv](framework-exports.csv): file, version, size, ordinal, name, forwarder; 326 rows). Every export of these files has a name; none is a forwarder.

| File | Version | Size | Exports | Imported by (of the sample below) |
|---|---|---|---|---|
| `hidclass.sys` | 4.10.0.2222 | 23520 | 1 (`HidRegisterMinidriver`) | `hidusb.sys` |
| `hidparse.sys` | 4.10.0.2222 | 44368 | 30 | `hidclass.sys` (4 names) |
| `ks.sys` | 4.10.0.2222 | 98432 | 186 | `portcls.sys`, `stream.sys`, `wdmaud.sys`, `sysaudio.sys`, `kmixer.sys`, `swmidi.sys`, `swenum.sys`, `mspclock.sys`, `mskssrv.sys`, `redbook.sys` |
| `portcls.sys` | 4.10.0.2222 | 165424 | 48 | none of the sample |
| `stream.sys` | 4.10.0.2222 | 39776 | 20 | `usbcamd.sys`, `usbaudio.sys`, `usbintel.sys` |
| `usbcamd.sys` | 4.10.0.1998 | 12944 | 6 | `usbintel.sys` |
| `usbd.sys` | 4.10.0.2222 | 18912 | 30 | `hidusb.sys`, `usbcamd.sys`, `usbhub.sys`, `uhcd.sys`, `openhci.sys`, `usbaudio.sys`, `usbscan.sys`, `usbser.sys`, `usbloop.sys` |
| `wmilib.sys` | 4.10.0.2222 | 3600 | 3 | `usbhub.sys` |
| `ccport.sys` | 4.10.0.2222 | 31680 | 1 | none of the sample |
| `redbook.sys` | 4.10.0.2222 | 5664 | 1 (`_RedbookRegister@4`) | none of the sample |

The other files of the sample export nothing: each has no export table, rechecked file by file. `ndis.sys` is not on Windows 9x. `ks.sys` exports 186 names where WINUSB 1.4's Windows 2000 list has 213, and `usbd.sys` 30 where it has 33 (below).

**The first edition's, Windows ME's, Windows 2000's and Windows XP's exports** ([framework-exports-systems.csv](framework-exports-systems.csv): system, file, version, size, SHA-256, source, ordinal, name, forwarder; 2816 rows), made by `scripts/gap/frameworkexports.py` from the images `extract.py` names, as data, nothing run. For Windows 98 first edition and ME the files are those of the CAB set; for Windows 2000 (first release and the images with Service Pack 1, 3 and 4 integrated) and Windows XP (first release and with Service Pack 3 integrated) they are the files of `I386\`, and where `I386\` has none, those of the driver cache's cabinets in the order `I386\DRVINDEX.INF` gives, the service pack's cabinet before `DRIVER.CAB`, each taken only where its section of `DRVINDEX.INF` lists the file (the source column). The 2000 SP1, SP3 and XP rows are in the CSV and in `testing/gap-framework-exports-systems.md`; the table below keeps the first release and SP4. The script read again the 98 SE files and gave the 326 rows of [framework-exports.csv](framework-exports.csv) exactly (name, ordinal and file, no difference either way). Every export of these files has a name; none is a forwarder. Names against Windows 98 SE's table of the same file ("not in SE" is a name the system exports and 98 SE does not; "only in SE" the reverse):

| File | 98 FE | ME | 2000 | 2000 SP4 |
|---|---|---|---|---|
| `hidclass.sys` | 4.10.0.1998, 1 name, same as SE | 4.90.3000.0, 1, same | 5.0.2163.1, 1, same | 5.0.2195.6655, 1, same |
| `hidparse.sys` | 4.10.0.1998, 26 names, 4 only in SE | 4.90.3000.0, 30, same | 5.0.2134.1, 30, same | 5.0.2195.6702, 30, same |
| `ks.sys` | 4.10.0.1998, 101, 4 not in SE, 89 only in SE | 4.90.3000.0, 215, 57 not in SE, 28 only in SE | 5.0.2189.1, 213, 53 not in SE, 26 only in SE | 5.0.2195.6655 (`SP4.CAB`), 213, same names as 2000 |
| `portcls.sys` | 4.10.0.1998, 39, 9 only in SE | 4.90.3000.0, 57, 10 not in SE, 1 only in SE | 5.0.2174.1, 50, 3 not in SE, 1 only in SE | 5.0.2195.6655 (`SP4.CAB`), 50, same names as 2000 |
| `stream.sys` | 4.10.0.1998, 19, 1 only in SE | 4.90.3000.0, 22, 2 not in SE | 5.0.2169.1, 20, same | 5.0.2195.6663 (`SP4.CAB`), 20, same names as 2000 |
| `usbcamd.sys` | 4.10.0.1998, 6, same | 4.10.0.1998, 6, same | 5.0.2135.1, 8, 2 not in SE | the same file as 2000 |
| `usbd.sys` | 4.10.0.1998, 29, 5 not in SE, 6 only in SE | 4.90.3000.0, 33, 4 not in SE, 1 only in SE | 5.0.2147.1, 33, 4 not in SE, 1 only in SE | 5.0.2195.6658, 33, same names as 2000 |
| `wmilib.sys` | not on the image | 4.90.0.3000, 3, same | 5.0.2134.1, 3, same | the same file as 2000 |
| `ccport.sys` | not on the image | 4.90.0.3000, 23 names, 23 not in SE, 1 only in SE | not on the image | not on the image |
| `redbook.sys` | 4.10.0.1998, 1, same | 4.90.0.3000, 1, same | present, no export table | present, no export table |

"The same file as 2000" has the same SHA-256 in the CSV. "Not on the image" is not in the CAB set (98 FE, ME) or in neither `I386\` nor a cabinet `DRVINDEX.INF` lists it in (2000). The SP4 column's `ks.sys`, `portcls.sys` and `stream.sys` were first read from `DRIVER.CAB`, the first release's copies; `DRVINDEX.INF` lists them in `SP4.CAB`, from which they are read now. The first edition's `ks.sys` exports 101 names where Second Edition's exports 186, and its `portcls.sys` 39 where Second Edition's 48: a client written for Second Edition's frameworks may import names the first edition's lack (inferred from the counts, not tried with a client; task 14.1's "differences a supplied call cannot fix" for the class frameworks). Windows 2000's four files that WINUSB 1.4 lists (`hidclass.sys`, `ks.sys`, `portcls.sys`, `usbd.sys`) export exactly the names of its lists in [usbnt-w2k-lists.csv](usbnt-w2k-lists.csv) (1, 213, 50 and 33; no name on one side only), on all four Windows 2000 images. The whole list read twice, with the same CSV; the 98 SE rows were the validation.

**Imports of a sample** ([framework-imports.csv](framework-imports.csv): file, version, size, module, name; 1299 rows). The sample is 27 drivers of 98 SE: the USB stack (`usbd.sys`, `usbhub.sys`, `uhcd.sys`, `openhci.sys`), the HID drivers, the kernel streaming and port class drivers and their clients, the USB class drivers, `usbcamd.sys` with its two clients `usbintel.sys` and `usbloop.sys`, `ccport.sys`, `ntmap.sys`, `redbook.sys` and some kernel streaming filters. Every import resolves: each name imported from `ntoskrnl.exe` or `hal.dll` is registered by 98 SE's `NTKERN.VXD` (wdm9x.csv), and each name imported from another driver of the sample is in that driver's export table above. Per driver, the number of names imported from each module:

| Driver | Imports from |
|---|---|
| `hidclass.sys` | `ntoskrnl.exe` 44, `hal.dll` 4, `hidparse.sys` 4 |
| `hidparse.sys` | `ntoskrnl.exe` 4 |
| `hidusb.sys` | `ntoskrnl.exe` 18, `hal.dll` 2, `usbd.sys` 2, `hidclass.sys` 1 |
| `ks.sys` | `ntoskrnl.exe` 104, `hal.dll` 8 |
| `portcls.sys` | `ntoskrnl.exe` 79, `hal.dll` 9, `ks.sys` 46 |
| `stream.sys` | `ntoskrnl.exe` 80, `hal.dll` 4, `ks.sys` 31 |
| `usbcamd.sys` | `ntoskrnl.exe` 24, `hal.dll` 3, `usbd.sys` 2, `stream.sys` 4 |
| `usbd.sys` | `ntoskrnl.exe` 45, `hal.dll` 2 |
| `usbhub.sys` | `ntoskrnl.exe` 55, `hal.dll` 4, `usbd.sys` 12, `wmilib.sys` 3 |
| `uhcd.sys` | `ntoskrnl.exe` 41, `hal.dll` 11, `usbd.sys` 8 |
| `openhci.sys` | `ntoskrnl.exe` 40, `hal.dll` 5, `usbd.sys` 8 |
| `wmilib.sys` | `ntoskrnl.exe` 5 |
| `usbaudio.sys` | `ntoskrnl.exe` 25, `hal.dll` 3, `usbd.sys` 3, `stream.sys` 4 |
| `wdmaud.sys` | `ntoskrnl.exe` 57, `hal.dll` 3, `ks.sys` 3 |
| `sysaudio.sys` | `ntoskrnl.exe` 43, `hal.dll` 2, `ks.sys` 32 |
| `ccport.sys` | `ntoskrnl.exe` 30, `hal.dll` 2 |
| `usbscan.sys` | `ntoskrnl.exe` 28, `usbd.sys` 2 |
| `usbser.sys` | `ntoskrnl.exe` 51, `hal.dll` 3, `usbd.sys` 2 |
| `ntmap.sys` | `ntoskrnl.exe` 21, `hal.dll` 3 |
| `swenum.sys` | `ntoskrnl.exe` 6, `ks.sys` 8 |
| `mspclock.sys` | `ntoskrnl.exe` 9, `ks.sys` 27 |
| `mskssrv.sys` | `ntoskrnl.exe` 17, `ks.sys` 14 |
| `kmixer.sys` | `ntoskrnl.exe` 41, `hal.dll` 3, `ks.sys` 34 |
| `swmidi.sys` | `ntoskrnl.exe` 32, `hal.dll` 1, `ks.sys` 18 |
| `redbook.sys` | `ntoskrnl.exe` 19, `ks.sys` 2 |
| `usbintel.sys` | `ntoskrnl.exe` 8, `stream.sys` 1, `usbcamd.sys` 5 |
| `usbloop.sys` | `ntoskrnl.exe` 22, `usbd.sys` 3 |

`ndiswmi.sys` (5.0.1755.1, 16480 bytes) has no import table and is not in the CSV, and `ndishlp.sys` is not a PE file and is not read.

**WINUSB 1.4's export lists** ([usbnt-exports.csv](usbnt-exports.csv), [usbnt-w2k-lists.csv](usbnt-w2k-lists.csv)). Read from WINUSB 1.4 (its NT line, as it stood at 1.3) snapshot files `build/<system>/ntoskrnl.exp` and `hal.exp` (one name per line), from a local snapshot copy, read only. Names and sizes in bytes:

| System list | `ntoskrnl.exp` names | Size | `hal.exp` names | Size |
|---|---|---|---|---|
| NT 3.1 RTM | 618 | 13220 | 69 | 1465 |
| NT 3.1 SP3 | 618 | 13220 | 69 | 1465 |
| NT 3.5 | 751 | 15895 | 86 | 1824 |
| NT 3.51 | 858 | 18345 | 86 | 1822 |
| NT 4.0 | 1016 | 21640 | 90 | 1933 |

[usbnt-exports.csv](usbnt-exports.csv) has one row per name found in any list or any kernel (1122 rows), with a yes or no for each of the five lists and each of the four kernels of "Sources": NT 3.1 `NTOSKRNL.EXE` 3.10.5098.1, 788964 bytes, 618 names; NT 3.5 3.50.800.1, 752944, 751; NT 3.51 3.51.1025.1, 804864, 854; NT 4.0 SP1 4.0.1381.1, 868288, 1011; and `HAL.DLL` with 69, 86, 86 and 90 names. Checked against the kernels themselves:

- The NT 3.1 RTM and NT 3.5 `ntoskrnl.exp` lists and all four `hal.exp` lists match their kernels name for name.
- The NT 3.51 list has 4 names the NT 3.51 kernel of the install image does not export: `RtlIsNameLegalDOS8Dot3`, `SeMarkLogonSessionForTerminationNotification`, `SeRegisterLogonSessionTerminatedRoutine` and `SeUnregisterLogonSessionTerminatedRoutine`.
- The NT 4.0 list has 5 names the NT 4.0 SP1 kernel does not export: `ExAllocatePoolWithTagPriority`, `MmHighestUserAddress`, `MmMapLockedPagesSpecifyCache`, `MmSystemRangeStart` and `MmUserProbeAddress`.
- No kernel of the images has a name its list lacks. 605 `ntoskrnl.exe` names and all 69 NT 3.1 `hal.dll` names are in all five lists and all four kernels. The NT 3.1 SP3 list is held against no kernel of its own.

[usbnt-w2k-lists.csv](usbnt-w2k-lists.csv) holds WINUSB 1.4's Windows 2000 lists for four framework files (`build/w2k/<file>.exp`), each name set against the 98 SE export table of the same file: `hidclass.exp` 1 name (23 bytes; 1 exported by 98 SE), `ks.exp` 213 (5550 bytes; 160 exported by 98 SE, 53 not), `portcls.exp` 50 (1196 bytes; 47 and 3), `usbd.exp` 33 (848 bytes; 29 and 4). A name 98 SE does not export is not available to a driver that must load there.

## Earlier reads a silent failure could have changed

Before the checks above, `extract.py` ignored the result of the 7-Zip calls of its Windows 9x loop (extracting and listing each CAB) and printed such a system as extracted whatever they returned. So the tables of 95 OSR2, 98 SE and ME depended on calls whose failure would have gone unseen. All three were read again with the checks: every count and every table is as before (names registered under `ntoskrnl.exe`, `hal.dll` and `ndis.sys`, and LE modules scanned: 95 OSR2 23, 13, 220 and 220 modules; 98 SE 400, 39, 277 and 283 modules, with 28 files of its CAB set whose name contains `usb`; ME 406, 39, 272 and 226 modules, with 30). One file failed the new check: ME's `win9x\CATALOG.CAB` is not a cabinet (it starts with the bytes `30831f08`, DER-encoded data, not `MSCF`); the old loop skipped it without saying so. It holds no file of the CAB set, so no ME result changes; "Sources" now names it. The NT images and the driver kits were extracted with checks before, and were read again with these unchanged.

## Not yet read

- **Windows 98 first edition in a running system:** the first-edition column is read from the files of `win98fe-retail.iso`, as the others are. That its `NDIS.VXD` and `NTKERN.VXD` behave as their tables say, and the NDIS level its NDIS reports, are not read: task 14.4 asks for a first-edition guest reading, which is still to do.
- **The supplement as installed:** the "95 + USB supplement" column applies the supplement's own INF placement to OSR2's CAB set (method, item 5); no system with the supplement installed was read, and OSR 2.1 install media (a CD or OEM preinstallation carrying the supplement already) are not among the maintainers' media.
- **Windows 2000 before SP4:** the first-release image (`win2k-pro-5.00.2195.1-retail-en.iso`) is a column; the SP1 and SP3 images were read only for their EHCI files (`facts.md`, F2; `scripts/gap/ehci.py`). No Service Pack 2 image is held.
- **The NT 3.5 DDK:** not on the maintainers' media, so NT 3.5 has no layout column.
- **Later service packs** of NT 3.51 and 4.0 (only the files of the images above), and for 2000 and XP only the files in `I386\` of each image, not the copies in `DRIVER.CAB` or the service pack CAB (except the class framework files of the first release and of the image with Service Pack 4 integrated, which `frameworkexports.py` reads from `I386\` and then `DRIVER.CAB`).
- **The multiprocessor and other HALs of NT** count only as notes: a call counts as present by `NTOSKRNL.EXE` and `HAL.DLL`.
- **WINUSB 1.4's export lists** are read ("What the class frameworks export"), but only the lists of WINUSB 1.4 (its NT line, as it stood at 1.3) snapshot. Its NT 3.1 SP3 list is byte-identical to its RTM list, and no NT 3.1 SP3 kernel is held to check it against. The NT tables of this analysis still come from the kernels themselves.
- **Behaviour:** these tables say whether a name resolves, not what the call does there. The layouts are read from the kits' headers, not from the running kernels.
- **What each class framework exports** is read for Windows 98 SE, the first edition, ME, Windows 2000 (first release and with Service Pack 1, 3 and 4) and Windows XP (first release and with Service Pack 3; framework-exports-systems.csv). Not read: Windows Vista's and later systems' framework files. No `ndis.sys` exists on Windows 9x (see below), so no NDIS export table of 9x is read from a file; the names `NDIS.VXD` registers under that name are counted in "Also read". The `usbcamd.sys` of 98 SE is the 4.10.0.1998 copy, as in the first edition. The Windows 2000 files `hidclass.sys`, `ks.sys`, `portcls.sys` and `usbd.sys` are read from the Windows 2000 images too, and agree with WINUSB 1.4's lists.
- **Left to the other tasks:** streams (14.2), the facts of `docs/architecture.md` (14.3), NDIS levels reported by running systems (14.4), and Windows 3.x's services, read against the Windows 3.1 DDK (23.2, as rewritten under roadmap question 82).

## Also read

Counts of names registered or exported to PE drivers by each system's NDIS and SCSI port, as found while reading the files above (task 14.4 takes NDIS further). On Windows 95, 98 and ME these are the tables `NDIS.VXD` registers as `NDIS.SYS` and `SCSIPORT.PDR` registers as `SCSIPORT.SYS`; on NT, the export tables of `NDIS.SYS` and `SCSIPORT.SYS`. `NDIS.VXD` of 98 SE also registers 4 names as `TCPIP.SYS` and that of 98 first edition 2, and `PCI.VXD` of both editions of 98 and of ME registers 8 as `PCI.DLL`. Windows 9x carries NDIS as `NDIS.VXD` only: no CAB set read holds an `ndis.sys` ("Class framework and USB files").

<!-- generated: also -->
| System | NDIS file | Version | Named exports to PE drivers | SCSI port names |
|---|---|---|---|---|
| NT 3.1 | `NDIS.SYS` | 3.10.497.1 | 97 | 43 |
| NT 3.5 | `NDIS.SYS` | 3.50.800.1 | 162 | 45 |
| NT 3.51 | `NDIS.SYS` | 3.51.1037.1 | 167 | 45 |
| NT 4.0 SP1 | `NDIS.SYS` | 4.0.1371.1 | 256 | 45 |
| 95 RTM | `ndis.vxd` | 4.0.0.950 | 188 | 37 |
| 95 OSR2 | `ndis.vxd` | 4.0.0.1111 | 220 | 45 |
| 95 + USB supplement | `ndis.vxd` | 4.0.0.1111 | 220 | 45 |
| 95 OSR2.5 | `ndis.vxd` | 4.0.0.1111 | 220 | 45 |
| 98 FE | `ndis.vxd` | 4.10.0.1998 | 261 | 45 |
| 98 SE | `ndis.vxd` | 4.10.0.2222 | 277 | 45 |
| ME | `ndis.vxd` | 4.90.0.3000 | 272 | 45 |
| 2000 | `NDIS.SYS` | 5.0.2167.1 | 310 | 45 |
| 2000 SP4 | `NDIS.SYS` | 5.0.2195.6655 | 312 | 45 |
| XP SP3 | `NDIS.SYS` | 5.1.2600.5512 | 276 | 48 |
<!-- end generated: also -->
