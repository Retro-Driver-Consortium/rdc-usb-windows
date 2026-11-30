# 0055 - USB-hosted logon stalls after installed-system conversion

**State:** open. The maintainers' coordinator agreed to merge task 11.37
with the fault open and assigned the fix to `wt/cvfnh`. The fix and the
11.37-R readings belong to release 2 under roadmap question 2036.

## Seen

On QEMU xHCI, USB-hosted logon waited after conversion on three systems:

- Windows XP x86 (`final.wininst.wininst-boot-convert-xp-r11`): `usb1`
  stayed at the welcome screen for 1206 s with the pre-logon screen saver
  off.
- Windows XP x64 (`final.wininst.wcx2-convert-xp64-r11`): the `usb1`
  taskbar never appeared during the run.
- Windows Server 2003 x64 (`final.wininst.wcx2-convert-2003x64-r11`):
  the `usb1` taskbar never appeared during the run. In r10, both USB
  starts took about ten minutes to log on with the pre-logon screen
  saver enabled. The rig saw the shell on the first start. The screen
  saver covered the second session.

The timings suggest that logon waits for the pre-logon screen-saver
event. The screen saver normally starts after 600 s. With it off, the
wait can outlast the observation window. The
[boot converter test record](../testing/boot-converter-native-nt.md)
gives the timings and SetupAPI evidence.

## Windows 2000

Windows 2000 r11 (`final.wininst.wininst-boot-convert-2000-r11`)
reached the desktop on both USB starts with the pre-logon screen saver
off. A later reading showed Found New Hardware for the controller.

## Diagnosis

During USB logon, the USB disk and USBSTOR disk installs reported
`required reboot` after the boot volume vetoed removal. The xHCI PCI
device and `USB\RDCUXHCI_ROOT_HUB` reported `no compatible drivers`,
prompting Found New Hardware. The delay recurred on a Server 2003 x64
USB start where the disk installs did not repeat. The screen-saver
timing and the disabled-saver reading support the link to the pre-logon
screen-saver event. The underlying cause remains open.

## Pass check

Explorer appears about one minute after boot with the pre-logon screen
saver disabled and no input on Windows 2000, Windows XP, Windows XP x64
and Windows Server 2003 x64.
