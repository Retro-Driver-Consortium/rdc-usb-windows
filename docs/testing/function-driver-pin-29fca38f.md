# Function-driver pin 29fca38f

Roadmap task 8.8 and Windows design record 0012, section 11.2. The
Windows package pin moves from `fc06f70ba73673b2110fdbe15b520a63d1ec2520`
to `29fca38fb4a78e300c8c264261b6dc3e94768d53`. See the
[previous pin reading](function-driver-pin-fc06f70b.md).

FD a2689120 adds the shared virtual SCSI port's disk registration and
withdrawal when WDMHOST offers the storage-unit service. WDMHOST
inventory v2 can then associate a disk's port, path, target and LUN with
its USB controller for older-NT installed-system conversion. Hosts
without the service keep the existing address-query path. FD design
record 0029, section 12, covers registration, and rdc-winwdm record 0056
covers the host inventory. FD record 0029, section 11.3, covers late
partition discovery and disk-class recovery through a volatile service
key and temporary image alias on IDE-only NT systems.

FD record 0049, section 14, covers the 98 SE and ME boot storage link,
shutdown handoff and image descriptors. The storage SYS and IOS PDR
carry descriptors, and the existing package rule carries RDCUMSBT.TXT
with its four storage artifacts in 98-me/. The published Bridge and
Handoff claims remain 0 pending guest readings. The IOS bridge also
keeps split disk I/O and CD sense continuations in queue order. The
shared storage core is rebuilt into the W9X ownership probe.

FD records 0033 and 0037 cover UAS resume-state propagation. FD record
0012, section 7, covers removal, including completing active UAS
commands when the device disappears. FD record 0035, section 2, covers
the hosted Windows 95 HID middle button. FD record 0066 covers the
98 SE UAC1 test INF's inbox KS and WDM audio registration through
AlsoInstall in place of the private SysAudio RunOnce entry.

The x86 storage import allowlist and hosted names table record
ExQueueWorkItem for the shutdown worker and ZwCreateKey and ZwDeleteKey
for the NT disk-class alias. ZwSetValueKey was already in the storage
allowlist and is now attributed to the storage image in the names
table as well.

The packaged WDMHOST source at rdc-winwdm ccba1c61 resolves those
three Zw registry names through WhRegistryOverride in src/host/hreg.c
before it checks the NT kernel's exports. WINWDM.386 supplies them on
Windows 95.

The pinned UAS build script compiles the IOS port driver without the FD
include directory that holds rdcutypes.h. The Windows class build applies
the include flag from FD e3137752 to a build-local copy of that script.
The pinned checkout supplies the headers and sources, as required by FD
record 0051. The Windows wrapper still forwards -CoreDir for older FD
scripts that use it. Design record 0012, section 11.2, describes the
blob check and why this fix requires an unmodified UAS build script.

Installed-system USB conversion on Windows 95 and NT 3.1 to 4.0, and
the Windows 98 SE and ME USB boot handoff, are later-release work. The
verification packages described below include the older systems' storage
set and serial pair in winwdm/. Conversion and handoff were outside this
host reading.

## Build and package reading

The full build and package checks ran on 64-bit Windows 11 Pro
(10.0.26300) with complete BOOT inputs. The explicit -ClassDir and
-ClassCommit build passed with -CoreDir also supplied. It built rdcuasio.pdr and continued through rdcuvdu.sys.
The FD import check matched all 60 x86 storage imports to WINWDM.386.
The arrival check passed 300 rows in 14 manifests with 30 gathered
fragments. The existing arrival rows and permitted differences cover
the pin.

Compared with the fc06f70b build at Windows fe525b1744f8, the release
archive went from 174 to 172 paths and QEMU went from 171 to 172.
Both add 98-me/RDCUMSBT.TXT. Its four artifact hashes match and it
reports Bridge 0 and Handoff 0. The x86 storage image grew from 156576
to 170208 bytes. Its staged package copies and all seven NT BOOT
providers contain identical storage image bytes. The 98 SE/ME storage
PDR grew from 6503 to 13947 bytes. The W9X ownership probe grew from
603577 to 604197 bytes, and its build receipt names the new FD pin.
The UAS PDR matches the earlier bytes. Apart from the DriverVer stamp,
the only changed INF is the UAC1 test INF.

The xHCI Setup folders for NT 3.1, NT 3.5 and 3.51, and NT 4.0 each
needed 2853 FAT12 clusters. A 1.44 MB floppy holds 2847. The release
archive thus omits RDCUN31X.IMG, RDCUN35X.IMG and RDCUNT4X.IMG, which the
baseline QEMU archive already omitted. BOOT/IMAGES/NTSETUP.TXT records
the omissions under the capacity rule in Windows design record 0002.
The Setup folders and providers remain in both verification archives.
The BOOT inputs include a converter rebuilt from this Windows branch
with the existing hosted BOOT dependency. Both base archives passed the
SHA256.TXT and ZIP checks.

The 811 integrated and 812 standalone check cases passed. The standalone
run also tests that the caller's scratch sentinel survives. BOOT
packaging and media fixtures passed.

An earlier release 1 pin followed at 39f5a0cf. See the [release 1 pin history](function-driver-pin-770293e6.md).
