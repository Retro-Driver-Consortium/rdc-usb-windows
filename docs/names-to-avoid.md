# Names to avoid

The collision check of the output-file prefix `rdcu` (task 0.9 of `roadmap.md`; "Decided for every RDC repository", "The prefix `rdcu`: collision check"). The maintainers keep the prefix after the check found `RDCU.EXE` (maintainers: "Keep rdcu"), with no output of this project named as a file the check finds. This file keeps the list of names an output of this project must not take, and records what was read to find them and what is still to be read.

## The names to avoid

No output of this project is named as any of these files:

| Name | Where it was found |
|---|---|
| `RDCU.EXE` | "Remote Computer Description Updater", a program of another author, version 1.4.0.0, found by the web search recorded in `roadmap.md` ("The prefix `rdcu`: collision check") |

No file on the install media read below, and no file in the driver packs read below, has a name beginning with `rdcu`.

Names beginning with `rdc` found as context. They do not begin with `rdcu`, so no `rdcu` name can equal them; they are recorded so that the wider prefix's names are known:

| Name | Where it was found |
|---|---|
| `RDCHOST.DLL` (compressed as `RDCHOST.DL_`) | Windows XP SP3 x86 (`I386`) and Windows XP x64 SP2 (`AMD64`), on the image and in `TXTSETUP.SIF`, `LAYOUT.INF` and `DOSNET.INF`; the same on the four further Windows XP images in the table of further images below |
| `RDCAMERADRIVER.DLL`, `RDCAMERADRIVER.INF`, `RDCAMERADRIVER.INF_LOC`, `RDCAMERAMEDIASOURCE.DLL` | Windows 10 22H2 x86 and x64, and Windows 11 build 26300 x64, in `install.wim` (the driver store, `Windows\INF` and `WinSxS`) |
| `RDCPCI5.SYS` | RDC Semiconductor's Windows 98 driver for its R6040 Ethernet controller, found by the web search recorded in `roadmap.md` |

## What was read

### Install media

The maintainers' media, one image per system this project targets. Each image was read with `scripts/names/scan_names.py` (its method is in `scripts/names/README.md`): the image listed with 7-Zip; its cabinets (the Windows 9x cabinet sets, `DRIVER.CAB` and `SP*.CAB`), `install.wim` and `boot.wim`, the single-file compressed files (`FILE.EX_`, resolved to their expanded names from their own headers) and the setup lists (`TXTSETUP.SIF`, `LAYOUT.INF`, `DOSNET.INF`) extracted to a work directory outside the repository and read in turn; a WIM is listed with all of its editions. Every name was compared with the prefixes `rdcu` and `rdc`, case-insensitive.

"Names read" is the number of distinct entries read (a file name in one place on the image, in one edition of a WIM, in one cabinet set, or in one setup list); "distinct" is the number of different names among them. "Not opened" counts the containers on the image that were not opened; their own names were read, the names inside them were not.

