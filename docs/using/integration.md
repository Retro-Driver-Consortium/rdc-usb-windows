# Installing from Windows Setup and from integrated install media

Integrate the USB 3 controller driver, `rdcuxhci.sys`, by adding the driver to the install media beforehand with nLite (Windows 2000, XP and Server 2003), NTLite or DISM (Windows 7 to 10). Where the driver loads during Setup, a USB keyboard and a USB stick on a USB 3 controller can be used during the install. An integrated Plug and Play driver loads when Windows configures the controller (on 64-bit Windows Vista and later, once test signing is on, as below).

The download carries a plain-text form of this guide, `INTEGRATE.TXT`, at its root (source: `docs/using/integrate.txt`).

The `noboot` download has no driver disk for Windows NT 3.1 to 4.0 and no `BOOT` folder. The sections on `BOOT\SETUP-NT`, `BOOT\IMAGES` and text-mode integration from those files apply only to builds that include `BOOT`.

The download's `nt-x86` and `nt-x64` folders each hold `txtsetup.oem` for [the F6 floppy](#the-f6-floppy). Integrate the INFs as Plug and Play drivers.

## Which folder

Choose the family that matches the target Windows. The controller and basic drivers are in the family folder at the package root. Offered drivers are in `USBDRV\<kind>\<family>\`, where each folder is a complete Have Disk set. The included function-driver files are those of the pinned rdc-usb-function-drivers release.

| Folder | Windows | Holds |
|---|---|---|
| `95` | 95 | The drivers rdc-winwdm loads (`rdcuxhcw.inf`, `rdcuxhci.sys`, `rdcuehcw.inf`, `rdcuehci.sys`, `rdcuusbd.sys`, and the connection manager); no integration route |
| `nt3-4` | NT 3.1 to 4.0 | The same set for rdc-winwdm; no integration route |
| `98-me` | 98 SE, ME (`98-me\fe`: 98 first edition) | `rdcuxhci.inf`, `rdcuxhci.sys`, `rdcuehci.inf`, `rdcuehci.sys`; the storage driver `rdcumsc.inf`/`rdcumsc.sys` and bridge `rdcumsio.inf`/`rdcumsio.pdr`; the UAS driver `rdcuas.inf`/`rdcuas.sys` and bridge `rdcuasio.inf`/`rdcuasio.pdr` |
| `nt-x86` | 32-bit Windows 2000, XP, Server 2003, Vista, 7, 8, 8.1, 10 | `rdcuxhci.inf`, `rdcuxhci.sys`, `rdcuhlpr.sys`, `txtsetup.oem` (F6), `rdcuehci.inf`, `rdcuehci.sys`, the UAS driver `rdcuas.inf`/`rdcuas.sys` and the Basic floppy INF `rdcuflpn.inf` |
| `nt-x64` | XP x64, Server 2003 x64, 64-bit Vista to 10 | `rdcuxhci.inf`, `rdcuxhci.sys`, `txtsetup.oem` (F6), the UAS driver `rdcuas.inf`/`rdcuas.sys` with its catalog `rdcuas.cat`, and the Basic floppy INF `rdcuflpn.inf`; when test-signed, `rdcuxhci.cat` and `rdcutest.cer` |

When the installer build carries UAS (`INST_CARRIES_UAS`),
select `rdcuas.inf` in the family folder, `nt-x86\` for a 32-bit NT image or
`nt-x64\` for a 64-bit NT image. The 64-bit folder holds the pinned release's
test-signed driver and `rdcuas.cat`, signed by rdc-usb-function-drivers'
certificate, beside `rdcuxhci.inf` and its own catalog. The Windows 98 SE and ME set is in
`98-me\`, with its bridge (`rdcuasio.inf` and `rdcuasio.pdr`).

When included, `rdcuvdu.inf`, `rdcuvdu.sys` and the standalone viewer `RDCUCAM.EXE` are in `USBDRV\video\98-me\` and `USBDRV\video\nt-x86\`. Run the viewer directly from the matching folder without installation to preview the camera or take snapshots.

For text-mode Setup of Windows 2000, XP and Server 2003, `nt-x86` and `nt-x64` each hold `txtsetup.oem` beside the controller driver files it names: see [the F6 floppy](#the-f6-floppy). Other Windows Setup driver media are outside the download's scope. See [Setup media in builds that carry BOOT](#setup-media-in-builds-that-carry-boot).

`rdcuehci.inf` and `rdcuehci.sys` are the USB 2.0 (EHCI) controller driver. To put the EHCI driver on install media for a supported system, add `rdcuehci.inf` with the integration tool. To install it after Windows Setup finishes, run the RDC package's `INSTALL.BAT` or `SETUP.EXE` from within Windows. The package's installer offers and installs its EHCI driver by default where the [EHCI offer rules](ehci.md) allow it.

Windows 98 SE and ME have no text-mode Setup or integration tool. Use the RDC package's installer from within Windows.

The `95` folder (Windows 95) and the `nt3-4` folder (Windows NT 3.1 to 4.0) are for the systems whose drivers rdc-winwdm loads; nothing of them goes into Setup or install media. Their INFs are not for any other Windows.

On NT 3.51 and NT 4.0 SP1, with rdc-winwdm 1.5 or later installed, `tools\rdcuinst\RDCUINST.EXE`, run from a command prompt in the package, installs the drivers from `nt3-4` (`/uninstall` removes them, `/list` shows the plan and changes nothing); the installer's window there shows the same plan and names this command. It stops, changing nothing, where WINUSB's NT driver is installed: uninstall that first.

The `95` and `nt3-4` folders also hold the storage driver, `rdcumscw.inf` and `rdcumsc.sys` (in `95` with its port driver pair `rdcumsiw.inf` and `rdcumsio.pdr`), which is also the UAS driver on these systems. The `USBDRV\hid\95` and `USBDRV\hid\nt3-4` folders also hold `hidclass.sys`, the HID class stand-in that the installer places; no INF names it.

## Which drivers are x86 only

The xHCI driver, the connection manager and the networking miniports each have an amd64 INF. The EHCI driver, the helper, `RDCUPFW.SYS` and `rdcuusbd.sys` are x86 only. The folders `95\` and `nt3-4\` hold the drivers that rdc-winwdm loads on Windows 95 and Windows NT 3.1 to 4.0; in each, the connection manager is in `cm\`.

## The class INFs

The INF-only packages bind drivers Windows already has, or that a storage pack has put on Windows 98, to a kind of device.

| INF | Folder | Windows | What it binds |
|---|---|---|---|
| `rdcuflp9.inf` | `USBDRV\floppy\98-me\` | 98 SE, with a storage pack that supplies `USBSTOR.SYS`, `USBNTMAP.SYS` and `USBMPHLP.PDR` | USB floppy drives (UFI), by the storage pack's drivers |
| `rdcuflpm.inf` | `USBDRV\floppy\98-me\` | ME | USB floppy drives, by ME's own `USBSTOR.SYS` and `USBNTMAP.SYS` |
| `rdcuprnm.inf` | `USBDRV\printer\98-me\` | ME | USB printers, by ME's own `usbprint.sys` |
| `rdcuptpm.inf` | `USBDRV\ptp\98-me\` | ME | PTP cameras, by ME's own `STI.PTPUSBSection` (`ptpusd.dll`, `ptpusb.dll`, `usbscan.sys`) |
| `rdcuflpn.inf` | `nt-x86\` or `nt-x64\` | 2000 and later | USB floppy drives, by the install sections of Windows' own `usbstor.inf` |
| `rdcucdc.inf` | `USBDRV\cdc\<family>\` | 2000 and later | CDC-ACM serial devices as COM ports, by Windows' own `usbser.sys` |
| `rdcurnds.inf` | `USBDRV\network\<family>\` | XP to 7 | RNDIS network devices, by the install sections of Windows' own `netrndis.inf` |
| `rdcucdcm.inf` | `USBDRV\cdc\nt-x86\` | 2000 | Composite boards with a CDC-ACM serial function, each by its vendor and product id, whole, as a COM port by Windows' own `usbser.sys`; a board bound whole loses its other functions, so add it only for such a board whose serial port is wanted. `rdcucdc.inf` binds the serial function alone of the boards whose descriptors put it at interface 0 |

For the NT rows that use `<family>`, choose `nt-x86` or `nt-x64` to match the image. The Realtek card reader set for Windows 98 SE and ME is in `USBDRV\storage\98-me\`. Select `rdcurtsm.inf` there and keep the accompanying `rdcumsc.sys` in the same folder.

When slipstreaming, select the applicable controller, Basic and UAS INFs in the root family folder and the applicable class INFs in their `USBDRV\<kind>\<family>\` folders. Add them as Plug and Play drivers. On Windows 98 SE and ME, use Device Manager after Windows Setup and browse to the same driver folder.

USB Audio, when supplied by the function-drivers pin, is in
`USBDRV\audio\<family>\`. Use `rdcuaud.inf` and keep the image beside it,
with the function drivers' catalog in the x64 folder.

For USB serial bridges on Windows 2000 and 32-bit XP, keep `rdcuser2.inf`,
`rdcuserc.inf` and `rdcuser.sys` together in `USBDRV\serial\nt-x86`; on XP
x64 and 64-bit Vista and 7, keep them with `rdcuser.cat` in
`USBDRV\serial\nt-x64`. Stage `rdcuserc.inf` before installing the adapter
with `rdcuser2.inf`.

The connection manager and Thunderbolt networking are in the family folder's `cm\` and `cm\tbnet\`. `cm\rdcucmf.inx` is the connection manager's filter for the tunnel ports; it is named `.inx` so that a search of the folder never offers it for a bridge, and is not for integration. The installer and tools are in `tools\`. The manual USB audio test set is in `USBDRV\test\uac1\98-me\`.

## The F6 floppy

The download's `nt-x86` and `nt-x64` folders each hold `txtsetup.oem`, the file text-mode Setup reads after F6, beside the USB 3 controller driver files it names.

The release page also offers two ready 1.44 MB floppy images as separate files beside the zip: `rdc-usb-f6-2kxp-x86-<version>.img` for Windows 2000 and 32-bit XP and Server 2003, made from `nt-x86`, and `rdc-usb-f6-xp-x64-<version>.img` for XP x64 and Server 2003 x64, made from `nt-x64`. Each image holds the same `txtsetup.oem` and driver files as its folder.

The floppy carries the USB 3 controller driver, `rdcuxhci.sys`, and on the 32-bit floppy its helper `rdcuhlpr.sys`, and no other RDC driver: with them, text-mode Setup serves the USB 3 controller and a USB keyboard, mouse or stick behind it. The EHCI, UAS and class drivers are not offered at F6; add them after Setup with `SETUP.EXE`, or integrate them as Plug and Play drivers (below). The driver needs no added settings at F6 or in a Windows PE: a value that is not in the registry has the default given in the settings guide.

For the initial F6 and floppy-selection prompts on either architecture, use a keyboard that works before the RDC driver loads, such as a USB keyboard with firmware support, a PS/2 keyboard, or equivalent virtual machine input.

Before starting Setup on XP x64 or Server 2003 x64, have a PS/2 keyboard or equivalent virtual machine input available for graphical Setup, including product-key entry and unsigned-driver questions.

1. Download the image for the Windows being installed from the release page: `rdc-usb-f6-2kxp-x86-<version>.img` or `rdc-usb-f6-xp-x64-<version>.img` (`rdc-usb-f6-2kxp-x64-<version>.img` up to 0.2.0.0). Its SHA-256 is in the `.sha256` file beside it.
2. Write the image to a 1.44 MB floppy with a disk image writer, or give the image to the virtual machine as its floppy drive A:.
3. For 32-bit Windows 2000, XP and Server 2003 only: copy `USBD.SY_`, `HIDCLASS.SY_`, `HIDPARSE.SY_` and `USBSTOR.SY_` from the `I386` folder of the Windows CD you are installing to the root of the floppy, with no folder. For a virtual machine's image, add them to the image's root with a floppy image tool. The download does not carry these four files, which are Windows' own; the image leaves room for them. The default choice in step 6 needs them.
4. Start Setup from the Windows CD with the floppy in drive A:. When the bottom line reads "Press F6 if you need to install a third party SCSI or RAID driver", press F6.
5. At "Setup could not determine the type of one or more mass storage devices", press S, keep the floppy in drive A:, and press Enter.
6. Choose the driver from the list and press Enter: on the 32-bit floppy the first choice in the table below is highlighted. Press Enter again to go on with Setup.
7. Select a disk on the computer's own disk controller. Setup may list the USB stick as an install target, but Windows installed there may fail to boot. When text-mode Setup finishes copying files, eject the floppy, leave the Windows CD available for graphical Setup, and boot from the target disk.
8. When Windows has started, run `SETUP.EXE` from the download to add the USB Tree, the EHCI, UAS and class drivers that apply, and the entry in Add/Remove Programs.

The 32-bit floppy offers two choices:

| Choice | Use it for |
|---|---|
| RDC USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD) | The default. The controller and its USB devices in text-mode Setup, and a USB keyboard, mouse or stick that keeps working into graphical Setup. It needs the four files of the Windows CD being installed on the floppy, at its root. Setup asks for them in drive A:; it cannot read them from the CD |
| RDC USB 3 Controller (32-bit Windows 2000/XP) | The controller and its USB devices in text-mode Setup alone, for a floppy without the four files |

The 64-bit floppy has the one choice, `RDC USB 3 Controller (Windows XP x64)`: XP x64 and Server 2003 x64 do not need the four files.

The Recovery Console, started from the CD, takes the floppy the same way (F6, then S).

To make the floppy without the image, copy to the root of an empty 1.44 MB floppy `txtsetup.oem`, `rdcuxhci.sys`, `rdcuhlpr.sys` and `rdcuxhci.inf` from `nt-x86` (and the four files of step 3), or `txtsetup.oem`, `rdcuxhci.sys`, `rdcuxhci.inf` and `rdcuxhci.cat` from `nt-x64`. A whole folder does not fit on a floppy.

From the source repository, `scripts\make-f6-floppy.ps1 -Package <the nt-x86 folder> -CdI386 <the CD's I386 folder> -Out <image>` writes the 32-bit image with the four files already on it. The command uses the ordinary `nt-x86` folder from a `noboot`, `98-up` or `full` build.

