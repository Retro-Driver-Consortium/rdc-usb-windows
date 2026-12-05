# Windows 98 first edition asks for `usbui.dll`, which the edition does not have

State: fixed (maintainers decided option b of question 2103). Found by the install reading of design record 0226 on Windows 98
first edition (4.10.1998), an emulator reading; see
[the test record](../testing/w98fe-readings.md). The fix was read: an unattended
`/yes /usb /ehci` install on the first edition raised no Insert Disk box.

While Setup installs the xHCI controller, Windows shows "Insert Disk": the file
`usbui.dll` on "RDC USB Driver Disk" cannot be found. The cause is
`rdcuxhci.inf`, section `Xhci.CopyUI`, which copies `usbui.dll,,,16` (do not
overwrite) so that a 98 SE or ME with no Windows USB driver installed yet has
the property-page provider that `EnumPropPages32` names. The first edition's
retail CD carries no `usbui.dll` in any cabinet (it has `lgpusbui.dll`
only), so the copy has no source: pointing "Copy files from" at the CD's
`WIN98` folder fails, and Skip File lets the install finish.

What follows from it on the first edition: the install waits for a person
on that dialog (an unattended Setup run waits), and the controller's property
pages that `usbui.dll` provides are absent. The controller itself started with
problem 0 after Skip File.

Fix options (design record 0226, question 2103; the maintainers decided the second):

- Document Skip File for the first edition (the install guide's section) and
  leave the INF alone.
- Have Setup stage an INF for the first edition without the copy and without
  the `EnumPropPages32` values; this changes the packaged INF's bytes per
  system and is the maintainers' choice.
