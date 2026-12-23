# 0110. USB boot moves to release 2

Agreed (maintainers: "All USB boot to release 2, by exclusion").

## Roadmap tasks

Task 13.5 covers release 1 packages and their installer reading. Tasks 8.3
and 11.35 to 11.39 cover Setup driver media and the USB boot package,
converter, installer and documentation in release 2. Record 0012 covers
ordinary install-media integration under task 8.4.

## Source

Roadmap question 2036 records the maintainers' decision.
`docs/build-and-test.md` and the Release scope section of
`scripts/README.md` describe the 98-up build, installer and packaging
scope. Design record 0012, section 11.14, describes the two-archive layout.

## Original scope (historical)

The original release 1 plan used `-ReleaseScope 98-up`. Current release 1
cuts use `-ReleaseScope noboot`. The original scope omitted the entire
BOOT tree, Setup driver media and the installed-system conversion programs.
Build and package steps skip BOOT inputs in this scope.
The root SETUP.EXE still starts ordinary driver Setup. Ordinary USB storage,
including USBSTOR, mass storage, UAS and their class driver installation,
keeps its existing path.

The same scope selects the installer build. Its wizard omits the Boot from
USB page and Components choices, including conversion on Windows 98 SE and
ME. The boot engine refuses dispatch in this scope before any package or
system access. Setup identifies USB boot as release 2 when it refuses
a boot switch or an option used only by the converter. Its diagnostic
puts the refused switch on a separate line. The ordinary /yes and /list
options remain available. In both scopes, /help and -help go through the
ordinary unknown-argument path, which prints installer usage. Setup help
identifies USB boot as release 2. The default scope, full, keeps the USB
boot source and the existing full package and installer paths.

## Verification

Verify both builds by inspecting the downloads and their inventories.
Check that the scoped package checks reject leaked BOOT trees, Setup media
and converters, and that the default package checks still validate BOOT.
Use host argument and wizard checks where available and guest readings for
installer interaction. Check /help and -help in both host scope builds and
read the resulting diagnostic and usage in the scoped guest console.

## Order of work

1. Use the existing 98-up scope to skip BOOT build and packaging steps.
   Check the staged packages and both downloads for excluded files.
2. Build the native installer with that scope. Check the wizard layout
   and boot switch refusals with host tests, then read them in a guest.
3. Update the roadmap, build instructions and user guides once the
   package and installer scope checks agree.

## Open questions

Question 2036 settles the release scope. What wording should Setup use
for the USB boot refusal and help?

- (a) Approve the draft wording that says USB boot will be available in
  release 2 and names the refused switch in the diagnostic.
- (b) Supply replacement wording for the diagnostic and help.

Proposed: (a).

## Amendment: the F6 text-mode Setup file returns to release 1

Decided (maintainers; roadmap question 2259): from 0.1.9.0 the release
download carries `txtsetup.oem` for text-mode Setup of Windows 2000, XP
and Server 2003, as xHCI98 does, in the two driver folders that already
hold the files it names: `nt-x86\txtsetup.oem` (the bytes of
`src/wdm/txtsetup.oem`) beside `rdcuxhci.sys`, `rdcuhlpr.sys` and
`rdcuxhci.inf`, and `nt-x64\txtsetup.oem` (the bytes of
`src/wdm/txtsetup-amd64.oem`) beside `rdcuxhci.sys` and `rdcuxhci.inf`.
This revises the original scope above in this one respect, and question
2036 with it: the ordinary F6 file of design record 0012 (task 8.14,
split from task 8.3) is a release 1 file again.

What stays in release 2 is unchanged: the `BOOT` tree (`SETUP-NT`,
`IMAGES`, `CONVERT`), the RDCUBOOT conversion and its programs, the NT
3.1 to 4.0 driver disk (`src/ntboot/txtsetup.oem`, `rdcuboot.*`), ready
BOOT floppy images, installing Windows onto a USB disk (task 8.3-R, question
1197) and the installer's boot choices. Microsoft's `USBD.SY_`,
`HIDCLASS.SY_`, `HIDPARSE.SY_` and `USBSTOR.SY_`, which the 32-bit
default option takes from the user's own CD, are never carried.