### Known issues

- **Without the four files of the CD** (the choice "RDC USB 3 Controller (32-bit Windows 2000/XP)"), Windows 2000 stops at its first graphical start with STOP `c000026c` when a USB keyboard, mouse or stick was used in text mode ([issue 0044](../issues/0044-xhci98-16-w2k-f6-first-gui-boot-usbd.md)), and Windows XP leaves a USB keyboard without a driver until graphical Setup's "Installing Devices" ends, so the unsigned-driver questions shown there cannot be answered from it ([issue 0038](../issues/0038-xhci98-10-xp-f6-gui-mode-usb-input.md)). Windows Setup copies `usbd.sys`, `hidclass.sys` and `hidparse.sys` only for Windows' own USB controllers. The default choice copies them from the floppy and avoids both.
- **XP x64 and Server 2003 x64** have no such choice: a USB keyboard does not answer the unsigned-driver questions of "Installing Devices" ([issue 0038](../issues/0038-xhci98-10-xp-f6-gui-mode-usb-input.md)). Answer them with a PS/2 keyboard, or integrate the driver as a Plug and Play driver instead.
- **Installing Windows onto a USB disk with the download.** Graphical Setup sets the USB storage driver back to demand start (`Start` 3), so the installed Windows does not start from the USB disk. Install onto a disk on the computer's own disk controller.

