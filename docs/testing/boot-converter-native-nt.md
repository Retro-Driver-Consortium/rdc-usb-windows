# Installed-system USB boot converter on native NT

Task 11.37-R and [design record 0002, section 9.8](../design/0002-installer-and-tree-adaptation.md).
The post-conversion USB logon stall is open as [issue 0055](../issues/0055-usb-conversion-logon-stall.md).

## Emulator readings

The XP x86 r11 and Server 2003 x64 r10 legs used QEMU 11.1.0 (build
ge470268ff4). The package manifest SHA-256 values stand in for source
commits as the build identifiers.

- r11 x86 (Windows 2000 and XP):
  `118bbdd6684d7b3620997ab837fb6e17c644413f7ce0108a51f3526d451abffb`
- r11 amd64 (XP x64 and Server 2003 x64):
  `ad03a36c911a80cfb10316de53a0fdd375249a925dc10d84b04abe3501b3bf59`
- r10 amd64 (Server 2003 x64 and the XP x64 comparison):
  `d7a39d375299e4ccd50d2ea75973db8cbc002da31485576d04410957916a8d04`

### USB starts

- `final.wininst.wininst-boot-convert-xp-r11` (Windows XP RTM x86,
  QEMU xHCI). The first converted USB start (`usb1`) failed after 1206 s
  at the welcome screen. The pre-logon screen saver was disabled and the
  rig sent no input. User profile and Group Policy processing ran, but
  Userinit and Explorer did not start. The guest continued to perform disk
  I/O and run idle tasks, including a System Restore checkpoint 18 minutes
  into the wait. In the same run, IDE starts reached Explorer within
  one second of user Group Policy.
- `final.wininst.wcx2-convert-xp64-r11` (Windows XP x64). The `usb1`
  taskbar never appeared during the run.
- `final.wininst.wcx2-convert-2003x64-r11` (Windows Server 2003 x64).
  The `usb1` taskbar never appeared during the run.
- `final.wininst.wininst-boot-convert-2000-r11` (Windows 2000). Both USB
  starts reached the desktop with the pre-logon screen saver off. A
  later reading showed Found New Hardware for the controller.
- `final.wininst.wcx2-convert-2003x64-r10` (Windows Server 2003 x64,
  QEMU xHCI). On both USB starts, SetupAPI first logged client-side
  installation 602 s after server-side installation and 604 s after EventLog
  started. The pre-logon screen saver was enabled with a 600 s timeout.
  The first start showed Found New Hardware over the desktop. On the second
  start, the screen saver covered the logged-on session and the rig did
  not see the shell. The boot and USB disk I/O continued. The XP x64
  comparison in the same diagnosis reached the desktop after 670 s and
  676 s on its two USB starts.

## Logon evidence

SetupAPI logged `required reboot` (W104) during USB logon while
installing the USB disk and its USBSTOR disk device. The boot volume
vetoed query-remove (W100). This was recorded in XP r11 `usb1` and
Server 2003 x64 r10 `usb1`. The disk installs did not repeat on Server
2003 x64 r10 `usb2`, where the logon delay recurred. The QEMU xHCI PCI
device (`PCI\VEN_1B36&DEV_000D`) and `USB\RDCUXHCI_ROOT_HUB` logged
`no compatible drivers` (0xe0000228); the unmatched devices recurred on
both Server 2003 x64 USB starts and prompted Found New Hardware.

The timings implicate the pre-logon screen-saver event in releasing the
stall when enabled. With it disabled, XP r11 stayed at welcome throughout
the observation window, with no automatic path to the desktop observed.
The cause of the stall remains unconfirmed.

## Reading owed

On Windows 2000, Windows XP, Windows XP x64 and Windows Server 2003 x64,
boot the converted USB system with the pre-logon screen saver disabled
and no input. Explorer must appear about one minute after boot on each
system. Record elapsed time on the first and second USB starts. This
reading belongs to release 2 (roadmap question 2036).
