# vxd

The PCI bridge window VxD for Windows 98 SE and ME is `RDCUPFW.VXD` in `pfw`.

The Windows 95 host, `RDCUHCD.VXD`, was here until it was retired (roadmap question 493, and the maintainers' decision to take it out of the tree for the first release, task 25.9): a static VxD that ran rdc-usb-core's UHCI, OHCI, EHCI and interim xHCI cores, polling only, and bound no device. Windows 95 is served by this project's WDM drivers on rdc-winwdm (`docs/using/install-winwdm.md`). Its design and what was read of it stay as history in `docs/design/0003-windows95-vxd-host.md` and `docs/testing/` (`rdcuhcd-first-image.md` and the records after it); its code is in the history of this repository before the commit that retired it.

## The build

`scripts\build-vxd.ps1`, called by `scripts\build.ps1`, runs `scripts\build-pfw.ps1`: Open Watcom 2 and the Windows 98 SE DDK's `LINK.EXE` 5.12, as xHCI98 builds them, taking nothing of rdc-usb-core. The images go to `out\vxd\x86\` and, for the test builds, `out\vxd\x86\qemu\`. The import check holds each to its list in `scripts\imports\`.