### Setup media in builds that carry BOOT

The text-mode Setup files for builds that carry BOOT are under `BOOT\SETUP-NT`: `X86` for 32-bit Windows 2000, XP and Server 2003, and `X64` for XP x64 and Server 2003 x64. Each folder holds `TXTSETUP.OEM` beside its controller INF, driver and catalog.

Ready floppy images are under `BOOT\IMAGES`: `RDCUX64.IMG` for XP x64 and Server 2003 x64, and the controller-only images `RDCU2K.IMG`, `RDCUXP.IMG` and `RDCU2003.IMG`, which offer only **RDC USB 3 Controller (32-bit Windows 2000/XP)**.

For a USB system install on 32-bit Windows, assemble full local media with the matching Windows CD's `I386` folder:

```
scripts\make-f6-floppy.ps1 -BootFamily X86 -Package <BOOT\SETUP-NT\X86> -CdI386 <the target CD's I386 folder> -BootTarget <w2k|xp|w2003> -Out <image>
```

The full 32-bit media take the four Microsoft files from the target Windows CD named by `-CdI386`. The script writes them only to the requested local folder or image.

For NT 3.1 to 4.0 use the [NT provider disk](install-winwdm.md#installing-windows-nt-from-the-driver-disk).

The default choice on the full 32-bit `BOOT` media also loads the USB storage driver at Windows startup. Without it, the first start from a USB system disk stops with STOP `0x7B`.

On XP, graphical Setup's Installing Devices can set the USB storage driver back to demand start. A USB system disk needs USBSTOR at boot start through graphical Setup and subsequent device reconfiguration. The xHCI driver retains that setting when it can identify the system disk behind its own USBSTOR path. See [boot registry settings](settings-ntboot.md#native-2000-xp-and-server-2003).

## nLite: Windows 2000, XP and Server 2003

For Plug and Play integration, copy the Windows CD with nLite and choose
Drivers among the tasks. Add the controller and applicable EHCI INF from the
root family folder as Plug and Play drivers, with the UAS INF from the same
folder where it applies. Add any applicable class INF
from its `USBDRV\<kind>\<family>\` folder as a Plug and Play driver. Write
the image and start Setup from it.

Integrating with nLite does not avoid the F6 step on Windows 2000 and XP. On an integrated CD, Windows 2000 stops at the first boot, and on XP the USB keyboard stops working during "Installing Devices". Use [the F6 floppy](#the-f6-floppy) with the four files of your Windows CD, or use a PS/2 keyboard and install the drivers after Setup.

For text-mode integration, use the following steps with a build that
carries BOOT.

nLite copies the CD to a folder, adds drivers to it and writes a new CD image. For controller-only text-mode integration on 32-bit Windows 2000, XP or Server 2003, start with `BOOT\SETUP-NT\X86`. For the full 32-bit option, use the F6 command above with `-LocalFolder <new folder>` in place of `-Out <image>` and use the resulting folder. For XP x64 or Server 2003 x64, use `BOOT\SETUP-NT\X64`.

1. Copy the Windows CD with nLite and choose Drivers among the tasks.
2. On the Drivers page choose Insert, then Single driver, and pick `RDCUXHCI.INF` in the selected Setup folder.
3. nLite reads `TXTSETUP.OEM` beside the INF. Choose the text-mode driver and the controller option for your media. For the locally assembled full 32-bit folder, choose "RDC USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD)".
4. Add the applicable EHCI, Basic and UAS INFs from the root family folder and the applicable class INFs from `USBDRV\<kind>\<family>\` as Plug and Play drivers.
5. Write the image and start Setup from it.

See [Booting Windows from a USB disk](boot-usb.md) for media choices and installed-system conversion.

## x64 WinPE test signing for NTLite and DISM

When adding the test-signed x64 driver to `boot.wim` with
either tool, put `nt-x64\rdcutest.cer` into the Local Computer Root and
TrustedPublisher stores of each `boot.wim` image that gets the driver.

On the servicing PC, open an administrator Command Prompt in the unpacked
RDC package. Install the certificate in the servicing PC's two stores as
shown under [the test signature](#64-bit-windows-vista-to-10-the-test-signature).
Find its thumbprint with `certutil -dump nt-x64\rdcutest.cer` and remove any
spaces from it. With the first `boot.wim` index mounted at `C:\work\mount`,
replace `<thumbprint>` in the following commands with that value.

```
reg load HKLM\RdcWinPE C:\work\mount\Windows\System32\config\SOFTWARE
reg copy "HKLM\SOFTWARE\Microsoft\SystemCertificates\Root\Certificates\<thumbprint>" "HKLM\RdcWinPE\Microsoft\SystemCertificates\Root\Certificates\<thumbprint>" /s /f
reg copy "HKLM\SOFTWARE\Microsoft\SystemCertificates\TrustedPublisher\Certificates\<thumbprint>" "HKLM\RdcWinPE\Microsoft\SystemCertificates\TrustedPublisher\Certificates\<thumbprint>" /s /f
reg unload HKLM\RdcWinPE
```

Commit the image after both copies succeed and the hive is unloaded. Repeat
for each other `boot.wim` index that gets the driver.

On the test computer, turn off Secure Boot before booting the media. On
the writable media, enable test signing for the default Windows PE boot
entry. Replace `<media>` with its path, keeping the quotes.

```
bcdedit /store "<media>\boot\bcd" /set {default} testsigning on
```

For UEFI boot, use the media's `efi\microsoft\boot\bcd` store. After Windows
Setup finishes, run the RDC package's Setup for the RDC USB Tree, the
applicable filters and the Add/Remove Programs entry.

## NTLite: Windows 7 to 10

1. Load the image (`install.wim`, and `boot.wim` for Setup itself) in NTLite.
2. On the Drivers page choose Add, and pick `rdcuxhci.inf` in `nt-x86` or `nt-x64`, as the image is 32-bit or 64-bit; add it to each edition of `install.wim` wanted.
3. Add it to `boot.wim` as well, to both its images (Windows PE and Setup), where a USB keyboard, mouse or stick on the USB 3 controller is needed during Setup itself; a machine whose Setup already serves the controller needs none there.
4. Add the applicable UAS INF from `nt-x86\` or `nt-x64\` and class INFs from `USBDRV\<kind>\nt-x86\` or `USBDRV\<kind>\nt-x64\` to the intended images, matching the image.
5. Apply, and write the image.

Windows 8, 8.1 and 10 have a USB 3 driver of their own: on those, integrate the driver only where it is wanted in place of Windows' own (below).

## DISM: Windows 7 to 10

From an administrator command prompt, with `install.wim` and `boot.wim` copied to a folder you can write to and an empty mount folder:

```
dism /Get-WimInfo /WimFile:C:\work\install.wim
dism /Mount-Wim /WimFile:C:\work\install.wim /Index:1 /MountDir:C:\work\mount
dism /Image:C:\work\mount /Add-Driver /Driver:C:\pkg\nt-x86\rdcuxhci.inf /ForceUnsigned
dism /Unmount-Wim /MountDir:C:\work\mount /Commit
```

Use the index of the edition you install and repeat for each; `nt-x64` for a 64-bit image. Repeat the Add-Driver step with the full path to the UAS INF in the family folder and to each applicable class INF under `USBDRV\<kind>\<family>\`, for example `/Driver:C:\pkg\nt-x86\rdcuas.inf` for a 32-bit Windows 7 image. Do the same for `boot.wim`, whose index 1 is Windows PE and index 2 is Setup, where the driver is needed during Setup. `/ForceUnsigned` is needed: the 32-bit package is unsigned, and the 64-bit package carries a test signature, which DISM does not take as a signature without it.

## 64-bit Windows Vista to 10: the test signature

64-bit Vista and later load a kernel driver only when it is signed. To test-sign the ordinary 64-bit package, use `scripts\sign-test.ps1 -Package <the package> [-Pfx <file>] [-PasswordFile <file>] [-Wdk <WDK 7.1 folder>]`. It signs the Windows images and catalogs and writes `nt-x64\rdcutest.cer`.

The local signing script preserves x64 sets already signed by the pinned function-driver release. Base downloads with signed X64 Setup media use the separate ready-folder procedure in `scripts/README.md`, "The download".

`-Pfx`, or the environment variable `RDCU_TESTSIGN_PFX`, names the password-protected `.pfx` kept outside the repository. `-PasswordFile` reads its password from a file, `-Wdk` names the WDK 7.1 folder, and `sign-test.ps1 -Create -Pfx <file>` makes a key.

Windows accepts the signature only in test-signing mode and with the package's certificate trusted. If BitLocker protects the system drive, suspend it before changing the boot setting. After Setup, run these commands from an administrator command prompt in the package.

```
certutil -addstore Root nt-x64\rdcutest.cer
certutil -addstore TrustedPublisher nt-x64\rdcutest.cer
bcdedit /set testsigning on
```

On Windows Vista through 10 x64, the pinned UAS, MIDI, audio
and serial drivers require Test Mode and trust in their shared certificate.
Setup adds it when you install through Setup. For an integrated image or
a manual Have Disk install, trust it on the installed system from an
administrator Command Prompt in the extracted package.

```text
certutil -addstore Root USBDRV\rdc-usb-function-drivers.cer
certutil -addstore TrustedPublisher USBDRV\rdc-usb-function-drivers.cer
```

Until the restart, the integrated driver is installed but not loaded, and
the controller is left without a running driver. Restart Windows and run
`bcdedit /enum {current}` to verify that it shows `testsigning Yes`.
If the Windows Security prompt appears during installation, choose
"Install this driver software anyway" for the RDC driver. On Windows 8, 8.1 and 10, Secure Boot must be off for test-signing mode. Windows shows "Test Mode" on the desktop while test signing is on. XP x64 and Server 2003 x64 need no test-signing mode: Windows may ask before it installs a driver it cannot verify, and the driver loads without the certificate trusted.

## Windows 8, 8.1 and 10

These have a USB 3 driver of their own, and the INF matches every USB 3 controller (`PCI\CC_0C0330`) as well. Integrate the driver only when it is wanted in place of Windows' own on every USB 3 controller of the machines installed from the image.
