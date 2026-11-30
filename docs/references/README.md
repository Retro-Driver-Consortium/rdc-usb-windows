# references

Specifications and other third-party documents are not tracked. This file records where to fetch each one: filename, version, SHA-256, URL. The specifications read so far are in "Specifications" below.

## Specifications

Documents read for a fact, kept by the maintainers outside the tree and never tracked. A fact taken from one cites its section and page (`gap-analysis/facts-ehci2.md`, F13; `gap-analysis/facts.md`, F12, "read since").

To check a copy: `sha256sum <file>`, or `certutil -hashfile <file> SHA256`.

| File | Document | Size | SHA-256 | URL |
|---|---|---|---|---|
| `ehci-r10.pdf` | Enhanced Host Controller Interface Specification for Universal Serial Bus, Revision 1.0 (EHCI 1.0) | 1,108,693 bytes | `c58e21fc633794eaef2832e440ade26fbeaa79b33ca6d081ad28a54b53057f11` | https://0x04.net/~mwk/doc/usb/ehci-r10.pdf, a mirror; the copy rdc-usb-core's records name (its record 0010, section B.4, gives the address and says Intel's own address refused the download); fetched again from this address for task 24.2, the same SHA-256 |
| `ehci-specification-for-usb.pdf` | The same document, Revision 1.0 by its cover, as Intel publishes it, 155 pages (its page tree's leaf pages, as in `ehci-r10.pdf`) | 3,067,729 bytes | `dc76e77870930617dc0b2c8195aff6073f652d593f7b90a47dd0f22d3329c5e1` | https://www.intel.com/content/dam/www/public/us/en/documents/technical-specifications/ehci-specification-for-usb.pdf, Intel's own address, which served it for task 24.2; a different file from `ehci-r10.pdf` with the same text on the same printed pages for every passage `gap-analysis/facts.md`, F12 quotes |
| `usb20.pdf` | Universal Serial Bus Specification, Revision 2.0, 650 pages | 5,983,789 bytes | `d39698a33486c399124af92bd02e4f978fd9a836b5cf4e52e6e4633eb1d89f61` | https://www.usb.org/sites/default/files/usb_20_20250603.zip, the package as published by USB-IF (the name's digits are the package's own, as published, not a date written here); the member `usb_20_20250603/usb_20_20240927/usb_20_20240927/usb_20.pdf` inside it is the hashed file; the copy the maintainers' usb-wdm-free repository holds, whose test record on the UAC2 specification names the same package |
| `uhci11d.pdf` | Universal Host Controller Interface (UHCI) Design Guide, Revision 1.1, by Intel Corporation (its cover says "under review") | 524,648 bytes | `ce6e77ffbb03e320a4407424d3f485a6cb450b20fde4185a6c67ef808ec223c2` | http://www.o3one.org/hwdocs/usb/uhci11d.pdf, a third-party mirror; Intel's own address refused the download (HTTP 403). The maintainers' copy is held outside the tree, in a folder of its own with the page's retrieval note |
| `hcir1_0a.pdf` | OpenHCI, Open Host Controller Interface Specification for USB, Release 1.0a, by Compaq, Microsoft and National Semiconductor | 686,057 bytes | `588a27e934e3fd17ade596321d482ffb2269db17576293cd646065abd59f2a98` | http://www.o3one.org/hwdocs/usb/hcir1_0a.pdf, a third-party mirror; the same SHA-256 as the copy the maintainers already held. The copy is held outside the tree, in a folder of its own with the retrieval note |

## Source copies

Copies of a source project's tree that the maintainers hold outside the tree and that are not a git checkout, so a file read is named by its SHA-256 and not by a commit (`AGENTS.md`, "Maintainers decide"). Never tracked; code brought over from one is recorded in `legal-provenance.md`.

**WINUSB 1.4-pre.** A pre-release copy of WINUSB (https://github.com/ages2001/WINUSB) after its 1.3, in which WINUSB 1.4 is the folder `src/nt`; its `README.md` still names it 1.3 and lists its later changes under "Unreleased (after 1.3)". The maintainers' copy; not published when it was read, so no address is given. Read for roadmap task 1.6 ("Learned from WINUSB and WINUSB 1.4", "Read again: WINUSB 1.4-pre"). The files read, as `sha256sum` prints them, from the copy's root:

```
3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986 *LICENSE
8be4c026026eeb32be7c44d58d5f4db827def10fb4a27c261360996d4fd72ac0 *README.md
906096e1b62d1b85173a3848491272240eb3367efcfc82df72b1ef86e123c12f *MANUAL.md
d966bd100cd98760e1d6772806beacfe4879eabfb8f6b0c2971099208afcbf1f *MANUAL-NT.md
5601cc33c403e2b66e044ad79d20727c074d82da0621e22d3bd27dcd0f72728c *docs/SPLIT-DESIGN.md
3b4d8d85fc6fb0f1232984c752e0d122a30acfd4814e8373d241ad4ff653b800 *src/nt/CHANGELOG.md
22a5a38884746c9c4d4bb3fa05419baec316246db9ce51900bac79c23950a550 *src/nt/RELEASE-1.4-STATUS.md
f3a5fb43ebaee4361449ea809d1e299f3049785162a2fda62a875fd89a738043 *src/nt/src/usbdi.c
a3e67d561810b84dbfefc8e0bcedd6cb8329f2774ed973fb6d14d5c041b8ad6b *src/nt/src/usbsleep.h
fc513a4dd52abf9320f6dd15d6585c5be4867defa5729747ba0126e916281c6b *src/nt/src/wdmmain.c
9a0a22c8ee2f5b0e652323254fc55ab1405034fbf9d639330f8fd9d3c64940ef *src/nt/src/hcehci.c
f37207646a5eec4a503e008e8f09fc99d2adbc9dcc97b836d9a50da4fb05f205 *src/nt/src/ntirq.c
92e0cac5dd3257e11d874dde074620d1eb092773315bea0e6868d4528734f668 *src/nt/src/usbcore.c
9aa1ded99f0033536cd514bb55f249e3cc3f2c552992221a157d6d7b4e42ddb4 *src/nt/tools/pnpinst.c
ba24c17f255c4e9f4f0f7b85c798c26fb852c83eb627debd07ff3310c0fee4f4 *src/nt/tools/usbinst.c
38180fb09e9e2328ed834e8e295c0698bc9ff537ff9ff0d59e7df32a658bad29 *src/nt/build/mkinf.py
```

The comparison used the WINUSB 1.4 NT-line snapshot. [Arrival file evidence](../provenance/source-files.tsv) identifies its arrived files by SHA-256 and Git blob ID. The maintainers allowed code from WINUSB 1.4-pre as it stands (maintainers: "Just get the code from there, no need to cite or commit.").

## Install media

The install images of each system, kept by the maintainers outside the tree and never tracked (`AGENTS.md`, "Third-party material and provenance"). The test plan ([testing/test-plan.md](../testing/test-plan.md)) says what each is read for, and a test record names the image a system was installed from. Each system is as the file's name says unless a note says what was read of it. Images rebuilt or customised for another project's tests are not install media and are not recorded here. What is still to be obtained is listed in the test plan, "Not yet available".

**How images are named.** The maintainers' media are named by their naming scheme: a family folder (`win1-3`, `dos`, `win9x`, `winnt3x-4`, `win2k`, `winxp`, `winvista-7`, `win8-10`, `ddk`), then the image's name as product, version, edition, architecture and language, each as far as it applies (`win9x/win98se-4.10.2222.iso`). An image is identified by its SHA-256, not its name: a copy under any other name is the same image when the hash matches. "Formerly" gives the name an image had before, where that name helps to recognise a public image (Microsoft's own `en_windows_...` names and its download names); images outside the scheme keep their names.

To check a copy: `sha256sum <file>`, or `certutil -hashfile <file> SHA256`.

| File | Formerly | System | SHA-256 | URL |
|---|---|---|---|---|
| `winnt3x-4/winnt31-wks-3.10.511.1.iso` | - | Windows NT 3.1 Workstation (3.10.511.1), CD | `ee2a27153c0942b6b82f9b15145f3b7eaa34b331add1d077cc6f8d69b9223c0b` | The maintainers' own media |
| `winnt3x-4/winnt35-wks-3.50.807.iso` | - | Windows NT 3.5 Workstation (3.50.807), CD | `109d2c28e3d774e01987434b11c622fbf336e01f28eec2eafe40544f166852d1` | The maintainers' own media |
| `winnt3x-4/winnt351-wks-3.51.1057.1-en.iso` | `en_winnt_3.51.wks.iso` | Windows NT 3.51 Workstation (3.51.1057.1), CD | `b9d0e8417c1f502d1de22c249401b593be2a7fe59524b27a624dfa8dedaa099c` | The maintainers' own media |
| `winnt3x-4/winnt40-wks-4.00.1381-sp1-en.iso` | - | Windows NT 4.0 Workstation (4.00.1381), Service Pack 1 integrated | `4b397a3d60cab870d0b27c4fe2fe1f2942343cda5494733dfd268ae0d3695f42` | The maintainers' own media |
| `win9x/win95-rtm-oem.iso` | `Microsoft Windows 95 (OEM) (RTM).iso` | Windows 95, first release, OEM, CD: volume label `WINDOWS95`; its setup VxDs carry version 4.0.0.950 | `4cf4dc217b52338482d4a50997ac107abe63156bfe00bc65998124d265bcbace` | The maintainers' own media |
| `win9x/win95-osr2-4.00.1111.iso` | - | Windows 95 OSR2 (4.00.950 B), CD; holds no USB supplement (its file list read) | `b4f39760e99b1f53d8de40bc1485463b91684a17265d89366fc5227cc1d99900` | The maintainers' own media |
| `win9x/win95-osr2.1-usbsupp.exe` | `USBSUPP.EXE` | The USB supplement to OSR2 (OSR 2.1): a cabinet self-extractor holding `WDMUSB.EXE` (itself one, 30 files, among them `NTKERN.VXD` 4.3.0.1212 and `USBD.SYS` 4.3.0.1214) and `DETROIT.EXE`; its `DETROIT.INF` names it "USB Supplement to OSR2". The same file as `other\updates\usb\usbsupp.exe` on the OSR 2.5 CD | `5da31d0b26a0fb73cacaaa14a3cef0e828b3110b1c67f7a447081c0237370e8d` | The maintainers' own media |
| `win9x/win95-osr2.5-4.03.1216-en.iso` | `Win95_OSR25.iso` | Windows 95 OSR 2.5, CD: volume label `WIN95_OSR25`; its CAB set's registering VxDs are OSR2's files (4.0.0.1111, same SHA-256), and `other\updates\usb` holds the USB supplement, `usbupd2.exe` and `oemusb.exe` | `493212b2a3cd391269e55a8fde5ee0a35e29ddece4b5910ec49df69ab62f5e26` | The maintainers' own media |
| `win9x/win98fe-retail.iso` | `Windows 98 FE (101 - Retail Full).iso` | Windows 98 first edition, retail, CD: volume label `WINDOWS 98`; its setup VxDs and drivers carry version 4.10.0.1998 | `d8cc13d94cc749bb2ea55df9e612c4fa989cc132b9873293f498760c8ddbc69b` | The maintainers' own media |
| `win9x/win98se-4.10.2222.iso` | - | Windows 98 Second Edition | `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584` | The maintainers' own media |
| `Microsoft Windows 98 Second Edition (4.10.2222) (OEM) [Czech].iso` | - | Windows 98 Second Edition, Czech, OEM | `95ffd92033f63adb2dc94c90af571755deb18453b6cc00dbbcbf1356f4f69519` | The maintainers' own media |
| `win9x/winme-4.90.3000-oem.iso` | - | Windows ME, OEM | `aa7b36e0249e3fe4f100a976a98d2e06f94635cbd6b247610001a4f37ccb67c4` | The maintainers' own media |
| `win2k/win2k-pro-5.00.2195.1-retail-en.iso` | `5.00.2195.1_x86fre_Professional_en-us-W2PFPP_EN.iso` | Windows 2000 Professional, first release, CD: volume label `W2PFPP_EN`; `I386\NTOSKRNL.EX_` 5.0.2195.1 | `0d901b135b29826e34588e3a9facd33dbed299be38a773fe36c75a13ea2740c1` | The maintainers' own media |
| `win2k/win2k-pro-sp1-5.00.2195.1620-oem-en.iso` | `5.00.2195.1620_x86fre_client-professional_oem_en-us-SP1POEM_EN.iso` | Windows 2000 Professional with Service Pack 1 integrated, OEM, CD: volume label `SP1POEM_EN`; `CDROM_SP.TST` and `I386\SP1.CAB` on it; `I386\NTOSKRNL.EX_` 5.0.2195.1620 | `eb949ee8f03eb23c311a80e59792cba79c2944d1f74fde4dec2c56f7f5fc20ba` | The maintainers' own media |
| `win2k/win2k-pro-sp3-oem.iso` | `Windows2000ProfessionalSP3.iso` | Windows 2000 Professional with Service Pack 3 integrated, OEM, CD: volume label `YRMPOEM_EN`; `CDROMSP3.TST` and `I386\SP3.CAB` on it; `I386\NTOSKRNL.EX_` 5.0.2195.5438 | `f6d880e6447933d224061897503055f5a6345ca3507f3b9f4c7ba2f6aa6fc2a5` | The maintainers' own media |
| `win2k/win2k-pro-sp4.iso` | - | Windows 2000 Professional, Service Pack 4 integrated (its `CDROM_IP.5` and `I386\SP4.CAB` read) | `e3816f6e80b66ff686ead03eeafffe9daf020a5e4717b8bd4736b7c51733ba22` | The maintainers' own media |
| `Win XP Pro SP3 OEM original.iso` | - | Windows XP Professional SP3, OEM | `47e08ec0d987783411efe47dc3582824e4abd5b0931059d34c2f644bb4144f98` | The maintainers' own media |
| `en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` | - | Windows XP Professional SP3, volume licence | `fd8c8d42c1581e8767217fe800bfc0d5649c0ad20d754c927d6c763e446d1927` | The maintainers' own media |
| `winxp/winxp-pro-sp3-vl-x86.iso` | - | The same image as the row above, under another name (the same SHA-256) | `fd8c8d42c1581e8767217fe800bfc0d5649c0ad20d754c927d6c763e446d1927` | The maintainers' own media |
| `winxp/winxp-sp2-x86.iso` | - | Windows XP Professional with Service Pack 2, 32-bit, by its disc markers; its product id marks the volume-licence channel. Opened: it was customised with nLite and carries an unattended answer file, so it is not original media and does not serve as a clean reading of XP Service Pack 2. An original XP SP2 image is not held | `83d0a5e8eb62e919cb821ceb98c41255f49dc90341767ce1166bdbbfa4a033cb` | The maintainers' own media |
| `winxp/winxp-pro-sp2-vl-x64.iso` | - | Windows XP Professional x64 SP2, volume licence | `ace108a116ed33ddbfd6b7e2c5f21bcef9b3ba777ca9a8052730138341a3d67d` | The maintainers' own media |
| `en_windows_server_2003_standard.iso` | - | Windows Server 2003 Standard RTM, x86 (5.2.3790.0), CD, 568276992 bytes | `ee6db3c5085bc608ef4e673da4ac5a26a846d4357a420f612c943812771bcf32` | The maintainers' own media |
| `winxp/ws2003-std-x64-en.iso` | `en_windows_server_2003_standard_x64.iso` | Windows Server 2003 Standard x64 Edition, the first x64 release, CD: volume label `ARMSXFPP_EN`; root marker files `WIN51` and `WIN51AS`; `AMD64\NTOSKRNL.EX_` 5.2.3790.1830, the Service Pack 1 build; no Service Pack 2 on it | `86d26ed95ec1278198076c0b564f3753d549cf8a3dfed41d14f4c2b321d79b48` | Downloaded by the maintainers |
| `winvista-7/winvista-sp2-x86-en.iso` | `en_windows_vista_sp2_x86_dvd_342266.iso` | Windows Vista SP2, 32-bit | `9c36fed4255bd05a8506b2da88f9aad73643395e155e609398aacd2b5276289c` | The maintainers' own media |
| `winvista-7/winvista-sp2-x64-en.iso` | `en_windows_vista_sp2_x64_dvd_342267.iso` | Windows Vista SP2, x64 | `edf9f947c5791469fd7d2d40a5dcce663efa754f91847aa1d28ed7f585675b78` | The maintainers' own media |
| `winvista-7/win7-pro-sp1-vl-x86-en.iso` | `en_windows_7_professional_with_sp1_vl_build_x86_dvd_u_677896.iso` | Windows 7 Professional SP1, 32-bit, volume licence | `681b2da019d28284594357f716617ce3d977ff6fc1fa5d426a42b4c83960515c` | The maintainers' own media |
| `winvista-7/win7-pro-sp1-vl-x64-en.iso` | `en_windows_7_professional_with_sp1_vl_build_x64_dvd_u_677791.iso` | Windows 7 Professional SP1, x64, volume licence | `ca475cfd190f28c40984af5e608c83b2a1bd0aef691f9820d68a684aa01bdd2b` | The maintainers' own media |
| `win8-10/win8-pro-vl-x86-en.iso` | `en_windows_8_pro_vl_x86_dvd_917830.iso` | Windows 8 Pro, 32-bit, volume licence | `316e3e56ab1a50360ac9f7d2187ff2cac0e276cb52d0b24d8238679ba6f52475` | The maintainers' own media |
| `win8-10/win8-x64.iso` | - | Windows 8 retail media, x64, build 9200.16384, holding Windows 8 Pro and Windows 8 | `f475d6dfd7f234f6bccee4a0e5feee3ad9b166edfa53190564b31ac00aaeafa9` | The maintainers' own media |
| `win8-10/win81-x86-en.iso` | `Win8.1_English_x32.iso` | Windows 8.1, 32-bit | `a569191631a41a260cd180b0d6b926cd2064235f0ac0e3e4ccc387f440e0827a` | The maintainers' own media |
| `win8-10/win81-update-x64-en.iso` | `en_windows_8.1_with_update_x64_dvd_6051480.iso` | Windows 8.1 with Update, x64 | `d8333cf427eb3318ff6ab755eb1dd9d433f0e2ae43745312c1cd23e83ca1ce51` | The maintainers' own media |
| `win8-10/win10-22h2-x86-en.iso` | `Win10_22H2_English_x32v1.iso` | Windows 10 22H2, 32-bit | `ac0b7045b6c3a72a4d46daab0944e109a55d9ede3a11b775fdb57c2dd3fca2ef` | The maintainers' own media |
| `win8-10/win10-22h2-x64-en.iso` | `Win10_22H2_English_x64v1.iso` | Windows 10 22H2, x64 | `a6f470ca6d331eb353b815c043e327a347f594f37ff525f17764738fe812852e` | The maintainers' own media |
| `dos/freedos-1.4-livecd.iso` | `FD14LIVE.iso` | FreeDOS 1.4 Live CD: volume label `FD14-LiveCD` | `c48a9dcf4b8e22f44e268a9879745f0bd88c061195ac584e6ef2deb0477f81fb` | The maintainers' own media |

### Service packs and updates

Archives the maintainers downloaded, each a 7-Zip archive (`7z t` passed on each), then extracted into a folder of the same name without the extension, the archive removed; the SHA-256 of each row is of the archive it was extracted from. An executable inside a folder is not opened; what one holds is named from its file name only. One other download was still in progress when this list was written, and is not recorded.

| File | Formerly | What it holds | SHA-256 | URL |
|---|---|---|---|---|
| `winnt3x-4/winnt31-sp3` | - | Windows NT 3.1 U.S. Service Pack 3, as its `README.TXT` names it: the floppy set, folders `NT31SP3\Disk1` to `Disk9`, 221 files | `b657320c9ca0faed9329e8a6815c54bf6d14640edad59cc1d91efeb492f75362` | Downloaded by the maintainers |
| `winnt3x-4/winnt35-sp3` | - | Windows NT 3.5 U.S. Service Pack 3, as its `README.TXT` names it: the floppy set, folders `NT35SP3\Disk1` to `Disk8`, and `NT35SP3\ReadME`, 212 files | `bb47f1399dec5d9be37468d19256566374f1e333c427747def4a66b9f9cf05bc` | Downloaded by the maintainers |
| `winnt3x-4/winnt351-sp5` | - | Windows NT 3.51 Service Pack 5 by its folder name: one folder, `NT351SP5`, 292 files | `8a50194511629e965fb446418083802dda0cbe1cfa9d91a2dd25df7a08b3ea23` | Downloaded by the maintainers |
| `winnt3x-4/winnt40-sp3` | - | One file, `winnt40sp3.exe` (18,423,896 bytes): Windows NT 4.0 Service Pack 3 by its name | `45434b3b955b858b5855edf68b37425c9b47a1aad313a487f75d352c4ac40dc7` | Downloaded by the maintainers |
| `winnt3x-4/winnt40-sp6a` | - | One file, `sp6ai386.exe` (35,720,696 bytes): Windows NT 4.0 Service Pack 6a for x86 by its name | `6f58f78aee42790bf449e64124fce5f3aa83aa6f9b9bc40cbb555f38b023bca9` | Downloaded by the maintainers |
| `winnt3x-4/winnt40-usb-support-patch` | - | One file, `Windows NT 4 USB Support Patch.exe` (5,050,944 bytes): a USB support patch for Windows NT 4.0 by its name; who made it and what it installs are not read | `e258a39966215abdfa7b5d912473445065d091e815e9ad51b1e54bc81fb4374a` | Downloaded by the maintainers |

### Driver kits

The driver kits, by the same scheme (`ddk` folder) or, for the packages, under their own names.

| File | Formerly | Kit | SHA-256 | URL |
|---|---|---|---|---|
| `ddk/winnt31-sdk-ddk-msdn.iso` | `NT3.1_DDK+SDK.ISO`, then `ddk/winnt31-sdk-ddk-msdn-oct1994.iso` | Windows NT 3.1 Win32 SDK and DDK, MSDN CD: volume label `WIN32SDK`; `DDK\INC\NTDDK.H` on it | `f9ffdd7854302d44170be17b8bf7b185fa9d3327a44225dbdab981b282a50849` | The maintainers' own media |
| `ddk/win30-ddk-1990-06-01-525-floppies` | - | Windows 3.0 DDK, 5.25-inch 1.2 MB floppy images: `disk01.img` to `disk08.img` (the device driver disks) and `Vdk1.img` and `Vdk2.img` (the virtual device disks; `Vdk1.img` SHA-256 `a74dff200c5a9be7a2a35d7c7f2198f57980106a188ab8d7988f40a3e5590d88`, `Vdk2.img` `ff3cfbda49c146c180e4cf011653868c445138925183e82549c6ac063065c6a7`), FAT file systems whose files are stored in Microsoft's COMPRESS format; by its own note not dumped from original media. The SHA-256 is of the archive it was extracted from, which is not kept | `1903cc7408cc97546deda33ac1626d2c8a4fce60d9da39b59406159c4e123f65` | Downloaded by the maintainers |
| `ddk/ws2003sp1-ddk-3790.1830-en.iso` | `1830_usa_ddk.iso` | Windows Server 2003 SP1 DDK, build 3790.1830 as its name says: volume label `RTM`; its `common` cabinets hold the kit, among them `wnet_DDKINCS.cab` with the `inc\ddk\wdm\wnet` headers | `7a27263e4c3c89dee113eba75dc9145bf7019b43a2c5e24bc9382dbde79f7f8b` | The maintainers' own media |
| `microsoft.windows.wdk.x64.10.0.28000.2526.nupkg` | - | The Windows 11 kit, version 10.0.28000.2526 (its `Microsoft.Windows.WDK.x64.nuspec`), x64 kernel-mode headers and libraries: a ZIP file; no x86 kernel library in it | `63c939fb5a79295bf40e941db592681272219b04edff095fe2f3d123e5579a90` | https://api.nuget.org/v3-flatcontainer/microsoft.windows.wdk.x64/10.0.28000.2526/microsoft.windows.wdk.x64.10.0.28000.2526.nupkg |
| `microsoft.windows.sdk.cpp.10.0.28000.2526.nupkg` | - | The Windows SDK of the same version, whose `c\Include\10.0.28000.0\shared` holds `usb.h`, `usbioctl.h` and `usbspec.h`: a ZIP file | `be1b419491607eae6f7c57844ebab39face9643c51e2af1d9176a3ba0d0b23fc` | https://api.nuget.org/v3-flatcontainer/microsoft.windows.sdk.cpp/10.0.28000.2526/microsoft.windows.sdk.cpp.10.0.28000.2526.nupkg |
| `wdksetup.exe` | - | The Windows Driver Kit for Windows 11 22H2, kit 10.0.22621.0, installer version 10.1.22621.382: run with `/layout` it downloads the kit without installing it; of what it downloads, `Windows Driver Kit Headers and Libs-x86_en-us.msi` (SHA-256 `5a42c0a02b781c614bd656f894bb7ea004093c0db1ee83c23a46ab35bf9a37c3`), expanded with `msiexec /a`, holds `Lib\10.0.22621.0\km\x86\usbdex.lib`, the x86 library the 10.0.28000.2526 kit lacks (`gap-analysis/streams.md`, section 1.5) | `f3948d1486f8a7821bcef431487d3893fcd3a053d97ab37a1333a0c26e0bd232` | https://download.microsoft.com/download/c/6/4/c64e8e90-4143-4e86-93d7-0209b0b30626/wdk/wdksetup.exe (from https://go.microsoft.com/fwlink/?linkid=2196230) |

### Floppy sets

The floppy images of the older systems, as `sha256sum` prints them; each set is checked with `sha256sum -c` in its own folder. All are the maintainers' own media.

Windows NT 3.1 Workstation (3.10.511.1), 3.5-inch set, in `winnt3x-4/winnt31-wks-3.10.511.1-floppies`:

```
4b76422a11acbfdf86512b7a9cc13c87fa05363b28048e0001db4a4c3bbb00fc *Disk01.img
3423c92b94f4728fc0b2d837db5828b075e60fcee97ab05de761feedeaedadda *Disk02.img
2ab060314380e06185143c1360a7d74072b6a606fe0500b7335baee10a058c7a *Disk03.img
dcde37ea18cfed3acadee7b2cf9d0efa250c72f6dbc9dd171e4975a11d0a8582 *Disk04.img
83f55301def4942ad774253da3188ab9ec50ad699c9ff42c1e07169d92ba985c *Disk05.img
2fed0cc49393bcce5666a287f958bdfb334dc6af87f049c72a18a003f1ff92a1 *Disk06.img
67e0ceecfe4d2f6b0e5efa5a10811a25d9d395e6ff10b168408811b1fd9a0adf *Disk07.img
a947386302625103d01dde46341b070e1b69c5a56c6f28b3a8caad0f9de5a333 *Disk08.img
2f9103d21d15d98c441cb19a4dbcb8b7d4dc978b1ccd64f6d3ffde379be103cb *Disk09.img
27dee84f0cba92d89cc227656bbc4915e679363afbb0eacc70df3ea0a45cd3fe *Disk10.img
932fdd4afeb8f70e51152a797b3dbc64e0a087ed701d2d047ae189e038523245 *Disk11.img
c306960cc347a2485aa0fa2207e2ee5c8737778da1ce6be037d78779ff383345 *Disk12.img
3a63b5e696d52880c74c6609c1c81fcc89afd6724f41f48f6d0828412899f685 *Disk13.img
bd3a35700417b690d9b0223cb93c42ff155cf72565e6031782a1fce747790d1d *Disk14.img
8b6b3181133cda5f9fdba4d6eb551eeb984c78d97ec490667613d521b98ed7d7 *Disk15.img
dfb1d024f7e6170e5a83f323fab7ca283a7c1a2169829d59ae4db676f2d49ba1 *Disk16.img
0c7ab8166be5b6a80e31c3b3f588b682453b1e56f09ec759c1130076458b0a3e *Disk17.img
1dbce18369aa3d1550f7666c24d994f8ff63a13dd7410aac66452d25af9281ed *Disk18.img
7f908f4efd7b74428a00336c9dd56194355979e113d66fdeb3b4a901d7da18b4 *Disk19.img
e9520d60a1d70afc0f669b904be615b5af82c5852d800df0d0c8093c48ceffc4 *Disk20.img
10314c1355bbfcaebc86c2c455658f9b0406d4f89345f715f7ec9c2d48036d6b *Disk21.img
7315e425cfd43edf34550b90073343cae2799b470d9863e2679ce80f197c48ed *Disk22.img
```

Windows NT 3.5 Workstation (3.50.807), setup floppies for the CD, in `winnt3x-4/winnt35-wks-3.50.807-extras/Bootdisks`:

```
b9b288b6c74db0ed8b703573ce8a0decf73787bfc53c24dac73ec798221b1f5b *Windows NT 3.5 Workstation Setup Boot Disk.img
e8dcf882f187f5c74cc3a6cbd53d5ae6b880057efd64e6f0a269d9b77fd62a3b *Windows NT 3.5 Workstation Setup Disk 2.img
5f8e50acd5e5ffb34346519b9e01bf17f442bde15ff3363255548a154d6191e1 *Windows NT 3.5 Workstation Setup Disk 3.img
```

Beside it, in `winnt3x-4/winnt35-wks-3.50.807-extras/Pentium II+ Patch`, setup files the copy carries for installing on later processors (its `ReadThis.txt` says to copy them into the system folder after the first restart):

```
5f481b87eb07096e4d8e9cbb508f163b0ed3ca96a1e11215ad15a3b2724d0095 *ReadThis.txt
17622adbb092d7ad1670555134340520de434d9db1a1786525faa0baf9f0bbc9 *initial.inf
e44f6bf748e7d8fa0eb96ac53b1bb6e55fd52d60a7c8bea405d006b0c91b64bd *setup.inf
```

Windows NT 3.51 Workstation (3.51.1057.1), setup floppies for the CD, in `winnt3x-4/winnt351-wks-3.51.1057.1-extras/Bootdisks`:

```
eeeeb5b96f2f7e3b36810e3318603a096daa24661215e94883d2b0a51c51a844 *Disk01.img
71106233162b57e437210fe39e247549d2fbb1820ad01dff28f93480c3ba4eed *Disk02.img
779875a30c7080fa4e8e9d6bc6f515cc8e6dd066a46b69b8be6b681f21eb19d7 *Disk03.img
```

Windows 95 OSR2 (4.00.950 B), 3.5-inch set, in `win9x/win95-osr2-4.00.1111-floppies`:

```
134df44178444675237cf51fb1b7f7f60af1fc5f4170e8ceff5bd11d6965d6c9 *Boot.img
fa35f53e28dfe17d23af01eb27cf37384ec8dfc8a0d21a91a8b3a7def2dae3d2 *Disk01.img
991b7d929bd83413abc8b2c1f9e5dfa9ad10f55d8221acddd4dac197d724cba3 *Disk02.img
47c13ec3b0822b141018f35f6e7d7aec45f5aae6a677a2877086fd35b6b34a05 *Disk03.img
749f9af9fbad10ec3c01d1a75a7d8ac24a485e7ad8afca8ed514a6ffce8825fa *Disk04.img
534cf0a89aa8797045e7d2de84dcc3f47b3d171f99a86885e3d7e6d67ba138ae *Disk05.img
b48f8e7541a6b64d1e8aa9e2943251e7f03f658ca2fcbdf1acf337ccadfeefea *Disk06.img
0cea8c271cba68e64298a190b995f57ad601cb4fce056545cae07d76b97fa8e0 *Disk07.img
99b64f1346e5f7853dabe80153f918efb7b261f6ca62a16fb751ad539d025904 *Disk08.img
a6212974e892ea2d2db07c53b71264867d24e46b936ca354fb793e434334ec42 *Disk09.img
1e8623247ed3e84eec70582785c33a09c808b5f4900ed0fc900149235a2bdc15 *Disk10.img
d28ccb290e9fa381f686e392eff4d3144c1bcb73da91721054554783c0ef790d *Disk11.img
5a1d30779bd1287c79315af2314ae634bfdeb6f2effaf1c19c73c713463a5a68 *Disk12.img
8138763e41e62aae7f470867045ff0ff0fd9480734253d863b6e14b3d926c028 *Disk13.img
c005e6d55cfc2d5b347c07f049085070708978947119ff0654d8c5e0cb48c8ba *Disk14.img
5daa18386f4f831a669c272f4f630240f0b9e8625f7e0ef8addd38420edb20b7 *Disk15.img
4a4d98284d048b3e75ded2d760863634fbee83cc8156363f4a922f04f5286087 *Disk16.img
dce0c820120184542b242c23a53d68d7bd1fff4c7ef17d88f2e68ba0cdda52af *Disk17.img
681cf60fc3839776db20929b5180b13571fa762d39a29e994550df3f4723463e *Disk18.img
e5c176f3d076d57c58ba9645ff6758b150bc4c90fe583806fa948da485ebede7 *Disk19.img
22b298c129bae54b22074e310d52658e6dc0be60273c70bdb7b3792402cc48b9 *Disk20.img
92346df0c4fd13831c944b5163dbd1fa4d688df51201a506975c9931066e4a0a *Disk21.img
35bbe8ee76f467f2efcff775fab6b3ce17055f6b54e238bfacc76ef3c2a9b89b *Disk22.img
```

Windows 1.04, 5.25-inch set (360 KB disk images), in `win1-3/win1.04-floppies`:

```
cb1a306a4d4c4de94fcc44e2d41198e7346df23f756e5025e2f57051695173f6 *D1_Setup.img
f1f5f0b81c400b713c96bf8fe5c2bd13ce2cd2d20752a86b2634c483876d1510 *D2_Build.img
5552ca3420ef2454154e3286e74fd0a826b5635603e2087fefd076cda7f9ebee *D3_Utility.img
b24964fc896fa8cb27dc8be1c0d087886c1ab15ae95624891df2cb21fcf6688d *D4_Font.img
0394d3513960fd2c721d82da4eb83f6456686cff767f79a5d4d1532928e47eb3 *D5_Apps.img
0fa003f82e4e7d85c7db1f6ba3f1168e988c7a0ab64295b8ed2d3ab9eb344fdd *D6_Write.img
57eeed4f6dd9ea9af1ad257a3f57f1b2c931136980bca4b23e7ffb8e4bfe75e2 *D7_Spdisk.img
```

Windows 2.03, 3.5-inch set (720 KB disk images), in `win1-3/win2.03-floppies`:

```
7dcfc9c2933fa808306b34ab6ec6c0de46ec1e485994a767a3ab1b706cc4b692 *disk1.img
f5a0f17c126e5742cd93d9173e52b092ba07eb6347cb4eb1f99f0223b4c755a3 *disk2.img
8da41ec7546921d5ef48c617ab454919f4ed0c74ebefd91278ffe7e95f2bc812 *disk3.img
4f61d16e4f19fec9d2fc47329c16c389feb3c07c63d2af2c234d11c441ecf7a6 *disk4.img
0e45deea26b4c98fccee58220ed955c6e33edb89531c094ac9936eb60debf072 *disk5.img
```

Windows 3.0, 3.5-inch set (720 KB disk images), in `win1-3/win3.0-floppies`:

```
58de1cb3b39a91656fcbb3c3555719f6cddd206b11d11fddbef27a5c3087b61c *DISK01.IMG
4d338459ac4a550da5361e77e0cb81cc9591b6058f3fed346e58275ef0d58e42 *DISK02.IMG
b23c61486a5c72d92e287de6a7be6a88d20d99d1241a82f4f7abbf8c4daa5bca *DISK03.IMG
2368eabf5b12387597ca3e2713cf8eb96d56ceee188b80e75b26c08dce04c906 *DISK04.IMG
c09cc57d178ab7f03d5e6fed86a944fa0d56e41f7001b7d5f2e78c896fed9004 *DISK05.IMG
c94b7816a792881e8062be95b4b8519272129a57db2ebe7a48b9e9871714cf5f *DISK06.IMG
c31b4919016bafaf14366731f810bad0e6b4eebe3d655900c71cfa922780fec3 *DISK07.IMG
```

Windows 3.1 (3.10.103), 3.5-inch set (1.44 MB disk images), in `win1-3/win3.1-3.10.103-floppies`:

```
86a56b7068993037ae950d0c81b29029b154e8c068c3f72f5e5e51a5833be8e2 *Disk01.img
c8343fd2b8be589df1d3634cd73c7e6eb493e1009a7b58fdbaf856db113665c7 *Disk02.img
1f5e2bd0d96d1aabd4e83690f208f4b0b637f029bf53c93f0823291fe1fb6f0f *Disk03.img
ba4f934f75b80d8e7652a077b49724db67c7daa5c529cc877cb91a32f99ae576 *Disk04.img
4560f34f960b54bec30a4d8cd90c94fc4e6d1f45814c8659d1e5626afce9c8c3 *Disk05.img
3747b2670dfbc5c5e91396853f372a1ffd6aa876e5af442518172bfb59a4ad15 *Disk06.img
```

Windows 3.11, retail, 3.5-inch set (1.44 MB disk images), in `win1-3/win3.11-retail-floppies`:

```
bfe61ee42e61add2442bffa20b39996557835f54057b9efef19b05f92173a778 *DISK1.IMG
56a2afc50ab3fc49825764af01c81bdd8d11411012e8553e18dc48f61c3590ff *DISK2.IMG
3ea9110e04337da2873f53e472243873b28256b34ec70dc217eb73975361b6f0 *DISK3.IMG
13538166b2bfb988a76bb72657fcedf444a1ea5b22cc6444fa1130a01f8d2bba *DISK4.IMG
9d702c60162014bd50dd4875577f4783156b9949cbd072df58e93361028c8df7 *DISK5.IMG
d6b9736df3962c2e0a052e207cf7074055a194effdafd7c0d71f998de3862477 *DISK6.IMG
```

Windows for Workgroups 3.11, OEM, 3.5-inch set (1.44 MB disk images), in `win1-3/wfw3.11-oem-floppies`:

```
e25b14977909417decc4f66552d0d9203e5e9fd7db218618045800689cd00b9a *Disk01.img
605ad983dd31ef67530932b73859d9dd66b7ff8c4b98e1a5b9b2969090e61260 *Disk02.img
4cf217bd4d90c19810373ce220cb19ee179c47d65dd3381708be03f9c0fb3372 *Disk03.img
99746e8858d100c8e7101f7b78f730cb96e235b10160f3c29d73c49bf843ab85 *Disk04.img
89bf30cd8e3dbe0030f8765d7fabf2311169284b44e1b0c1e825a17b56e4d91a *Disk05.img
5b740ab651fba8326adc85162e144684de5419104d0e3f05e415badbde6b75c2 *Disk06.img
68635c62f2664e9e53398a02305c22888a8d4ec720d05894d10b6b9a33f93fac *Disk07.img
454c5aa20389c02ce7f518923523e0579495f1672aa1d3fc755e37c03b117f9e *Disk08.img
```

MS-DOS 6.22 with the Supplemental Disk, 3.5-inch set (1.44 MB disk images), in `dos/msdos-6.22-plus-enhanced-tools-floppies`:

```
b88030401122d234ea6aafba3cfed7de2b7b1782700a67be5498edca6f9fec5d *Disk1.img
e1d48a415495a17d65316d5328a91d7df0910fb1e42b0b07e7dbf8a4b4df305a *Disk2.img
52a3b4e7f5973c38f2517dbb20426bf5c8bd62f202e84a85d3d7283401d5e63c *Disk3.img
774ea0611b5602133f7719339294eb6936d1256bb534733ecdd9c9de47e57090 *Suppdisk.img
```

FreeDOS 1.4, the boot floppy beside the Live CD (1.44 MB disk image, volume label `FD14-BOOT`), in `dos/freedos-1.4-livecd-extras`:

```
ab6882e068ec2a47cf2f60bf0260d247310f2a4ed0050bcf749c54e80a08dd9e *FD14BOOT.img
```