| System | Image | SHA-256 | Names read | Distinct | `rdcu` hits | `rdc` hits | Not opened |
|---|---|---|---|---|---|---|---|
| Windows 3.1 DDK | `ddk/win31-ddk.iso` | `1d8ee1917880c6ea5ea7f77e8075dfa864fe0872abb0d0cde45b0e9d00e5e523` | 16255 | 7024 | none | none | none |
| Windows 95, first release, OEM | `win9x/win95-rtm-oem.iso` | `4cf4dc217b52338482d4a50997ac107abe63156bfe00bc65998124d265bcbace` | 3397 | 3030 | none | none | none |
| Windows 95 OSR2 | `win9x/win95-osr2-4.00.1111.iso` | `b4f39760e99b1f53d8de40bc1485463b91684a17265d89366fc5227cc1d99900` | 7536 | 4182 | none | none | ZIP 10 |
| Windows 95 OSR 2.1 USB supplement | `win9x/win95-osr2.1-usbsupp.exe` | `5da31d0b26a0fb73cacaaa14a3cef0e828b3110b1c67f7a447081c0237370e8d` | 2 | 2 | none | none | none |
| The same, its inner `WDMUSB.EXE`, read as an image of its own | `WDMUSB.EXE` (extracted from the row above) | `337ed3f061277285dd6ce9fb3dc3f3ba15c8ff832191db12fc7a59f1cc6bb80c` | 30 | 30 | none | none | none |
| Windows 95 OSR 2.5 | `win9x/win95-osr2.5-4.03.1216-en.iso` | `493212b2a3cd391269e55a8fde5ee0a35e29ddece4b5910ec49df69ab62f5e26` | 10019 | 8725 | none | none | ZIP 10 |
| Windows 98 first edition, retail | `win9x/win98fe-retail.iso` | `d8cc13d94cc749bb2ea55df9e612c4fa989cc132b9873293f498760c8ddbc69b` | 20116 | 18357 | none | none | cabinets 7-Zip cannot read 6, floppy image 1, ZIP 1 |
| Windows 98 SE | `win9x/win98se-4.10.2222.iso` | `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584` | 15224 | 13994 | none | none | cabinets 7-Zip cannot read 11, floppy images 2, ZIP 1 |
| Windows ME | `win9x/winme-4.90.3000-oem.iso` | `aa7b36e0249e3fe4f100a976a98d2e06f94635cbd6b247610001a4f37ccb67c4` | 8256 | 7960 | none | none | cabinets 7-Zip cannot read 8, floppy image 1 |
| Windows NT 3.1 | `winnt3x-4/winnt31-wks-3.10.511.1.iso` | `ee2a27153c0942b6b82f9b15145f3b7eaa34b331add1d077cc6f8d69b9223c0b` | 5806 | 2909 | none | none | none |
| Windows NT 3.5 | `winnt3x-4/winnt35-wks-3.50.807.iso` | `109d2c28e3d774e01987434b11c622fbf336e01f28eec2eafe40544f166852d1` | 19494 | 3851 | none | none | none |
| Windows NT 3.51 | `winnt3x-4/winnt351-wks-3.51.1057.1-en.iso` | `b9d0e8417c1f502d1de22c249401b593be2a7fe59524b27a624dfa8dedaa099c` | 29936 | 4520 | none | none | ZIP 1 |
| Windows NT 4.0 Workstation SP1 | `winnt3x-4/winnt40-wks-4.00.1381-sp1-en.iso` | `4b397a3d60cab870d0b27c4fe2fe1f2942343cda5494733dfd268ae0d3695f42` | 59403 | 8304 | none | none | floppy image 1 |
| Windows 2000 Professional, first release | `win2k/win2k-pro-5.00.2195.1-retail-en.iso` | `0d901b135b29826e34588e3a9facd33dbed299be38a773fe36c75a13ea2740c1` | 37206 | 17405 | none | none | cabinets 7-Zip cannot read 11, floppy images 5, MSI 3, ZIP 1 |
| Windows 2000 Professional SP1, OEM | `win2k/win2k-pro-sp1-5.00.2195.1620-oem-en.iso` | `eb949ee8f03eb23c311a80e59792cba79c2944d1f74fde4dec2c56f7f5fc20ba` | 37447 | 17630 | none | none | cabinets 7-Zip cannot read 11, floppy images 5, MSI 3, ZIP 1 |
| Windows 2000 Professional SP3, OEM | `win2k/win2k-pro-sp3-oem.iso` | `f6d880e6447933d224061897503055f5a6345ca3507f3b9f4c7ba2f6aa6fc2a5` | 37479 | 17525 | none | none | cabinets 7-Zip cannot read 11, floppy images 5, MSI 3, ZIP 1 |
| Windows 2000 Professional SP4 | `win2k/win2k-pro-sp4.iso` | `e3816f6e80b66ff686ead03eeafffe9daf020a5e4717b8bd4736b7c51733ba22` | 37085 | 17250 | none | none | cabinets 7-Zip cannot read 11, floppy images 5, MSI 3, ZIP 1 |
| Windows XP Professional SP3 x86 | `winxp/winxp-pro-sp3-vl-x86.iso` (read under Microsoft's name `en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`, the same SHA-256) | `fd8c8d42c1581e8767217fe800bfc0d5649c0ad20d754c927d6c763e446d1927` | 55014 | 22821 | none | `RDCHOST.DLL` | floppy image 1, MSI 3 |
| Windows XP Professional x64 SP2 | `winxp/winxp-pro-sp2-vl-x64.iso` | `ace108a116ed33ddbfd6b7e2c5f21bcef9b3ba777ca9a8052730138341a3d67d` | 56235 | 22396 | none | `RDCHOST.DLL` | floppy image 1, MSI 4 |
| Windows Vista SP2 x86 | `winvista-7/winvista-sp2-x86-en.iso` | `9c36fed4255bd05a8506b2da88f9aad73643395e155e609398aacd2b5276289c` | 347846 | 38418 | none | none | MSI 1 |
| Windows Vista SP2 x64 | `winvista-7/winvista-sp2-x64-en.iso` | `edf9f947c5791469fd7d2d40a5dcce663efa754f91847aa1d28ed7f585675b78` | 283914 | 44160 | none | none | MSI 1 |
| Windows 7 Professional SP1 x86 | `winvista-7/win7-pro-sp1-vl-x86-en.iso` | `681b2da019d28284594357f716617ce3d977ff6fc1fa5d426a42b4c83960515c` | 69504 | 31486 | none | none | MSI 1 |
| Windows 7 Professional SP1 x64 | `winvista-7/win7-pro-sp1-vl-x64-en.iso` | `ca475cfd190f28c40984af5e608c83b2a1bd0aef691f9820d68a684aa01bdd2b` | 87278 | 36826 | none | none | MSI 1 |
| Windows 8 x86 | `win8-10/win8-pro-vl-x86-en.iso` | `316e3e56ab1a50360ac9f7d2187ff2cac0e276cb52d0b24d8238679ba6f52475` | 88454 | 38653 | none | none | none |
| Windows 8 x64 | `win8-10/win8-x64.iso` | `f475d6dfd7f234f6bccee4a0e5feee3ad9b166edfa53190564b31ac00aaeafa9` | 166361 | 45545 | none | none | none |
| Windows 8.1 x86 | `win8-10/win81-x86-en.iso` | `a569191631a41a260cd180b0d6b926cd2064235f0ac0e3e4ccc387f440e0827a` | 157812 | 52536 | none | none | none |
| Windows 8.1 x64 | `win8-10/win81-update-x64-en.iso` | `d8333cf427eb3318ff6ab755eb1dd9d433f0e2ae43745312c1cd23e83ca1ce51` | 216668 | 67149 | none | none | none |
| Windows 10 22H2 x86 | `win8-10/win10-22h2-x86-en.iso` | `ac0b7045b6c3a72a4d46daab0944e109a55d9ede3a11b775fdb57c2dd3fca2ef` | 832459 | 46100 | none | `RDCAMERADRIVER.DLL`, `.INF`, `.INF_LOC`, `RDCAMERAMEDIASOURCE.DLL` | none |
| Windows 10 22H2 x64 | `win8-10/win10-22h2-x64-en.iso` | `a6f470ca6d331eb353b815c043e327a347f594f37ff525f17764738fe812852e` | 1107767 | 55611 | none | `RDCAMERADRIVER.DLL`, `.INF`, `.INF_LOC`, `RDCAMERAMEDIASOURCE.DLL` | none |
| Windows Server 2003 SP1 DDK (3790.1830) | `ddk/ws2003sp1-ddk-3790.1830-en.iso` | `7a27263e4c3c89dee113eba75dc9145bf7019b43a2c5e24bc9382dbde79f7f8b` | 9474 | 9455 | none | none | MSI 3 |
| FreeDOS 1.4 Live CD | `dos/freedos-1.4-livecd.iso` | `c48a9dcf4b8e22f44e268a9879745f0bd88c061195ac584e6ef2deb0477f81fb` | 3396 | 2415 | none | none | ZIP 196, floppy images 5 |

**Further images.** Images that are not in the maintainers' naming scheme, read with the same script and the same checks (no read failed, no problem reported), each under the file name it has. They are identified by SHA-256; where an image is a remaster or carries another name for a system read above, the table says only what its own file name and listing show. The Microsoft-named Windows XP SP3 x86 image of the same folder is the row of the table above (the same SHA-256). Windows 11 was read in a run of its own, and the Windows 7 image's read repeated in a second run gave the same counts.

| System | Image | SHA-256 | Names read | Distinct | `rdcu` hits | `rdc` hits | Not opened |
|---|---|---|---|---|---|---|---|
| Windows XP Professional SP3 x86, OEM (volume label `GRTMPOEM_EN`) | `Win XP Pro SP3 OEM original.iso` | `47e08ec0d987783411efe47dc3582824e4abd5b0931059d34c2f644bb4144f98` | 55037 | 22839 | none | `RDCHOST.DLL` | floppy or disk image 1, MSI 3 |
| A Windows XP x64 image, read under its file name | `XPX64U4T.iso` | `ff689013b668ae8e96f83e94c7263b269d1e24c6dc320a39d84a8914c959be25` | 57870 | 23855 | none | `RDCHOST.DLL` | floppy or disk image 2, MSI 4 |
| A Windows XP x86 image, read under its file name | `XPX86U4T.iso` | `5d30a2df80a958a6e5dbec3d45c6321fc55fd097e745840e7427c22ccf4a6511` | 56078 | 23711 | none | `RDCHOST.DLL` | floppy or disk image 2, MSI 3 |
| A Windows XP x86 image, read under its file name | `xp86-xhci.iso` | `4717fabf0133e16e09e625f61331aab92e724f31b3349541c4833c2c17719e88` | 55081 | 22857 | none | `RDCHOST.DLL` | floppy or disk image 2, MSI 3 |
| A small bootable image, read under its file name | `UWI_v030-beta_base.iso` | `9212579ea5c39d5612fc3f7b53130ae46c3e193b106bc2f789f2ec91886c1518` | 412 | 215 | none | none | floppy or disk image 3 |
| A WIM image named for Windows 2000, read under its file name | `2000.WIM` | `091f539d4dc96fe4b8f5707244336d23ffff7e54c1a7ead804938869c616673f` | 70924 | 11624 | none | none | MSI 25, ZIP 7 |
| A disk image named for Windows 98, read under its file name | `win98qi_v1.1.0_ALL_usb.img` | `26abc408023d8fdcadd7fd07193589f0eb88bc224b56e89465bfa5640b32760f` | 1097 | 1045 | none | none | floppy or disk image 1, ZIP 9 |
| An image named for Windows 7, with WIM and ESD editions, read under its file name | `Windows 7 Updated v5 RC1 2020 Debloat.iso` | `099629b220493bbc105e0b0700a7c520a553a96f741cbeabe38fe7f7f0e893b7` | 584950 | 68056 | none | none | none |
| Windows 11 client x64, build 26300 (`install.wim`) | `Windows11_Client_x64_en-us_26300_9457.iso` | `bd4307df32bc8af33b39ccecb1174aeb345386630f89a2b86c7a4e36b55ea650` | 1653946 | 79560 | none | `RDCAMERADRIVER.DLL`, `RDCAMERADRIVER.INF`, `RDCAMERADRIVER.INF_LOC`, `RDCAMERAMEDIASOURCE.DLL` | none |

The Windows XP images' `rdc` hits are `RDCHOST.DLL` (with its compressed `RDCHOST.DL_` and the three setup lists), as on the XP images above; the Windows 11 image's are `RDCameraDriver.dll`, `RDCameraDriver.inf`, `RDCameraDriver.inf_loc` and `RDCameraMediaSource.dll` in the driver store, `Windows\INF` and `WinSxS` of each of its 11 editions, as on Windows 10. None begins with `rdcu`.

The floppy sets, each disk image read as an image of its own (each disk's SHA-256 is in `docs/references/README.md`, "Floppy sets"). "Names read" is summed over the disks of the set:

| System | Folder | Disks | Names read | `rdcu` hits | `rdc` hits | Not opened |
|---|---|---|---|---|---|---|
| Windows 1.04 | `win1-3/win1.04-floppies` | 7 | 179 | none | none | none |
| Windows 2.03 | `win1-3/win2.03-floppies` | 5 | 172 | none | none | none |
| Windows 3.0 | `win1-3/win3.0-floppies` | 7 | 282 | none | none | none |
| Windows 3.1 (3.10.103) | `win1-3/win3.1-3.10.103-floppies` | 6 | 917 | none | none | none |
| Windows 3.11, retail | `win1-3/win3.11-retail-floppies` | 6 | 908 | none | none | none |
| Windows for Workgroups 3.11, OEM | `win1-3/wfw3.11-oem-floppies` | 8 | 1117 | none | none | none |
| MS-DOS 6.22 with the Supplemental Disk | `dos/msdos-6.22-plus-enhanced-tools-floppies` | 4 | 199 | none | none | none |
| FreeDOS 1.4 boot floppy | `dos/freedos-1.4-livecd-extras` (`FD14BOOT.img`) | 1 | 198 | none | none | none |
| Windows 95 OSR2 | `win9x/win95-osr2-4.00.1111-floppies` | 23 (a boot disk and 22) | 2156 | none | none | cabinets 7-Zip cannot read 23 (the setup cabinets, which span the disks) |

**Read to finish task 0.9.** The media of the maintainers' set not read above, read with the same script and the same checks (no read failed; the one container it could not open is in the last row). Each image is identified by SHA-256; the service packs held as loose files, not as an image, are read by listing their file names (every file of the folder, the compressed `FILE.EX_` names read as they stand, which differ from the expanded names only in the last character).

| System | How opened | SHA-256 | Names read | Distinct | `rdcu` hits | `rdc` hits | Not opened |
|---|---|---|---|---|---|---|---|
| Windows XP Professional SP2 x86, the customised image (not original media) | image listed with 7-Zip, its cabinets and setup lists read | `83d0a5e8eb62e919cb821ceb98c41255f49dc90341767ce1166bdbbfa4a033cb` | 56058 | 23701 | none | `RDCHOST.DLL` | floppy or disk images 2, MSI 3 |
| A Windows XP Professional x86 image named for the first release, volume licence (not identified in `docs/references/README.md`; read as found, not shown to be original) | the same | `63763b1e0d3a15b1604ad5fca725d2c53cfecc766ee8272019adcf45663cf863` | 52002 | 21537 | none | `RDCHOST.DLL` | floppy or disk image 1, MSI 3 |
| Windows Server 2003 Standard x64 | the same | `86d26ed95ec1278198076c0b564f3753d549cf8a3dfed41d14f4c2b321d79b48` | 60147 | 25594 | none | `RDCHOST.DLL` | floppy or disk image 1, MSI 4 |
| A Windows 7 Professional SP1 x86 image named as updated (not identified in `docs/references/README.md`; read as found, not shown to be original) | image listed, `install.wim` read with all its editions, cabinets read | `237aa16b19c2a605e6d537b2e874b0354ddf05528f6fa5aeb9827274ee79986a` | 84395 | 39257 | none | none | MSI 1 |
| A Windows 7 Enterprise SP1 x64 image named as updated (not identified in `docs/references/README.md`; read as found, not shown to be original) | the same | `9112d1cfa96a0dbe8d5ffef2246cf236cffe87eb2447468764e9acb30ce6a285` | 109476 | 48231 | none | none | MSI 1 |
| Windows NT 3.1 Workstation, floppy set (22 disks) | each disk read as an image of its own | each disk's SHA-256 is not recorded here | 3479 | not summed | none | none | none |
| Windows NT 3.1 Service Pack 3 | file names of the 9 disk folders listed | none (loose files) | 221 | 207 | none | none | none |
| Windows NT 3.5 Service Pack 3 | file names of the 8 disk folders and the read-me folder listed | none (loose files) | 212 | 200 | none | none | none |
| Windows NT 3.51 Service Pack 5 | file names of the folder listed | none (loose files) | 292 | 291 | none | none | none |
| Windows NT 4.0 Service Pack 3 | self-extractor opened with 7-Zip | `6ea16414a4e0b1e5d769ffec108d193b1890e8ab1639fd6c36211ebd6501090d` | 656 | 656 | none | none | none |
| Windows NT 4.0 Service Pack 6a | self-extractor opened with 7-Zip, its cabinets read | `d0e104b49cc451975a38c11b70bd6c9495c4ebe6a321f4b30ac0a579b5bad9cf` | 1178 | 1176 | none | none | none |
| Windows NT 4.0 USB support patch | self-extractor opened with 7-Zip | `ff70d0ce87ae963a40de99b438f5bddde2579d6ac974f150f056b1acf114752a` | 10 | 10 | none | none | 2 InstallShield cabinets 7-Zip cannot read |

The development kits on the same media were read too, since a driver's name could be taken from a kit's samples or libraries: Windows NT 3.1 Win32 SDK and DDK (MSDN) 14938 names (8181 distinct), Windows NT 3.51 DDK 5298 (3221), Windows NT 4.0 DDK 6836 (3987), Windows Driver Kit 7.1 12416 (12414; MSI 129 not opened); none has a name beginning `rdcu` or `rdc`.

The Windows NT 3.1 floppy set is the same system as the NT 3.1 CD read above. The exact collision check of the project's own output names (each `RDCU*` file name the repository's sources, installers and test records use, among them `rdcuxhci.sys`, `rdcuehci.sys`, `rdcuwdm.sys`, `RDCUSCR.EXE`, `RDCUINST.EXE`, `RDCUTR32.EXE`, `rdcupfw.sys`, and the upgrade's `RDCUFIN.EXE`, `RDCUFN64.EXE` and boot marker `RDCUUPG.BOT`, design record 0056) against the names found: no name found on any medium read begins with `rdcu`, so none equals a project name, and none is `RDCU.EXE`, the one name to avoid, which no project name equals.

**Read again with checks.** The first reading of 21 of the images above (the Windows 3.1 DDK, Windows 95 OSR2, 98 SE, ME, NT 3.1 to 4.0, 2000 SP4, and XP to 10) used a version of `scan_names.py` that ignored 7-Zip's exit code when listing and the result of its extraction, so a failed read could have passed as a read that found no name. The script now stops an image whose listing or extraction fails and reports it as not read (`scripts/names/README.md`). All 21 were read again with the checks: every count and every hit is as in the table, and none failed. The containers each counts as not opened are the ones it counted before.

Notes on the images:

- Windows 3.x: the Windows 3.0, 3.1, 3.11 and Windows for Workgroups 3.11 floppy sets above are the system's own install media. The Windows 3.1 DDK (`ddk/win31-ddk.iso`) is a development kit, not the system's files.
- Windows 95 OSR2 floppies: each disk lists its files, but its setup cabinet continues across the disks, and 7-Zip lists none of the 23 cabinets read disk by disk; the names inside them were read from the OSR2 CD's CAB set instead (its row above), which is not shown to be the same set.
- The OSR 2.1 USB supplement: `USBSUPP.EXE` holds two files, `WDMUSB.EXE` and `DETROIT.EXE`; `WDMUSB.EXE` was extracted and read as an image of its own (its 30 files). The same `usbsupp.exe` (same SHA-256) is on the OSR 2.5 CD, `other\updates\usb`, with `usbupd2.exe` and `oemusb.exe` beside it, which the OSR 2.5 row lists by name but does not open (an executable inside an image is not opened).
- Windows 98 first edition: the 6 cabinets 7-Zip cannot read are InstallShield cabinets of a demo under `cdsample\demos`.
- Windows ME: one of the 8 cabinets 7-Zip cannot read, `win9x\CATALOG.CAB`, is not a cabinet at all (signed catalog data); the other 7 are InstallShield cabinets.
- MS-DOS 6.22: 140 of its compressed names (`FILE.EX_`) are in a format whose header gives no name; they keep their compressed names, which differ from the expanded ones only in the last character.
- FreeDOS 1.4: its packages are ZIP files (196); the first reading did not open them, the second did ("Containers opened", below).
- Windows Server 2003 SP1 DDK: its cabinets store their files as `<cabinet>_FILE_<n>`, so the names the scan read inside them (9013 of its 9474) are those stored names. The real names are given by the INF beside each cabinet (`common\<cabinet>.inf`, the `[Files_n]` sections): those were read separately from all 206 INFs, 8578 names (4651 distinct), none beginning with `rdc`.
- Windows NT 3.1: `winnt3x-4/winnt31-wks-3.10.511.1.iso` is the CD image. Its compressed files are SZDD files; their expanded names were read from their headers.
- Windows 2000: `win2k/win2k-pro-sp4.iso` is a Windows 2000 Professional CD with Service Pack 4 included (`CDROM_NT.5`, `CDROMSP4.TST`, `I386` on the image).
- The cabinets 7-Zip cannot read are other installers' cabinets (InstallShield `data1.cab` and its companions) among the third-party drivers and add-ons on the Windows 98, ME and 2000 images, but for ME's `CATALOG.CAB` (below). A compressed file in an installer's own format (as InstallShield's `_INST32I.EX_`) keeps its compressed name, which differs from its expanded name only in the last character of the extension; the prefix check holds for it.
- Inside a WIM, the names were read and no cabinet or other container was opened.

### Containers opened

The containers the tables above counted as not opened were opened in a second reading, for task 0.9: ZIP files, MSI packages, floppy and disk images, cabinets inside cabinets, the cabinets inside each WIM (every edition of it), the InstallShield cabinets, and the setup cabinet of the Windows 95 OSR2 floppy set. `scripts/names/scan_names.py` does not do this reading (it opens no ZIP, MSI or container inside a WIM); the second reading used a recursive scan kept in a scratch folder and not tracked, whose procedure is stated here in full so that it can be repeated or made into a tracked script. The procedure, for one image (or floppy disk, service pack or patch):

1. List it with `7z l -slt -sccUTF-8 <container>`. The first block of the output is the container itself (it has a `Type` line); every later block is an entry. Entries marked as folders (`Folder = +`, or an `Attributes` value beginning with `D`) are skipped. For every other entry the last component of its path, with both slash kinds read as separators, is the name read; it is compared with the prefixes below and with the project names. An entry is counted once for each container it is listed from.
2. Failures are never counted as reads. A listing that exits non-zero and gives no entry marks the container as not read: it is copied aside for a second try and reported under "Not read". A listing that exits non-zero but gives entries (the volume of a multi-volume cabinet set listed alone, for example) keeps its entries, and the exit code is recorded as a problem. An extraction that exits non-zero is recorded as a problem.
3. If the listing shows a container (extension `.zip`, `.msi`, `.cab`, `.img`, `.ima`, `.iso`, `.wim`, `.esd`, `.7z`, `.jar`, `.vhd`, `.mst`, `.msp`, `.cmp`, `.arj` or `.lzh`), extract the containers of that listing, and only them, to a fresh work folder outside the repository: `7z x <container> -o<folder> -y -bd -ir!*.zip -ir!*.msi ...` with one `-ir!*.<extension>` for each extension above. A WIM is extracted this way in all its editions (7-Zip puts each edition in a folder named by its index).
4. Walk the work folder and repeat from step 1 on each container found there, with the folder's path appended to the label, to a depth of six containers inside one another (nothing in the images read went deeper). When all of a container's inside has been read, delete its work folder.
5. A floppy set is read disk by disk, and then all its disks are extracted into one folder and every cabinet there is listed from that folder, so that a cabinet that continues across disks (the Windows 95 OSR2 setup cabinet) has its volumes beside it.
6. An InstallShield cabinet that 7-Zip cannot read (`data1.cab`, `_sys1.cab`, `_user1.cab`; a set must be in one folder with its `data2.cab`) is listed with `unshield l data1.cab`; unshield reads the header and extracts nothing. unshield 1.5.1 was fetched as `1.5.1.tar.gz`, the source tarball of the project's version 1.5.1 release, from the project's repository, `https://github.com/twogood/unshield` (the release is identified here by its file name and SHA-256, not by a tag; SHA-256 `34cd97ff1e6f764436d71676e3d6842dc7bd8e2dd5014068da5c560fe4661f60`; free software, not kept in the tree) and built in a scratch folder with the system C compiler from `src/unshield.c`, `lib/*.c`, `lib/md5/md5c.c` and `lib/convert_utf/ConvertUTF.c`, with a hand-written `lib/unshield_config.h` in place of the one its build system generates (its own MD5, `fnmatch` and `iconv` present, `SIZE_FORMAT` as `"zu"`), `-DHAVE_CONFIG_H -DPROTOTYPES=1 -include stdint.h`, and linked with `-lz`.

The comparison is the same as above: every name against the prefixes `rdcu` and `rdc`, case-insensitive, and, as a second comparison, against the project's own names of the form `rdcu*.ext`. Those were derived from the tracked files of this repository at the commit the work began from, by `git grep -h -o -i -E "\brdcu[a-z0-9_]*\.[a-z0-9_]{1,3}\b" | tr A-Z a-z | sort -u`, which gave 419 names (source files and headers included, so the set is wider than the output names: among them `rdcuxhci.sys`, `rdcuehci.sys`, `rdcuwdm.sys`, `rdcuhcd.vxd`, `rdcuinst.exe`, `rdcutree.exe`, `rdcupfw.sys`). Nothing was run, and nothing from any image is tracked. The Tree was renamed `RDCUTR32.EXE` afterwards (maintainers; design record 0002, section 2): `rdcutree.exe` in the list above is its earlier name, and the new name begins with `rdcu` as the others do, so the comparison, that no name found begins with `rdcu`, covers it.

"Names read" here counts each entry once for each container it was listed from (the image, then every container inside it, each cabinet listed separately). It is not the first table's figure and the two are not comparable, in either direction: the first reading counted setup-list entries (`TXTSETUP.SIF`, `LAYOUT.INF`, `DOSNET.INF`) and the expanded names of compressed files, and counted a file of a cabinet set once for the set, so on some images (Windows 2000 SP4: 37085 then, 16005 here) it is the larger; the second reading lists every container, so on others (Windows 98 SE, whose first-table figure is smaller) it is much larger (784999 here). "Distinct" is the number of different names, case-insensitive, over the image and everything opened in it, by the same two scopes. "Opened" is the number of containers listed, the image included.

| Image | Opened | Names read | Distinct | `rdcu` hits | `rdc` hits | Not read |
|---|---|---|---|---|---|---|
| `win95-rtm-oem.iso` | 20 | 29080 | 3030 | none | none | 2 `INSTALL.CMP` files (not archives) |
| `win95-osr2-4.00.1111.iso` | 98 | 79230 | 4716 | none | none | none |
| `win95-osr2-4.00.1111-floppies` (23 disks, their setup cabinet read with all disks in one folder) | 117 | 52214 | 2554 | none | none | none |
| `win95-osr2.5-4.03.1216-en.iso` | 252 | 87221 | 11535 | none | none | none (the three `IE4_*.CAB` are parts of a cabinet set, read as a set) |
| `win98fe-retail.iso` | 1180 | 684660 | 21270 | none | none | `plat2meg.img` (a data file, not a disk image); the cabinets of the demo under `cdsample\demos\pitrial.cd` (a Microsoft Setup set of six, 7-Zip lists them as one set with a volume warning) read |
| `win98se-4.10.2222.iso` | 953 | 784999 | 17865 | none | none | InstallShield cabinets of the Citrix clients (`ica16`, `ica32`): zero-filled on this image, and the same cabinets read from the Windows 2000 and ME images; `plat2meg.img`, zero-filled; one text profile `MSN.CMP` |
| `winme-4.90.3000-oem.iso` | 368 | 216181 | 11828 | none | none | `CATALOG.CAB` (signed catalog data, not a cabinet); one text profile `MSN.CMP` |
| `winnt351-wks-3.51.1057.1-en.iso` | 2 | 10099 | 2848 | none | none | none |
| `winnt40-wks-4.00.1381-sp1-en.iso` | 1 | 17773 | 5690 | none | none | one `INSTALL.CMP`, the boot image |
| `win2k-pro-5.00.2195.1-retail-en.iso` | 44 | 16027 | 11972 | none | none | firmware file `E100S960.IMA` (not a disk image), the boot image |
| `win2k-pro-sp1-5.00.2195.1620-oem-en.iso` | 50 | 16475 | 12194 | none | none | the same |
| `win2k-pro-sp3-oem.iso` | 46 | 16290 | 12047 | none | none | the same |
| `win2k-pro-sp4.iso` | 43 | 16005 | 11806 | none | none | the same |
| `winxp-pro-sp3-vl-x86.iso` | 34 | 15009 | 14758 | none | `RDCHOST.DL_` | firmware file `NETWLAN5.IMG` (not a disk image), the boot image |
| `winxp-pro-sp2-vl-x64.iso` | 25 | 13239 | 13044 | none | `RDCHOST.DL_` | the boot image |
| `winxp-sp2-x86.iso` (the customised image) | 34 | 15478 | 15196 | none | `RDCHOST.DL_` | as the SP3 image |
| `EN_Microsoft_Windows_XP_PRO_RTM_CD_VL.iso` (read under this name) | 34 | 14353 | 14119 | none | `RDCHOST.DL_` | the boot image |
| `ws2003-std-x64-en.iso` | 28 | 15643 | 15459 | none | `RDCHOST.DL_` | the boot image |
| `Win XP Pro SP3 OEM original.iso`, `XPX86U4T.iso`, `xp86-xhci.iso` | 34 each | 15024, 15485, 15039 | 14767, 15202, 14777 | none | `RDCHOST.DL_` | as the SP3 image |
| `XPX64U4T.iso` | 25 | 14053 | 13812 | none | `RDCHOST.DL_` | the boot image |
| `winvista-sp2-x86-en.iso`, `winvista-sp2-x64-en.iso` | 30, 20 | 354217, 290006 | 38557, 44299 | none | none | none |
| `win7-pro-sp1-vl-x86-en.iso`, `win7-pro-sp1-vl-x64-en.iso` | 14, 14 | 81145, 99160 | 31738, 37078 | none | none | 2 `template.cmp` (not archives) in the x86 image |
| the updated Windows 7 Professional SP1 x86 and Enterprise SP1 x64 images (`win7-pro-sp1-x86-en-updated-*`, `win7-ent-sp1-x64-en-updated-*`) | 15, 15 | 96504, 121826 | 39494, 48468 | none | none | 3 `template.cmp` in the x86 image |
| `Windows 7 Updated v5 RC1 2020 Debloat.iso` | 388 | 671790 | 72728 | none | none | none |
| `win8-pro-vl-x86-en.iso`, `win8-x64.iso` | 8, 25 | 101466, 217415 | 38678, 45667 | none | none | `template.cmp` files only (2 and 8) |
| `win81-x86-en.iso`, `win81-update-x64-en.iso` | 19, 35 | 218722, 281402 | 52641, 67301 | none | none | `template.cmp` files (4 and 8); 4 Hyper-V integration services MSI packages in the x64 image (two in each of two editions) |
| `win10-22h2-x86-en.iso` | 107 | 1042131 | 47798 | none | `rdcameradriver.inf`, `RDCameraDriver.dll`, `RDCameraMediaSource.dll`, `rdcameradriver.inf_loc` | none |
| `win10-22h2-x64-en.iso` | 159 | 1338569 | 57548 | none | the same four | 22 small nested WIMs (`WindowsDefenderApplicationGuard.wim`, `DrtmAuthTxt.wim`, one of each in each of 11 editions) and 11 copies of `initrd.img` |
| `Windows11_Client_x64_en-us_26300_9457.iso` | 255 | 1940877 | 83556 | none | the same four | none |
| `2000.WIM` | 83 | 42052 | 11133 | none | none | 4 firmware files named `.IMA` (not disk images), one MSI in the installer cache |
| `win98qi_v1.1.0_ALL_usb.img` | 96 | 2630 | 2098 | none | none | `cdrom.img` (a boot image of 2949120 bytes with no file system 7-Zip reads: a string search for `rdcu` finds nothing); the InstallShield cabinet set in `ide32brl.zip` read (below) |
| `UWI_v030-beta_base.iso` | 3 | 416 | 215 | none | none | the boot image |
| `wdk-7.1-7600.16385.iso` | 253 | 17724 | 12787 | none | none | none (its MSI packages opened) |
| `ws2003sp1-ddk-3790.1830-en.iso` | 211 | 9760 | 9545 | none | none | none (3 MSI opened; the names inside its cabinets are stored names, `<cabinet>_FILE_<n>`, as noted above) |
| `freedos-1.4-livecd.iso` | 469 | 41105 | 24458 | none | none | 133 entries: the boot image, 27 malformed cabinets that a cabinet-extractor package ships as test files, 104 data files named `.img` (game graphics assets and a build image, not disk images), one `.7z` test archive |
| the floppy sets of Windows 1.04, 2.03, 3.0, 3.1, 3.11, Windows for Workgroups 3.11, MS-DOS 6.22 with its Supplemental Disk, the FreeDOS boot floppy, the Windows 3.0 DDK, and the 22 disks of the Windows NT 3.1 floppy set | 7, 5, 7, 6, 6, 8, 4, 1, 10, 22 | 179, 172, 282, 467, 462, 568, 199, 198, 2645, 1206 | 179, 172, 282, 467, 462, 568, 196, 164, 1812, 1206 | none | none | none |
| `winnt40sp3.exe`, `sp6ai386.exe` | 1, 2 | 649, 1178 | 649, 1176 | none | none | none |
| `Windows NT 4 USB Support Patch.exe` | 1 | 10 | 10 | none | none | its two InstallShield cabinets read (below) |

The InstallShield cabinets, listed with unshield (names only):

| Where | Files listed | `rdcu` hits | `rdc` hits |
|---|---|---|---|
| Windows 98 SE `drivers\cpu\intel` (CPU number tool) | 55 | none | none |
| Windows ME `sbsi` | 125 | none | none |
| Citrix client `ica32`, Windows ME (the Windows 98 SE copies of `ica16` and `ica32` are zero-filled) | 70 | none | none |
| Citrix client `ica16` and `ica32`, Windows 2000 Professional (identical on the four images), and Level 8 message queue client | 39 (`ica16`), 70 (`ica32`), 83 (Level 8) | none | none |
| Windows NT 4.0 USB support patch (`data1.cab`, `data2.cab`; USB class and vendor driver files) | 29 | none | none |
| `ide32brl.zip` in `win98qi_v1.1.0_ALL_usb.img` | 0 listed (the cabinet holds no file entries) | none | none |
| usb-wdm-nonfree, the 15 InstallShield cabinets (7 sets: us122, rtl8150, rtl815x for Windows 7, 8, Vista and XP, rtl8187) | 7, 105, 108, 108, 75, 75 and 225 (190 distinct names) | none | none |

Three read-only references were read too, by file name (every file of each tree, directories included, and, for rdc-winwdm, every name in its history). They are identified as follows: WINUSB 1.4-pre by its name only (WINUSB 1.4-pre, a pre-release tree; the maintainers allow it without a commit); rdc-winwdm by its commit `82aa76b` on its main branch (the tree read is an ancestor of that branch's head, which is later); RLTKLAN 1.1 by its name `RLTKLAN-1.1-final` and the SHA-256 of its release archive `RLTKLAN-1.1-final.zip`, `b3f7bbdb48a1a6443f727d126bb1e23de0c186996b2c5b415a734b053adcf9dc`. Results: the WINUSB 1.4 pre-release tree (562 distinct file names; its three `.IMG` disk images opened, 20 names more), the rdc-winwdm repository (303 distinct file names, 311 tracked), and the RLTKLAN 1.1 tree (210 distinct file names). No name begins with `rdcu` or `rdc` in any of them (the only match is the folder name `rdc-winwdm` itself), and none equals a name of this project.

Result: no file name beginning with `rdcu`, in any case, was found in any container, image, floppy set, service pack, patch, kit or reference above; none equals any of the project's 419 names; and none is `RDCU.EXE`, so the list of names to avoid stands as it was. The `rdc` names found are the ones already listed (`RDCHOST.DLL` in XP and Server 2003, the `rdcamera*` files of Windows 10 and 11), and no other.

Left unread in this reading, each with its own name read and none beginning `rdc`: the 22 nested WIMs (`WindowsDefenderApplicationGuard.wim`, `DrtmAuthTxt.wim`) and 11 `initrd.img` files of Windows 10 x64; the 4 Hyper-V MSI packages of Windows 8.1 x64 and the one MSI of `2000.WIM`; the El Torito boot images (`Boot-NoEmul.img`, and `cdrom.img` of the Windows 98 disk image, of no file system 7-Zip reads) on most CD images; the FreeDOS test material (a `.7z` test archive, 27 malformed cabinets shipped as test files by a cabinet-extractor package, and 104 `.img` game data files); the firmware and data files named `.img` or `.ima` that are not disk images; the `.cmp` files; and the InstallShield cabinets that are zero-filled on the Windows 98 SE image (read from the Windows 2000 and ME images instead).

### Driver packs

rdc-usb-external-drivers, and the two repositories whose packs will feed it, read with `git ls-files` (tracked files) and a walk of the working tree (release and output folders included) for names beginning with `rdc`, and the cabinets among their tracked files (15, all in usb-wdm-nonfree) listed with `7z l`:

| Repository | Commit | Tracked files | `rdcu` hits | `rdc` hits | Not read |
|---|---|---|---|---|---|
| rdc-usb-external-drivers | `18838de` | 1058 (1053 driver files in `SHA256.TXT`; 6 category folders) | none | none | none |
| usb-wdm-nonfree | `fad7ca5` | 1066 | none | none | none (the 15 InstallShield cabinets read with unshield, "Containers opened", above) |
| usb-wdm-free | `e3b3ad7` | 1470 (19074 files in the working tree, `out/` and `release/` included) | none | none | none in its packs |

The packages of rdc-usb-external-drivers at commit `18838de` were read again with `7z l` on every container they hold (98: 15 cabinets, 54 device-metadata packages and 29 executables): 80 opened, 18 that 7-Zip could not open (the 15 InstallShield cabinets of us122, rtl8150, rtl815x and rtl8187, already read with unshield from usb-wdm-nonfree in "Containers opened", and 3 executables that are not archives); 1082 names read, 102 distinct; no name begins `rdcu` or `rdc`, and none equals a name of this project.

## How to read them again

From the root of a clone, with Python 3 and 7-Zip, and an empty work directory outside the repository with room for the largest `install.wim` (about 6 GB). Each image path is where that image lies in the maintainers' media (`<media>` is their folder):

```
python -I scripts/names/scan_names.py --7z 7z --work <work> --out results.jsonl ^
  "<media>/ddk/win31-ddk.iso" ^
  "<media>/win9x/win95-rtm-oem.iso" ^
  "<media>/win9x/win95-osr2.1-usbsupp.exe" ^
  "<media>/win9x/win95-osr2.5-4.03.1216-en.iso" ^
  "<media>/win9x/win98fe-retail.iso" ^
  "<media>/win2k/win2k-pro-5.00.2195.1-retail-en.iso" ^
  "<media>/win2k/win2k-pro-sp1-5.00.2195.1620-oem-en.iso" ^
  "<media>/win2k/win2k-pro-sp3-oem.iso" ^
  "<media>/ddk/ws2003sp1-ddk-3790.1830-en.iso" ^
  "<media>/dos/freedos-1.4-livecd.iso" ^
  "<media>/win9x/win95-osr2-4.00.1111.iso" ^
  "<media>/win9x/win98se-4.10.2222.iso" ^
  "<media>/win9x/winme-4.90.3000-oem.iso" ^
  "<media>/winnt3x-4/winnt31-wks-3.10.511.1.iso" ^
  "<media>/winnt3x-4/winnt35-wks-3.50.807.iso" ^
  "<media>/winnt3x-4/winnt351-wks-3.51.1057.1-en.iso" ^
  "<media>/winnt3x-4/winnt40-wks-4.00.1381-sp1-en.iso" ^
  "<media>/win2k/win2k-pro-sp4.iso" ^
  "<media>/winxp/winxp-pro-sp3-vl-x86.iso" ^
  "<media>/winxp/winxp-pro-sp2-vl-x64.iso" ^
  "<media>/winvista-7/winvista-sp2-x86-en.iso" ^
  "<media>/winvista-7/winvista-sp2-x64-en.iso" ^
  "<media>/winvista-7/win7-pro-sp1-vl-x86-en.iso" ^
  "<media>/winvista-7/win7-pro-sp1-vl-x64-en.iso" ^
  "<media>/win8-10/win8-pro-vl-x86-en.iso" ^
  "<media>/win8-10/win8-x64.iso" ^
  "<media>/win8-10/win81-x86-en.iso" ^
  "<media>/win8-10/win81-update-x64-en.iso" ^
  "<media>/win8-10/win10-22h2-x86-en.iso" ^
  "<media>/win8-10/win10-22h2-x64-en.iso"
```

The floppy sets are given the same way, every disk image of each folder in the floppy table (`<media>/win1-3/win3.1-3.10.103-floppies/Disk01.img` and so on), and `WDMUSB.EXE` after extracting it from `USBSUPP.EXE` to a folder of its own (`7z x`).

The images are named by the maintainers' naming scheme and identified by SHA-256 (`docs/references/README.md`, "Install media"); a copy under another name is the same image when its SHA-256 matches the table above. (`^` continues the line in the Windows command prompt; in a POSIX shell use `\`.) Each output line is one image's counts, SHA-256, `rdcu` hits (`hits`) and `rdc` hits (`context_hits`). The extractions are deleted as each image is done.

The driver packs, from the parent folder of the clones:

```
git -C usb-wdm-nonfree ls-files | grep -iE "(^|/)rdc[^/]*$"
git -C usb-wdm-free ls-files | grep -iE "(^|/)rdc[^/]*$"
git -C rdc-usb-external-drivers ls-files
find usb-wdm-nonfree usb-wdm-free rdc-usb-external-drivers -path "*/.git" -prune -o -type f -iname "rdc*" -print
```

## Still to be read

Not in the maintainers' media, or not read; each is to be read before the first release names a file, where it can be had:

- Windows 3.1 and 3.11 editions other than those read (as Windows for Workgroups 3.1), and Windows 3.x language versions.
- OSR 2.1 install media (a CD or preinstallation with the supplement already in it): only the supplement itself was read. `USBUPD2.EXE` and `OEMUSB.EXE` on the OSR 2.5 CD, by name only.
- Windows 2000 Service Pack 2: no image held.
- Windows NT 4.0 Service Packs 2, 4 and 5 (not held), and the NT 3.5 and 3.51 service packs other than the ones read (NT 3.1 SP3, NT 3.5 SP3, NT 3.51 SP5, NT 4.0 SP3 and SP6a, and the NT 4.0 USB support patch are read, above); the two InstallShield cabinets of that patch were opened in the second reading.
- Original Windows XP Professional SP2 x86 media: the image held is customised (nLite, an unattended answer file; `docs/references/README.md`), so the files the customisation removed are not read. Original media of the first release of XP, of Windows 7 Enterprise SP1 and of the updated Windows 7 Professional x86 are likewise not shown to be held: the rows above were read as found.
- Windows XP, Vista, 7, 8, 8.1 and 11 editions not on the images read (as XP Home, the 7 editions other than Professional), and later updates of any system (update rollups, cumulative updates of Windows 10 and 11).
- Windows Server 2003 Standard RTM x86 is held and was read for the user-mode export table (`docs/gap-analysis/README.md`). It has yet to be scanned for this names check. Windows Server 2003 Standard x64 was scanned above. Other server media are still to be obtained: Windows NT Server 3.1 to 4.0, Windows 2000 Server, other Server 2003 editions and service packs, 2008, 2008 R2, 2012, 2012 R2, and 2016 to 2022.
- The containers of the second reading that stayed closed ("Containers opened"): the 22 nested WIMs (`WindowsDefenderApplicationGuard.wim`, `DrtmAuthTxt.wim`) and 11 `initrd.img` files of Windows 10 x64; the 4 Hyper-V MSI packages of Windows 8.1 x64 and the one MSI of `2000.WIM`; the El Torito boot images (`Boot-NoEmul.img`, and `cdrom.img` of the Windows 98 disk image, of no file system 7-Zip reads) on most CD images; the FreeDOS test material (a `.7z` test archive, 27 malformed cabinets shipped as test files by a cabinet-extractor package, and 104 `.img` game data files); the firmware and data files named `.img` or `.ima` that are not disk images; the `.cmp` files; and the InstallShield cabinets that are zero-filled on the Windows 98 SE image (read from the Windows 2000 and ME images instead); their own names were read, none begins with `rdc`.