**Packaging.** The current release cut uses `noboot`. All three scopes
(`noboot`, `98-up` and `full`) copy the two files into the family folders.
The scope deny lists of `98-up` and `noboot` allow exactly `nt-x86/txtsetup.oem` and
`nt-x64/txtsetup.oem`, and keep refusing a `txtsetup.oem` anywhere else and
any image in the zip. The full scope keeps its `BOOT\SETUP-NT` and
`BOOT\IMAGES` media. In every scope the two ordinary F6 images are separate
downloads, never inside the zip. The files are static
templates: they name no catalog and nothing in them depends on a
signature. Release signing changes only the `nt-x64` images and adds
their catalog and certificate, so the shipped `txtsetup.oem` names the
signed files of its folder. The download check (`verify-downloads.py`,
run on the unsigned and on the final signed download) requires both files
(and the two images beside the zip, below) from 0.1.9.0 on, with their `[Disks]` tag file and every file their disk
`d1` names beside them.

**Ready floppy images** (maintainers, further decisions under question
2259). Each release from 0.1.9.0 also has two ready 1.44 MB FAT12 images
of `scripts\make-f6-floppy.ps1`, published as separate files beside the
zip and not inside it: `rdc-usb-f6-2kxp-x86-<version>.img`, made from `nt-x86` for
Windows 2000 and 32-bit XP and Server 2003 (one image; no image of its own
for 2000), and `rdc-usb-f6-2kxp-x64-<version>.img`, made from `nt-x64` for XP x64 and
Server 2003 x64 (from 0.2.1.0 this image is `rdc-usb-f6-xp-x64-<version>.img`;
[record 0012](0012-packages-f6-and-test-signing.md) has the change). Each holds `txtsetup.oem`, the files its disk `d1` names
and the catalog their INF names where the folder holds it; the zip keeps
`txtsetup.oem` and those files in its two folders as above. The floppies
carry the xHCI entries alone (no EHCI entry). Neither image carries
Microsoft's `USBD.SY_`, `HIDCLASS.SY_`, `HIDPARSE.SY_` or `USBSTOR.SY_`.
The 32-bit default option, `RDCUXW2K`, takes those four from its disk
`d2`, which `txtsetup.oem` tags `\usbd.sy_` at the root of the same drive
A:. Of the ways offered (room on the image for the user to add the files,
or a second disk for `d2`), the image leaves room: it is made with
`make-f6-floppy.ps1 -NoCdFiles`, which refuses an image with less than
128 KiB free or fewer than four free root entries, and the user copies the
four files from the `I386` folder of their own CD to the root of the
written floppy (or into the image with an image tool). Once they are
there the default option works unchanged, with one floppy and no disk
swap; `txtsetup.oem` is not changed. A second disk would need a second
floppy and a disk swap Setup asks for in drive A:, for no gain.

The images are made after signing, from the signed folder files: the
release cut makes both from the signed base after the signing step and
writes each beside the zip with its own `.sha256` file, in the manifest
form of the zip's; a build's packaging makes them the same way from its
unsigned folders, under `out\dl\f6\<flavour>\`, where the unsigned
download check reads them. "Beside the zip" means the published downloads. The cut checks read each image's FAT12 root against its
folder in the zip: the same files, byte for byte, the `[Disks]` tag file
present, and on the 32-bit image none of the four CD files and the room
for them; and they refuse an image inside the zip.

**Verification.** Package and download checks with planted faults: each
file missing, changed, its tag or a named file missing, a stray
`txtsetup.oem` in `BOOT`, `nt3-4`, `98-me` or `USBDRV`, a CD file or an
image elsewhere; an image missing, with a file differing from its folder,
without its tag file, with an extra file, with a CD file, or too full. Guest readings: text-mode Setup of Windows 2000 and XP with
`rdc-usb-f6-2kxp-x86-<version>.img`, the four CD files added as the user guide
says (task 8.14-R).
