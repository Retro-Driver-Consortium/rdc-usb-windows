# src/wdm/class

The shared Windows 95 and Windows NT 3.1 to 4.0 INFs for drivers of rdc-usb-function-drivers under rdc-winwdm follow the form of design record 0053, question 1108, (a): one INF per driver, its undecorated models section alone, `DevLoader` `*WDMKIT` and `NTMPDriver` for Windows 95, an `.NT` install section with its service for `HOSTCTL` on NT. `scripts/check-wwinf.ps1` checks the shared INFs; `scripts/build-class.ps1` runs it.

- `rdcuhdu.inf`: rdc-usb-function-drivers' HID minidriver, `rdcuhdu.sys` (its design record 0036; the name a proposal, its question 690), for every USB HID interface (roadmap questions 1206 to 1210). `scripts/build-class.ps1` puts it, with the build's `DriverVer` date, beside the image it builds in `out\class\hidmini`, where the pinned commit of rdc-usb-function-drivers (`src/wdm/class.commit`) holds the minidriver.
- `rdcumscw.inf`: rdc-usb-function-drivers' storage front end, `rdcumsc.sys` (its design record 0029), for every USB mass storage interface, the front end's own match refusing the protocols it does not serve (design record 0071; roadmap task 25.5); on Windows 95 the port driver file `rdcumsio.pdr` carries each unit to the I/O Supervisor (that repository's record 0034, section 2.16). The name keeps it apart from that repository's own `rdcumsc.inf` of the Windows 98 packages. `scripts/build-class.ps1` puts it, `rdcumsiw.inf` and `rdcumsio.pdr` beside the x86 image in `out\class\msc`.
- `rdcumsiw.inf`: the Windows 95 storage-unit INF, derived from the shipped rdc-usb-function-drivers' `rdcumsio.inf`. It binds a disk's child devnode to the preinstalled `rdcumsio.pdr` in `SYSTEM\IOSUBSYS`. The shared `rdcumsio.inf` serves the Windows 98 and ME packages.
- `rdcuserw.inf`: rdc-usb-function-drivers' serial front end, `rdcuser.sys` (its design record 0038), for CDC ACM and the bridges the serial core serves on NT 3.1 to 4.0 (design record 0071, section 9; roadmap task 17.1). The model IDs include the split serial interfaces. Windows 95 uses the debugger-log side. The class build checks the model IDs against the pinned serial module tables with `scripts/check-serial-wwinf.ps1`. The name keeps it apart from that repository's own `rdcuser9.inf` and `rdcuser2.inf` of the Windows 98 and later packages. `scripts/build-class.ps1` puts it beside the x86 image in `out\class\serial`.

`scripts/make-packages.ps1` carries the minidriver and its HID class stand-in and the serial pair in the older systems' package folders `USBDRV\<class>\95\` and `USBDRV\<class>\nt3-4\`, and the storage set (its two INFs, its image and its port driver file), which is also the UAS driver there, in `95\` and `nt3-4\` beside the controller drivers (design record 0072, section 2.5; roadmap task 18.7) (the HID pair in `USBDRV\hid\95\` and `USBDRV\hid\nt3-4\`, maintainers: "Move under USBDRV"; design record 0053, section 11; design record 0071). The installer installs what the folder carries on NT 3.1 to 4.0 and Windows 95 (design record 0071, section 8): on NT the images and the hosted drivers' keys as the controllers', `hidclass.sys` beside the minidriver; on Windows 95 the INFs in `INF\OTHER`, the images in `SYSTEM32\DRIVERS` and the storage port driver file in `SYSTEM\IOSUBSYS`. The Windows 95 device installs use those prestaged files. The shared class INFs keep their image copy directive in the NT install section.

The optional audio and MIDI set follows design record 0097. `rdcuauwn.inf`
and `rdcumdwn.inf` are NT-only HOSTCTL inputs with an undecorated models
section and NT-decorated install and service sections. The NT host suites check their bindings and settings.
`check-wwinf.ps1` skips these two INFs as standalone inputs and uses them to
check the matching IDs and settings in `rdcuau95.inf` and `rdcumd95.inf`.
The Windows 95 pair uses SetupX's undecorated models, `*WDMKIT` and
`NTMPDriver`. `rdcuvdu.inf` is a Windows 98 and ME INF outside this check.

`build-class.ps1` puts the stamped NT INFs and the checked x86 images,
`rdcuaud.sys` and `rdcumidi.sys`, in `out\class\ntav`. Packaging puts
that set in `USBDRV\audio\nt3-4\` and `USBDRV\midi\nt3-4\` and puts the
Windows 95 INFs with the image each names in `USBDRV\audio\95\` and
`USBDRV\midi\95\`.

`rdcuprnw.inf` installs the printer transport on the older systems (record
0082): rdcuprn.sys on all five systems, rdcuprmn.dll and the printer monitor
registration on Windows 95 alone. The three-file package set is complete
or absent. NT uses its system local port monitor.
